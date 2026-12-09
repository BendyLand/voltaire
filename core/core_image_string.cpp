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

#include <cstdio>
#include <thirdparty/grisu2/grisu2.h>
// This file was generated using the `misc/scripts/ucaps_fetch.py` script.

#define LTU_LEN 1505
#define UTL_LEN 1488

static const int caps_table[LTU_LEN][2] = {
	{ 0x0061, 0x0041 },
	{ 0x0062, 0x0042 },
	{ 0x0063, 0x0043 },
	{ 0x0064, 0x0044 },
	{ 0x0065, 0x0045 },
	{ 0x0066, 0x0046 },
	{ 0x0067, 0x0047 },
	{ 0x0068, 0x0048 },
	{ 0x0069, 0x0049 },
	{ 0x006A, 0x004A },
	{ 0x006B, 0x004B },
	{ 0x006C, 0x004C },
	{ 0x006D, 0x004D },
	{ 0x006E, 0x004E },
	{ 0x006F, 0x004F },
	{ 0x0070, 0x0050 },
	{ 0x0071, 0x0051 },
	{ 0x0072, 0x0052 },
	{ 0x0073, 0x0053 },
	{ 0x0074, 0x0054 },
	{ 0x0075, 0x0055 },
	{ 0x0076, 0x0056 },
	{ 0x0077, 0x0057 },
	{ 0x0078, 0x0058 },
	{ 0x0079, 0x0059 },
	{ 0x007A, 0x005A },
	{ 0x00B5, 0x039C },
	{ 0x00E0, 0x00C0 },
	{ 0x00E1, 0x00C1 },
	{ 0x00E2, 0x00C2 },
	{ 0x00E3, 0x00C3 },
	{ 0x00E4, 0x00C4 },
	{ 0x00E5, 0x00C5 },
	{ 0x00E6, 0x00C6 },
	{ 0x00E7, 0x00C7 },
	{ 0x00E8, 0x00C8 },
	{ 0x00E9, 0x00C9 },
	{ 0x00EA, 0x00CA },
	{ 0x00EB, 0x00CB },
	{ 0x00EC, 0x00CC },
	{ 0x00ED, 0x00CD },
	{ 0x00EE, 0x00CE },
	{ 0x00EF, 0x00CF },
	{ 0x00F0, 0x00D0 },
	{ 0x00F1, 0x00D1 },
	{ 0x00F2, 0x00D2 },
	{ 0x00F3, 0x00D3 },
	{ 0x00F4, 0x00D4 },
	{ 0x00F5, 0x00D5 },
	{ 0x00F6, 0x00D6 },
	{ 0x00F8, 0x00D8 },
	{ 0x00F9, 0x00D9 },
	{ 0x00FA, 0x00DA },
	{ 0x00FB, 0x00DB },
	{ 0x00FC, 0x00DC },
	{ 0x00FD, 0x00DD },
	{ 0x00FE, 0x00DE },
	{ 0x00FF, 0x0178 },
	{ 0x0101, 0x0100 },
	{ 0x0103, 0x0102 },
	{ 0x0105, 0x0104 },
	{ 0x0107, 0x0106 },
	{ 0x0109, 0x0108 },
	{ 0x010B, 0x010A },
	{ 0x010D, 0x010C },
	{ 0x010F, 0x010E },
	{ 0x0111, 0x0110 },
	{ 0x0113, 0x0112 },
	{ 0x0115, 0x0114 },
	{ 0x0117, 0x0116 },
	{ 0x0119, 0x0118 },
	{ 0x011B, 0x011A },
	{ 0x011D, 0x011C },
	{ 0x011F, 0x011E },
	{ 0x0121, 0x0120 },
	{ 0x0123, 0x0122 },
	{ 0x0125, 0x0124 },
	{ 0x0127, 0x0126 },
	{ 0x0129, 0x0128 },
	{ 0x012B, 0x012A },
	{ 0x012D, 0x012C },
	{ 0x012F, 0x012E },
	{ 0x0131, 0x0049 },
	{ 0x0133, 0x0132 },
	{ 0x0135, 0x0134 },
	{ 0x0137, 0x0136 },
	{ 0x013A, 0x0139 },
	{ 0x013C, 0x013B },
	{ 0x013E, 0x013D },
	{ 0x0140, 0x013F },
	{ 0x0142, 0x0141 },
	{ 0x0144, 0x0143 },
	{ 0x0146, 0x0145 },
	{ 0x0148, 0x0147 },
	{ 0x014B, 0x014A },
	{ 0x014D, 0x014C },
	{ 0x014F, 0x014E },
	{ 0x0151, 0x0150 },
	{ 0x0153, 0x0152 },
	{ 0x0155, 0x0154 },
	{ 0x0157, 0x0156 },
	{ 0x0159, 0x0158 },
	{ 0x015B, 0x015A },
	{ 0x015D, 0x015C },
	{ 0x015F, 0x015E },
	{ 0x0161, 0x0160 },
	{ 0x0163, 0x0162 },
	{ 0x0165, 0x0164 },
	{ 0x0167, 0x0166 },
	{ 0x0169, 0x0168 },
	{ 0x016B, 0x016A },
	{ 0x016D, 0x016C },
	{ 0x016F, 0x016E },
	{ 0x0171, 0x0170 },
	{ 0x0173, 0x0172 },
	{ 0x0175, 0x0174 },
	{ 0x0177, 0x0176 },
	{ 0x017A, 0x0179 },
	{ 0x017C, 0x017B },
	{ 0x017E, 0x017D },
	{ 0x017F, 0x0053 },
	{ 0x0180, 0x0243 },
	{ 0x0183, 0x0182 },
	{ 0x0185, 0x0184 },
	{ 0x0188, 0x0187 },
	{ 0x018C, 0x018B },
	{ 0x0192, 0x0191 },
	{ 0x0195, 0x01F6 },
	{ 0x0199, 0x0198 },
	{ 0x019A, 0x023D },
	{ 0x019B, 0xA7DC },
	{ 0x019E, 0x0220 },
	{ 0x01A1, 0x01A0 },
	{ 0x01A3, 0x01A2 },
	{ 0x01A5, 0x01A4 },
	{ 0x01A8, 0x01A7 },
	{ 0x01AD, 0x01AC },
	{ 0x01B0, 0x01AF },
	{ 0x01B4, 0x01B3 },
	{ 0x01B6, 0x01B5 },
	{ 0x01B9, 0x01B8 },
	{ 0x01BD, 0x01BC },
	{ 0x01BF, 0x01F7 },
	{ 0x01C5, 0x01C4 },
	{ 0x01C6, 0x01C4 },
	{ 0x01C8, 0x01C7 },
	{ 0x01C9, 0x01C7 },
	{ 0x01CB, 0x01CA },
	{ 0x01CC, 0x01CA },
	{ 0x01CE, 0x01CD },
	{ 0x01D0, 0x01CF },
	{ 0x01D2, 0x01D1 },
	{ 0x01D4, 0x01D3 },
	{ 0x01D6, 0x01D5 },
	{ 0x01D8, 0x01D7 },
	{ 0x01DA, 0x01D9 },
	{ 0x01DC, 0x01DB },
	{ 0x01DD, 0x018E },
	{ 0x01DF, 0x01DE },
	{ 0x01E1, 0x01E0 },
	{ 0x01E3, 0x01E2 },
	{ 0x01E5, 0x01E4 },
	{ 0x01E7, 0x01E6 },
	{ 0x01E9, 0x01E8 },
	{ 0x01EB, 0x01EA },
	{ 0x01ED, 0x01EC },
	{ 0x01EF, 0x01EE },
	{ 0x01F2, 0x01F1 },
	{ 0x01F3, 0x01F1 },
	{ 0x01F5, 0x01F4 },
	{ 0x01F9, 0x01F8 },
	{ 0x01FB, 0x01FA },
	{ 0x01FD, 0x01FC },
	{ 0x01FF, 0x01FE },
	{ 0x0201, 0x0200 },
	{ 0x0203, 0x0202 },
	{ 0x0205, 0x0204 },
	{ 0x0207, 0x0206 },
	{ 0x0209, 0x0208 },
	{ 0x020B, 0x020A },
	{ 0x020D, 0x020C },
	{ 0x020F, 0x020E },
	{ 0x0211, 0x0210 },
	{ 0x0213, 0x0212 },
	{ 0x0215, 0x0214 },
	{ 0x0217, 0x0216 },
	{ 0x0219, 0x0218 },
	{ 0x021B, 0x021A },
	{ 0x021D, 0x021C },
	{ 0x021F, 0x021E },
	{ 0x0223, 0x0222 },
	{ 0x0225, 0x0224 },
	{ 0x0227, 0x0226 },
	{ 0x0229, 0x0228 },
	{ 0x022B, 0x022A },
	{ 0x022D, 0x022C },
	{ 0x022F, 0x022E },
	{ 0x0231, 0x0230 },
	{ 0x0233, 0x0232 },
	{ 0x023C, 0x023B },
	{ 0x023F, 0x2C7E },
	{ 0x0240, 0x2C7F },
	{ 0x0242, 0x0241 },
	{ 0x0247, 0x0246 },
	{ 0x0249, 0x0248 },
	{ 0x024B, 0x024A },
	{ 0x024D, 0x024C },
	{ 0x024F, 0x024E },
	{ 0x0250, 0x2C6F },
	{ 0x0251, 0x2C6D },
	{ 0x0252, 0x2C70 },
	{ 0x0253, 0x0181 },
	{ 0x0254, 0x0186 },
	{ 0x0256, 0x0189 },
	{ 0x0257, 0x018A },
	{ 0x0259, 0x018F },
	{ 0x025B, 0x0190 },
	{ 0x025C, 0xA7AB },
	{ 0x0260, 0x0193 },
	{ 0x0261, 0xA7AC },
	{ 0x0263, 0x0194 },
	{ 0x0264, 0xA7CB },
	{ 0x0265, 0xA78D },
	{ 0x0266, 0xA7AA },
	{ 0x0268, 0x0197 },
	{ 0x0269, 0x0196 },
	{ 0x026A, 0xA7AE },
	{ 0x026B, 0x2C62 },
	{ 0x026C, 0xA7AD },
	{ 0x026F, 0x019C },
	{ 0x0271, 0x2C6E },
	{ 0x0272, 0x019D },
	{ 0x0275, 0x019F },
	{ 0x027D, 0x2C64 },
	{ 0x0280, 0x01A6 },
	{ 0x0282, 0xA7C5 },
	{ 0x0283, 0x01A9 },
	{ 0x0287, 0xA7B1 },
	{ 0x0288, 0x01AE },
	{ 0x0289, 0x0244 },
	{ 0x028A, 0x01B1 },
	{ 0x028B, 0x01B2 },
	{ 0x028C, 0x0245 },
	{ 0x0292, 0x01B7 },
	{ 0x029D, 0xA7B2 },
	{ 0x029E, 0xA7B0 },
	{ 0x0345, 0x0399 },
	{ 0x0371, 0x0370 },
	{ 0x0373, 0x0372 },
	{ 0x0377, 0x0376 },
	{ 0x037B, 0x03FD },
	{ 0x037C, 0x03FE },
	{ 0x037D, 0x03FF },
	{ 0x03AC, 0x0386 },
	{ 0x03AD, 0x0388 },
	{ 0x03AE, 0x0389 },
	{ 0x03AF, 0x038A },
	{ 0x03B1, 0x0391 },
	{ 0x03B2, 0x0392 },
	{ 0x03B3, 0x0393 },
	{ 0x03B4, 0x0394 },
	{ 0x03B5, 0x0395 },
	{ 0x03B6, 0x0396 },
	{ 0x03B7, 0x0397 },
	{ 0x03B8, 0x0398 },
	{ 0x03B9, 0x0399 },
	{ 0x03BA, 0x039A },
	{ 0x03BB, 0x039B },
	{ 0x03BC, 0x039C },
	{ 0x03BD, 0x039D },
	{ 0x03BE, 0x039E },
	{ 0x03BF, 0x039F },
	{ 0x03C0, 0x03A0 },
	{ 0x03C1, 0x03A1 },
	{ 0x03C2, 0x03A3 },
	{ 0x03C3, 0x03A3 },
	{ 0x03C4, 0x03A4 },
	{ 0x03C5, 0x03A5 },
	{ 0x03C6, 0x03A6 },
	{ 0x03C7, 0x03A7 },
	{ 0x03C8, 0x03A8 },
	{ 0x03C9, 0x03A9 },
	{ 0x03CA, 0x03AA },
	{ 0x03CB, 0x03AB },
	{ 0x03CC, 0x038C },
	{ 0x03CD, 0x038E },
	{ 0x03CE, 0x038F },
	{ 0x03D0, 0x0392 },
	{ 0x03D1, 0x0398 },
	{ 0x03D5, 0x03A6 },
	{ 0x03D6, 0x03A0 },
	{ 0x03D7, 0x03CF },
	{ 0x03D9, 0x03D8 },
	{ 0x03DB, 0x03DA },
	{ 0x03DD, 0x03DC },
	{ 0x03DF, 0x03DE },
	{ 0x03E1, 0x03E0 },
	{ 0x03E3, 0x03E2 },
	{ 0x03E5, 0x03E4 },
	{ 0x03E7, 0x03E6 },
	{ 0x03E9, 0x03E8 },
	{ 0x03EB, 0x03EA },
	{ 0x03ED, 0x03EC },
	{ 0x03EF, 0x03EE },
	{ 0x03F0, 0x039A },
	{ 0x03F1, 0x03A1 },
	{ 0x03F2, 0x03F9 },
	{ 0x03F3, 0x037F },
	{ 0x03F5, 0x0395 },
	{ 0x03F8, 0x03F7 },
	{ 0x03FB, 0x03FA },
	{ 0x0430, 0x0410 },
	{ 0x0431, 0x0411 },
	{ 0x0432, 0x0412 },
	{ 0x0433, 0x0413 },
	{ 0x0434, 0x0414 },
	{ 0x0435, 0x0415 },
	{ 0x0436, 0x0416 },
	{ 0x0437, 0x0417 },
	{ 0x0438, 0x0418 },
	{ 0x0439, 0x0419 },
	{ 0x043A, 0x041A },
	{ 0x043B, 0x041B },
	{ 0x043C, 0x041C },
	{ 0x043D, 0x041D },
	{ 0x043E, 0x041E },
	{ 0x043F, 0x041F },
	{ 0x0440, 0x0420 },
	{ 0x0441, 0x0421 },
	{ 0x0442, 0x0422 },
	{ 0x0443, 0x0423 },
	{ 0x0444, 0x0424 },
	{ 0x0445, 0x0425 },
	{ 0x0446, 0x0426 },
	{ 0x0447, 0x0427 },
	{ 0x0448, 0x0428 },
	{ 0x0449, 0x0429 },
	{ 0x044A, 0x042A },
	{ 0x044B, 0x042B },
	{ 0x044C, 0x042C },
	{ 0x044D, 0x042D },
	{ 0x044E, 0x042E },
	{ 0x044F, 0x042F },
	{ 0x0450, 0x0400 },
	{ 0x0451, 0x0401 },
	{ 0x0452, 0x0402 },
	{ 0x0453, 0x0403 },
	{ 0x0454, 0x0404 },
	{ 0x0455, 0x0405 },
	{ 0x0456, 0x0406 },
	{ 0x0457, 0x0407 },
	{ 0x0458, 0x0408 },
	{ 0x0459, 0x0409 },
	{ 0x045A, 0x040A },
	{ 0x045B, 0x040B },
	{ 0x045C, 0x040C },
	{ 0x045D, 0x040D },
	{ 0x045E, 0x040E },
	{ 0x045F, 0x040F },
	{ 0x0461, 0x0460 },
	{ 0x0463, 0x0462 },
	{ 0x0465, 0x0464 },
	{ 0x0467, 0x0466 },
	{ 0x0469, 0x0468 },
	{ 0x046B, 0x046A },
	{ 0x046D, 0x046C },
	{ 0x046F, 0x046E },
	{ 0x0471, 0x0470 },
	{ 0x0473, 0x0472 },
	{ 0x0475, 0x0474 },
	{ 0x0477, 0x0476 },
	{ 0x0479, 0x0478 },
	{ 0x047B, 0x047A },
	{ 0x047D, 0x047C },
	{ 0x047F, 0x047E },
	{ 0x0481, 0x0480 },
	{ 0x048B, 0x048A },
	{ 0x048D, 0x048C },
	{ 0x048F, 0x048E },
	{ 0x0491, 0x0490 },
	{ 0x0493, 0x0492 },
	{ 0x0495, 0x0494 },
	{ 0x0497, 0x0496 },
	{ 0x0499, 0x0498 },
	{ 0x049B, 0x049A },
	{ 0x049D, 0x049C },
	{ 0x049F, 0x049E },
	{ 0x04A1, 0x04A0 },
	{ 0x04A3, 0x04A2 },
	{ 0x04A5, 0x04A4 },
	{ 0x04A7, 0x04A6 },
	{ 0x04A9, 0x04A8 },
	{ 0x04AB, 0x04AA },
	{ 0x04AD, 0x04AC },
	{ 0x04AF, 0x04AE },
	{ 0x04B1, 0x04B0 },
	{ 0x04B3, 0x04B2 },
	{ 0x04B5, 0x04B4 },
	{ 0x04B7, 0x04B6 },
	{ 0x04B9, 0x04B8 },
	{ 0x04BB, 0x04BA },
	{ 0x04BD, 0x04BC },
	{ 0x04BF, 0x04BE },
	{ 0x04C2, 0x04C1 },
	{ 0x04C4, 0x04C3 },
	{ 0x04C6, 0x04C5 },
	{ 0x04C8, 0x04C7 },
	{ 0x04CA, 0x04C9 },
	{ 0x04CC, 0x04CB },
	{ 0x04CE, 0x04CD },
	{ 0x04CF, 0x04C0 },
	{ 0x04D1, 0x04D0 },
	{ 0x04D3, 0x04D2 },
	{ 0x04D5, 0x04D4 },
	{ 0x04D7, 0x04D6 },
	{ 0x04D9, 0x04D8 },
	{ 0x04DB, 0x04DA },
	{ 0x04DD, 0x04DC },
	{ 0x04DF, 0x04DE },
	{ 0x04E1, 0x04E0 },
	{ 0x04E3, 0x04E2 },
	{ 0x04E5, 0x04E4 },
	{ 0x04E7, 0x04E6 },
	{ 0x04E9, 0x04E8 },
	{ 0x04EB, 0x04EA },
	{ 0x04ED, 0x04EC },
	{ 0x04EF, 0x04EE },
	{ 0x04F1, 0x04F0 },
	{ 0x04F3, 0x04F2 },
	{ 0x04F5, 0x04F4 },
	{ 0x04F7, 0x04F6 },
	{ 0x04F9, 0x04F8 },
	{ 0x04FB, 0x04FA },
	{ 0x04FD, 0x04FC },
	{ 0x04FF, 0x04FE },
	{ 0x0501, 0x0500 },
	{ 0x0503, 0x0502 },
	{ 0x0505, 0x0504 },
	{ 0x0507, 0x0506 },
	{ 0x0509, 0x0508 },
	{ 0x050B, 0x050A },
	{ 0x050D, 0x050C },
	{ 0x050F, 0x050E },
	{ 0x0511, 0x0510 },
	{ 0x0513, 0x0512 },
	{ 0x0515, 0x0514 },
	{ 0x0517, 0x0516 },
	{ 0x0519, 0x0518 },
	{ 0x051B, 0x051A },
	{ 0x051D, 0x051C },
	{ 0x051F, 0x051E },
	{ 0x0521, 0x0520 },
	{ 0x0523, 0x0522 },
	{ 0x0525, 0x0524 },
	{ 0x0527, 0x0526 },
	{ 0x0529, 0x0528 },
	{ 0x052B, 0x052A },
	{ 0x052D, 0x052C },
	{ 0x052F, 0x052E },
	{ 0x0561, 0x0531 },
	{ 0x0562, 0x0532 },
	{ 0x0563, 0x0533 },
	{ 0x0564, 0x0534 },
	{ 0x0565, 0x0535 },
	{ 0x0566, 0x0536 },
	{ 0x0567, 0x0537 },
	{ 0x0568, 0x0538 },
	{ 0x0569, 0x0539 },
	{ 0x056A, 0x053A },
	{ 0x056B, 0x053B },
	{ 0x056C, 0x053C },
	{ 0x056D, 0x053D },
	{ 0x056E, 0x053E },
	{ 0x056F, 0x053F },
	{ 0x0570, 0x0540 },
	{ 0x0571, 0x0541 },
	{ 0x0572, 0x0542 },
	{ 0x0573, 0x0543 },
	{ 0x0574, 0x0544 },
	{ 0x0575, 0x0545 },
	{ 0x0576, 0x0546 },
	{ 0x0577, 0x0547 },
	{ 0x0578, 0x0548 },
	{ 0x0579, 0x0549 },
	{ 0x057A, 0x054A },
	{ 0x057B, 0x054B },
	{ 0x057C, 0x054C },
	{ 0x057D, 0x054D },
	{ 0x057E, 0x054E },
	{ 0x057F, 0x054F },
	{ 0x0580, 0x0550 },
	{ 0x0581, 0x0551 },
	{ 0x0582, 0x0552 },
	{ 0x0583, 0x0553 },
	{ 0x0584, 0x0554 },
	{ 0x0585, 0x0555 },
	{ 0x0586, 0x0556 },
	{ 0x10D0, 0x1C90 },
	{ 0x10D1, 0x1C91 },
	{ 0x10D2, 0x1C92 },
	{ 0x10D3, 0x1C93 },
	{ 0x10D4, 0x1C94 },
	{ 0x10D5, 0x1C95 },
	{ 0x10D6, 0x1C96 },
	{ 0x10D7, 0x1C97 },
	{ 0x10D8, 0x1C98 },
	{ 0x10D9, 0x1C99 },
	{ 0x10DA, 0x1C9A },
	{ 0x10DB, 0x1C9B },
	{ 0x10DC, 0x1C9C },
	{ 0x10DD, 0x1C9D },
	{ 0x10DE, 0x1C9E },
	{ 0x10DF, 0x1C9F },
	{ 0x10E0, 0x1CA0 },
	{ 0x10E1, 0x1CA1 },
	{ 0x10E2, 0x1CA2 },
	{ 0x10E3, 0x1CA3 },
	{ 0x10E4, 0x1CA4 },
	{ 0x10E5, 0x1CA5 },
	{ 0x10E6, 0x1CA6 },
	{ 0x10E7, 0x1CA7 },
	{ 0x10E8, 0x1CA8 },
	{ 0x10E9, 0x1CA9 },
	{ 0x10EA, 0x1CAA },
	{ 0x10EB, 0x1CAB },
	{ 0x10EC, 0x1CAC },
	{ 0x10ED, 0x1CAD },
	{ 0x10EE, 0x1CAE },
	{ 0x10EF, 0x1CAF },
	{ 0x10F0, 0x1CB0 },
	{ 0x10F1, 0x1CB1 },
	{ 0x10F2, 0x1CB2 },
	{ 0x10F3, 0x1CB3 },
	{ 0x10F4, 0x1CB4 },
	{ 0x10F5, 0x1CB5 },
	{ 0x10F6, 0x1CB6 },
	{ 0x10F7, 0x1CB7 },
	{ 0x10F8, 0x1CB8 },
	{ 0x10F9, 0x1CB9 },
	{ 0x10FA, 0x1CBA },
	{ 0x10FD, 0x1CBD },
	{ 0x10FE, 0x1CBE },
	{ 0x10FF, 0x1CBF },
	{ 0x13F8, 0x13F0 },
	{ 0x13F9, 0x13F1 },
	{ 0x13FA, 0x13F2 },
	{ 0x13FB, 0x13F3 },
	{ 0x13FC, 0x13F4 },
	{ 0x13FD, 0x13F5 },
	{ 0x1C80, 0x0412 },
	{ 0x1C81, 0x0414 },
	{ 0x1C82, 0x041E },
	{ 0x1C83, 0x0421 },
	{ 0x1C84, 0x0422 },
	{ 0x1C85, 0x0422 },
	{ 0x1C86, 0x042A },
	{ 0x1C87, 0x0462 },
	{ 0x1C88, 0xA64A },
	{ 0x1C8A, 0x1C89 },
	{ 0x1D79, 0xA77D },
	{ 0x1D7D, 0x2C63 },
	{ 0x1D8E, 0xA7C6 },
	{ 0x1E01, 0x1E00 },
	{ 0x1E03, 0x1E02 },
	{ 0x1E05, 0x1E04 },
	{ 0x1E07, 0x1E06 },
	{ 0x1E09, 0x1E08 },
	{ 0x1E0B, 0x1E0A },
	{ 0x1E0D, 0x1E0C },
	{ 0x1E0F, 0x1E0E },
	{ 0x1E11, 0x1E10 },
	{ 0x1E13, 0x1E12 },
	{ 0x1E15, 0x1E14 },
	{ 0x1E17, 0x1E16 },
	{ 0x1E19, 0x1E18 },
	{ 0x1E1B, 0x1E1A },
	{ 0x1E1D, 0x1E1C },
	{ 0x1E1F, 0x1E1E },
	{ 0x1E21, 0x1E20 },
	{ 0x1E23, 0x1E22 },
	{ 0x1E25, 0x1E24 },
	{ 0x1E27, 0x1E26 },
	{ 0x1E29, 0x1E28 },
	{ 0x1E2B, 0x1E2A },
	{ 0x1E2D, 0x1E2C },
	{ 0x1E2F, 0x1E2E },
	{ 0x1E31, 0x1E30 },
	{ 0x1E33, 0x1E32 },
	{ 0x1E35, 0x1E34 },
	{ 0x1E37, 0x1E36 },
	{ 0x1E39, 0x1E38 },
	{ 0x1E3B, 0x1E3A },
	{ 0x1E3D, 0x1E3C },
	{ 0x1E3F, 0x1E3E },
	{ 0x1E41, 0x1E40 },
	{ 0x1E43, 0x1E42 },
	{ 0x1E45, 0x1E44 },
	{ 0x1E47, 0x1E46 },
	{ 0x1E49, 0x1E48 },
	{ 0x1E4B, 0x1E4A },
	{ 0x1E4D, 0x1E4C },
	{ 0x1E4F, 0x1E4E },
	{ 0x1E51, 0x1E50 },
	{ 0x1E53, 0x1E52 },
	{ 0x1E55, 0x1E54 },
	{ 0x1E57, 0x1E56 },
	{ 0x1E59, 0x1E58 },
	{ 0x1E5B, 0x1E5A },
	{ 0x1E5D, 0x1E5C },
	{ 0x1E5F, 0x1E5E },
	{ 0x1E61, 0x1E60 },
	{ 0x1E63, 0x1E62 },
	{ 0x1E65, 0x1E64 },
	{ 0x1E67, 0x1E66 },
	{ 0x1E69, 0x1E68 },
	{ 0x1E6B, 0x1E6A },
	{ 0x1E6D, 0x1E6C },
	{ 0x1E6F, 0x1E6E },
	{ 0x1E71, 0x1E70 },
	{ 0x1E73, 0x1E72 },
	{ 0x1E75, 0x1E74 },
	{ 0x1E77, 0x1E76 },
	{ 0x1E79, 0x1E78 },
	{ 0x1E7B, 0x1E7A },
	{ 0x1E7D, 0x1E7C },
	{ 0x1E7F, 0x1E7E },
	{ 0x1E81, 0x1E80 },
	{ 0x1E83, 0x1E82 },
	{ 0x1E85, 0x1E84 },
	{ 0x1E87, 0x1E86 },
	{ 0x1E89, 0x1E88 },
	{ 0x1E8B, 0x1E8A },
	{ 0x1E8D, 0x1E8C },
	{ 0x1E8F, 0x1E8E },
	{ 0x1E91, 0x1E90 },
	{ 0x1E93, 0x1E92 },
	{ 0x1E95, 0x1E94 },
	{ 0x1E9B, 0x1E60 },
	{ 0x1EA1, 0x1EA0 },
	{ 0x1EA3, 0x1EA2 },
	{ 0x1EA5, 0x1EA4 },
	{ 0x1EA7, 0x1EA6 },
	{ 0x1EA9, 0x1EA8 },
	{ 0x1EAB, 0x1EAA },
	{ 0x1EAD, 0x1EAC },
	{ 0x1EAF, 0x1EAE },
	{ 0x1EB1, 0x1EB0 },
	{ 0x1EB3, 0x1EB2 },
	{ 0x1EB5, 0x1EB4 },
	{ 0x1EB7, 0x1EB6 },
	{ 0x1EB9, 0x1EB8 },
	{ 0x1EBB, 0x1EBA },
	{ 0x1EBD, 0x1EBC },
	{ 0x1EBF, 0x1EBE },
	{ 0x1EC1, 0x1EC0 },
	{ 0x1EC3, 0x1EC2 },
	{ 0x1EC5, 0x1EC4 },
	{ 0x1EC7, 0x1EC6 },
	{ 0x1EC9, 0x1EC8 },
	{ 0x1ECB, 0x1ECA },
	{ 0x1ECD, 0x1ECC },
	{ 0x1ECF, 0x1ECE },
	{ 0x1ED1, 0x1ED0 },
	{ 0x1ED3, 0x1ED2 },
	{ 0x1ED5, 0x1ED4 },
	{ 0x1ED7, 0x1ED6 },
	{ 0x1ED9, 0x1ED8 },
	{ 0x1EDB, 0x1EDA },
	{ 0x1EDD, 0x1EDC },
	{ 0x1EDF, 0x1EDE },
	{ 0x1EE1, 0x1EE0 },
	{ 0x1EE3, 0x1EE2 },
	{ 0x1EE5, 0x1EE4 },
	{ 0x1EE7, 0x1EE6 },
	{ 0x1EE9, 0x1EE8 },
	{ 0x1EEB, 0x1EEA },
	{ 0x1EED, 0x1EEC },
	{ 0x1EEF, 0x1EEE },
	{ 0x1EF1, 0x1EF0 },
	{ 0x1EF3, 0x1EF2 },
	{ 0x1EF5, 0x1EF4 },
	{ 0x1EF7, 0x1EF6 },
	{ 0x1EF9, 0x1EF8 },
	{ 0x1EFB, 0x1EFA },
	{ 0x1EFD, 0x1EFC },
	{ 0x1EFF, 0x1EFE },
	{ 0x1F00, 0x1F08 },
	{ 0x1F01, 0x1F09 },
	{ 0x1F02, 0x1F0A },
	{ 0x1F03, 0x1F0B },
	{ 0x1F04, 0x1F0C },
	{ 0x1F05, 0x1F0D },
	{ 0x1F06, 0x1F0E },
	{ 0x1F07, 0x1F0F },
	{ 0x1F10, 0x1F18 },
	{ 0x1F11, 0x1F19 },
	{ 0x1F12, 0x1F1A },
	{ 0x1F13, 0x1F1B },
	{ 0x1F14, 0x1F1C },
	{ 0x1F15, 0x1F1D },
	{ 0x1F20, 0x1F28 },
	{ 0x1F21, 0x1F29 },
	{ 0x1F22, 0x1F2A },
	{ 0x1F23, 0x1F2B },
	{ 0x1F24, 0x1F2C },
	{ 0x1F25, 0x1F2D },
	{ 0x1F26, 0x1F2E },
	{ 0x1F27, 0x1F2F },
	{ 0x1F30, 0x1F38 },
	{ 0x1F31, 0x1F39 },
	{ 0x1F32, 0x1F3A },
	{ 0x1F33, 0x1F3B },
	{ 0x1F34, 0x1F3C },
	{ 0x1F35, 0x1F3D },
	{ 0x1F36, 0x1F3E },
	{ 0x1F37, 0x1F3F },
	{ 0x1F40, 0x1F48 },
	{ 0x1F41, 0x1F49 },
	{ 0x1F42, 0x1F4A },
	{ 0x1F43, 0x1F4B },
	{ 0x1F44, 0x1F4C },
	{ 0x1F45, 0x1F4D },
	{ 0x1F51, 0x1F59 },
	{ 0x1F53, 0x1F5B },
	{ 0x1F55, 0x1F5D },
	{ 0x1F57, 0x1F5F },
	{ 0x1F60, 0x1F68 },
	{ 0x1F61, 0x1F69 },
	{ 0x1F62, 0x1F6A },
	{ 0x1F63, 0x1F6B },
	{ 0x1F64, 0x1F6C },
	{ 0x1F65, 0x1F6D },
	{ 0x1F66, 0x1F6E },
	{ 0x1F67, 0x1F6F },
	{ 0x1F70, 0x1FBA },
	{ 0x1F71, 0x1FBB },
	{ 0x1F72, 0x1FC8 },
	{ 0x1F73, 0x1FC9 },
	{ 0x1F74, 0x1FCA },
	{ 0x1F75, 0x1FCB },
	{ 0x1F76, 0x1FDA },
	{ 0x1F77, 0x1FDB },
	{ 0x1F78, 0x1FF8 },
	{ 0x1F79, 0x1FF9 },
	{ 0x1F7A, 0x1FEA },
	{ 0x1F7B, 0x1FEB },
	{ 0x1F7C, 0x1FFA },
	{ 0x1F7D, 0x1FFB },
	{ 0x1F80, 0x1F88 },
	{ 0x1F81, 0x1F89 },
	{ 0x1F82, 0x1F8A },
	{ 0x1F83, 0x1F8B },
	{ 0x1F84, 0x1F8C },
	{ 0x1F85, 0x1F8D },
	{ 0x1F86, 0x1F8E },
	{ 0x1F87, 0x1F8F },
	{ 0x1F90, 0x1F98 },
	{ 0x1F91, 0x1F99 },
	{ 0x1F92, 0x1F9A },
	{ 0x1F93, 0x1F9B },
	{ 0x1F94, 0x1F9C },
	{ 0x1F95, 0x1F9D },
	{ 0x1F96, 0x1F9E },
	{ 0x1F97, 0x1F9F },
	{ 0x1FA0, 0x1FA8 },
	{ 0x1FA1, 0x1FA9 },
	{ 0x1FA2, 0x1FAA },
	{ 0x1FA3, 0x1FAB },
	{ 0x1FA4, 0x1FAC },
	{ 0x1FA5, 0x1FAD },
	{ 0x1FA6, 0x1FAE },
	{ 0x1FA7, 0x1FAF },
	{ 0x1FB0, 0x1FB8 },
	{ 0x1FB1, 0x1FB9 },
	{ 0x1FB3, 0x1FBC },
	{ 0x1FBE, 0x0399 },
	{ 0x1FC3, 0x1FCC },
	{ 0x1FD0, 0x1FD8 },
	{ 0x1FD1, 0x1FD9 },
	{ 0x1FE0, 0x1FE8 },
	{ 0x1FE1, 0x1FE9 },
	{ 0x1FE5, 0x1FEC },
	{ 0x1FF3, 0x1FFC },
	{ 0x214E, 0x2132 },
	{ 0x2170, 0x2160 },
	{ 0x2171, 0x2161 },
	{ 0x2172, 0x2162 },
	{ 0x2173, 0x2163 },
	{ 0x2174, 0x2164 },
	{ 0x2175, 0x2165 },
	{ 0x2176, 0x2166 },
	{ 0x2177, 0x2167 },
	{ 0x2178, 0x2168 },
	{ 0x2179, 0x2169 },
	{ 0x217A, 0x216A },
	{ 0x217B, 0x216B },
	{ 0x217C, 0x216C },
	{ 0x217D, 0x216D },
	{ 0x217E, 0x216E },
	{ 0x217F, 0x216F },
	{ 0x2184, 0x2183 },
	{ 0x24D0, 0x24B6 },
	{ 0x24D1, 0x24B7 },
	{ 0x24D2, 0x24B8 },
	{ 0x24D3, 0x24B9 },
	{ 0x24D4, 0x24BA },
	{ 0x24D5, 0x24BB },
	{ 0x24D6, 0x24BC },
	{ 0x24D7, 0x24BD },
	{ 0x24D8, 0x24BE },
	{ 0x24D9, 0x24BF },
	{ 0x24DA, 0x24C0 },
	{ 0x24DB, 0x24C1 },
	{ 0x24DC, 0x24C2 },
	{ 0x24DD, 0x24C3 },
	{ 0x24DE, 0x24C4 },
	{ 0x24DF, 0x24C5 },
	{ 0x24E0, 0x24C6 },
	{ 0x24E1, 0x24C7 },
	{ 0x24E2, 0x24C8 },
	{ 0x24E3, 0x24C9 },
	{ 0x24E4, 0x24CA },
	{ 0x24E5, 0x24CB },
	{ 0x24E6, 0x24CC },
	{ 0x24E7, 0x24CD },
	{ 0x24E8, 0x24CE },
	{ 0x24E9, 0x24CF },
	{ 0x2C30, 0x2C00 },
	{ 0x2C31, 0x2C01 },
	{ 0x2C32, 0x2C02 },
	{ 0x2C33, 0x2C03 },
	{ 0x2C34, 0x2C04 },
	{ 0x2C35, 0x2C05 },
	{ 0x2C36, 0x2C06 },
	{ 0x2C37, 0x2C07 },
	{ 0x2C38, 0x2C08 },
	{ 0x2C39, 0x2C09 },
	{ 0x2C3A, 0x2C0A },
	{ 0x2C3B, 0x2C0B },
	{ 0x2C3C, 0x2C0C },
	{ 0x2C3D, 0x2C0D },
	{ 0x2C3E, 0x2C0E },
	{ 0x2C3F, 0x2C0F },
	{ 0x2C40, 0x2C10 },
	{ 0x2C41, 0x2C11 },
	{ 0x2C42, 0x2C12 },
	{ 0x2C43, 0x2C13 },
	{ 0x2C44, 0x2C14 },
	{ 0x2C45, 0x2C15 },
	{ 0x2C46, 0x2C16 },
	{ 0x2C47, 0x2C17 },
	{ 0x2C48, 0x2C18 },
	{ 0x2C49, 0x2C19 },
	{ 0x2C4A, 0x2C1A },
	{ 0x2C4B, 0x2C1B },
	{ 0x2C4C, 0x2C1C },
	{ 0x2C4D, 0x2C1D },
	{ 0x2C4E, 0x2C1E },
	{ 0x2C4F, 0x2C1F },
	{ 0x2C50, 0x2C20 },
	{ 0x2C51, 0x2C21 },
	{ 0x2C52, 0x2C22 },
	{ 0x2C53, 0x2C23 },
	{ 0x2C54, 0x2C24 },
	{ 0x2C55, 0x2C25 },
	{ 0x2C56, 0x2C26 },
	{ 0x2C57, 0x2C27 },
	{ 0x2C58, 0x2C28 },
	{ 0x2C59, 0x2C29 },
	{ 0x2C5A, 0x2C2A },
	{ 0x2C5B, 0x2C2B },
	{ 0x2C5C, 0x2C2C },
	{ 0x2C5D, 0x2C2D },
	{ 0x2C5E, 0x2C2E },
	{ 0x2C5F, 0x2C2F },
	{ 0x2C61, 0x2C60 },
	{ 0x2C65, 0x023A },
	{ 0x2C66, 0x023E },
	{ 0x2C68, 0x2C67 },
	{ 0x2C6A, 0x2C69 },
	{ 0x2C6C, 0x2C6B },
	{ 0x2C73, 0x2C72 },
	{ 0x2C76, 0x2C75 },
	{ 0x2C81, 0x2C80 },
	{ 0x2C83, 0x2C82 },
	{ 0x2C85, 0x2C84 },
	{ 0x2C87, 0x2C86 },
	{ 0x2C89, 0x2C88 },
	{ 0x2C8B, 0x2C8A },
	{ 0x2C8D, 0x2C8C },
	{ 0x2C8F, 0x2C8E },
	{ 0x2C91, 0x2C90 },
	{ 0x2C93, 0x2C92 },
	{ 0x2C95, 0x2C94 },
	{ 0x2C97, 0x2C96 },
	{ 0x2C99, 0x2C98 },
	{ 0x2C9B, 0x2C9A },
	{ 0x2C9D, 0x2C9C },
	{ 0x2C9F, 0x2C9E },
	{ 0x2CA1, 0x2CA0 },
	{ 0x2CA3, 0x2CA2 },
	{ 0x2CA5, 0x2CA4 },
	{ 0x2CA7, 0x2CA6 },
	{ 0x2CA9, 0x2CA8 },
	{ 0x2CAB, 0x2CAA },
	{ 0x2CAD, 0x2CAC },
	{ 0x2CAF, 0x2CAE },
	{ 0x2CB1, 0x2CB0 },
	{ 0x2CB3, 0x2CB2 },
	{ 0x2CB5, 0x2CB4 },
	{ 0x2CB7, 0x2CB6 },
	{ 0x2CB9, 0x2CB8 },
	{ 0x2CBB, 0x2CBA },
	{ 0x2CBD, 0x2CBC },
	{ 0x2CBF, 0x2CBE },
	{ 0x2CC1, 0x2CC0 },
	{ 0x2CC3, 0x2CC2 },
	{ 0x2CC5, 0x2CC4 },
	{ 0x2CC7, 0x2CC6 },
	{ 0x2CC9, 0x2CC8 },
	{ 0x2CCB, 0x2CCA },
	{ 0x2CCD, 0x2CCC },
	{ 0x2CCF, 0x2CCE },
	{ 0x2CD1, 0x2CD0 },
	{ 0x2CD3, 0x2CD2 },
	{ 0x2CD5, 0x2CD4 },
	{ 0x2CD7, 0x2CD6 },
	{ 0x2CD9, 0x2CD8 },
	{ 0x2CDB, 0x2CDA },
	{ 0x2CDD, 0x2CDC },
	{ 0x2CDF, 0x2CDE },
	{ 0x2CE1, 0x2CE0 },
	{ 0x2CE3, 0x2CE2 },
	{ 0x2CEC, 0x2CEB },
	{ 0x2CEE, 0x2CED },
	{ 0x2CF3, 0x2CF2 },
	{ 0x2D00, 0x10A0 },
	{ 0x2D01, 0x10A1 },
	{ 0x2D02, 0x10A2 },
	{ 0x2D03, 0x10A3 },
	{ 0x2D04, 0x10A4 },
	{ 0x2D05, 0x10A5 },
	{ 0x2D06, 0x10A6 },
	{ 0x2D07, 0x10A7 },
	{ 0x2D08, 0x10A8 },
	{ 0x2D09, 0x10A9 },
	{ 0x2D0A, 0x10AA },
	{ 0x2D0B, 0x10AB },
	{ 0x2D0C, 0x10AC },
	{ 0x2D0D, 0x10AD },
	{ 0x2D0E, 0x10AE },
	{ 0x2D0F, 0x10AF },
	{ 0x2D10, 0x10B0 },
	{ 0x2D11, 0x10B1 },
	{ 0x2D12, 0x10B2 },
	{ 0x2D13, 0x10B3 },
	{ 0x2D14, 0x10B4 },
	{ 0x2D15, 0x10B5 },
	{ 0x2D16, 0x10B6 },
	{ 0x2D17, 0x10B7 },
	{ 0x2D18, 0x10B8 },
	{ 0x2D19, 0x10B9 },
	{ 0x2D1A, 0x10BA },
	{ 0x2D1B, 0x10BB },
	{ 0x2D1C, 0x10BC },
	{ 0x2D1D, 0x10BD },
	{ 0x2D1E, 0x10BE },
	{ 0x2D1F, 0x10BF },
	{ 0x2D20, 0x10C0 },
	{ 0x2D21, 0x10C1 },
	{ 0x2D22, 0x10C2 },
	{ 0x2D23, 0x10C3 },
	{ 0x2D24, 0x10C4 },
	{ 0x2D25, 0x10C5 },
	{ 0x2D27, 0x10C7 },
	{ 0x2D2D, 0x10CD },
	{ 0xA641, 0xA640 },
	{ 0xA643, 0xA642 },
	{ 0xA645, 0xA644 },
	{ 0xA647, 0xA646 },
	{ 0xA649, 0xA648 },
	{ 0xA64B, 0xA64A },
	{ 0xA64D, 0xA64C },
	{ 0xA64F, 0xA64E },
	{ 0xA651, 0xA650 },
	{ 0xA653, 0xA652 },
	{ 0xA655, 0xA654 },
	{ 0xA657, 0xA656 },
	{ 0xA659, 0xA658 },
	{ 0xA65B, 0xA65A },
	{ 0xA65D, 0xA65C },
	{ 0xA65F, 0xA65E },
	{ 0xA661, 0xA660 },
	{ 0xA663, 0xA662 },
	{ 0xA665, 0xA664 },
	{ 0xA667, 0xA666 },
	{ 0xA669, 0xA668 },
	{ 0xA66B, 0xA66A },
	{ 0xA66D, 0xA66C },
	{ 0xA681, 0xA680 },
	{ 0xA683, 0xA682 },
	{ 0xA685, 0xA684 },
	{ 0xA687, 0xA686 },
	{ 0xA689, 0xA688 },
	{ 0xA68B, 0xA68A },
	{ 0xA68D, 0xA68C },
	{ 0xA68F, 0xA68E },
	{ 0xA691, 0xA690 },
	{ 0xA693, 0xA692 },
	{ 0xA695, 0xA694 },
	{ 0xA697, 0xA696 },
	{ 0xA699, 0xA698 },
	{ 0xA69B, 0xA69A },
	{ 0xA723, 0xA722 },
	{ 0xA725, 0xA724 },
	{ 0xA727, 0xA726 },
	{ 0xA729, 0xA728 },
	{ 0xA72B, 0xA72A },
	{ 0xA72D, 0xA72C },
	{ 0xA72F, 0xA72E },
	{ 0xA733, 0xA732 },
	{ 0xA735, 0xA734 },
	{ 0xA737, 0xA736 },
	{ 0xA739, 0xA738 },
	{ 0xA73B, 0xA73A },
	{ 0xA73D, 0xA73C },
	{ 0xA73F, 0xA73E },
	{ 0xA741, 0xA740 },
	{ 0xA743, 0xA742 },
	{ 0xA745, 0xA744 },
	{ 0xA747, 0xA746 },
	{ 0xA749, 0xA748 },
	{ 0xA74B, 0xA74A },
	{ 0xA74D, 0xA74C },
	{ 0xA74F, 0xA74E },
	{ 0xA751, 0xA750 },
	{ 0xA753, 0xA752 },
	{ 0xA755, 0xA754 },
	{ 0xA757, 0xA756 },
	{ 0xA759, 0xA758 },
	{ 0xA75B, 0xA75A },
	{ 0xA75D, 0xA75C },
	{ 0xA75F, 0xA75E },
	{ 0xA761, 0xA760 },
	{ 0xA763, 0xA762 },
	{ 0xA765, 0xA764 },
	{ 0xA767, 0xA766 },
	{ 0xA769, 0xA768 },
	{ 0xA76B, 0xA76A },
	{ 0xA76D, 0xA76C },
	{ 0xA76F, 0xA76E },
	{ 0xA77A, 0xA779 },
	{ 0xA77C, 0xA77B },
	{ 0xA77F, 0xA77E },
	{ 0xA781, 0xA780 },
	{ 0xA783, 0xA782 },
	{ 0xA785, 0xA784 },
	{ 0xA787, 0xA786 },
	{ 0xA78C, 0xA78B },
	{ 0xA791, 0xA790 },
	{ 0xA793, 0xA792 },
	{ 0xA794, 0xA7C4 },
	{ 0xA797, 0xA796 },
	{ 0xA799, 0xA798 },
	{ 0xA79B, 0xA79A },
	{ 0xA79D, 0xA79C },
	{ 0xA79F, 0xA79E },
	{ 0xA7A1, 0xA7A0 },
	{ 0xA7A3, 0xA7A2 },
	{ 0xA7A5, 0xA7A4 },
	{ 0xA7A7, 0xA7A6 },
	{ 0xA7A9, 0xA7A8 },
	{ 0xA7B5, 0xA7B4 },
	{ 0xA7B7, 0xA7B6 },
	{ 0xA7B9, 0xA7B8 },
	{ 0xA7BB, 0xA7BA },
	{ 0xA7BD, 0xA7BC },
	{ 0xA7BF, 0xA7BE },
	{ 0xA7C1, 0xA7C0 },
	{ 0xA7C3, 0xA7C2 },
	{ 0xA7C8, 0xA7C7 },
	{ 0xA7CA, 0xA7C9 },
	{ 0xA7CD, 0xA7CC },
	{ 0xA7CF, 0xA7CE },
	{ 0xA7D1, 0xA7D0 },
	{ 0xA7D3, 0xA7D2 },
	{ 0xA7D5, 0xA7D4 },
	{ 0xA7D7, 0xA7D6 },
	{ 0xA7D9, 0xA7D8 },
	{ 0xA7DB, 0xA7DA },
	{ 0xA7F6, 0xA7F5 },
	{ 0xAB53, 0xA7B3 },
	{ 0xAB70, 0x13A0 },
	{ 0xAB71, 0x13A1 },
	{ 0xAB72, 0x13A2 },
	{ 0xAB73, 0x13A3 },
	{ 0xAB74, 0x13A4 },
	{ 0xAB75, 0x13A5 },
	{ 0xAB76, 0x13A6 },
	{ 0xAB77, 0x13A7 },
	{ 0xAB78, 0x13A8 },
	{ 0xAB79, 0x13A9 },
	{ 0xAB7A, 0x13AA },
	{ 0xAB7B, 0x13AB },
	{ 0xAB7C, 0x13AC },
	{ 0xAB7D, 0x13AD },
	{ 0xAB7E, 0x13AE },
	{ 0xAB7F, 0x13AF },
	{ 0xAB80, 0x13B0 },
	{ 0xAB81, 0x13B1 },
	{ 0xAB82, 0x13B2 },
	{ 0xAB83, 0x13B3 },
	{ 0xAB84, 0x13B4 },
	{ 0xAB85, 0x13B5 },
	{ 0xAB86, 0x13B6 },
	{ 0xAB87, 0x13B7 },
	{ 0xAB88, 0x13B8 },
	{ 0xAB89, 0x13B9 },
	{ 0xAB8A, 0x13BA },
	{ 0xAB8B, 0x13BB },
	{ 0xAB8C, 0x13BC },
	{ 0xAB8D, 0x13BD },
	{ 0xAB8E, 0x13BE },
	{ 0xAB8F, 0x13BF },
	{ 0xAB90, 0x13C0 },
	{ 0xAB91, 0x13C1 },
	{ 0xAB92, 0x13C2 },
	{ 0xAB93, 0x13C3 },
	{ 0xAB94, 0x13C4 },
	{ 0xAB95, 0x13C5 },
	{ 0xAB96, 0x13C6 },
	{ 0xAB97, 0x13C7 },
	{ 0xAB98, 0x13C8 },
	{ 0xAB99, 0x13C9 },
	{ 0xAB9A, 0x13CA },
	{ 0xAB9B, 0x13CB },
	{ 0xAB9C, 0x13CC },
	{ 0xAB9D, 0x13CD },
	{ 0xAB9E, 0x13CE },
	{ 0xAB9F, 0x13CF },
	{ 0xABA0, 0x13D0 },
	{ 0xABA1, 0x13D1 },
	{ 0xABA2, 0x13D2 },
	{ 0xABA3, 0x13D3 },
	{ 0xABA4, 0x13D4 },
	{ 0xABA5, 0x13D5 },
	{ 0xABA6, 0x13D6 },
	{ 0xABA7, 0x13D7 },
	{ 0xABA8, 0x13D8 },
	{ 0xABA9, 0x13D9 },
	{ 0xABAA, 0x13DA },
	{ 0xABAB, 0x13DB },
	{ 0xABAC, 0x13DC },
	{ 0xABAD, 0x13DD },
	{ 0xABAE, 0x13DE },
	{ 0xABAF, 0x13DF },
	{ 0xABB0, 0x13E0 },
	{ 0xABB1, 0x13E1 },
	{ 0xABB2, 0x13E2 },
	{ 0xABB3, 0x13E3 },
	{ 0xABB4, 0x13E4 },
	{ 0xABB5, 0x13E5 },
	{ 0xABB6, 0x13E6 },
	{ 0xABB7, 0x13E7 },
	{ 0xABB8, 0x13E8 },
	{ 0xABB9, 0x13E9 },
	{ 0xABBA, 0x13EA },
	{ 0xABBB, 0x13EB },
	{ 0xABBC, 0x13EC },
	{ 0xABBD, 0x13ED },
	{ 0xABBE, 0x13EE },
	{ 0xABBF, 0x13EF },
	{ 0xFF41, 0xFF21 },
	{ 0xFF42, 0xFF22 },
	{ 0xFF43, 0xFF23 },
	{ 0xFF44, 0xFF24 },
	{ 0xFF45, 0xFF25 },
	{ 0xFF46, 0xFF26 },
	{ 0xFF47, 0xFF27 },
	{ 0xFF48, 0xFF28 },
	{ 0xFF49, 0xFF29 },
	{ 0xFF4A, 0xFF2A },
	{ 0xFF4B, 0xFF2B },
	{ 0xFF4C, 0xFF2C },
	{ 0xFF4D, 0xFF2D },
	{ 0xFF4E, 0xFF2E },
	{ 0xFF4F, 0xFF2F },
	{ 0xFF50, 0xFF30 },
	{ 0xFF51, 0xFF31 },
	{ 0xFF52, 0xFF32 },
	{ 0xFF53, 0xFF33 },
	{ 0xFF54, 0xFF34 },
	{ 0xFF55, 0xFF35 },
	{ 0xFF56, 0xFF36 },
	{ 0xFF57, 0xFF37 },
	{ 0xFF58, 0xFF38 },
	{ 0xFF59, 0xFF39 },
	{ 0xFF5A, 0xFF3A },
	{ 0x10428, 0x10400 },
	{ 0x10429, 0x10401 },
	{ 0x1042A, 0x10402 },
	{ 0x1042B, 0x10403 },
	{ 0x1042C, 0x10404 },
	{ 0x1042D, 0x10405 },
	{ 0x1042E, 0x10406 },
	{ 0x1042F, 0x10407 },
	{ 0x10430, 0x10408 },
	{ 0x10431, 0x10409 },
	{ 0x10432, 0x1040A },
	{ 0x10433, 0x1040B },
	{ 0x10434, 0x1040C },
	{ 0x10435, 0x1040D },
	{ 0x10436, 0x1040E },
	{ 0x10437, 0x1040F },
	{ 0x10438, 0x10410 },
	{ 0x10439, 0x10411 },
	{ 0x1043A, 0x10412 },
	{ 0x1043B, 0x10413 },
	{ 0x1043C, 0x10414 },
	{ 0x1043D, 0x10415 },
	{ 0x1043E, 0x10416 },
	{ 0x1043F, 0x10417 },
	{ 0x10440, 0x10418 },
	{ 0x10441, 0x10419 },
	{ 0x10442, 0x1041A },
	{ 0x10443, 0x1041B },
	{ 0x10444, 0x1041C },
	{ 0x10445, 0x1041D },
	{ 0x10446, 0x1041E },
	{ 0x10447, 0x1041F },
	{ 0x10448, 0x10420 },
	{ 0x10449, 0x10421 },
	{ 0x1044A, 0x10422 },
	{ 0x1044B, 0x10423 },
	{ 0x1044C, 0x10424 },
	{ 0x1044D, 0x10425 },
	{ 0x1044E, 0x10426 },
	{ 0x1044F, 0x10427 },
	{ 0x104D8, 0x104B0 },
	{ 0x104D9, 0x104B1 },
	{ 0x104DA, 0x104B2 },
	{ 0x104DB, 0x104B3 },
	{ 0x104DC, 0x104B4 },
	{ 0x104DD, 0x104B5 },
	{ 0x104DE, 0x104B6 },
	{ 0x104DF, 0x104B7 },
	{ 0x104E0, 0x104B8 },
	{ 0x104E1, 0x104B9 },
	{ 0x104E2, 0x104BA },
	{ 0x104E3, 0x104BB },
	{ 0x104E4, 0x104BC },
	{ 0x104E5, 0x104BD },
	{ 0x104E6, 0x104BE },
	{ 0x104E7, 0x104BF },
	{ 0x104E8, 0x104C0 },
	{ 0x104E9, 0x104C1 },
	{ 0x104EA, 0x104C2 },
	{ 0x104EB, 0x104C3 },
	{ 0x104EC, 0x104C4 },
	{ 0x104ED, 0x104C5 },
	{ 0x104EE, 0x104C6 },
	{ 0x104EF, 0x104C7 },
	{ 0x104F0, 0x104C8 },
	{ 0x104F1, 0x104C9 },
	{ 0x104F2, 0x104CA },
	{ 0x104F3, 0x104CB },
	{ 0x104F4, 0x104CC },
	{ 0x104F5, 0x104CD },
	{ 0x104F6, 0x104CE },
	{ 0x104F7, 0x104CF },
	{ 0x104F8, 0x104D0 },
	{ 0x104F9, 0x104D1 },
	{ 0x104FA, 0x104D2 },
	{ 0x104FB, 0x104D3 },
	{ 0x10597, 0x10570 },
	{ 0x10598, 0x10571 },
	{ 0x10599, 0x10572 },
	{ 0x1059A, 0x10573 },
	{ 0x1059B, 0x10574 },
	{ 0x1059C, 0x10575 },
	{ 0x1059D, 0x10576 },
	{ 0x1059E, 0x10577 },
	{ 0x1059F, 0x10578 },
	{ 0x105A0, 0x10579 },
	{ 0x105A1, 0x1057A },
	{ 0x105A3, 0x1057C },
	{ 0x105A4, 0x1057D },
	{ 0x105A5, 0x1057E },
	{ 0x105A6, 0x1057F },
	{ 0x105A7, 0x10580 },
	{ 0x105A8, 0x10581 },
	{ 0x105A9, 0x10582 },
	{ 0x105AA, 0x10583 },
	{ 0x105AB, 0x10584 },
	{ 0x105AC, 0x10585 },
	{ 0x105AD, 0x10586 },
	{ 0x105AE, 0x10587 },
	{ 0x105AF, 0x10588 },
	{ 0x105B0, 0x10589 },
	{ 0x105B1, 0x1058A },
	{ 0x105B3, 0x1058C },
	{ 0x105B4, 0x1058D },
	{ 0x105B5, 0x1058E },
	{ 0x105B6, 0x1058F },
	{ 0x105B7, 0x10590 },
	{ 0x105B8, 0x10591 },
	{ 0x105B9, 0x10592 },
	{ 0x105BB, 0x10594 },
	{ 0x105BC, 0x10595 },
	{ 0x10CC0, 0x10C80 },
	{ 0x10CC1, 0x10C81 },
	{ 0x10CC2, 0x10C82 },
	{ 0x10CC3, 0x10C83 },
	{ 0x10CC4, 0x10C84 },
	{ 0x10CC5, 0x10C85 },
	{ 0x10CC6, 0x10C86 },
	{ 0x10CC7, 0x10C87 },
	{ 0x10CC8, 0x10C88 },
	{ 0x10CC9, 0x10C89 },
	{ 0x10CCA, 0x10C8A },
	{ 0x10CCB, 0x10C8B },
	{ 0x10CCC, 0x10C8C },
	{ 0x10CCD, 0x10C8D },
	{ 0x10CCE, 0x10C8E },
	{ 0x10CCF, 0x10C8F },
	{ 0x10CD0, 0x10C90 },
	{ 0x10CD1, 0x10C91 },
	{ 0x10CD2, 0x10C92 },
	{ 0x10CD3, 0x10C93 },
	{ 0x10CD4, 0x10C94 },
	{ 0x10CD5, 0x10C95 },
	{ 0x10CD6, 0x10C96 },
	{ 0x10CD7, 0x10C97 },
	{ 0x10CD8, 0x10C98 },
	{ 0x10CD9, 0x10C99 },
	{ 0x10CDA, 0x10C9A },
	{ 0x10CDB, 0x10C9B },
	{ 0x10CDC, 0x10C9C },
	{ 0x10CDD, 0x10C9D },
	{ 0x10CDE, 0x10C9E },
	{ 0x10CDF, 0x10C9F },
	{ 0x10CE0, 0x10CA0 },
	{ 0x10CE1, 0x10CA1 },
	{ 0x10CE2, 0x10CA2 },
	{ 0x10CE3, 0x10CA3 },
	{ 0x10CE4, 0x10CA4 },
	{ 0x10CE5, 0x10CA5 },
	{ 0x10CE6, 0x10CA6 },
	{ 0x10CE7, 0x10CA7 },
	{ 0x10CE8, 0x10CA8 },
	{ 0x10CE9, 0x10CA9 },
	{ 0x10CEA, 0x10CAA },
	{ 0x10CEB, 0x10CAB },
	{ 0x10CEC, 0x10CAC },
	{ 0x10CED, 0x10CAD },
	{ 0x10CEE, 0x10CAE },
	{ 0x10CEF, 0x10CAF },
	{ 0x10CF0, 0x10CB0 },
	{ 0x10CF1, 0x10CB1 },
	{ 0x10CF2, 0x10CB2 },
	{ 0x10D70, 0x10D50 },
	{ 0x10D71, 0x10D51 },
	{ 0x10D72, 0x10D52 },
	{ 0x10D73, 0x10D53 },
	{ 0x10D74, 0x10D54 },
	{ 0x10D75, 0x10D55 },
	{ 0x10D76, 0x10D56 },
	{ 0x10D77, 0x10D57 },
	{ 0x10D78, 0x10D58 },
	{ 0x10D79, 0x10D59 },
	{ 0x10D7A, 0x10D5A },
	{ 0x10D7B, 0x10D5B },
	{ 0x10D7C, 0x10D5C },
	{ 0x10D7D, 0x10D5D },
	{ 0x10D7E, 0x10D5E },
	{ 0x10D7F, 0x10D5F },
	{ 0x10D80, 0x10D60 },
	{ 0x10D81, 0x10D61 },
	{ 0x10D82, 0x10D62 },
	{ 0x10D83, 0x10D63 },
	{ 0x10D84, 0x10D64 },
	{ 0x10D85, 0x10D65 },
	{ 0x118C0, 0x118A0 },
	{ 0x118C1, 0x118A1 },
	{ 0x118C2, 0x118A2 },
	{ 0x118C3, 0x118A3 },
	{ 0x118C4, 0x118A4 },
	{ 0x118C5, 0x118A5 },
	{ 0x118C6, 0x118A6 },
	{ 0x118C7, 0x118A7 },
	{ 0x118C8, 0x118A8 },
	{ 0x118C9, 0x118A9 },
	{ 0x118CA, 0x118AA },
	{ 0x118CB, 0x118AB },
	{ 0x118CC, 0x118AC },
	{ 0x118CD, 0x118AD },
	{ 0x118CE, 0x118AE },
	{ 0x118CF, 0x118AF },
	{ 0x118D0, 0x118B0 },
	{ 0x118D1, 0x118B1 },
	{ 0x118D2, 0x118B2 },
	{ 0x118D3, 0x118B3 },
	{ 0x118D4, 0x118B4 },
	{ 0x118D5, 0x118B5 },
	{ 0x118D6, 0x118B6 },
	{ 0x118D7, 0x118B7 },
	{ 0x118D8, 0x118B8 },
	{ 0x118D9, 0x118B9 },
	{ 0x118DA, 0x118BA },
	{ 0x118DB, 0x118BB },
	{ 0x118DC, 0x118BC },
	{ 0x118DD, 0x118BD },
	{ 0x118DE, 0x118BE },
	{ 0x118DF, 0x118BF },
	{ 0x16E60, 0x16E40 },
	{ 0x16E61, 0x16E41 },
	{ 0x16E62, 0x16E42 },
	{ 0x16E63, 0x16E43 },
	{ 0x16E64, 0x16E44 },
	{ 0x16E65, 0x16E45 },
	{ 0x16E66, 0x16E46 },
	{ 0x16E67, 0x16E47 },
	{ 0x16E68, 0x16E48 },
	{ 0x16E69, 0x16E49 },
	{ 0x16E6A, 0x16E4A },
	{ 0x16E6B, 0x16E4B },
	{ 0x16E6C, 0x16E4C },
	{ 0x16E6D, 0x16E4D },
	{ 0x16E6E, 0x16E4E },
	{ 0x16E6F, 0x16E4F },
	{ 0x16E70, 0x16E50 },
	{ 0x16E71, 0x16E51 },
	{ 0x16E72, 0x16E52 },
	{ 0x16E73, 0x16E53 },
	{ 0x16E74, 0x16E54 },
	{ 0x16E75, 0x16E55 },
	{ 0x16E76, 0x16E56 },
	{ 0x16E77, 0x16E57 },
	{ 0x16E78, 0x16E58 },
	{ 0x16E79, 0x16E59 },
	{ 0x16E7A, 0x16E5A },
	{ 0x16E7B, 0x16E5B },
	{ 0x16E7C, 0x16E5C },
	{ 0x16E7D, 0x16E5D },
	{ 0x16E7E, 0x16E5E },
	{ 0x16E7F, 0x16E5F },
	{ 0x16EBB, 0x16EA0 },
	{ 0x16EBC, 0x16EA1 },
	{ 0x16EBD, 0x16EA2 },
	{ 0x16EBE, 0x16EA3 },
	{ 0x16EBF, 0x16EA4 },
	{ 0x16EC0, 0x16EA5 },
	{ 0x16EC1, 0x16EA6 },
	{ 0x16EC2, 0x16EA7 },
	{ 0x16EC3, 0x16EA8 },
	{ 0x16EC4, 0x16EA9 },
	{ 0x16EC5, 0x16EAA },
	{ 0x16EC6, 0x16EAB },
	{ 0x16EC7, 0x16EAC },
	{ 0x16EC8, 0x16EAD },
	{ 0x16EC9, 0x16EAE },
	{ 0x16ECA, 0x16EAF },
	{ 0x16ECB, 0x16EB0 },
	{ 0x16ECC, 0x16EB1 },
	{ 0x16ECD, 0x16EB2 },
	{ 0x16ECE, 0x16EB3 },
	{ 0x16ECF, 0x16EB4 },
	{ 0x16ED0, 0x16EB5 },
	{ 0x16ED1, 0x16EB6 },
	{ 0x16ED2, 0x16EB7 },
	{ 0x16ED3, 0x16EB8 },
	{ 0x1E922, 0x1E900 },
	{ 0x1E923, 0x1E901 },
	{ 0x1E924, 0x1E902 },
	{ 0x1E925, 0x1E903 },
	{ 0x1E926, 0x1E904 },
	{ 0x1E927, 0x1E905 },
	{ 0x1E928, 0x1E906 },
	{ 0x1E929, 0x1E907 },
	{ 0x1E92A, 0x1E908 },
	{ 0x1E92B, 0x1E909 },
	{ 0x1E92C, 0x1E90A },
	{ 0x1E92D, 0x1E90B },
	{ 0x1E92E, 0x1E90C },
	{ 0x1E92F, 0x1E90D },
	{ 0x1E930, 0x1E90E },
	{ 0x1E931, 0x1E90F },
	{ 0x1E932, 0x1E910 },
	{ 0x1E933, 0x1E911 },
	{ 0x1E934, 0x1E912 },
	{ 0x1E935, 0x1E913 },
	{ 0x1E936, 0x1E914 },
	{ 0x1E937, 0x1E915 },
	{ 0x1E938, 0x1E916 },
	{ 0x1E939, 0x1E917 },
	{ 0x1E93A, 0x1E918 },
	{ 0x1E93B, 0x1E919 },
	{ 0x1E93C, 0x1E91A },
	{ 0x1E93D, 0x1E91B },
	{ 0x1E93E, 0x1E91C },
	{ 0x1E93F, 0x1E91D },
	{ 0x1E940, 0x1E91E },
	{ 0x1E941, 0x1E91F },
	{ 0x1E942, 0x1E920 },
	{ 0x1E943, 0x1E921 },
};

static const int reverse_caps_table[UTL_LEN][2] = {
	{ 0x0041, 0x0061 },
	{ 0x0042, 0x0062 },
	{ 0x0043, 0x0063 },
	{ 0x0044, 0x0064 },
	{ 0x0045, 0x0065 },
	{ 0x0046, 0x0066 },
	{ 0x0047, 0x0067 },
	{ 0x0048, 0x0068 },
	{ 0x0049, 0x0069 },
	{ 0x004A, 0x006A },
	{ 0x004B, 0x006B },
	{ 0x004C, 0x006C },
	{ 0x004D, 0x006D },
	{ 0x004E, 0x006E },
	{ 0x004F, 0x006F },
	{ 0x0050, 0x0070 },
	{ 0x0051, 0x0071 },
	{ 0x0052, 0x0072 },
	{ 0x0053, 0x0073 },
	{ 0x0054, 0x0074 },
	{ 0x0055, 0x0075 },
	{ 0x0056, 0x0076 },
	{ 0x0057, 0x0077 },
	{ 0x0058, 0x0078 },
	{ 0x0059, 0x0079 },
	{ 0x005A, 0x007A },
	{ 0x00C0, 0x00E0 },
	{ 0x00C1, 0x00E1 },
	{ 0x00C2, 0x00E2 },
	{ 0x00C3, 0x00E3 },
	{ 0x00C4, 0x00E4 },
	{ 0x00C5, 0x00E5 },
	{ 0x00C6, 0x00E6 },
	{ 0x00C7, 0x00E7 },
	{ 0x00C8, 0x00E8 },
	{ 0x00C9, 0x00E9 },
	{ 0x00CA, 0x00EA },
	{ 0x00CB, 0x00EB },
	{ 0x00CC, 0x00EC },
	{ 0x00CD, 0x00ED },
	{ 0x00CE, 0x00EE },
	{ 0x00CF, 0x00EF },
	{ 0x00D0, 0x00F0 },
	{ 0x00D1, 0x00F1 },
	{ 0x00D2, 0x00F2 },
	{ 0x00D3, 0x00F3 },
	{ 0x00D4, 0x00F4 },
	{ 0x00D5, 0x00F5 },
	{ 0x00D6, 0x00F6 },
	{ 0x00D8, 0x00F8 },
	{ 0x00D9, 0x00F9 },
	{ 0x00DA, 0x00FA },
	{ 0x00DB, 0x00FB },
	{ 0x00DC, 0x00FC },
	{ 0x00DD, 0x00FD },
	{ 0x00DE, 0x00FE },
	{ 0x0100, 0x0101 },
	{ 0x0102, 0x0103 },
	{ 0x0104, 0x0105 },
	{ 0x0106, 0x0107 },
	{ 0x0108, 0x0109 },
	{ 0x010A, 0x010B },
	{ 0x010C, 0x010D },
	{ 0x010E, 0x010F },
	{ 0x0110, 0x0111 },
	{ 0x0112, 0x0113 },
	{ 0x0114, 0x0115 },
	{ 0x0116, 0x0117 },
	{ 0x0118, 0x0119 },
	{ 0x011A, 0x011B },
	{ 0x011C, 0x011D },
	{ 0x011E, 0x011F },
	{ 0x0120, 0x0121 },
	{ 0x0122, 0x0123 },
	{ 0x0124, 0x0125 },
	{ 0x0126, 0x0127 },
	{ 0x0128, 0x0129 },
	{ 0x012A, 0x012B },
	{ 0x012C, 0x012D },
	{ 0x012E, 0x012F },
	{ 0x0130, 0x0069 },
	{ 0x0132, 0x0133 },
	{ 0x0134, 0x0135 },
	{ 0x0136, 0x0137 },
	{ 0x0139, 0x013A },
	{ 0x013B, 0x013C },
	{ 0x013D, 0x013E },
	{ 0x013F, 0x0140 },
	{ 0x0141, 0x0142 },
	{ 0x0143, 0x0144 },
	{ 0x0145, 0x0146 },
	{ 0x0147, 0x0148 },
	{ 0x014A, 0x014B },
	{ 0x014C, 0x014D },
	{ 0x014E, 0x014F },
	{ 0x0150, 0x0151 },
	{ 0x0152, 0x0153 },
	{ 0x0154, 0x0155 },
	{ 0x0156, 0x0157 },
	{ 0x0158, 0x0159 },
	{ 0x015A, 0x015B },
	{ 0x015C, 0x015D },
	{ 0x015E, 0x015F },
	{ 0x0160, 0x0161 },
	{ 0x0162, 0x0163 },
	{ 0x0164, 0x0165 },
	{ 0x0166, 0x0167 },
	{ 0x0168, 0x0169 },
	{ 0x016A, 0x016B },
	{ 0x016C, 0x016D },
	{ 0x016E, 0x016F },
	{ 0x0170, 0x0171 },
	{ 0x0172, 0x0173 },
	{ 0x0174, 0x0175 },
	{ 0x0176, 0x0177 },
	{ 0x0178, 0x00FF },
	{ 0x0179, 0x017A },
	{ 0x017B, 0x017C },
	{ 0x017D, 0x017E },
	{ 0x0181, 0x0253 },
	{ 0x0182, 0x0183 },
	{ 0x0184, 0x0185 },
	{ 0x0186, 0x0254 },
	{ 0x0187, 0x0188 },
	{ 0x0189, 0x0256 },
	{ 0x018A, 0x0257 },
	{ 0x018B, 0x018C },
	{ 0x018E, 0x01DD },
	{ 0x018F, 0x0259 },
	{ 0x0190, 0x025B },
	{ 0x0191, 0x0192 },
	{ 0x0193, 0x0260 },
	{ 0x0194, 0x0263 },
	{ 0x0196, 0x0269 },
	{ 0x0197, 0x0268 },
	{ 0x0198, 0x0199 },
	{ 0x019C, 0x026F },
	{ 0x019D, 0x0272 },
	{ 0x019F, 0x0275 },
	{ 0x01A0, 0x01A1 },
	{ 0x01A2, 0x01A3 },
	{ 0x01A4, 0x01A5 },
	{ 0x01A6, 0x0280 },
	{ 0x01A7, 0x01A8 },
	{ 0x01A9, 0x0283 },
	{ 0x01AC, 0x01AD },
	{ 0x01AE, 0x0288 },
	{ 0x01AF, 0x01B0 },
	{ 0x01B1, 0x028A },
	{ 0x01B2, 0x028B },
	{ 0x01B3, 0x01B4 },
	{ 0x01B5, 0x01B6 },
	{ 0x01B7, 0x0292 },
	{ 0x01B8, 0x01B9 },
	{ 0x01BC, 0x01BD },
	{ 0x01C4, 0x01C6 },
	{ 0x01C5, 0x01C6 },
	{ 0x01C7, 0x01C9 },
	{ 0x01C8, 0x01C9 },
	{ 0x01CA, 0x01CC },
	{ 0x01CB, 0x01CC },
	{ 0x01CD, 0x01CE },
	{ 0x01CF, 0x01D0 },
	{ 0x01D1, 0x01D2 },
	{ 0x01D3, 0x01D4 },
	{ 0x01D5, 0x01D6 },
	{ 0x01D7, 0x01D8 },
	{ 0x01D9, 0x01DA },
	{ 0x01DB, 0x01DC },
	{ 0x01DE, 0x01DF },
	{ 0x01E0, 0x01E1 },
	{ 0x01E2, 0x01E3 },
	{ 0x01E4, 0x01E5 },
	{ 0x01E6, 0x01E7 },
	{ 0x01E8, 0x01E9 },
	{ 0x01EA, 0x01EB },
	{ 0x01EC, 0x01ED },
	{ 0x01EE, 0x01EF },
	{ 0x01F1, 0x01F3 },
	{ 0x01F2, 0x01F3 },
	{ 0x01F4, 0x01F5 },
	{ 0x01F6, 0x0195 },
	{ 0x01F7, 0x01BF },
	{ 0x01F8, 0x01F9 },
	{ 0x01FA, 0x01FB },
	{ 0x01FC, 0x01FD },
	{ 0x01FE, 0x01FF },
	{ 0x0200, 0x0201 },
	{ 0x0202, 0x0203 },
	{ 0x0204, 0x0205 },
	{ 0x0206, 0x0207 },
	{ 0x0208, 0x0209 },
	{ 0x020A, 0x020B },
	{ 0x020C, 0x020D },
	{ 0x020E, 0x020F },
	{ 0x0210, 0x0211 },
	{ 0x0212, 0x0213 },
	{ 0x0214, 0x0215 },
	{ 0x0216, 0x0217 },
	{ 0x0218, 0x0219 },
	{ 0x021A, 0x021B },
	{ 0x021C, 0x021D },
	{ 0x021E, 0x021F },
	{ 0x0220, 0x019E },
	{ 0x0222, 0x0223 },
	{ 0x0224, 0x0225 },
	{ 0x0226, 0x0227 },
	{ 0x0228, 0x0229 },
	{ 0x022A, 0x022B },
	{ 0x022C, 0x022D },
	{ 0x022E, 0x022F },
	{ 0x0230, 0x0231 },
	{ 0x0232, 0x0233 },
	{ 0x023A, 0x2C65 },
	{ 0x023B, 0x023C },
	{ 0x023D, 0x019A },
	{ 0x023E, 0x2C66 },
	{ 0x0241, 0x0242 },
	{ 0x0243, 0x0180 },
	{ 0x0244, 0x0289 },
	{ 0x0245, 0x028C },
	{ 0x0246, 0x0247 },
	{ 0x0248, 0x0249 },
	{ 0x024A, 0x024B },
	{ 0x024C, 0x024D },
	{ 0x024E, 0x024F },
	{ 0x0370, 0x0371 },
	{ 0x0372, 0x0373 },
	{ 0x0376, 0x0377 },
	{ 0x037F, 0x03F3 },
	{ 0x0386, 0x03AC },
	{ 0x0388, 0x03AD },
	{ 0x0389, 0x03AE },
	{ 0x038A, 0x03AF },
	{ 0x038C, 0x03CC },
	{ 0x038E, 0x03CD },
	{ 0x038F, 0x03CE },
	{ 0x0391, 0x03B1 },
	{ 0x0392, 0x03B2 },
	{ 0x0393, 0x03B3 },
	{ 0x0394, 0x03B4 },
	{ 0x0395, 0x03B5 },
	{ 0x0396, 0x03B6 },
	{ 0x0397, 0x03B7 },
	{ 0x0398, 0x03B8 },
	{ 0x0399, 0x03B9 },
	{ 0x039A, 0x03BA },
	{ 0x039B, 0x03BB },
	{ 0x039C, 0x03BC },
	{ 0x039D, 0x03BD },
	{ 0x039E, 0x03BE },
	{ 0x039F, 0x03BF },
	{ 0x03A0, 0x03C0 },
	{ 0x03A1, 0x03C1 },
	{ 0x03A3, 0x03C3 },
	{ 0x03A4, 0x03C4 },
	{ 0x03A5, 0x03C5 },
	{ 0x03A6, 0x03C6 },
	{ 0x03A7, 0x03C7 },
	{ 0x03A8, 0x03C8 },
	{ 0x03A9, 0x03C9 },
	{ 0x03AA, 0x03CA },
	{ 0x03AB, 0x03CB },
	{ 0x03CF, 0x03D7 },
	{ 0x03D8, 0x03D9 },
	{ 0x03DA, 0x03DB },
	{ 0x03DC, 0x03DD },
	{ 0x03DE, 0x03DF },
	{ 0x03E0, 0x03E1 },
	{ 0x03E2, 0x03E3 },
	{ 0x03E4, 0x03E5 },
	{ 0x03E6, 0x03E7 },
	{ 0x03E8, 0x03E9 },
	{ 0x03EA, 0x03EB },
	{ 0x03EC, 0x03ED },
	{ 0x03EE, 0x03EF },
	{ 0x03F4, 0x03B8 },
	{ 0x03F7, 0x03F8 },
	{ 0x03F9, 0x03F2 },
	{ 0x03FA, 0x03FB },
	{ 0x03FD, 0x037B },
	{ 0x03FE, 0x037C },
	{ 0x03FF, 0x037D },
	{ 0x0400, 0x0450 },
	{ 0x0401, 0x0451 },
	{ 0x0402, 0x0452 },
	{ 0x0403, 0x0453 },
	{ 0x0404, 0x0454 },
	{ 0x0405, 0x0455 },
	{ 0x0406, 0x0456 },
	{ 0x0407, 0x0457 },
	{ 0x0408, 0x0458 },
	{ 0x0409, 0x0459 },
	{ 0x040A, 0x045A },
	{ 0x040B, 0x045B },
	{ 0x040C, 0x045C },
	{ 0x040D, 0x045D },
	{ 0x040E, 0x045E },
	{ 0x040F, 0x045F },
	{ 0x0410, 0x0430 },
	{ 0x0411, 0x0431 },
	{ 0x0412, 0x0432 },
	{ 0x0413, 0x0433 },
	{ 0x0414, 0x0434 },
	{ 0x0415, 0x0435 },
	{ 0x0416, 0x0436 },
	{ 0x0417, 0x0437 },
	{ 0x0418, 0x0438 },
	{ 0x0419, 0x0439 },
	{ 0x041A, 0x043A },
	{ 0x041B, 0x043B },
	{ 0x041C, 0x043C },
	{ 0x041D, 0x043D },
	{ 0x041E, 0x043E },
	{ 0x041F, 0x043F },
	{ 0x0420, 0x0440 },
	{ 0x0421, 0x0441 },
	{ 0x0422, 0x0442 },
	{ 0x0423, 0x0443 },
	{ 0x0424, 0x0444 },
	{ 0x0425, 0x0445 },
	{ 0x0426, 0x0446 },
	{ 0x0427, 0x0447 },
	{ 0x0428, 0x0448 },
	{ 0x0429, 0x0449 },
	{ 0x042A, 0x044A },
	{ 0x042B, 0x044B },
	{ 0x042C, 0x044C },
	{ 0x042D, 0x044D },
	{ 0x042E, 0x044E },
	{ 0x042F, 0x044F },
	{ 0x0460, 0x0461 },
	{ 0x0462, 0x0463 },
	{ 0x0464, 0x0465 },
	{ 0x0466, 0x0467 },
	{ 0x0468, 0x0469 },
	{ 0x046A, 0x046B },
	{ 0x046C, 0x046D },
	{ 0x046E, 0x046F },
	{ 0x0470, 0x0471 },
	{ 0x0472, 0x0473 },
	{ 0x0474, 0x0475 },
	{ 0x0476, 0x0477 },
	{ 0x0478, 0x0479 },
	{ 0x047A, 0x047B },
	{ 0x047C, 0x047D },
	{ 0x047E, 0x047F },
	{ 0x0480, 0x0481 },
	{ 0x048A, 0x048B },
	{ 0x048C, 0x048D },
	{ 0x048E, 0x048F },
	{ 0x0490, 0x0491 },
	{ 0x0492, 0x0493 },
	{ 0x0494, 0x0495 },
	{ 0x0496, 0x0497 },
	{ 0x0498, 0x0499 },
	{ 0x049A, 0x049B },
	{ 0x049C, 0x049D },
	{ 0x049E, 0x049F },
	{ 0x04A0, 0x04A1 },
	{ 0x04A2, 0x04A3 },
	{ 0x04A4, 0x04A5 },
	{ 0x04A6, 0x04A7 },
	{ 0x04A8, 0x04A9 },
	{ 0x04AA, 0x04AB },
	{ 0x04AC, 0x04AD },
	{ 0x04AE, 0x04AF },
	{ 0x04B0, 0x04B1 },
	{ 0x04B2, 0x04B3 },
	{ 0x04B4, 0x04B5 },
	{ 0x04B6, 0x04B7 },
	{ 0x04B8, 0x04B9 },
	{ 0x04BA, 0x04BB },
	{ 0x04BC, 0x04BD },
	{ 0x04BE, 0x04BF },
	{ 0x04C0, 0x04CF },
	{ 0x04C1, 0x04C2 },
	{ 0x04C3, 0x04C4 },
	{ 0x04C5, 0x04C6 },
	{ 0x04C7, 0x04C8 },
	{ 0x04C9, 0x04CA },
	{ 0x04CB, 0x04CC },
	{ 0x04CD, 0x04CE },
	{ 0x04D0, 0x04D1 },
	{ 0x04D2, 0x04D3 },
	{ 0x04D4, 0x04D5 },
	{ 0x04D6, 0x04D7 },
	{ 0x04D8, 0x04D9 },
	{ 0x04DA, 0x04DB },
	{ 0x04DC, 0x04DD },
	{ 0x04DE, 0x04DF },
	{ 0x04E0, 0x04E1 },
	{ 0x04E2, 0x04E3 },
	{ 0x04E4, 0x04E5 },
	{ 0x04E6, 0x04E7 },
	{ 0x04E8, 0x04E9 },
	{ 0x04EA, 0x04EB },
	{ 0x04EC, 0x04ED },
	{ 0x04EE, 0x04EF },
	{ 0x04F0, 0x04F1 },
	{ 0x04F2, 0x04F3 },
	{ 0x04F4, 0x04F5 },
	{ 0x04F6, 0x04F7 },
	{ 0x04F8, 0x04F9 },
	{ 0x04FA, 0x04FB },
	{ 0x04FC, 0x04FD },
	{ 0x04FE, 0x04FF },
	{ 0x0500, 0x0501 },
	{ 0x0502, 0x0503 },
	{ 0x0504, 0x0505 },
	{ 0x0506, 0x0507 },
	{ 0x0508, 0x0509 },
	{ 0x050A, 0x050B },
	{ 0x050C, 0x050D },
	{ 0x050E, 0x050F },
	{ 0x0510, 0x0511 },
	{ 0x0512, 0x0513 },
	{ 0x0514, 0x0515 },
	{ 0x0516, 0x0517 },
	{ 0x0518, 0x0519 },
	{ 0x051A, 0x051B },
	{ 0x051C, 0x051D },
	{ 0x051E, 0x051F },
	{ 0x0520, 0x0521 },
	{ 0x0522, 0x0523 },
	{ 0x0524, 0x0525 },
	{ 0x0526, 0x0527 },
	{ 0x0528, 0x0529 },
	{ 0x052A, 0x052B },
	{ 0x052C, 0x052D },
	{ 0x052E, 0x052F },
	{ 0x0531, 0x0561 },
	{ 0x0532, 0x0562 },
	{ 0x0533, 0x0563 },
	{ 0x0534, 0x0564 },
	{ 0x0535, 0x0565 },
	{ 0x0536, 0x0566 },
	{ 0x0537, 0x0567 },
	{ 0x0538, 0x0568 },
	{ 0x0539, 0x0569 },
	{ 0x053A, 0x056A },
	{ 0x053B, 0x056B },
	{ 0x053C, 0x056C },
	{ 0x053D, 0x056D },
	{ 0x053E, 0x056E },
	{ 0x053F, 0x056F },
	{ 0x0540, 0x0570 },
	{ 0x0541, 0x0571 },
	{ 0x0542, 0x0572 },
	{ 0x0543, 0x0573 },
	{ 0x0544, 0x0574 },
	{ 0x0545, 0x0575 },
	{ 0x0546, 0x0576 },
	{ 0x0547, 0x0577 },
	{ 0x0548, 0x0578 },
	{ 0x0549, 0x0579 },
	{ 0x054A, 0x057A },
	{ 0x054B, 0x057B },
	{ 0x054C, 0x057C },
	{ 0x054D, 0x057D },
	{ 0x054E, 0x057E },
	{ 0x054F, 0x057F },
	{ 0x0550, 0x0580 },
	{ 0x0551, 0x0581 },
	{ 0x0552, 0x0582 },
	{ 0x0553, 0x0583 },
	{ 0x0554, 0x0584 },
	{ 0x0555, 0x0585 },
	{ 0x0556, 0x0586 },
	{ 0x10A0, 0x2D00 },
	{ 0x10A1, 0x2D01 },
	{ 0x10A2, 0x2D02 },
	{ 0x10A3, 0x2D03 },
	{ 0x10A4, 0x2D04 },
	{ 0x10A5, 0x2D05 },
	{ 0x10A6, 0x2D06 },
	{ 0x10A7, 0x2D07 },
	{ 0x10A8, 0x2D08 },
	{ 0x10A9, 0x2D09 },
	{ 0x10AA, 0x2D0A },
	{ 0x10AB, 0x2D0B },
	{ 0x10AC, 0x2D0C },
	{ 0x10AD, 0x2D0D },
	{ 0x10AE, 0x2D0E },
	{ 0x10AF, 0x2D0F },
	{ 0x10B0, 0x2D10 },
	{ 0x10B1, 0x2D11 },
	{ 0x10B2, 0x2D12 },
	{ 0x10B3, 0x2D13 },
	{ 0x10B4, 0x2D14 },
	{ 0x10B5, 0x2D15 },
	{ 0x10B6, 0x2D16 },
	{ 0x10B7, 0x2D17 },
	{ 0x10B8, 0x2D18 },
	{ 0x10B9, 0x2D19 },
	{ 0x10BA, 0x2D1A },
	{ 0x10BB, 0x2D1B },
	{ 0x10BC, 0x2D1C },
	{ 0x10BD, 0x2D1D },
	{ 0x10BE, 0x2D1E },
	{ 0x10BF, 0x2D1F },
	{ 0x10C0, 0x2D20 },
	{ 0x10C1, 0x2D21 },
	{ 0x10C2, 0x2D22 },
	{ 0x10C3, 0x2D23 },
	{ 0x10C4, 0x2D24 },
	{ 0x10C5, 0x2D25 },
	{ 0x10C7, 0x2D27 },
	{ 0x10CD, 0x2D2D },
	{ 0x13A0, 0xAB70 },
	{ 0x13A1, 0xAB71 },
	{ 0x13A2, 0xAB72 },
	{ 0x13A3, 0xAB73 },
	{ 0x13A4, 0xAB74 },
	{ 0x13A5, 0xAB75 },
	{ 0x13A6, 0xAB76 },
	{ 0x13A7, 0xAB77 },
	{ 0x13A8, 0xAB78 },
	{ 0x13A9, 0xAB79 },
	{ 0x13AA, 0xAB7A },
	{ 0x13AB, 0xAB7B },
	{ 0x13AC, 0xAB7C },
	{ 0x13AD, 0xAB7D },
	{ 0x13AE, 0xAB7E },
	{ 0x13AF, 0xAB7F },
	{ 0x13B0, 0xAB80 },
	{ 0x13B1, 0xAB81 },
	{ 0x13B2, 0xAB82 },
	{ 0x13B3, 0xAB83 },
	{ 0x13B4, 0xAB84 },
	{ 0x13B5, 0xAB85 },
	{ 0x13B6, 0xAB86 },
	{ 0x13B7, 0xAB87 },
	{ 0x13B8, 0xAB88 },
	{ 0x13B9, 0xAB89 },
	{ 0x13BA, 0xAB8A },
	{ 0x13BB, 0xAB8B },
	{ 0x13BC, 0xAB8C },
	{ 0x13BD, 0xAB8D },
	{ 0x13BE, 0xAB8E },
	{ 0x13BF, 0xAB8F },
	{ 0x13C0, 0xAB90 },
	{ 0x13C1, 0xAB91 },
	{ 0x13C2, 0xAB92 },
	{ 0x13C3, 0xAB93 },
	{ 0x13C4, 0xAB94 },
	{ 0x13C5, 0xAB95 },
	{ 0x13C6, 0xAB96 },
	{ 0x13C7, 0xAB97 },
	{ 0x13C8, 0xAB98 },
	{ 0x13C9, 0xAB99 },
	{ 0x13CA, 0xAB9A },
	{ 0x13CB, 0xAB9B },
	{ 0x13CC, 0xAB9C },
	{ 0x13CD, 0xAB9D },
	{ 0x13CE, 0xAB9E },
	{ 0x13CF, 0xAB9F },
	{ 0x13D0, 0xABA0 },
	{ 0x13D1, 0xABA1 },
	{ 0x13D2, 0xABA2 },
	{ 0x13D3, 0xABA3 },
	{ 0x13D4, 0xABA4 },
	{ 0x13D5, 0xABA5 },
	{ 0x13D6, 0xABA6 },
	{ 0x13D7, 0xABA7 },
	{ 0x13D8, 0xABA8 },
	{ 0x13D9, 0xABA9 },
	{ 0x13DA, 0xABAA },
	{ 0x13DB, 0xABAB },
	{ 0x13DC, 0xABAC },
	{ 0x13DD, 0xABAD },
	{ 0x13DE, 0xABAE },
	{ 0x13DF, 0xABAF },
	{ 0x13E0, 0xABB0 },
	{ 0x13E1, 0xABB1 },
	{ 0x13E2, 0xABB2 },
	{ 0x13E3, 0xABB3 },
	{ 0x13E4, 0xABB4 },
	{ 0x13E5, 0xABB5 },
	{ 0x13E6, 0xABB6 },
	{ 0x13E7, 0xABB7 },
	{ 0x13E8, 0xABB8 },
	{ 0x13E9, 0xABB9 },
	{ 0x13EA, 0xABBA },
	{ 0x13EB, 0xABBB },
	{ 0x13EC, 0xABBC },
	{ 0x13ED, 0xABBD },
	{ 0x13EE, 0xABBE },
	{ 0x13EF, 0xABBF },
	{ 0x13F0, 0x13F8 },
	{ 0x13F1, 0x13F9 },
	{ 0x13F2, 0x13FA },
	{ 0x13F3, 0x13FB },
	{ 0x13F4, 0x13FC },
	{ 0x13F5, 0x13FD },
	{ 0x1C89, 0x1C8A },
	{ 0x1C90, 0x10D0 },
	{ 0x1C91, 0x10D1 },
	{ 0x1C92, 0x10D2 },
	{ 0x1C93, 0x10D3 },
	{ 0x1C94, 0x10D4 },
	{ 0x1C95, 0x10D5 },
	{ 0x1C96, 0x10D6 },
	{ 0x1C97, 0x10D7 },
	{ 0x1C98, 0x10D8 },
	{ 0x1C99, 0x10D9 },
	{ 0x1C9A, 0x10DA },
	{ 0x1C9B, 0x10DB },
	{ 0x1C9C, 0x10DC },
	{ 0x1C9D, 0x10DD },
	{ 0x1C9E, 0x10DE },
	{ 0x1C9F, 0x10DF },
	{ 0x1CA0, 0x10E0 },
	{ 0x1CA1, 0x10E1 },
	{ 0x1CA2, 0x10E2 },
	{ 0x1CA3, 0x10E3 },
	{ 0x1CA4, 0x10E4 },
	{ 0x1CA5, 0x10E5 },
	{ 0x1CA6, 0x10E6 },
	{ 0x1CA7, 0x10E7 },
	{ 0x1CA8, 0x10E8 },
	{ 0x1CA9, 0x10E9 },
	{ 0x1CAA, 0x10EA },
	{ 0x1CAB, 0x10EB },
	{ 0x1CAC, 0x10EC },
	{ 0x1CAD, 0x10ED },
	{ 0x1CAE, 0x10EE },
	{ 0x1CAF, 0x10EF },
	{ 0x1CB0, 0x10F0 },
	{ 0x1CB1, 0x10F1 },
	{ 0x1CB2, 0x10F2 },
	{ 0x1CB3, 0x10F3 },
	{ 0x1CB4, 0x10F4 },
	{ 0x1CB5, 0x10F5 },
	{ 0x1CB6, 0x10F6 },
	{ 0x1CB7, 0x10F7 },
	{ 0x1CB8, 0x10F8 },
	{ 0x1CB9, 0x10F9 },
	{ 0x1CBA, 0x10FA },
	{ 0x1CBD, 0x10FD },
	{ 0x1CBE, 0x10FE },
	{ 0x1CBF, 0x10FF },
	{ 0x1E00, 0x1E01 },
	{ 0x1E02, 0x1E03 },
	{ 0x1E04, 0x1E05 },
	{ 0x1E06, 0x1E07 },
	{ 0x1E08, 0x1E09 },
	{ 0x1E0A, 0x1E0B },
	{ 0x1E0C, 0x1E0D },
	{ 0x1E0E, 0x1E0F },
	{ 0x1E10, 0x1E11 },
	{ 0x1E12, 0x1E13 },
	{ 0x1E14, 0x1E15 },
	{ 0x1E16, 0x1E17 },
	{ 0x1E18, 0x1E19 },
	{ 0x1E1A, 0x1E1B },
	{ 0x1E1C, 0x1E1D },
	{ 0x1E1E, 0x1E1F },
	{ 0x1E20, 0x1E21 },
	{ 0x1E22, 0x1E23 },
	{ 0x1E24, 0x1E25 },
	{ 0x1E26, 0x1E27 },
	{ 0x1E28, 0x1E29 },
	{ 0x1E2A, 0x1E2B },
	{ 0x1E2C, 0x1E2D },
	{ 0x1E2E, 0x1E2F },
	{ 0x1E30, 0x1E31 },
	{ 0x1E32, 0x1E33 },
	{ 0x1E34, 0x1E35 },
	{ 0x1E36, 0x1E37 },
	{ 0x1E38, 0x1E39 },
	{ 0x1E3A, 0x1E3B },
	{ 0x1E3C, 0x1E3D },
	{ 0x1E3E, 0x1E3F },
	{ 0x1E40, 0x1E41 },
	{ 0x1E42, 0x1E43 },
	{ 0x1E44, 0x1E45 },
	{ 0x1E46, 0x1E47 },
	{ 0x1E48, 0x1E49 },
	{ 0x1E4A, 0x1E4B },
	{ 0x1E4C, 0x1E4D },
	{ 0x1E4E, 0x1E4F },
	{ 0x1E50, 0x1E51 },
	{ 0x1E52, 0x1E53 },
	{ 0x1E54, 0x1E55 },
	{ 0x1E56, 0x1E57 },
	{ 0x1E58, 0x1E59 },
	{ 0x1E5A, 0x1E5B },
	{ 0x1E5C, 0x1E5D },
	{ 0x1E5E, 0x1E5F },
	{ 0x1E60, 0x1E61 },
	{ 0x1E62, 0x1E63 },
	{ 0x1E64, 0x1E65 },
	{ 0x1E66, 0x1E67 },
	{ 0x1E68, 0x1E69 },
	{ 0x1E6A, 0x1E6B },
	{ 0x1E6C, 0x1E6D },
	{ 0x1E6E, 0x1E6F },
	{ 0x1E70, 0x1E71 },
	{ 0x1E72, 0x1E73 },
	{ 0x1E74, 0x1E75 },
	{ 0x1E76, 0x1E77 },
	{ 0x1E78, 0x1E79 },
	{ 0x1E7A, 0x1E7B },
	{ 0x1E7C, 0x1E7D },
	{ 0x1E7E, 0x1E7F },
	{ 0x1E80, 0x1E81 },
	{ 0x1E82, 0x1E83 },
	{ 0x1E84, 0x1E85 },
	{ 0x1E86, 0x1E87 },
	{ 0x1E88, 0x1E89 },
	{ 0x1E8A, 0x1E8B },
	{ 0x1E8C, 0x1E8D },
	{ 0x1E8E, 0x1E8F },
	{ 0x1E90, 0x1E91 },
	{ 0x1E92, 0x1E93 },
	{ 0x1E94, 0x1E95 },
	{ 0x1E9E, 0x00DF },
	{ 0x1EA0, 0x1EA1 },
	{ 0x1EA2, 0x1EA3 },
	{ 0x1EA4, 0x1EA5 },
	{ 0x1EA6, 0x1EA7 },
	{ 0x1EA8, 0x1EA9 },
	{ 0x1EAA, 0x1EAB },
	{ 0x1EAC, 0x1EAD },
	{ 0x1EAE, 0x1EAF },
	{ 0x1EB0, 0x1EB1 },
	{ 0x1EB2, 0x1EB3 },
	{ 0x1EB4, 0x1EB5 },
	{ 0x1EB6, 0x1EB7 },
	{ 0x1EB8, 0x1EB9 },
	{ 0x1EBA, 0x1EBB },
	{ 0x1EBC, 0x1EBD },
	{ 0x1EBE, 0x1EBF },
	{ 0x1EC0, 0x1EC1 },
	{ 0x1EC2, 0x1EC3 },
	{ 0x1EC4, 0x1EC5 },
	{ 0x1EC6, 0x1EC7 },
	{ 0x1EC8, 0x1EC9 },
	{ 0x1ECA, 0x1ECB },
	{ 0x1ECC, 0x1ECD },
	{ 0x1ECE, 0x1ECF },
	{ 0x1ED0, 0x1ED1 },
	{ 0x1ED2, 0x1ED3 },
	{ 0x1ED4, 0x1ED5 },
	{ 0x1ED6, 0x1ED7 },
	{ 0x1ED8, 0x1ED9 },
	{ 0x1EDA, 0x1EDB },
	{ 0x1EDC, 0x1EDD },
	{ 0x1EDE, 0x1EDF },
	{ 0x1EE0, 0x1EE1 },
	{ 0x1EE2, 0x1EE3 },
	{ 0x1EE4, 0x1EE5 },
	{ 0x1EE6, 0x1EE7 },
	{ 0x1EE8, 0x1EE9 },
	{ 0x1EEA, 0x1EEB },
	{ 0x1EEC, 0x1EED },
	{ 0x1EEE, 0x1EEF },
	{ 0x1EF0, 0x1EF1 },
	{ 0x1EF2, 0x1EF3 },
	{ 0x1EF4, 0x1EF5 },
	{ 0x1EF6, 0x1EF7 },
	{ 0x1EF8, 0x1EF9 },
	{ 0x1EFA, 0x1EFB },
	{ 0x1EFC, 0x1EFD },
	{ 0x1EFE, 0x1EFF },
	{ 0x1F08, 0x1F00 },
	{ 0x1F09, 0x1F01 },
	{ 0x1F0A, 0x1F02 },
	{ 0x1F0B, 0x1F03 },
	{ 0x1F0C, 0x1F04 },
	{ 0x1F0D, 0x1F05 },
	{ 0x1F0E, 0x1F06 },
	{ 0x1F0F, 0x1F07 },
	{ 0x1F18, 0x1F10 },
	{ 0x1F19, 0x1F11 },
	{ 0x1F1A, 0x1F12 },
	{ 0x1F1B, 0x1F13 },
	{ 0x1F1C, 0x1F14 },
	{ 0x1F1D, 0x1F15 },
	{ 0x1F28, 0x1F20 },
	{ 0x1F29, 0x1F21 },
	{ 0x1F2A, 0x1F22 },
	{ 0x1F2B, 0x1F23 },
	{ 0x1F2C, 0x1F24 },
	{ 0x1F2D, 0x1F25 },
	{ 0x1F2E, 0x1F26 },
	{ 0x1F2F, 0x1F27 },
	{ 0x1F38, 0x1F30 },
	{ 0x1F39, 0x1F31 },
	{ 0x1F3A, 0x1F32 },
	{ 0x1F3B, 0x1F33 },
	{ 0x1F3C, 0x1F34 },
	{ 0x1F3D, 0x1F35 },
	{ 0x1F3E, 0x1F36 },
	{ 0x1F3F, 0x1F37 },
	{ 0x1F48, 0x1F40 },
	{ 0x1F49, 0x1F41 },
	{ 0x1F4A, 0x1F42 },
	{ 0x1F4B, 0x1F43 },
	{ 0x1F4C, 0x1F44 },
	{ 0x1F4D, 0x1F45 },
	{ 0x1F59, 0x1F51 },
	{ 0x1F5B, 0x1F53 },
	{ 0x1F5D, 0x1F55 },
	{ 0x1F5F, 0x1F57 },
	{ 0x1F68, 0x1F60 },
	{ 0x1F69, 0x1F61 },
	{ 0x1F6A, 0x1F62 },
	{ 0x1F6B, 0x1F63 },
	{ 0x1F6C, 0x1F64 },
	{ 0x1F6D, 0x1F65 },
	{ 0x1F6E, 0x1F66 },
	{ 0x1F6F, 0x1F67 },
	{ 0x1F88, 0x1F80 },
	{ 0x1F89, 0x1F81 },
	{ 0x1F8A, 0x1F82 },
	{ 0x1F8B, 0x1F83 },
	{ 0x1F8C, 0x1F84 },
	{ 0x1F8D, 0x1F85 },
	{ 0x1F8E, 0x1F86 },
	{ 0x1F8F, 0x1F87 },
	{ 0x1F98, 0x1F90 },
	{ 0x1F99, 0x1F91 },
	{ 0x1F9A, 0x1F92 },
	{ 0x1F9B, 0x1F93 },
	{ 0x1F9C, 0x1F94 },
	{ 0x1F9D, 0x1F95 },
	{ 0x1F9E, 0x1F96 },
	{ 0x1F9F, 0x1F97 },
	{ 0x1FA8, 0x1FA0 },
	{ 0x1FA9, 0x1FA1 },
	{ 0x1FAA, 0x1FA2 },
	{ 0x1FAB, 0x1FA3 },
	{ 0x1FAC, 0x1FA4 },
	{ 0x1FAD, 0x1FA5 },
	{ 0x1FAE, 0x1FA6 },
	{ 0x1FAF, 0x1FA7 },
	{ 0x1FB8, 0x1FB0 },
	{ 0x1FB9, 0x1FB1 },
	{ 0x1FBA, 0x1F70 },
	{ 0x1FBB, 0x1F71 },
	{ 0x1FBC, 0x1FB3 },
	{ 0x1FC8, 0x1F72 },
	{ 0x1FC9, 0x1F73 },
	{ 0x1FCA, 0x1F74 },
	{ 0x1FCB, 0x1F75 },
	{ 0x1FCC, 0x1FC3 },
	{ 0x1FD8, 0x1FD0 },
	{ 0x1FD9, 0x1FD1 },
	{ 0x1FDA, 0x1F76 },
	{ 0x1FDB, 0x1F77 },
	{ 0x1FE8, 0x1FE0 },
	{ 0x1FE9, 0x1FE1 },
	{ 0x1FEA, 0x1F7A },
	{ 0x1FEB, 0x1F7B },
	{ 0x1FEC, 0x1FE5 },
	{ 0x1FF8, 0x1F78 },
	{ 0x1FF9, 0x1F79 },
	{ 0x1FFA, 0x1F7C },
	{ 0x1FFB, 0x1F7D },
	{ 0x1FFC, 0x1FF3 },
	{ 0x2126, 0x03C9 },
	{ 0x212A, 0x006B },
	{ 0x212B, 0x00E5 },
	{ 0x2132, 0x214E },
	{ 0x2160, 0x2170 },
	{ 0x2161, 0x2171 },
	{ 0x2162, 0x2172 },
	{ 0x2163, 0x2173 },
	{ 0x2164, 0x2174 },
	{ 0x2165, 0x2175 },
	{ 0x2166, 0x2176 },
	{ 0x2167, 0x2177 },
	{ 0x2168, 0x2178 },
	{ 0x2169, 0x2179 },
	{ 0x216A, 0x217A },
	{ 0x216B, 0x217B },
	{ 0x216C, 0x217C },
	{ 0x216D, 0x217D },
	{ 0x216E, 0x217E },
	{ 0x216F, 0x217F },
	{ 0x2183, 0x2184 },
	{ 0x24B6, 0x24D0 },
	{ 0x24B7, 0x24D1 },
	{ 0x24B8, 0x24D2 },
	{ 0x24B9, 0x24D3 },
	{ 0x24BA, 0x24D4 },
	{ 0x24BB, 0x24D5 },
	{ 0x24BC, 0x24D6 },
	{ 0x24BD, 0x24D7 },
	{ 0x24BE, 0x24D8 },
	{ 0x24BF, 0x24D9 },
	{ 0x24C0, 0x24DA },
	{ 0x24C1, 0x24DB },
	{ 0x24C2, 0x24DC },
	{ 0x24C3, 0x24DD },
	{ 0x24C4, 0x24DE },
	{ 0x24C5, 0x24DF },
	{ 0x24C6, 0x24E0 },
	{ 0x24C7, 0x24E1 },
	{ 0x24C8, 0x24E2 },
	{ 0x24C9, 0x24E3 },
	{ 0x24CA, 0x24E4 },
	{ 0x24CB, 0x24E5 },
	{ 0x24CC, 0x24E6 },
	{ 0x24CD, 0x24E7 },
	{ 0x24CE, 0x24E8 },
	{ 0x24CF, 0x24E9 },
	{ 0x2C00, 0x2C30 },
	{ 0x2C01, 0x2C31 },
	{ 0x2C02, 0x2C32 },
	{ 0x2C03, 0x2C33 },
	{ 0x2C04, 0x2C34 },
	{ 0x2C05, 0x2C35 },
	{ 0x2C06, 0x2C36 },
	{ 0x2C07, 0x2C37 },
	{ 0x2C08, 0x2C38 },
	{ 0x2C09, 0x2C39 },
	{ 0x2C0A, 0x2C3A },
	{ 0x2C0B, 0x2C3B },
	{ 0x2C0C, 0x2C3C },
	{ 0x2C0D, 0x2C3D },
	{ 0x2C0E, 0x2C3E },
	{ 0x2C0F, 0x2C3F },
	{ 0x2C10, 0x2C40 },
	{ 0x2C11, 0x2C41 },
	{ 0x2C12, 0x2C42 },
	{ 0x2C13, 0x2C43 },
	{ 0x2C14, 0x2C44 },
	{ 0x2C15, 0x2C45 },
	{ 0x2C16, 0x2C46 },
	{ 0x2C17, 0x2C47 },
	{ 0x2C18, 0x2C48 },
	{ 0x2C19, 0x2C49 },
	{ 0x2C1A, 0x2C4A },
	{ 0x2C1B, 0x2C4B },
	{ 0x2C1C, 0x2C4C },
	{ 0x2C1D, 0x2C4D },
	{ 0x2C1E, 0x2C4E },
	{ 0x2C1F, 0x2C4F },
	{ 0x2C20, 0x2C50 },
	{ 0x2C21, 0x2C51 },
	{ 0x2C22, 0x2C52 },
	{ 0x2C23, 0x2C53 },
	{ 0x2C24, 0x2C54 },
	{ 0x2C25, 0x2C55 },
	{ 0x2C26, 0x2C56 },
	{ 0x2C27, 0x2C57 },
	{ 0x2C28, 0x2C58 },
	{ 0x2C29, 0x2C59 },
	{ 0x2C2A, 0x2C5A },
	{ 0x2C2B, 0x2C5B },
	{ 0x2C2C, 0x2C5C },
	{ 0x2C2D, 0x2C5D },
	{ 0x2C2E, 0x2C5E },
	{ 0x2C2F, 0x2C5F },
	{ 0x2C60, 0x2C61 },
	{ 0x2C62, 0x026B },
	{ 0x2C63, 0x1D7D },
	{ 0x2C64, 0x027D },
	{ 0x2C67, 0x2C68 },
	{ 0x2C69, 0x2C6A },
	{ 0x2C6B, 0x2C6C },
	{ 0x2C6D, 0x0251 },
	{ 0x2C6E, 0x0271 },
	{ 0x2C6F, 0x0250 },
	{ 0x2C70, 0x0252 },
	{ 0x2C72, 0x2C73 },
	{ 0x2C75, 0x2C76 },
	{ 0x2C7E, 0x023F },
	{ 0x2C7F, 0x0240 },
	{ 0x2C80, 0x2C81 },
	{ 0x2C82, 0x2C83 },
	{ 0x2C84, 0x2C85 },
	{ 0x2C86, 0x2C87 },
	{ 0x2C88, 0x2C89 },
	{ 0x2C8A, 0x2C8B },
	{ 0x2C8C, 0x2C8D },
	{ 0x2C8E, 0x2C8F },
	{ 0x2C90, 0x2C91 },
	{ 0x2C92, 0x2C93 },
	{ 0x2C94, 0x2C95 },
	{ 0x2C96, 0x2C97 },
	{ 0x2C98, 0x2C99 },
	{ 0x2C9A, 0x2C9B },
	{ 0x2C9C, 0x2C9D },
	{ 0x2C9E, 0x2C9F },
	{ 0x2CA0, 0x2CA1 },
	{ 0x2CA2, 0x2CA3 },
	{ 0x2CA4, 0x2CA5 },
	{ 0x2CA6, 0x2CA7 },
	{ 0x2CA8, 0x2CA9 },
	{ 0x2CAA, 0x2CAB },
	{ 0x2CAC, 0x2CAD },
	{ 0x2CAE, 0x2CAF },
	{ 0x2CB0, 0x2CB1 },
	{ 0x2CB2, 0x2CB3 },
	{ 0x2CB4, 0x2CB5 },
	{ 0x2CB6, 0x2CB7 },
	{ 0x2CB8, 0x2CB9 },
	{ 0x2CBA, 0x2CBB },
	{ 0x2CBC, 0x2CBD },
	{ 0x2CBE, 0x2CBF },
	{ 0x2CC0, 0x2CC1 },
	{ 0x2CC2, 0x2CC3 },
	{ 0x2CC4, 0x2CC5 },
	{ 0x2CC6, 0x2CC7 },
	{ 0x2CC8, 0x2CC9 },
	{ 0x2CCA, 0x2CCB },
	{ 0x2CCC, 0x2CCD },
	{ 0x2CCE, 0x2CCF },
	{ 0x2CD0, 0x2CD1 },
	{ 0x2CD2, 0x2CD3 },
	{ 0x2CD4, 0x2CD5 },
	{ 0x2CD6, 0x2CD7 },
	{ 0x2CD8, 0x2CD9 },
	{ 0x2CDA, 0x2CDB },
	{ 0x2CDC, 0x2CDD },
	{ 0x2CDE, 0x2CDF },
	{ 0x2CE0, 0x2CE1 },
	{ 0x2CE2, 0x2CE3 },
	{ 0x2CEB, 0x2CEC },
	{ 0x2CED, 0x2CEE },
	{ 0x2CF2, 0x2CF3 },
	{ 0xA640, 0xA641 },
	{ 0xA642, 0xA643 },
	{ 0xA644, 0xA645 },
	{ 0xA646, 0xA647 },
	{ 0xA648, 0xA649 },
	{ 0xA64A, 0xA64B },
	{ 0xA64C, 0xA64D },
	{ 0xA64E, 0xA64F },
	{ 0xA650, 0xA651 },
	{ 0xA652, 0xA653 },
	{ 0xA654, 0xA655 },
	{ 0xA656, 0xA657 },
	{ 0xA658, 0xA659 },
	{ 0xA65A, 0xA65B },
	{ 0xA65C, 0xA65D },
	{ 0xA65E, 0xA65F },
	{ 0xA660, 0xA661 },
	{ 0xA662, 0xA663 },
	{ 0xA664, 0xA665 },
	{ 0xA666, 0xA667 },
	{ 0xA668, 0xA669 },
	{ 0xA66A, 0xA66B },
	{ 0xA66C, 0xA66D },
	{ 0xA680, 0xA681 },
	{ 0xA682, 0xA683 },
	{ 0xA684, 0xA685 },
	{ 0xA686, 0xA687 },
	{ 0xA688, 0xA689 },
	{ 0xA68A, 0xA68B },
	{ 0xA68C, 0xA68D },
	{ 0xA68E, 0xA68F },
	{ 0xA690, 0xA691 },
	{ 0xA692, 0xA693 },
	{ 0xA694, 0xA695 },
	{ 0xA696, 0xA697 },
	{ 0xA698, 0xA699 },
	{ 0xA69A, 0xA69B },
	{ 0xA722, 0xA723 },
	{ 0xA724, 0xA725 },
	{ 0xA726, 0xA727 },
	{ 0xA728, 0xA729 },
	{ 0xA72A, 0xA72B },
	{ 0xA72C, 0xA72D },
	{ 0xA72E, 0xA72F },
	{ 0xA732, 0xA733 },
	{ 0xA734, 0xA735 },
	{ 0xA736, 0xA737 },
	{ 0xA738, 0xA739 },
	{ 0xA73A, 0xA73B },
	{ 0xA73C, 0xA73D },
	{ 0xA73E, 0xA73F },
	{ 0xA740, 0xA741 },
	{ 0xA742, 0xA743 },
	{ 0xA744, 0xA745 },
	{ 0xA746, 0xA747 },
	{ 0xA748, 0xA749 },
	{ 0xA74A, 0xA74B },
	{ 0xA74C, 0xA74D },
	{ 0xA74E, 0xA74F },
	{ 0xA750, 0xA751 },
	{ 0xA752, 0xA753 },
	{ 0xA754, 0xA755 },
	{ 0xA756, 0xA757 },
	{ 0xA758, 0xA759 },
	{ 0xA75A, 0xA75B },
	{ 0xA75C, 0xA75D },
	{ 0xA75E, 0xA75F },
	{ 0xA760, 0xA761 },
	{ 0xA762, 0xA763 },
	{ 0xA764, 0xA765 },
	{ 0xA766, 0xA767 },
	{ 0xA768, 0xA769 },
	{ 0xA76A, 0xA76B },
	{ 0xA76C, 0xA76D },
	{ 0xA76E, 0xA76F },
	{ 0xA779, 0xA77A },
	{ 0xA77B, 0xA77C },
	{ 0xA77D, 0x1D79 },
	{ 0xA77E, 0xA77F },
	{ 0xA780, 0xA781 },
	{ 0xA782, 0xA783 },
	{ 0xA784, 0xA785 },
	{ 0xA786, 0xA787 },
	{ 0xA78B, 0xA78C },
	{ 0xA78D, 0x0265 },
	{ 0xA790, 0xA791 },
	{ 0xA792, 0xA793 },
	{ 0xA796, 0xA797 },
	{ 0xA798, 0xA799 },
	{ 0xA79A, 0xA79B },
	{ 0xA79C, 0xA79D },
	{ 0xA79E, 0xA79F },
	{ 0xA7A0, 0xA7A1 },
	{ 0xA7A2, 0xA7A3 },
	{ 0xA7A4, 0xA7A5 },
	{ 0xA7A6, 0xA7A7 },
	{ 0xA7A8, 0xA7A9 },
	{ 0xA7AA, 0x0266 },
	{ 0xA7AB, 0x025C },
	{ 0xA7AC, 0x0261 },
	{ 0xA7AD, 0x026C },
	{ 0xA7AE, 0x026A },
	{ 0xA7B0, 0x029E },
	{ 0xA7B1, 0x0287 },
	{ 0xA7B2, 0x029D },
	{ 0xA7B3, 0xAB53 },
	{ 0xA7B4, 0xA7B5 },
	{ 0xA7B6, 0xA7B7 },
	{ 0xA7B8, 0xA7B9 },
	{ 0xA7BA, 0xA7BB },
	{ 0xA7BC, 0xA7BD },
	{ 0xA7BE, 0xA7BF },
	{ 0xA7C0, 0xA7C1 },
	{ 0xA7C2, 0xA7C3 },
	{ 0xA7C4, 0xA794 },
	{ 0xA7C5, 0x0282 },
	{ 0xA7C6, 0x1D8E },
	{ 0xA7C7, 0xA7C8 },
	{ 0xA7C9, 0xA7CA },
	{ 0xA7CB, 0x0264 },
	{ 0xA7CC, 0xA7CD },
	{ 0xA7CE, 0xA7CF },
	{ 0xA7D0, 0xA7D1 },
	{ 0xA7D2, 0xA7D3 },
	{ 0xA7D4, 0xA7D5 },
	{ 0xA7D6, 0xA7D7 },
	{ 0xA7D8, 0xA7D9 },
	{ 0xA7DA, 0xA7DB },
	{ 0xA7DC, 0x019B },
	{ 0xA7F5, 0xA7F6 },
	{ 0xFF21, 0xFF41 },
	{ 0xFF22, 0xFF42 },
	{ 0xFF23, 0xFF43 },
	{ 0xFF24, 0xFF44 },
	{ 0xFF25, 0xFF45 },
	{ 0xFF26, 0xFF46 },
	{ 0xFF27, 0xFF47 },
	{ 0xFF28, 0xFF48 },
	{ 0xFF29, 0xFF49 },
	{ 0xFF2A, 0xFF4A },
	{ 0xFF2B, 0xFF4B },
	{ 0xFF2C, 0xFF4C },
	{ 0xFF2D, 0xFF4D },
	{ 0xFF2E, 0xFF4E },
	{ 0xFF2F, 0xFF4F },
	{ 0xFF30, 0xFF50 },
	{ 0xFF31, 0xFF51 },
	{ 0xFF32, 0xFF52 },
	{ 0xFF33, 0xFF53 },
	{ 0xFF34, 0xFF54 },
	{ 0xFF35, 0xFF55 },
	{ 0xFF36, 0xFF56 },
	{ 0xFF37, 0xFF57 },
	{ 0xFF38, 0xFF58 },
	{ 0xFF39, 0xFF59 },
	{ 0xFF3A, 0xFF5A },
	{ 0x10400, 0x10428 },
	{ 0x10401, 0x10429 },
	{ 0x10402, 0x1042A },
	{ 0x10403, 0x1042B },
	{ 0x10404, 0x1042C },
	{ 0x10405, 0x1042D },
	{ 0x10406, 0x1042E },
	{ 0x10407, 0x1042F },
	{ 0x10408, 0x10430 },
	{ 0x10409, 0x10431 },
	{ 0x1040A, 0x10432 },
	{ 0x1040B, 0x10433 },
	{ 0x1040C, 0x10434 },
	{ 0x1040D, 0x10435 },
	{ 0x1040E, 0x10436 },
	{ 0x1040F, 0x10437 },
	{ 0x10410, 0x10438 },
	{ 0x10411, 0x10439 },
	{ 0x10412, 0x1043A },
	{ 0x10413, 0x1043B },
	{ 0x10414, 0x1043C },
	{ 0x10415, 0x1043D },
	{ 0x10416, 0x1043E },
	{ 0x10417, 0x1043F },
	{ 0x10418, 0x10440 },
	{ 0x10419, 0x10441 },
	{ 0x1041A, 0x10442 },
	{ 0x1041B, 0x10443 },
	{ 0x1041C, 0x10444 },
	{ 0x1041D, 0x10445 },
	{ 0x1041E, 0x10446 },
	{ 0x1041F, 0x10447 },
	{ 0x10420, 0x10448 },
	{ 0x10421, 0x10449 },
	{ 0x10422, 0x1044A },
	{ 0x10423, 0x1044B },
	{ 0x10424, 0x1044C },
	{ 0x10425, 0x1044D },
	{ 0x10426, 0x1044E },
	{ 0x10427, 0x1044F },
	{ 0x104B0, 0x104D8 },
	{ 0x104B1, 0x104D9 },
	{ 0x104B2, 0x104DA },
	{ 0x104B3, 0x104DB },
	{ 0x104B4, 0x104DC },
	{ 0x104B5, 0x104DD },
	{ 0x104B6, 0x104DE },
	{ 0x104B7, 0x104DF },
	{ 0x104B8, 0x104E0 },
	{ 0x104B9, 0x104E1 },
	{ 0x104BA, 0x104E2 },
	{ 0x104BB, 0x104E3 },
	{ 0x104BC, 0x104E4 },
	{ 0x104BD, 0x104E5 },
	{ 0x104BE, 0x104E6 },
	{ 0x104BF, 0x104E7 },
	{ 0x104C0, 0x104E8 },
	{ 0x104C1, 0x104E9 },
	{ 0x104C2, 0x104EA },
	{ 0x104C3, 0x104EB },
	{ 0x104C4, 0x104EC },
	{ 0x104C5, 0x104ED },
	{ 0x104C6, 0x104EE },
	{ 0x104C7, 0x104EF },
	{ 0x104C8, 0x104F0 },
	{ 0x104C9, 0x104F1 },
	{ 0x104CA, 0x104F2 },
	{ 0x104CB, 0x104F3 },
	{ 0x104CC, 0x104F4 },
	{ 0x104CD, 0x104F5 },
	{ 0x104CE, 0x104F6 },
	{ 0x104CF, 0x104F7 },
	{ 0x104D0, 0x104F8 },
	{ 0x104D1, 0x104F9 },
	{ 0x104D2, 0x104FA },
	{ 0x104D3, 0x104FB },
	{ 0x10570, 0x10597 },
	{ 0x10571, 0x10598 },
	{ 0x10572, 0x10599 },
	{ 0x10573, 0x1059A },
	{ 0x10574, 0x1059B },
	{ 0x10575, 0x1059C },
	{ 0x10576, 0x1059D },
	{ 0x10577, 0x1059E },
	{ 0x10578, 0x1059F },
	{ 0x10579, 0x105A0 },
	{ 0x1057A, 0x105A1 },
	{ 0x1057C, 0x105A3 },
	{ 0x1057D, 0x105A4 },
	{ 0x1057E, 0x105A5 },
	{ 0x1057F, 0x105A6 },
	{ 0x10580, 0x105A7 },
	{ 0x10581, 0x105A8 },
	{ 0x10582, 0x105A9 },
	{ 0x10583, 0x105AA },
	{ 0x10584, 0x105AB },
	{ 0x10585, 0x105AC },
	{ 0x10586, 0x105AD },
	{ 0x10587, 0x105AE },
	{ 0x10588, 0x105AF },
	{ 0x10589, 0x105B0 },
	{ 0x1058A, 0x105B1 },
	{ 0x1058C, 0x105B3 },
	{ 0x1058D, 0x105B4 },
	{ 0x1058E, 0x105B5 },
	{ 0x1058F, 0x105B6 },
	{ 0x10590, 0x105B7 },
	{ 0x10591, 0x105B8 },
	{ 0x10592, 0x105B9 },
	{ 0x10594, 0x105BB },
	{ 0x10595, 0x105BC },
	{ 0x10C80, 0x10CC0 },
	{ 0x10C81, 0x10CC1 },
	{ 0x10C82, 0x10CC2 },
	{ 0x10C83, 0x10CC3 },
	{ 0x10C84, 0x10CC4 },
	{ 0x10C85, 0x10CC5 },
	{ 0x10C86, 0x10CC6 },
	{ 0x10C87, 0x10CC7 },
	{ 0x10C88, 0x10CC8 },
	{ 0x10C89, 0x10CC9 },
	{ 0x10C8A, 0x10CCA },
	{ 0x10C8B, 0x10CCB },
	{ 0x10C8C, 0x10CCC },
	{ 0x10C8D, 0x10CCD },
	{ 0x10C8E, 0x10CCE },
	{ 0x10C8F, 0x10CCF },
	{ 0x10C90, 0x10CD0 },
	{ 0x10C91, 0x10CD1 },
	{ 0x10C92, 0x10CD2 },
	{ 0x10C93, 0x10CD3 },
	{ 0x10C94, 0x10CD4 },
	{ 0x10C95, 0x10CD5 },
	{ 0x10C96, 0x10CD6 },
	{ 0x10C97, 0x10CD7 },
	{ 0x10C98, 0x10CD8 },
	{ 0x10C99, 0x10CD9 },
	{ 0x10C9A, 0x10CDA },
	{ 0x10C9B, 0x10CDB },
	{ 0x10C9C, 0x10CDC },
	{ 0x10C9D, 0x10CDD },
	{ 0x10C9E, 0x10CDE },
	{ 0x10C9F, 0x10CDF },
	{ 0x10CA0, 0x10CE0 },
	{ 0x10CA1, 0x10CE1 },
	{ 0x10CA2, 0x10CE2 },
	{ 0x10CA3, 0x10CE3 },
	{ 0x10CA4, 0x10CE4 },
	{ 0x10CA5, 0x10CE5 },
	{ 0x10CA6, 0x10CE6 },
	{ 0x10CA7, 0x10CE7 },
	{ 0x10CA8, 0x10CE8 },
	{ 0x10CA9, 0x10CE9 },
	{ 0x10CAA, 0x10CEA },
	{ 0x10CAB, 0x10CEB },
	{ 0x10CAC, 0x10CEC },
	{ 0x10CAD, 0x10CED },
	{ 0x10CAE, 0x10CEE },
	{ 0x10CAF, 0x10CEF },
	{ 0x10CB0, 0x10CF0 },
	{ 0x10CB1, 0x10CF1 },
	{ 0x10CB2, 0x10CF2 },
	{ 0x10D50, 0x10D70 },
	{ 0x10D51, 0x10D71 },
	{ 0x10D52, 0x10D72 },
	{ 0x10D53, 0x10D73 },
	{ 0x10D54, 0x10D74 },
	{ 0x10D55, 0x10D75 },
	{ 0x10D56, 0x10D76 },
	{ 0x10D57, 0x10D77 },
	{ 0x10D58, 0x10D78 },
	{ 0x10D59, 0x10D79 },
	{ 0x10D5A, 0x10D7A },
	{ 0x10D5B, 0x10D7B },
	{ 0x10D5C, 0x10D7C },
	{ 0x10D5D, 0x10D7D },
	{ 0x10D5E, 0x10D7E },
	{ 0x10D5F, 0x10D7F },
	{ 0x10D60, 0x10D80 },
	{ 0x10D61, 0x10D81 },
	{ 0x10D62, 0x10D82 },
	{ 0x10D63, 0x10D83 },
	{ 0x10D64, 0x10D84 },
	{ 0x10D65, 0x10D85 },
	{ 0x118A0, 0x118C0 },
	{ 0x118A1, 0x118C1 },
	{ 0x118A2, 0x118C2 },
	{ 0x118A3, 0x118C3 },
	{ 0x118A4, 0x118C4 },
	{ 0x118A5, 0x118C5 },
	{ 0x118A6, 0x118C6 },
	{ 0x118A7, 0x118C7 },
	{ 0x118A8, 0x118C8 },
	{ 0x118A9, 0x118C9 },
	{ 0x118AA, 0x118CA },
	{ 0x118AB, 0x118CB },
	{ 0x118AC, 0x118CC },
	{ 0x118AD, 0x118CD },
	{ 0x118AE, 0x118CE },
	{ 0x118AF, 0x118CF },
	{ 0x118B0, 0x118D0 },
	{ 0x118B1, 0x118D1 },
	{ 0x118B2, 0x118D2 },
	{ 0x118B3, 0x118D3 },
	{ 0x118B4, 0x118D4 },
	{ 0x118B5, 0x118D5 },
	{ 0x118B6, 0x118D6 },
	{ 0x118B7, 0x118D7 },
	{ 0x118B8, 0x118D8 },
	{ 0x118B9, 0x118D9 },
	{ 0x118BA, 0x118DA },
	{ 0x118BB, 0x118DB },
	{ 0x118BC, 0x118DC },
	{ 0x118BD, 0x118DD },
	{ 0x118BE, 0x118DE },
	{ 0x118BF, 0x118DF },
	{ 0x16E40, 0x16E60 },
	{ 0x16E41, 0x16E61 },
	{ 0x16E42, 0x16E62 },
	{ 0x16E43, 0x16E63 },
	{ 0x16E44, 0x16E64 },
	{ 0x16E45, 0x16E65 },
	{ 0x16E46, 0x16E66 },
	{ 0x16E47, 0x16E67 },
	{ 0x16E48, 0x16E68 },
	{ 0x16E49, 0x16E69 },
	{ 0x16E4A, 0x16E6A },
	{ 0x16E4B, 0x16E6B },
	{ 0x16E4C, 0x16E6C },
	{ 0x16E4D, 0x16E6D },
	{ 0x16E4E, 0x16E6E },
	{ 0x16E4F, 0x16E6F },
	{ 0x16E50, 0x16E70 },
	{ 0x16E51, 0x16E71 },
	{ 0x16E52, 0x16E72 },
	{ 0x16E53, 0x16E73 },
	{ 0x16E54, 0x16E74 },
	{ 0x16E55, 0x16E75 },
	{ 0x16E56, 0x16E76 },
	{ 0x16E57, 0x16E77 },
	{ 0x16E58, 0x16E78 },
	{ 0x16E59, 0x16E79 },
	{ 0x16E5A, 0x16E7A },
	{ 0x16E5B, 0x16E7B },
	{ 0x16E5C, 0x16E7C },
	{ 0x16E5D, 0x16E7D },
	{ 0x16E5E, 0x16E7E },
	{ 0x16E5F, 0x16E7F },
	{ 0x16EA0, 0x16EBB },
	{ 0x16EA1, 0x16EBC },
	{ 0x16EA2, 0x16EBD },
	{ 0x16EA3, 0x16EBE },
	{ 0x16EA4, 0x16EBF },
	{ 0x16EA5, 0x16EC0 },
	{ 0x16EA6, 0x16EC1 },
	{ 0x16EA7, 0x16EC2 },
	{ 0x16EA8, 0x16EC3 },
	{ 0x16EA9, 0x16EC4 },
	{ 0x16EAA, 0x16EC5 },
	{ 0x16EAB, 0x16EC6 },
	{ 0x16EAC, 0x16EC7 },
	{ 0x16EAD, 0x16EC8 },
	{ 0x16EAE, 0x16EC9 },
	{ 0x16EAF, 0x16ECA },
	{ 0x16EB0, 0x16ECB },
	{ 0x16EB1, 0x16ECC },
	{ 0x16EB2, 0x16ECD },
	{ 0x16EB3, 0x16ECE },
	{ 0x16EB4, 0x16ECF },
	{ 0x16EB5, 0x16ED0 },
	{ 0x16EB6, 0x16ED1 },
	{ 0x16EB7, 0x16ED2 },
	{ 0x16EB8, 0x16ED3 },
	{ 0x1E900, 0x1E922 },
	{ 0x1E901, 0x1E923 },
	{ 0x1E902, 0x1E924 },
	{ 0x1E903, 0x1E925 },
	{ 0x1E904, 0x1E926 },
	{ 0x1E905, 0x1E927 },
	{ 0x1E906, 0x1E928 },
	{ 0x1E907, 0x1E929 },
	{ 0x1E908, 0x1E92A },
	{ 0x1E909, 0x1E92B },
	{ 0x1E90A, 0x1E92C },
	{ 0x1E90B, 0x1E92D },
	{ 0x1E90C, 0x1E92E },
	{ 0x1E90D, 0x1E92F },
	{ 0x1E90E, 0x1E930 },
	{ 0x1E90F, 0x1E931 },
	{ 0x1E910, 0x1E932 },
	{ 0x1E911, 0x1E933 },
	{ 0x1E912, 0x1E934 },
	{ 0x1E913, 0x1E935 },
	{ 0x1E914, 0x1E936 },
	{ 0x1E915, 0x1E937 },
	{ 0x1E916, 0x1E938 },
	{ 0x1E917, 0x1E939 },
	{ 0x1E918, 0x1E93A },
	{ 0x1E919, 0x1E93B },
	{ 0x1E91A, 0x1E93C },
	{ 0x1E91B, 0x1E93D },
	{ 0x1E91C, 0x1E93E },
	{ 0x1E91D, 0x1E93F },
	{ 0x1E91E, 0x1E940 },
	{ 0x1E91F, 0x1E941 },
	{ 0x1E920, 0x1E942 },
	{ 0x1E921, 0x1E943 },
};

inline int _find_upper(int p_ch) {
	int low = 0;
	int high = LTU_LEN - 1;
	int middle;

	while (low <= high) {
		middle = (low + high) / 2;

		if (p_ch < caps_table[middle][0]) {
			high = middle - 1; // Search low end of array.
		} else if (caps_table[middle][0] < p_ch) {
			low = middle + 1; // Search high end of array.
		} else {
			return caps_table[middle][1];
		}
	}

	return p_ch;
}

inline int _find_lower(int p_ch) {
	int low = 0;
	int high = UTL_LEN - 1;
	int middle;

	while (low <= high) {
		middle = (low + high) / 2;

		if (p_ch < reverse_caps_table[middle][0]) {
			high = middle - 1; // Search low end of array.
		} else if (reverse_caps_table[middle][0] < p_ch) {
			low = middle + 1; // Search high end of array.
		} else {
			return reverse_caps_table[middle][1];
		}
	}

	return p_ch;
}

#include "core/version_generated.gen.h"

#ifdef _MSC_VER
#define _CRT_SECURE_NO_WARNINGS // to disable build-time warning which suggested to use strcpy_s
								// instead strcpy
#endif

#if defined(MINGW_ENABLED) || defined(_MSC_VER)
#define snprintf _snprintf_s
#endif

static const int MAX_DECIMALS = 32;

static _FORCE_INLINE_ char32_t lower_case(char32_t p_char)
{
	return (is_ascii_upper_case(p_char) ? (p_char + ('a' - 'A')) : p_char);
}

// Case-insensitive version of are_spans_equal
template <typename T1, typename T2>
static bool strings_equal_lower(const T1* p_lhs_begin, const T2* p_rhs_begin, size_t p_len)
{
	for (size_t i = 0; i < p_len; ++i) {
		if (_find_lower(p_lhs_begin[i]) != _find_lower(p_rhs_begin[i])) {
			return false;
		}
	}
	return true;
}

Error String::parse_url(
	String& r_scheme, String& r_host, int& r_port, String& r_path, String& r_fragment) const
{
	// Splits the URL into scheme, host, port, path, fragment. Strip credentials when present.
	String base = *this;
	r_scheme = "";
	r_host = "";
	r_port = 0;
	r_path = "";
	r_fragment = "";

	int pos = base.find("://");
	// Scheme
	if (pos != -1) {
		bool is_scheme_valid = true;
		for (int i = 0; i < pos; i++) {
			if (!is_ascii_alphanumeric_char(base[i]) && base[i] != '+' && base[i] != '-' &&
				base[i] != '.') {
				is_scheme_valid = false;
				break;
			}
		}
		if (is_scheme_valid) {
			r_scheme = base.substr(0, pos + 3).to_lower();
			base = base.substr(pos + 3);
		}
	}
	pos = base.find_char('#');
	// Fragment
	if (pos != -1) {
		r_fragment = base.substr(pos + 1);
		base = base.substr(0, pos);
	}
	pos = base.find_char('/');
	// Path
	if (pos != -1) {
		r_path = base.substr(pos);
		base = base.substr(0, pos);
	}
	// Host
	pos = base.find_char('@');
	if (pos != -1) {
		// Strip credentials
		base = base.substr(pos + 1);
	}
	if (base.begins_with("[")) {
		// Literal IPv6
		pos = base.rfind_char(']');
		if (pos == -1) {
			return ERR_INVALID_PARAMETER;
		}
		r_host = base.substr(1, pos - 1);
		base = base.substr(pos + 1);
	}
	else {
		// Anything else
		if (base.get_slice_count(":") > 2) {
			return ERR_INVALID_PARAMETER;
		}
		pos = base.rfind_char(':');
		if (pos == -1) {
			r_host = base;
			base = "";
		}
		else {
			r_host = base.substr(0, pos);
			base = base.substr(pos);
		}
	}
	if (r_host.is_empty()) {
		return ERR_INVALID_PARAMETER;
	}
	r_host = r_host.to_lower();
	// Port
	if (base.begins_with(":")) {
		base = base.substr(1);
		if (!base.is_valid_int()) {
			return ERR_INVALID_PARAMETER;
		}
		r_port = base.to_int();
		if (r_port < 1 || r_port > 65535) {
			return ERR_INVALID_PARAMETER;
		}
	}
	return OK;
}

void String::append_latin1(const Span<char>& p_cstr)
{
	if (p_cstr.is_empty()) {
		return;
	}

	const int prev_length = length();
	resize_uninitialized(prev_length + p_cstr.size() + 1); // include 0

	const char* src = p_cstr.ptr();
	const char* end = src + p_cstr.size();
	char32_t* dst = ptrw() + prev_length;

	for (; src < end; ++src, ++dst) {
		// If char is int8_t, a set sign bit will be reinterpreted as 256 - val implicitly.
		if (unlikely(*src == '\0')) {
			// NUL in string is allowed by the unicode standard, but unsupported in our
			// implementation right now.
			print_unicode_error("Unexpected NUL character", true);
			*dst = _replacement_char;
		}
		else {
			*dst = static_cast<uint8_t>(*src);
		}
	}
	*dst = 0;
}

Error String::append_utf32(const Span<char32_t>& p_cstr)
{
	if (p_cstr.is_empty()) {
		return OK;
	}

	Error error = OK;

	const int prev_length = length();
	resize_uninitialized(prev_length + p_cstr.size() + 1);
	const char32_t* src = p_cstr.ptr();
	const char32_t* end = p_cstr.ptr() + p_cstr.size();
	char32_t* dst = ptrw() + prev_length;

	// Copy the string, and check for UTF-32 problems.
	for (; src < end; ++src, ++dst) {
		const char32_t chr = *src;
		if (unlikely(chr == U'\0')) {
			// NUL in string is allowed by the unicode standard, but unsupported in our
			// implementation right now.
			print_unicode_error("Unexpected NUL character", true);
			*dst = _replacement_char;
			error = ERR_PARSE_ERROR;
		}
		else if (unlikely((chr & 0xfffff800) == 0xd800)) {
			print_unicode_error(vformat("Unpaired surrogate (%x)", (uint32_t)chr), true);
			*dst = _replacement_char;
			error = ERR_PARSE_ERROR;
		}
		else if (unlikely(chr > 0x10ffff)) {
			print_unicode_error(vformat("Invalid unicode codepoint (%x)", (uint32_t)chr), true);
			*dst = _replacement_char;
			error = ERR_PARSE_ERROR;
		}
		else {
			*dst = chr;
		}
	}
	*dst = 0;
	return error;
}

void String::append_utf32_unchecked(const Span<char32_t>& p_span)
{
	const int prev_length = length();
	resize_uninitialized(prev_length + p_span.size() + 1); // + 1 for \0
	char32_t* dst = ptrw() + prev_length;
	memcpy(dst, p_span.ptr(), p_span.size() * sizeof(char32_t));
	*(dst + p_span.size()) = _null;
}

String String::operator+(const String& p_str) const
{
	String res = *this;
	res += p_str;
	return res;
}

String String::operator+(const char* p_str) const
{
	String res = *this;
	res += p_str;
	return res;
}

String String::operator+(const wchar_t* p_str) const
{
	String res = *this;
	res += p_str;
	return res;
}

String String::operator+(const char32_t* p_str) const
{
	String res = *this;
	res += p_str;
	return res;
}

String String::operator+(char32_t p_char) const
{
	String res = *this;
	res += p_char;
	return res;
}

String operator+(const char* p_chr, const String& p_str)
{
	String tmp = p_chr;
	tmp += p_str;
	return tmp;
}

String operator+(const wchar_t* p_chr, const String& p_str)
{
#ifdef WINDOWS_ENABLED
	// wchar_t is 16-bit
	String tmp = String::utf16((const char16_t*)p_chr);
#else
	// wchar_t is 32-bit
	String tmp = (const char32_t*)p_chr;
#endif
	tmp += p_str;
	return tmp;
}

String operator+(char32_t p_chr, const String& p_str) { return (String::chr(p_chr) + p_str); }

String& String::operator+=(const String& p_str)
{
	if (is_empty()) {
		*this = p_str;
		return *this;
	}
	append_utf32_unchecked(p_str);
	return *this;
}

String& String::operator+=(const char* p_str)
{
	append_latin1(p_str);
	return *this;
}

String& String::operator+=(const wchar_t* p_str)
{
#ifdef WINDOWS_ENABLED
	// wchar_t is 16-bit
	*this += String::utf16((const char16_t*)p_str);
#else
	// wchar_t is 32-bit
	*this += String((const char32_t*)p_str);
#endif
	return *this;
}

String& String::operator+=(const char32_t* p_str)
{
	append_utf32(Span(p_str, strlen(p_str)));
	return *this;
}

String& String::operator+=(char32_t p_char)
{
	append_utf32(Span(&p_char, 1));
	return *this;
}

bool String::operator==(const char* p_str) const
{
	// Compare Latin-1 encoded c-string.
	return span() == Span(p_str, strlen(p_str)).reinterpret<uint8_t>();
}

bool String::operator==(const wchar_t* p_str) const
{
#ifdef WINDOWS_ENABLED
	// wchar_t is 16-bit, parse as UTF-16
	return *this == String::utf16((const char16_t*)p_str);
#else
	// wchar_t is 32-bit, compare char by char
	return *this == (const char32_t*)p_str;
#endif
}

bool String::operator==(const char32_t* p_str) const
{
	// Compare UTF-32 encoded c-string.
	return span() == Span(p_str, strlen(p_str));
}

bool String::operator==(const String& p_str) const { return span() == p_str.span(); }

bool String::operator==(const Span<char32_t>& p_str_range) const { return span() == p_str_range; }

bool operator==(const char* p_chr, const String& p_str) { return p_str == p_chr; }

bool operator==(const wchar_t* p_chr, const String& p_str)
{
#ifdef WINDOWS_ENABLED
	// wchar_t is 16-bit
	return p_str == String::utf16((const char16_t*)p_chr);
#else
	// wchar_t is 32-bit
	return p_str == (const char32_t*)p_chr;
#endif
}

bool operator!=(const char* p_chr, const String& p_str) { return !(p_str == p_chr); }

bool operator!=(const wchar_t* p_chr, const String& p_str)
{
#ifdef WINDOWS_ENABLED
	// wchar_t is 16-bit
	return !(p_str == String::utf16((const char16_t*)p_chr));
#else
	// wchar_t is 32-bit
	return !(p_str == String((const char32_t*)p_chr));
#endif
}

bool String::operator!=(const char* p_str) const { return (!(*this == p_str)); }

bool String::operator!=(const wchar_t* p_str) const { return (!(*this == p_str)); }

bool String::operator!=(const char32_t* p_str) const { return (!(*this == p_str)); }

bool String::operator!=(const String& p_str) const { return !((*this == p_str)); }

bool String::operator<=(const String& p_str) const { return !(p_str < *this); }

bool String::operator>(const String& p_str) const { return p_str < *this; }

bool String::operator>=(const String& p_str) const { return !(*this < p_str); }

bool String::operator<(const char* p_str) const
{
	if (is_empty() && p_str[0] == 0) {
		return false;
	}
	if (is_empty()) {
		return true;
	}
	return str_compare(get_data(), p_str) < 0;
}

bool String::operator<(const wchar_t* p_str) const
{
	if (is_empty() && p_str[0] == 0) {
		return false;
	}
	if (is_empty()) {
		return true;
	}

#ifdef WINDOWS_ENABLED
	// wchar_t is 16-bit
	return str_compare(get_data(), String::utf16((const char16_t*)p_str).get_data()) < 0;
#else
	// wchar_t is 32-bit
	return str_compare(get_data(), (const char32_t*)p_str) < 0;
#endif
}

bool String::operator<(const char32_t* p_str) const
{
	if (is_empty() && p_str[0] == 0) {
		return false;
	}
	if (is_empty()) {
		return true;
	}

	return str_compare(get_data(), p_str) < 0;
}

bool String::operator<(const String& p_str) const { return operator<(p_str.get_data()); }

signed char String::nocasecmp_to(const String& p_str) const
{
	if (is_empty() && p_str.is_empty()) {
		return 0;
	}
	if (is_empty()) {
		return -1;
	}
	if (p_str.is_empty()) {
		return 1;
	}

	const char32_t* that_str = p_str.get_data();
	const char32_t* this_str = get_data();

	while (true) {
		if (*that_str == 0 && *this_str == 0) { // If both strings are at the end, they are equal.
			return 0;
		}
		else if (*this_str == 0) { // If at the end of this, and not of other, we are less.
			return -1;
		}
		else if (*that_str == 0) { // If at end of other, and not of this, we are greater.
			return 1;
		}
		else if (_find_upper(*this_str) <
				   _find_upper(*that_str)) { // If current character in this is less, we are less.
			return -1;
		}
		else if (_find_upper(*this_str) >
				   _find_upper(
					   *that_str)) { // If current character in this is greater, we are greater.
			return 1;
		}

		this_str++;
		that_str++;
	}
}

signed char String::casecmp_to(const String& p_str) const
{
	if (is_empty() && p_str.is_empty()) {
		return 0;
	}
	if (is_empty()) {
		return -1;
	}
	if (p_str.is_empty()) {
		return 1;
	}

	const char32_t* that_str = p_str.get_data();
	const char32_t* this_str = get_data();

	while (true) {
		if (*that_str == 0 && *this_str == 0) { // If both strings are at the end, they are equal.
			return 0;
		}
		else if (*this_str == 0) { // If at the end of this, and not of other, we are less.
			return -1;
		}
		else if (*that_str == 0) { // If at end of other, and not of this, we are greater.
			return 1;
		}
		else if (*this_str < *that_str) { // If current character in this is less, we are less.
			return -1;
		}
		else if (*this_str >
				   *that_str) { // If current character in this is greater, we are greater.
			return 1;
		}

		this_str++;
		that_str++;
	}
}

static _FORCE_INLINE_ signed char natural_cmp_common(
	const char32_t*& r_this_str, const char32_t*& r_that_str)
{
	// Keep ptrs to start of numerical sequences.
	const char32_t* this_substr = r_this_str;
	const char32_t* that_substr = r_that_str;

	// Compare lengths of both numerical sequences, ignoring leading zeros.
	while (is_digit(*r_this_str)) {
		r_this_str++;
	}
	while (is_digit(*r_that_str)) {
		r_that_str++;
	}
	while (*this_substr == '0') {
		this_substr++;
	}
	while (*that_substr == '0') {
		that_substr++;
	}
	int this_len = r_this_str - this_substr;
	int that_len = r_that_str - that_substr;

	if (this_len < that_len) {
		return -1;
	}
	else if (this_len > that_len) {
		return 1;
	}

	// If lengths equal, compare lexicographically.
	while (this_substr != r_this_str && that_substr != r_that_str) {
		if (*this_substr < *that_substr) {
			return -1;
		}
		else if (*this_substr > *that_substr) {
			return 1;
		}
		this_substr++;
		that_substr++;
	}

	return 0;
}

static _FORCE_INLINE_ signed char naturalcasecmp_to_base(
	const char32_t* p_this_str, const char32_t* p_that_str)
{
	if (p_this_str && p_that_str) {
		while (*p_this_str == '.' || *p_that_str == '.') {
			if (*p_this_str++ != '.') {
				return 1;
			}
			if (*p_that_str++ != '.') {
				return -1;
			}
			if (!*p_that_str) {
				return 1;
			}
			if (!*p_this_str) {
				return -1;
			}
		}

		while (*p_this_str) {
			if (!*p_that_str) {
				return 1;
			}
			else if (is_digit(*p_this_str)) {
				if (!is_digit(*p_that_str)) {
					return -1;
				}

				signed char ret = natural_cmp_common(p_this_str, p_that_str);
				if (ret) {
					return ret;
				}
			}
			else if (is_digit(*p_that_str)) {
				return 1;
			}
			else {
				if (*p_this_str <
					*p_that_str) { // If current character in this is less, we are less.
					return -1;
				}
				else if (*p_this_str > *p_that_str) { // If current character in this is greater,
														// we are greater.
					return 1;
				}

				p_this_str++;
				p_that_str++;
			}
		}
		if (*p_that_str) {
			return -1;
		}
	}

	return 0;
}

signed char String::naturalcasecmp_to(const String& p_str) const
{
	const char32_t* this_str = get_data();
	const char32_t* that_str = p_str.get_data();

	return naturalcasecmp_to_base(this_str, that_str);
}

static _FORCE_INLINE_ signed char naturalnocasecmp_to_base(
	const char32_t* p_this_str, const char32_t* p_that_str)
{
	if (p_this_str && p_that_str) {
		while (*p_this_str == '.' || *p_that_str == '.') {
			if (*p_this_str++ != '.') {
				return 1;
			}
			if (*p_that_str++ != '.') {
				return -1;
			}
			if (!*p_that_str) {
				return 1;
			}
			if (!*p_this_str) {
				return -1;
			}
		}

		while (*p_this_str) {
			if (!*p_that_str) {
				return 1;
			}
			else if (is_digit(*p_this_str)) {
				if (!is_digit(*p_that_str)) {
					return -1;
				}

				signed char ret = natural_cmp_common(p_this_str, p_that_str);
				if (ret) {
					return ret;
				}
			}
			else if (is_digit(*p_that_str)) {
				return 1;
			}
			else {
				if (_find_upper(*p_this_str) <
					_find_upper(
						*p_that_str)) { // If current character in this is less, we are less.
					return -1;
				}
				else if (_find_upper(*p_this_str) >
						   _find_upper(*p_that_str)) { // If current character in this is greater,
													   // we are greater.
					return 1;
				}

				p_this_str++;
				p_that_str++;
			}
		}
		if (*p_that_str) {
			return -1;
		}
	}

	return 0;
}

signed char String::naturalnocasecmp_to(const String& p_str) const
{
	const char32_t* this_str = get_data();
	const char32_t* that_str = p_str.get_data();

	return naturalnocasecmp_to_base(this_str, that_str);
}

static _FORCE_INLINE_ signed char file_cmp_common(
	const char32_t*& r_this_str, const char32_t*& r_that_str)
{
	// Compare leading `_` sequences.
	while ((*r_this_str == '_' && *r_that_str) || (*r_this_str && *r_that_str == '_')) {
		// Sort `_` lower than everything except `.`
		if (*r_this_str != '_') {
			return *r_this_str == '.' ? -1 : 1;
		}
		else if (*r_that_str != '_') {
			return *r_that_str == '.' ? 1 : -1;
		}
		r_this_str++;
		r_that_str++;
	}

	return 0;
}

signed char String::filecasecmp_to(const String& p_str) const
{
	const char32_t* this_str = get_data();
	const char32_t* that_str = p_str.get_data();

	signed char ret = file_cmp_common(this_str, that_str);
	if (ret) {
		return ret;
	}

	return naturalcasecmp_to_base(this_str, that_str);
}

signed char String::filenocasecmp_to(const String& p_str) const
{
	const char32_t* this_str = get_data();
	const char32_t* that_str = p_str.get_data();

	signed char ret = file_cmp_common(this_str, that_str);
	if (ret) {
		return ret;
	}

	return naturalnocasecmp_to_base(this_str, that_str);
}

String String::_separate_compound_words() const
{
	if (length() == 0) {
		return *this;
	}

	const char32_t* cstr = get_data();
	int start_index = 0;
	String new_string;

	bool is_prev_upper = is_unicode_upper_case(cstr[0]);
	bool is_prev_lower = is_unicode_lower_case(cstr[0]);
	bool is_prev_digit = is_digit(cstr[0]);

	for (int i = 1; i < length(); i++) {
		const bool is_curr_upper = is_unicode_upper_case(cstr[i]);
		const bool is_curr_lower = is_unicode_lower_case(cstr[i]);
		const bool is_curr_digit = is_digit(cstr[i]);

		bool is_next_lower = false;
		if (i + 1 < length()) {
			is_next_lower = is_unicode_lower_case(cstr[i + 1]);
		}

		const bool cond_a = is_prev_lower && is_curr_upper; // aA
		const bool cond_b =
			(is_prev_upper || is_prev_digit) && is_curr_upper && is_next_lower; // AAa, 2Aa
		const bool cond_c = is_prev_digit && is_curr_lower && is_next_lower;	// 2aa
		const bool cond_d = (is_prev_upper || is_prev_lower) && is_curr_digit;	// A2, a2

		if (cond_a || cond_b || cond_c || cond_d) {
			new_string += substr(start_index, i - start_index) + " ";
			start_index = i;
		}

		is_prev_upper = is_curr_upper;
		is_prev_lower = is_curr_lower;
		is_prev_digit = is_curr_digit;
	}

	new_string += substr(start_index, size() - start_index);

	for (int i = 0; i < new_string.size(); i++) {
		const bool whitespace = is_whitespace(new_string[i]);
		const bool underscore = is_underscore(new_string[i]);
		const bool hyphen = is_hyphen(new_string[i]);

		if (whitespace || underscore || hyphen) {
			new_string[i] = ' ';
		}
	}

	return new_string.to_lower();
}

String String::capitalize() const
{
	String words = _separate_compound_words().strip_edges();
	String ret;
	for (int i = 0; i < words.get_slice_count(" "); i++) {
		String slice = words.get_slicec(' ', i);
		if (slice.length() > 0) {
			slice[0] = _find_upper(slice[0]);
			if (i > 0) {
				ret += " ";
			}
			ret += slice;
		}
	}
	return ret;
}

String String::to_camel_case() const
{
	String words = _separate_compound_words().strip_edges();
	String ret;
	for (int i = 0; i < words.get_slice_count(" "); i++) {
		String slice = words.get_slicec(' ', i);
		if (slice.length() > 0) {
			if (i == 0) {
				slice[0] = _find_lower(slice[0]);
			}
			else {
				slice[0] = _find_upper(slice[0]);
			}
			ret += slice;
		}
	}
	return ret;
}

String String::to_pascal_case() const
{
	String words = _separate_compound_words().strip_edges();
	String ret;
	for (int i = 0; i < words.get_slice_count(" "); i++) {
		String slice = words.get_slicec(' ', i);
		if (slice.length() > 0) {
			slice[0] = _find_upper(slice[0]);
			ret += slice;
		}
	}
	return ret;
}

String String::to_snake_case() const { return _separate_compound_words().replace_char(' ', '_'); }

String String::to_kebab_case() const { return _separate_compound_words().replace_char(' ', '-'); }

String String::get_with_code_lines() const
{
	const Vector<String> lines = split("\n");
	String ret;
	for (int i = 0; i < lines.size(); i++) {
		if (i > 0) {
			ret += "\n";
		}
		ret += vformat("%4d | %s", i + 1, lines[i]);
	}
	return ret;
}

int String::get_slice_count(const String& p_splitter) const
{
	if (is_empty()) {
		return 0;
	}
	if (p_splitter.is_empty()) {
		return 0;
	}

	int pos = 0;
	int slices = 1;

	while ((pos = find(p_splitter, pos)) >= 0) {
		slices++;
		pos += p_splitter.length();
	}

	return slices;
}

int String::get_slice_count(const char* p_splitter) const
{
	if (is_empty()) {
		return 0;
	}
	if (p_splitter == nullptr || *p_splitter == '\0') {
		return 0;
	}

	int pos = 0;
	int slices = 1;
	int splitter_length = strlen(p_splitter);

	while ((pos = find(p_splitter, pos)) >= 0) {
		slices++;
		pos += splitter_length;
	}

	return slices;
}

String String::get_slice(const String& p_splitter, int p_slice) const
{
	if (is_empty() || p_splitter.is_empty()) {
		return "";
	}

	int pos = 0;
	int prev_pos = 0;
	// int slices=1;
	if (p_slice < 0) {
		return "";
	}
	if (find(p_splitter) == -1) {
		return *this;
	}

	int i = 0;
	while (true) {
		pos = find(p_splitter, pos);
		if (pos == -1) {
			pos = length(); // reached end
		}

		int from = prev_pos;
		// int to=pos;

		if (p_slice == i) {
			return substr(from, pos - from);
		}

		if (pos == length()) { // reached end and no find
			break;
		}
		pos += p_splitter.length();
		prev_pos = pos;
		i++;
	}

	return ""; // no find!
}

String String::get_slice(const char* p_splitter, int p_slice) const
{
	if (is_empty() || p_splitter == nullptr || *p_splitter == '\0') {
		return "";
	}

	int pos = 0;
	int prev_pos = 0;
	// int slices=1;
	if (p_slice < 0) {
		return "";
	}
	if (find(p_splitter) == -1) {
		return *this;
	}

	int i = 0;
	const int splitter_length = strlen(p_splitter);
	while (true) {
		pos = find(p_splitter, pos);
		if (pos == -1) {
			pos = length(); // reached end
		}

		int from = prev_pos;
		// int to=pos;

		if (p_slice == i) {
			return substr(from, pos - from);
		}

		if (pos == length()) { // reached end and no find
			break;
		}
		pos += splitter_length;
		prev_pos = pos;
		i++;
	}

	return ""; // no find!
}

String String::get_slicec(char32_t p_splitter, int p_slice) const
{
	if (is_empty()) {
		return String();
	}

	if (p_slice < 0) {
		return String();
	}

	const char32_t* c = ptr();
	int i = 0;
	int prev = 0;
	int count = 0;
	while (true) {
		if (c[i] == 0 || c[i] == p_splitter) {
			if (p_slice == count) {
				return substr(prev, i - prev);
			}
			else if (c[i] == 0) {
				return String();
			}
			else {
				count++;
				prev = i + 1;
			}
		}

		i++;
	}
}

Vector<String> String::split_spaces(int p_maxsplit) const
{
	Vector<String> ret;
	int from = 0;
	int i = 0;
	int len = length();
	if (len == 0) {
		return ret;
	}

	bool inside = false;

	while (true) {
		bool empty = operator[](i) < 33;

		if (i == 0) {
			inside = !empty;
		}

		if (!empty && !inside) {
			inside = true;
			from = i;
		}

		if (empty && inside) {
			if (p_maxsplit > 0 && p_maxsplit == ret.size()) {
				// Put rest of the string and leave cycle.
				ret.push_back(substr(from));
				break;
			}
			ret.push_back(substr(from, i - from));
			inside = false;
		}

		if (i == len) {
			break;
		}
		i++;
	}

	return ret;
}

Vector<String> String::split(const String& p_splitter, bool p_allow_empty, int p_maxsplit) const
{
	Vector<String> ret;

	if (is_empty()) {
		if (p_allow_empty) {
			ret.push_back("");
		}
		return ret;
	}

	int from = 0;
	int len = length();

	while (true) {
		int end;
		if (p_splitter.is_empty()) {
			end = from + 1;
		}
		else {
			end = find(p_splitter, from);
			if (end < 0) {
				end = len;
			}
		}
		if (p_allow_empty || (end > from)) {
			if (p_maxsplit <= 0) {
				ret.push_back(substr(from, end - from));
			}
			else {
				// Put rest of the string and leave cycle.
				if (p_maxsplit == ret.size()) {
					ret.push_back(substr(from, len));
					break;
				}

				// Otherwise, push items until positive limit is reached.
				ret.push_back(substr(from, end - from));
			}
		}

		if (end == len) {
			break;
		}

		from = end + p_splitter.length();
	}

	return ret;
}

Vector<String> String::split(const char* p_splitter, bool p_allow_empty, int p_maxsplit) const
{
	Vector<String> ret;

	if (is_empty()) {
		if (p_allow_empty) {
			ret.push_back("");
		}
		return ret;
	}

	int from = 0;
	int len = length();
	const int splitter_length = strlen(p_splitter);

	while (true) {
		int end;
		if (p_splitter == nullptr || *p_splitter == '\0') {
			end = from + 1;
		}
		else {
			end = find(p_splitter, from);
			if (end < 0) {
				end = len;
			}
		}
		if (p_allow_empty || (end > from)) {
			if (p_maxsplit <= 0) {
				ret.push_back(substr(from, end - from));
			}
			else {
				// Put rest of the string and leave cycle.
				if (p_maxsplit == ret.size()) {
					ret.push_back(substr(from, len));
					break;
				}

				// Otherwise, push items until positive limit is reached.
				ret.push_back(substr(from, end - from));
			}
		}

		if (end == len) {
			break;
		}

		from = end + splitter_length;
	}

	return ret;
}

Vector<String> String::rsplit(const String& p_splitter, bool p_allow_empty, int p_maxsplit) const
{
	Vector<String> ret;
	const int len = length();
	int remaining_len = len;

	while (true) {
		if (remaining_len < p_splitter.length() || (p_maxsplit > 0 && p_maxsplit == ret.size())) {
			// no room for another splitter or hit max splits, push what's left and we're done
			if (p_allow_empty || remaining_len > 0) {
				ret.push_back(substr(0, remaining_len));
			}
			break;
		}

		int left_edge;
		if (p_splitter.is_empty()) {
			left_edge = remaining_len - 1;
			if (left_edge == 0) {
				left_edge--; // Skip to the < 0 condition.
			}
		}
		else {
			left_edge = rfind(p_splitter, remaining_len - p_splitter.length());
		}

		if (left_edge < 0) {
			// no more splitters, we're done
			ret.push_back(substr(0, remaining_len));
			break;
		}

		int substr_start = left_edge + p_splitter.length();
		if (p_allow_empty || substr_start < remaining_len) {
			ret.push_back(substr(substr_start, remaining_len - substr_start));
		}

		remaining_len = left_edge;
	}

	ret.reverse();
	return ret;
}

Vector<String> String::rsplit(const char* p_splitter, bool p_allow_empty, int p_maxsplit) const
{
	Vector<String> ret;
	const int len = length();
	const int splitter_length = strlen(p_splitter);
	int remaining_len = len;

	while (true) {
		if (remaining_len < splitter_length || (p_maxsplit > 0 && p_maxsplit == ret.size())) {
			// no room for another splitter or hit max splits, push what's left and we're done
			if (p_allow_empty || remaining_len > 0) {
				ret.push_back(substr(0, remaining_len));
			}
			break;
		}

		int left_edge;
		if (p_splitter == nullptr || *p_splitter == '\0') {
			left_edge = remaining_len - 1;
			if (left_edge == 0) {
				left_edge--; // Skip to the < 0 condition.
			}
		}
		else {
			left_edge = rfind(p_splitter, remaining_len - splitter_length);
		}

		if (left_edge < 0) {
			// no more splitters, we're done
			ret.push_back(substr(0, remaining_len));
			break;
		}

		int substr_start = left_edge + splitter_length;
		if (p_allow_empty || substr_start < remaining_len) {
			ret.push_back(substr(substr_start, remaining_len - substr_start));
		}

		remaining_len = left_edge;
	}

	ret.reverse();
	return ret;
}

Vector<double> String::split_floats(const String& p_splitter, bool p_allow_empty) const
{
	Vector<double> ret;
	int from = 0;
	int len = length();
	if (len == 0) {
		return ret;
	}

	String buffer = *this;
	while (true) {
		int end = find(p_splitter, from);
		if (end < 0) {
			end = len;
		}
		if (p_allow_empty || (end > from)) {
			buffer[end] = 0;
			ret.push_back(String::to_float(&buffer.get_data()[from]));
			buffer[end] = _cowdata.get(end);
		}

		if (end == len) {
			break;
		}

		from = end + p_splitter.length();
	}

	return ret;
}

Vector<float> String::split_floats_mk(const Vector<String>& p_splitters, bool p_allow_empty) const
{
	Vector<float> ret;
	int from = 0;
	int len = length();
	if (len == 0) {
		return ret;
	}

	String buffer = *this;
	while (true) {
		int idx = 0;
		int end = findmk(p_splitters, from, &idx);
		int spl_len = 1;
		if (end < 0) {
			end = len;
		}
		else {
			spl_len = p_splitters[idx].length();
		}

		if (p_allow_empty || (end > from)) {
			buffer[end] = 0;
			ret.push_back(String::to_float(&buffer.get_data()[from]));
			buffer[end] = _cowdata.get(end);
		}

		if (end == len) {
			break;
		}

		from = end + spl_len;
	}

	return ret;
}

Vector<int> String::split_ints(const String& p_splitter, bool p_allow_empty) const
{
	Vector<int> ret;
	int from = 0;
	int len = length();
	if (len == 0) {
		return ret;
	}

	while (true) {
		int end = find(p_splitter, from);
		if (end < 0) {
			end = len;
		}
		if (p_allow_empty || (end > from)) {
			ret.push_back(String::to_int(&get_data()[from], end - from));
		}

		if (end == len) {
			break;
		}

		from = end + p_splitter.length();
	}

	return ret;
}

Vector<int> String::split_ints_mk(const Vector<String>& p_splitters, bool p_allow_empty) const
{
	Vector<int> ret;
	int from = 0;
	int len = length();
	if (len == 0) {
		return ret;
	}

	while (true) {
		int idx = 0;
		int end = findmk(p_splitters, from, &idx);
		int spl_len = 1;
		if (end < 0) {
			end = len;
		}
		else {
			spl_len = p_splitters[idx].length();
		}

		if (p_allow_empty || (end > from)) {
			ret.push_back(String::to_int(&get_data()[from], end - from));
		}

		if (end == len) {
			break;
		}

		from = end + spl_len;
	}

	return ret;
}

String String::join(const Vector<String>& p_parts) const
{
	if (p_parts.is_empty()) {
		return String();
	}
	else if (p_parts.size() == 1) {
		return p_parts[0];
	}

	const int this_length = length();

	int new_size = (p_parts.size() - 1) * this_length;
	for (const String& part : p_parts) {
		new_size += part.length();
	}
	new_size += 1;

	String ret;
	ret.resize_uninitialized(new_size);
	char32_t* ret_ptrw = ret.ptrw();
	const char32_t* this_ptr = ptr();

	bool first = true;
	for (const String& part : p_parts) {
		if (first) {
			first = false;
		}
		else if (this_length) {
			memcpy(ret_ptrw, this_ptr, this_length * sizeof(char32_t));
			ret_ptrw += this_length;
		}

		const int part_length = part.length();
		if (part_length) {
			memcpy(ret_ptrw, part.ptr(), part_length * sizeof(char32_t));
			ret_ptrw += part_length;
		}
	}

	*ret_ptrw = 0;

	return ret;
}

char32_t String::char_uppercase(char32_t p_char) { return _find_upper(p_char); }

char32_t String::char_lowercase(char32_t p_char) { return _find_lower(p_char); }

String String::to_upper() const
{
	if (is_empty()) {
		return *this;
	}

	String upper;
	upper.resize_uninitialized(size());
	const char32_t* old_ptr = ptr();
	char32_t* upper_ptrw = upper.ptrw();

	while (*old_ptr) {
		*upper_ptrw++ = _find_upper(*old_ptr++);
	}

	*upper_ptrw = 0;

	return upper;
}

String String::to_lower() const
{
	if (is_empty()) {
		return *this;
	}

	String lower;
	lower.resize_uninitialized(size());
	const char32_t* old_ptr = ptr();
	char32_t* lower_ptrw = lower.ptrw();

	while (*old_ptr) {
		*lower_ptrw++ = _find_lower(*old_ptr++);
	}

	*lower_ptrw = 0;

	return lower;
}

String String::num(double p_num, int p_decimals)
{
	if (Math::is_nan(p_num)) {
		return "nan";
	}

	if (Math::is_inf(p_num)) {
		if (std::signbit(p_num)) {
			return "-inf";
		}
		else {
			return "inf";
		}
	}

	if (p_decimals < 0) {
		p_decimals = 14;
		const double abs_num = Math::abs(p_num);
		if (abs_num > 10) {
			// We want to align the digits to the above reasonable default, so we only
			// need to subtract log10 for numbers with a positive power of ten.
			p_decimals -= (int)std::floor(std::log10(abs_num));
		}
	}
	if (p_decimals > MAX_DECIMALS) {
		p_decimals = MAX_DECIMALS;
	}

	char fmt[7];
	fmt[0] = '%';
	fmt[1] = '.';

	if (p_decimals < 0) {
		fmt[1] = 'l';
		fmt[2] = 'f';
		fmt[3] = 0;
	}
	else if (p_decimals < 10) {
		fmt[2] = '0' + p_decimals;
		fmt[3] = 'l';
		fmt[4] = 'f';
		fmt[5] = 0;
	}
	else {
		fmt[2] = '0' + (p_decimals / 10);
		fmt[3] = '0' + (p_decimals % 10);
		fmt[4] = 'l';
		fmt[5] = 'f';
		fmt[6] = 0;
	}
	// if we want to convert a double with as much decimal places as
	// DBL_MAX or DBL_MIN then we would theoretically need a buffer of at least
	// DBL_MAX_10_EXP + 2 for DBL_MAX and DBL_MAX_10_EXP + 4 for DBL_MIN.
	// BUT those values where still giving me exceptions, so I tested from
	// DBL_MAX_10_EXP + 10 incrementing one by one and DBL_MAX_10_EXP + 17 (325)
	// was the first buffer size not to throw an exception
	char buf[325];

#if defined(__GNUC__) || defined(_MSC_VER)
	// PLEASE NOTE that, albeit vcrt online reference states that snprintf
	// should safely truncate the output to the given buffer size, we have
	// found a case where this is not true, so we should create a buffer
	// as big as needed
	snprintf(buf, 325, fmt, p_num);
#else
	sprintf(buf, fmt, p_num);
#endif

	buf[324] = 0;
	// Destroy trailing zeroes, except one after period.
	{
		bool period = false;
		int z = 0;
		while (buf[z]) {
			if (buf[z] == '.') {
				period = true;
			}
			z++;
		}

		if (period) {
			z--;
			while (z > 0) {
				if (buf[z] == '0') {
					buf[z] = 0;
				}
				else if (buf[z] == '.') {
					buf[z + 1] = '0';
					break;
				}
				else {
					break;
				}

				z--;
			}
		}
	}

	return buf;
}

String String::num_int64(int64_t p_num, int p_base, bool p_capitalize_hex)
{
	ERR_FAIL_COND_V_MSG(p_base < 2 || p_base > 36, "",
		"Cannot convert to base " + itos(p_base) + ", since the value is " +
			(p_base < 2 ? "less than 2." : "greater than 36."));

	bool sign = p_num < 0;

	int64_t n = p_num;

	int chars = 0;
	do {
		n /= p_base;
		chars++;
	} while (n);

	if (sign) {
		chars++;
	}
	String s;
	s.resize_uninitialized(chars + 1);
	char32_t* c = s.ptrw();
	c[chars] = 0;
	n = p_num;
	do {
		int mod = Math::abs(n % p_base);
		if (mod >= 10) {
			char a = (p_capitalize_hex ? 'A' : 'a');
			c[--chars] = a + (mod - 10);
		}
		else {
			c[--chars] = '0' + mod;
		}

		n /= p_base;
	} while (n);

	if (sign) {
		c[0] = '-';
	}

	return s;
}

String String::num_uint64(uint64_t p_num, int p_base, bool p_capitalize_hex)
{
	ERR_FAIL_COND_V_MSG(p_base < 2 || p_base > 36, "",
		"Cannot convert to base " + itos(p_base) + ", since the value is " +
			(p_base < 2 ? "less than 2." : "greater than 36."));

	uint64_t n = p_num;

	int chars = 0;
	do {
		n /= p_base;
		chars++;
	} while (n);

	String s;
	s.resize_uninitialized(chars + 1);
	char32_t* c = s.ptrw();
	c[chars] = 0;
	n = p_num;
	do {
		int mod = n % p_base;
		if (mod >= 10) {
			char a = (p_capitalize_hex ? 'A' : 'a');
			c[--chars] = a + (mod - 10);
		}
		else {
			c[--chars] = '0' + mod;
		}

		n /= p_base;
	} while (n);

	return s;
}

String String::num_real(double p_num, bool p_trailing)
{
	if (Math::is_nan(p_num) || Math::is_inf(p_num)) {
		return num(p_num, 0);
	}

	if (p_num == (double)(int64_t)p_num) {
		if (p_trailing) {
			return num_int64((int64_t)p_num) + ".0";
		}
		else {
			return num_int64((int64_t)p_num);
		}
	}

	int decimals = 14;
	// We want to align the digits to the above sane default, so we only need
	// to subtract log10 for numbers with a positive power of ten magnitude.
	const double abs_num = Math::abs(p_num);
	if (abs_num > 10) {
		decimals -= (int)std::floor(std::log10(abs_num));
	}

	return num(p_num, decimals);
}

String String::num_real(float p_num, bool p_trailing)
{
	if (Math::is_nan(p_num) || Math::is_inf(p_num)) {
		return num(p_num, 0);
	}

	if (p_num == (float)(int64_t)p_num) {
		if (p_trailing) {
			return num_int64((int64_t)p_num) + ".0";
		}
		else {
			return num_int64((int64_t)p_num);
		}
	}
	int decimals = 6;
	// We want to align the digits to the above sane default, so we only need
	// to subtract log10 for numbers with a positive power of ten magnitude.
	const float abs_num = Math::abs(p_num);
	if (abs_num > 10) {
		decimals -= (int)std::floor(std::log10(abs_num));
	}
	return num(p_num, decimals);
}

String String::num_scientific(double p_num)
{
	if (Math::is_nan(p_num) || Math::is_inf(p_num)) {
		return num(p_num, 0);
	}
	char buffer[256];
	char* last = grisu2::to_chars(buffer, p_num);
	return String::ascii(Span(buffer, last - buffer));
}

String String::num_scientific(float p_num)
{
	if (Math::is_nan(p_num) || Math::is_inf(p_num)) {
		return num(p_num, 0);
	}
	char buffer[256];
	char* last = grisu2::to_chars(buffer, p_num);
	return String::ascii(Span(buffer, last - buffer));
}

String String::md5(const uint8_t* p_md5) { return String::hex_encode_buffer(p_md5, 16); }

String String::hex_encode_buffer(const uint8_t* p_buffer, int p_len)
{
	static const char hex[16] = {
		'0', '1', '2', '3', '4', '5', '6', '7', '8', '9', 'a', 'b', 'c', 'd', 'e', 'f'};

	String ret;
	ret.resize_uninitialized(p_len * 2 + 1);
	char32_t* ret_ptrw = ret.ptrw();

	for (int i = 0; i < p_len; i++) {
		*ret_ptrw++ = hex[p_buffer[i] >> 4];
		*ret_ptrw++ = hex[p_buffer[i] & 0xF];
	}

	*ret_ptrw = 0;

	return ret;
}

Vector<uint8_t> String::hex_decode() const
{
	ERR_FAIL_COND_V_MSG(
		length() % 2 != 0, Vector<uint8_t>(), "Hexadecimal string of uneven length.");

#define HEX_TO_BYTE(m_output, m_index)                                                             \
	uint8_t m_output;                                                                              \
	c = operator[](m_index);                                                                       \
	if (is_digit(c)) {                                                                             \
		m_output = c - '0';                                                                        \
	} \
	else if (c >= 'a' && c <= 'f') {                                                             \
		m_output = c - 'a' + 10;                                                                   \
	} \
	else if (c >= 'A' && c <= 'F') {                                                             \
		m_output = c - 'A' + 10;                                                                   \
	} \
	else {                                                                                       \
		ERR_FAIL_V_MSG(Vector<uint8_t>(),                                                          \
			"Invalid hexadecimal character \"" + chr(c) + "\" at index " + m_index + ".");         \
	}

	Vector<uint8_t> out;
	int len = length() / 2;
	out.resize_uninitialized(len);
	uint8_t* out_ptrw = out.ptrw();
	for (int i = 0; i < len; i++) {
		char32_t c;
		HEX_TO_BYTE(first, i * 2);
		HEX_TO_BYTE(second, i * 2 + 1);
		out_ptrw[i] = first * 16 + second;
	}
	return out;
#undef HEX_TO_BYTE
}

void String::print_unicode_error(const String& p_message, bool p_critical) const
{
	if (p_critical) {
		print_error(
			vformat(U"Unicode parsing error, some characters were replaced with � (U+FFFD): %s",
				p_message));
	}
	else {
		print_error(vformat("Unicode parsing error: %s", p_message));
	}
}

CharString String::ascii(bool p_allow_extended) const
{
	if (!length()) {
		return CharString();
	}

	CharString cs;
	cs.resize_uninitialized(size());
	char* cs_ptrw = cs.ptrw();
	const char32_t* this_ptr = ptr();

	for (int i = 0; i < size(); i++) {
		char32_t c = this_ptr[i];
		if ((c <= 0x7f) || (c <= 0xff && p_allow_extended)) {
			cs_ptrw[i] = char(c);
		}
		else {
			print_unicode_error(vformat(
				"Invalid unicode codepoint (%x), cannot represent as ASCII/Latin-1", (uint32_t)c));
			cs_ptrw[i] = 0x20; // ASCII doesn't have a replacement character like unicode, 0x1a is
							   // sometimes used but is kinda arcane.
		}
	}

	return cs;
}

Error String::append_ascii(const Span<char>& p_range)
{
	if (p_range.is_empty()) {
		return OK;
	}

	const int prev_length = length();
	resize_uninitialized(prev_length + p_range.size() + 1); // Include \0

	const char* src = p_range.ptr();
	const char* end = src + p_range.size();
	char32_t* dst = ptrw() + prev_length;
	bool decode_failed = false;

	for (; src < end; ++src, ++dst) {
		// If char is int8_t, a set sign bit will be reinterpreted as 256 - val implicitly.
		const uint8_t chr = *src;
		if (unlikely(chr == '\0')) {
			// NUL in string is allowed by the unicode standard, but unsupported in our
			// implementation right now.
			print_unicode_error("Unexpected NUL character", true);
			*dst = _replacement_char;
		}
		else if (unlikely(chr > 127)) {
			print_unicode_error(vformat("Invalid ASCII codepoint (%x)", (uint32_t)chr), true);
			decode_failed = true;
			*dst = _replacement_char;
		}
		else {
			*dst = chr;
		}
	}
	*dst = _null;
	return decode_failed ? ERR_INVALID_DATA : OK;
}

Error String::append_utf8(const char* p_utf8, int p_len)
{
	if (!p_utf8) {
		return ERR_INVALID_DATA;
	}

	/* HANDLE BOM (Byte Order Mark) */
	if (p_len < 0 || p_len >= 3) {
		bool has_bom =
			uint8_t(p_utf8[0]) == 0xef && uint8_t(p_utf8[1]) == 0xbb && uint8_t(p_utf8[2]) == 0xbf;
		if (has_bom) {
			// 8-bit encoding, byte order has no meaning in UTF-8, just skip it
			if (p_len >= 0) {
				p_len -= 3;
			}
			p_utf8 += 3;
		}
	}

	if (p_len < 0) {
		p_len = strlen(p_utf8);
	}

	const int prev_length = length();
	// If all utf8 characters maps to ASCII, then the max size will be p_len, and we add +1 for the
	// null termination.
	resize_uninitialized(prev_length + p_len + 1);
	char32_t* dst = ptrw() + prev_length;

	Error result = Error::OK;

	const uint8_t* ptrtmp = (uint8_t*)p_utf8;
	const uint8_t* ptr_limit = (uint8_t*)p_utf8 + p_len;

	while (ptrtmp < ptr_limit && *ptrtmp) {
		uint8_t c = *ptrtmp;
		uint32_t unicode = _replacement_char;
		uint32_t size = 1;

		if ((c & 0b10000000) == 0) {
			unicode = c;
			if (unicode > 0x7F) {
				unicode = _replacement_char;
				print_unicode_error(vformat("Invalid unicode codepoint (%d)", unicode), true);
				result = Error::ERR_INVALID_DATA;
			}
		}
		else if ((c & 0b11100000) == 0b11000000) {
			if (ptrtmp + 1 >= ptr_limit) {
				print_unicode_error(vformat("Missing %x UTF-8 continuation byte", c), true);
				result = Error::ERR_INVALID_DATA;
			}
			else {
				uint8_t c2 = *(ptrtmp + 1);

				if ((c2 & 0b11000000) == 0b10000000) {
					unicode = (uint32_t)((c & 0b00011111) << 6) | (uint32_t)(c2 & 0b00111111);

					if (unicode < 0x80) {
						unicode = _replacement_char;
						print_unicode_error(vformat("Overlong encoding (%x %x)", c, c2));
						result = Error::ERR_INVALID_DATA;
					}
					else if (unicode > 0x7FF) {
						unicode = _replacement_char;
						print_unicode_error(
							vformat("Invalid unicode codepoint (%d)", unicode), true);
						result = Error::ERR_INVALID_DATA;
					}
					else {
						size = 2;
					}
				}
				else {
					print_unicode_error(
						vformat("Byte %x is not a correct continuation byte after %x", c2, c));
					result = Error::ERR_INVALID_DATA;
				}
			}
		}
		else if ((c & 0b11110000) == 0b11100000) {
			uint32_t range_min = (c == 0xE0) ? 0xA0 : 0x80;
			uint32_t range_max = (c == 0xED) ? 0x9F : 0xBF;
			uint8_t c2 = (ptrtmp + 1) < ptr_limit ? *(ptrtmp + 1) : 0;
			uint8_t c3 = (ptrtmp + 2) < ptr_limit ? *(ptrtmp + 2) : 0;
			bool c2_valid = c2 && (c2 >= range_min) && (c2 <= range_max);
			bool c3_valid = c3 && ((c3 & 0b11000000) == 0b10000000);

			if (c2_valid && c3_valid) {
				unicode = (uint32_t)((c & 0b00001111) << 12) | (uint32_t)((c2 & 0b00111111) << 6) |
						  (uint32_t)(c3 & 0b00111111);

				if (unicode < 0x800) {
					unicode = _replacement_char;
					print_unicode_error(vformat("Overlong encoding (%x %x %x)", c, c2, c3));
					result = Error::ERR_INVALID_DATA;
				}
				else if (unicode > 0xFFFF) {
					unicode = _replacement_char;
					print_unicode_error(vformat("Invalid unicode codepoint (%d)", unicode), true);
					result = Error::ERR_INVALID_DATA;
				}
				else {
					size = 3;
				}
			}
			else {
				if (c2 == 0) {
					print_unicode_error(vformat("Missing %x UTF-8 continuation byte", c), true);
				}
				else if (c2_valid == false) {
					print_unicode_error(
						vformat("Byte %x is not a correct continuation byte after %x", c2, c));
				}
				else if (c3 == 0) {
					print_unicode_error(
						vformat("Missing %x %x UTF-8 continuation byte", c, c2), true);
				}
				else {
					print_unicode_error(vformat(
						"Byte %x is not a correct continuation byte after %x %x", c3, c, c2));
					// The unicode specification, in paragraphe 3.9 "Unicode Encoding Forms"
					// Conformance state : "Only when a sequence of two or three bytes is a
					// truncated version of a sequence which is otherwise well-formed to that point,
					// is more than one byte replaced with a single U+FFFD" So here we replace the
					// first 2 bytes with one single replacement_char.
					size = 2;
				}

				result = Error::ERR_INVALID_DATA;
			}
		}
		else if ((c & 0b11111000) == 0b11110000) {
			uint32_t range_min = (c == 0xF0) ? 0x90 : 0x80;
			uint32_t range_max = (c == 0xF4) ? 0x8F : 0xBF;

			uint8_t c2 = ((ptrtmp + 1) < ptr_limit) ? *(ptrtmp + 1) : 0;
			uint8_t c3 = ((ptrtmp + 2) < ptr_limit) ? *(ptrtmp + 2) : 0;
			uint8_t c4 = ((ptrtmp + 3) < ptr_limit) ? *(ptrtmp + 3) : 0;

			bool c2_valid = c2 && (c2 >= range_min) && (c2 <= range_max);
			bool c3_valid = c3 && ((c3 & 0b11000000) == 0b10000000);
			bool c4_valid = c4 && ((c4 & 0b11000000) == 0b10000000);

			if (c2_valid && c3_valid && c4_valid) {
				unicode = (uint32_t)((c & 0b00000111) << 18) | (uint32_t)((c2 & 0b00111111) << 12) |
						  (uint32_t)((c3 & 0b00111111) << 6) | (uint32_t)(c4 & 0b00111111);

				if (unicode < 0x10000) {
					unicode = _replacement_char;
					print_unicode_error(vformat("Overlong encoding (%x %x %x %x)", c, c2, c3, c4));
					result = Error::ERR_INVALID_DATA;
				}
				else if (unicode > 0x10FFFF) {
					unicode = _replacement_char;
					print_unicode_error(vformat("Invalid unicode codepoint (%d)", unicode), true);
					result = Error::ERR_INVALID_DATA;
				}
				else {
					size = 4;
				}
			}
			else {
				if (c2 == 0) {
					print_unicode_error(vformat("Missing %x UTF-8 continuation byte", c), true);
				}
				else if (c2_valid == false) {
					print_unicode_error(
						vformat("Byte %x is not a correct continuation byte after %x", c2, c));
				}
				else if (c3 == 0) {
					print_unicode_error(
						vformat("Missing %x %x UTF-8 continuation byte", c, c2), true);
				}
				else if (c3_valid == false) {
					print_unicode_error(vformat(
						"Byte %x is not a correct continuation byte after %x %x", c3, c, c2));
					size = 2;
				}
				else if (c4 == 0) {
					print_unicode_error(
						vformat("Missing %x %x %x UTF-8 continuation byte", c, c2, c3), true);
				}
				else {
					print_unicode_error(
						vformat("Byte %x is not a correct continuation byte after %x %x %x", c4, c,
							c2, c3));
					size = 3;
				}

				result = Error::ERR_INVALID_DATA;
			}
		}
		else {
			print_unicode_error(vformat("Invalid UTF-8 leading byte (%x)", c), true);
			result = Error::ERR_INVALID_DATA;
		}

		(*dst++) = unicode;
		ptrtmp += size;
	}

	(*dst++) = 0;
	resize_uninitialized(dst - ptr());

	return result;
}

CharString String::utf8(Vector<uint8_t>* r_ch_length_map) const
{
	int l = length();
	if (!l) {
		return CharString();
	}

	uint8_t* map_ptr = nullptr;
	if (r_ch_length_map) {
		r_ch_length_map->resize_uninitialized(l);
		map_ptr = r_ch_length_map->ptrw();
	}

	const char32_t* d = &operator[](0);
	int fl = 0;
	for (int i = 0; i < l; i++) {
		uint32_t c = d[i];
		int ch_w = 1;
		if (c <= 0x7f) { // 7 bits.
			ch_w = 1;
		}
		else if (c <= 0x7ff) { // 11 bits
			ch_w = 2;
		}
		else if (c <= 0xffff) { // 16 bits
			ch_w = 3;
		}
		else if (c <= 0x001fffff) { // 21 bits
			ch_w = 4;
		}
		else if (c <= 0x03ffffff) { // 26 bits
			ch_w = 5;
			print_unicode_error(vformat("Invalid unicode codepoint (%x)", c));
		}
		else if (c <= 0x7fffffff) { // 31 bits
			ch_w = 6;
			print_unicode_error(vformat("Invalid unicode codepoint (%x)", c));
		}
		else {
			ch_w = 1;
			print_unicode_error(
				vformat("Invalid unicode codepoint (%x), cannot represent as UTF-8", c), true);
		}
		fl += ch_w;
		if (map_ptr) {
			map_ptr[i] = ch_w;
		}
	}

	CharString utf8s;
	if (fl == 0) {
		return utf8s;
	}

	utf8s.resize_uninitialized(fl + 1);
	uint8_t* cdst = (uint8_t*)utf8s.get_data();

#define APPEND_CHAR(m_c) *(cdst++) = m_c

	for (int i = 0; i < l; i++) {
		uint32_t c = d[i];

		if (c <= 0x7f) { // 7 bits.
			APPEND_CHAR(c);
		}
		else if (c <= 0x7ff) {							  // 11 bits
			APPEND_CHAR(uint32_t(0xc0 | ((c >> 6) & 0x1f)));  // Top 5 bits.
			APPEND_CHAR(uint32_t(0x80 | (c & 0x3f)));		  // Bottom 6 bits.
		}
		else if (c <= 0xffff) {							  // 16 bits
			APPEND_CHAR(uint32_t(0xe0 | ((c >> 12) & 0x0f))); // Top 4 bits.
			APPEND_CHAR(uint32_t(0x80 | ((c >> 6) & 0x3f)));  // Middle 6 bits.
			APPEND_CHAR(uint32_t(0x80 | (c & 0x3f)));		  // Bottom 6 bits.
		}
		else if (c <= 0x001fffff) {						  // 21 bits
			APPEND_CHAR(uint32_t(0xf0 | ((c >> 18) & 0x07))); // Top 3 bits.
			APPEND_CHAR(uint32_t(0x80 | ((c >> 12) & 0x3f))); // Upper middle 6 bits.
			APPEND_CHAR(uint32_t(0x80 | ((c >> 6) & 0x3f)));  // Lower middle 6 bits.
			APPEND_CHAR(uint32_t(0x80 | (c & 0x3f)));		  // Bottom 6 bits.
		}
		else if (c <= 0x03ffffff) {						  // 26 bits
			APPEND_CHAR(uint32_t(0xf8 | ((c >> 24) & 0x03))); // Top 2 bits.
			APPEND_CHAR(uint32_t(0x80 | ((c >> 18) & 0x3f))); // Upper middle 6 bits.
			APPEND_CHAR(uint32_t(0x80 | ((c >> 12) & 0x3f))); // middle 6 bits.
			APPEND_CHAR(uint32_t(0x80 | ((c >> 6) & 0x3f)));  // Lower middle 6 bits.
			APPEND_CHAR(uint32_t(0x80 | (c & 0x3f)));		  // Bottom 6 bits.
		}
		else if (c <= 0x7fffffff) {						  // 31 bits
			APPEND_CHAR(uint32_t(0xfc | ((c >> 30) & 0x01))); // Top 1 bit.
			APPEND_CHAR(uint32_t(0x80 | ((c >> 24) & 0x3f))); // Upper upper middle 6 bits.
			APPEND_CHAR(uint32_t(0x80 | ((c >> 18) & 0x3f))); // Lower upper middle 6 bits.
			APPEND_CHAR(uint32_t(0x80 | ((c >> 12) & 0x3f))); // Upper lower middle 6 bits.
			APPEND_CHAR(uint32_t(0x80 | ((c >> 6) & 0x3f)));  // Lower lower middle 6 bits.
			APPEND_CHAR(uint32_t(0x80 | (c & 0x3f)));		  // Bottom 6 bits.
		}
		else {
			// the string is a valid UTF32, so it should never happen ...
			print_unicode_error(vformat("Non scalar value (%x)", c), true);
			APPEND_CHAR(uint32_t(0xe0 | ((_replacement_char >> 12) & 0x0f))); // Top 4 bits.
			APPEND_CHAR(uint32_t(0x80 | ((_replacement_char >> 6) & 0x3f)));  // Middle 6 bits.
			APPEND_CHAR(uint32_t(0x80 | (_replacement_char & 0x3f)));		  // Bottom 6 bits.
		}
	}
#undef APPEND_CHAR
	*cdst = 0; // trailing zero

	return utf8s;
}

Error String::append_utf16(const char16_t* p_utf16, int p_len, bool p_default_little_endian)
{
	if (!p_utf16) {
		return ERR_INVALID_DATA;
	}

	int cstr_size = 0;
	int str_size = 0;

	bool byteswap = !p_default_little_endian;
	/* HANDLE BOM (Byte Order Mark) */
	if (p_len < 0 || p_len >= 1) {
		bool has_bom = false;
		if (uint16_t(p_utf16[0]) == 0xfeff) { // correct BOM, read as is
			has_bom = true;
			byteswap = false;
		}
		else if (uint16_t(p_utf16[0]) == 0xfffe) { // backwards BOM, swap bytes
			has_bom = true;
			byteswap = true;
		}
		if (has_bom) {
			if (p_len >= 0) {
				p_len -= 1;
			}
			p_utf16 += 1;
		}
	}

	bool decode_error = false;
	{
		const char16_t* ptrtmp = p_utf16;
		const char16_t* ptrtmp_limit = p_len >= 0 ? &p_utf16[p_len] : nullptr;
		uint32_t c_prev = 0;
		bool skip = false;
		while (ptrtmp != ptrtmp_limit && *ptrtmp) {
			uint32_t c = (byteswap) ? BSWAP16(*ptrtmp) : *ptrtmp;

			if ((c & 0xfffffc00) == 0xd800) { // lead surrogate
				if (skip) {
					print_unicode_error(
						vformat("Unpaired lead surrogate (%x [trail?] %x)", c_prev, c));
					decode_error = true;
				}
				skip = true;
			}
			else if ((c & 0xfffffc00) == 0xdc00) { // trail surrogate
				if (skip) {
					str_size--;
				}
				else {
					print_unicode_error(
						vformat("Unpaired trail surrogate (%x [lead?] %x)", c_prev, c));
					decode_error = true;
				}
				skip = false;
			}
			else {
				skip = false;
			}

			c_prev = c;
			str_size++;
			cstr_size++;
			ptrtmp++;
		}

		if (skip) {
			print_unicode_error(vformat("Unpaired lead surrogate (%x [eol])", c_prev));
			decode_error = true;
		}
	}

	if (str_size == 0) {
		clear();
		return OK; // empty string
	}

	const int prev_length = length();
	resize_uninitialized(prev_length + str_size + 1);
	char32_t* dst = ptrw() + prev_length;
	dst[str_size] = 0;

	bool skip = false;
	uint32_t c_prev = 0;
	while (cstr_size) {
		uint32_t c = (byteswap) ? BSWAP16(*p_utf16) : *p_utf16;

		if ((c & 0xfffffc00) == 0xd800) { // lead surrogate
			if (skip) {
				*(dst++) = c_prev; // unpaired, store as is
			}
			skip = true;
		}
		else if ((c & 0xfffffc00) == 0xdc00) { // trail surrogate
			if (skip) {
				*(dst++) =
					(c_prev << 10UL) + c - ((0xd800 << 10UL) + 0xdc00 - 0x10000); // decode pair
			}
			else {
				*(dst++) = c; // unpaired, store as is
			}
			skip = false;
		}
		else {
			*(dst++) = c;
			skip = false;
		}

		cstr_size--;
		p_utf16++;
		c_prev = c;
	}

	if (skip) {
		*(dst++) = c_prev;
	}

	if (decode_error) {
		return ERR_PARSE_ERROR;
	}
	else {
		return OK;
	}
}

Char16String String::utf16() const
{
	int l = length();
	if (!l) {
		return Char16String();
	}

	const char32_t* d = &operator[](0);
	int fl = 0;
	for (int i = 0; i < l; i++) {
		uint32_t c = d[i];
		if (c <= 0xffff) { // 16 bits.
			fl += 1;
			if ((c & 0xfffff800) == 0xd800) {
				print_unicode_error(vformat("Unpaired surrogate (%x)", c));
			}
		}
		else if (c <= 0x10ffff) { // 32 bits.
			fl += 2;
		}
		else {
			print_unicode_error(
				vformat("Invalid unicode codepoint (%x), cannot represent as UTF-16", c), true);
			fl += 1;
		}
	}

	Char16String utf16s;
	if (fl == 0) {
		return utf16s;
	}

	utf16s.resize_uninitialized(fl + 1);
	uint16_t* cdst = (uint16_t*)utf16s.get_data();

#define APPEND_CHAR(m_c) *(cdst++) = m_c

	for (int i = 0; i < l; i++) {
		uint32_t c = d[i];

		if (c <= 0xffff) { // 16 bits.
			APPEND_CHAR(c);
		}
		else if (c <= 0x10ffff) {						 // 32 bits.
			APPEND_CHAR(uint32_t((c >> 10) + 0xd7c0));	 // lead surrogate.
			APPEND_CHAR(uint32_t((c & 0x3ff) | 0xdc00)); // trail surrogate.
		}
		else {
			// the string is a valid UTF32, so it should never happen ...
			APPEND_CHAR(uint32_t((_replacement_char >> 10) + 0xd7c0));
			APPEND_CHAR(uint32_t((_replacement_char & 0x3ff) | 0xdc00));
		}
	}
#undef APPEND_CHAR
	*cdst = 0; // trailing zero

	return utf16s;
}

int64_t String::hex_to_int() const
{
	int len = length();
	if (len == 0) {
		return 0;
	}

	const char32_t* s = ptr();

	int64_t sign = s[0] == '-' ? -1 : 1;

	if (sign < 0) {
		s++;
	}

	if (len > 2 && s[0] == '0' && lower_case(s[1]) == 'x') {
		s += 2;
	}

	int64_t hex = 0;

	while (*s) {
		char32_t c = lower_case(*s);
		int64_t n;
		if (is_digit(c)) {
			n = c - '0';
		}
		else if (c >= 'a' && c <= 'f') {
			n = (c - 'a') + 10;
		}
		else {
			ERR_FAIL_V_MSG(0,
				vformat(R"(Invalid hexadecimal notation character "%c" (U+%04X) in string "%s".)",
					*s, static_cast<int32_t>(*s), *this));
		}
		// Check for overflow/underflow, with special case to ensure INT64_MIN does not result in
		// error
		bool overflow = ((hex > INT64_MAX / 16) &&
							(sign == 1 || (sign == -1 && hex != (INT64_MAX >> 4) + 1))) ||
						(sign == -1 && hex == (INT64_MAX >> 4) + 1 && c > '0');
		ERR_FAIL_COND_V_MSG(overflow, sign == 1 ? INT64_MAX : INT64_MIN,
			"Cannot represent " + *this + " as a 64-bit signed integer, since the value is " +
				(sign == 1 ? "too large." : "too small."));
		hex *= 16;
		hex += n;
		s++;
	}

	return hex * sign;
}

int64_t String::bin_to_int() const
{
	int len = length();
	if (len == 0) {
		return 0;
	}

	const char32_t* s = ptr();

	int64_t sign = s[0] == '-' ? -1 : 1;

	if (sign < 0) {
		s++;
	}

	if (len > 2 && s[0] == '0' && lower_case(s[1]) == 'b') {
		s += 2;
	}

	int64_t binary = 0;

	while (*s) {
		char32_t c = lower_case(*s);
		int64_t n;
		if (c == '0' || c == '1') {
			n = c - '0';
		}
		else {
			return 0;
		}
		// Check for overflow/underflow, with special case to ensure INT64_MIN does not result in
		// error
		bool overflow = ((binary > INT64_MAX / 2) &&
							(sign == 1 || (sign == -1 && binary != (INT64_MAX >> 1) + 1))) ||
						(sign == -1 && binary == (INT64_MAX >> 1) + 1 && c > '0');
		ERR_FAIL_COND_V_MSG(overflow, sign == 1 ? INT64_MAX : INT64_MIN,
			"Cannot represent " + *this + " as a 64-bit signed integer, since the value is " +
				(sign == 1 ? "too large." : "too small."));
		binary *= 2;
		binary += n;
		s++;
	}

	return binary * sign;
}

template <typename C, typename T> _ALWAYS_INLINE_ int64_t _to_int(const T& p_in, int p_to)
{
	// Accumulate the total number in an unsigned integer as the range is:
	// +9223372036854775807 to -9223372036854775808 and the smallest negative
	// number does not fit inside an int64_t. So we accumulate the positive
	// number in an unsigned, and then at the very end convert to its signed
	// form.
	uint64_t integer = 0;
	uint8_t digits = 0;
	bool positive = true;

	for (int i = 0; i < p_to; i++) {
		C c = p_in[i];
		if (is_digit(c)) {
			// No need to do expensive checks unless we're approaching INT64_MAX / INT64_MIN.
			if (unlikely(digits > 18)) {
				bool overflow = (integer > INT64_MAX / 10) ||
								(integer == INT64_MAX / 10 &&
									((positive && c > '7') || (!positive && c > '8')));
				ERR_FAIL_COND_V_MSG(overflow, positive ? INT64_MAX : INT64_MIN,
					"Cannot represent " + String(p_in) +
						" as a 64-bit signed integer, since the value is " +
						(positive ? "too large." : "too small."));
			}

			integer *= 10;
			integer += c - '0';
			++digits;

		}
		else if (integer == 0 && c == '-') {
			positive = !positive;
		}
	}

	if (positive) {
		return int64_t(integer);
	}
	else {
		return int64_t(integer * uint64_t(-1));
	}
}

int64_t String::to_int() const
{
	if (length() == 0) {
		return 0;
	}

	int to = (find_char('.') >= 0) ? find_char('.') : length();

	return _to_int<char32_t>(*this, to);
}

int64_t String::to_int(const char* p_str, int p_len)
{
	int to = 0;
	if (p_len >= 0) {
		to = p_len;
	}
	else {
		while (p_str[to] != 0 && p_str[to] != '.') {
			to++;
		}
	}

	return _to_int<char>(p_str, to);
}

int64_t String::to_int(const wchar_t* p_str, int p_len)
{
	int to = 0;
	if (p_len >= 0) {
		to = p_len;
	}
	else {
		while (p_str[to] != 0 && p_str[to] != '.') {
			to++;
		}
	}

	return _to_int<wchar_t>(p_str, to);
}

bool String::is_numeric() const
{
	if (length() == 0) {
		return false;
	}

	int s = 0;
	if (operator[](0) == '-') {
		++s;
	}
	bool dot = false;
	for (int i = s; i < length(); i++) {
		char32_t c = operator[](i);
		if (c == '.') {
			if (dot) {
				return false;
			}
			dot = true;
		}
		else if (!is_digit(c)) {
			return false;
		}
	}

	return true; // TODO: Use the parser below for this instead
}

template <typename C>
static double built_in_strtod(
	/* A decimal ASCII floating-point number,
	 * optionally preceded by white space. Must
	 * have form "-I.FE-X", where I is the integer
	 * part of the mantissa, F is the fractional
	 * part of the mantissa, and X is the
	 * exponent. Either of the signs may be "+",
	 * "-", or omitted. Either I or F may be
	 * omitted, or both. The decimal point isn't
	 * necessary unless F is present. The "E" may
	 * actually be an "e". E and X may both be
	 * omitted (but not just one). */
	const C* p_string,
	/* If non-nullptr, store terminating Cacter's
	 * address here. */
	C** r_end = nullptr)
{
	/* Largest possible base 10 exponent. Any
	 * exponent larger than this will already
	 * produce underflow or overflow, so there's
	 * no need to worry about additional digits. */
	static const int maxExponent = 511;
	/* Table giving binary powers of 10. Entry
	 * is 10^2^i. Used to convert decimal
	 * exponents into floating-point numbers. */
	static const double powersOf10[] = {
		10., 100., 1.0e4, 1.0e8, 1.0e16, 1.0e32, 1.0e64, 1.0e128, 1.0e256};

	bool sign, expSign = false;
	double fraction, dblExp;
	const double* d;
	const C* p;
	int c;
	/* Exponent read from "EX" field. */
	int exp = 0;
	/* Exponent that derives from the fractional
	 * part. Under normal circumstances, it is
	 * the negative of the number of digits in F.
	 * However, if I is very long, the last digits
	 * of I get dropped (otherwise a long I with a
	 * large negative exponent could cause an
	 * unnecessary overflow on I alone). In this
	 * case, fracExp is incremented one for each
	 * dropped digit. */
	int fracExp = 0;
	/* Number of digits in mantissa. */
	int mantSize;
	/* Number of mantissa digits BEFORE decimal point. */
	int decPt;
	/* Temporarily holds location of exponent in string. */
	const C* pExp;

	/*
	 * Strip off leading blanks and check for a sign.
	 */

	p = p_string;
	while (*p == ' ' || *p == '\t' || *p == '\n') {
		p += 1;
	}
	if (*p == '-') {
		sign = true;
		p += 1;
	}
	else {
		if (*p == '+') {
			p += 1;
		}
		sign = false;
	}

	/*
	 * Count the number of digits in the mantissa (including the decimal
	 * point), and also locate the decimal point.
	 */

	decPt = -1;
	for (mantSize = 0;; mantSize += 1) {
		c = *p;
		if (!is_digit(c)) {
			if ((c != '.') || (decPt >= 0)) {
				break;
			}
			decPt = mantSize;
		}
		p += 1;
	}

	/*
	 * Now suck up the digits in the mantissa. Use two integers to collect 9
	 * digits each (this is faster than using floating-point). If the mantissa
	 * has more than 18 digits, ignore the extras, since they can't affect the
	 * value anyway.
	 */

	pExp = p;
	p -= mantSize;
	if (decPt < 0) {
		decPt = mantSize;
	}
	else {
		mantSize -= 1; /* One of the digits was the point. */
	}
	if (mantSize > 18) {
		fracExp = decPt - 18;
		mantSize = 18;
	}
	else {
		fracExp = decPt - mantSize;
	}
	if (mantSize == 0) {
		fraction = 0.0;
		p = p_string;
		goto done;
	}
	else {
		int frac1, frac2;

		frac1 = 0;
		for (; mantSize > 9; mantSize -= 1) {
			c = *p;
			p += 1;
			if (c == '.') {
				c = *p;
				p += 1;
			}
			frac1 = 10 * frac1 + (c - '0');
		}
		frac2 = 0;
		for (; mantSize > 0; mantSize -= 1) {
			c = *p;
			p += 1;
			if (c == '.') {
				c = *p;
				p += 1;
			}
			frac2 = 10 * frac2 + (c - '0');
		}
		fraction = (1.0e9 * frac1) + frac2;
	}

	/*
	 * Skim off the exponent.
	 */

	p = pExp;
	if ((*p == 'E') || (*p == 'e')) {
		p += 1;
		if (*p == '-') {
			expSign = true;
			p += 1;
		}
		else {
			if (*p == '+') {
				p += 1;
			}
			expSign = false;
		}
		if (!is_digit(char32_t(*p))) {
			p = pExp;
			goto done;
		}
		while (is_digit(char32_t(*p))) {
			exp = exp * 10 + (*p - '0');
			p += 1;
		}
	}
	if (expSign) {
		exp = fracExp - exp;
	}
	else {
		exp = fracExp + exp;
	}

	/*
	 * Generate a floating-point number that represents the exponent. Do this
	 * by processing the exponent one bit at a time to combine many powers of
	 * 2 of 10. Then combine the exponent with the fraction.
	 */

	if (exp < 0) {
		expSign = true;
		exp = -exp;
	}
	else {
		expSign = false;
	}

	if (exp > maxExponent) {
		exp = maxExponent;
		WARN_PRINT("Exponent too high");
	}
	dblExp = 1.0;
	for (d = powersOf10; exp != 0; exp >>= 1, ++d) {
		if (exp & 01) {
			dblExp *= *d;
		}
	}
	if (expSign) {
		fraction /= dblExp;
	}
	else {
		fraction *= dblExp;
	}

done:
	if (r_end != nullptr) {
		*r_end = (C*)p;
	}

	if (sign) {
		return -fraction;
	}
	return fraction;
}

#define READING_SIGN 0
#define READING_INT 1
#define READING_DEC 2
#define READING_EXP 3
#define READING_DONE 4

double String::to_float(const char* p_str) { return built_in_strtod<char>(p_str); }

double String::to_float(const char32_t* p_str, const char32_t** r_end)
{
	return built_in_strtod<char32_t>(p_str, (char32_t**)r_end);
}

double String::to_float(const wchar_t* p_str, const wchar_t** r_end)
{
	return built_in_strtod<wchar_t>(p_str, (wchar_t**)r_end);
}

uint32_t String::num_characters(int64_t p_int)
{
	int r = 1;
	if (p_int < 0) {
		r += 1;
		if (p_int == INT64_MIN) {
			p_int = INT64_MAX;
		}
		else {
			p_int = -p_int;
		}
	}
	while (p_int >= 10) {
		p_int /= 10;
		r++;
	}
	return r;
}

int64_t String::to_int(const char32_t* p_str, int p_len, bool p_clamp)
{
	if (p_len == 0 || !p_str[0]) {
		return 0;
	}
	///@todo make more exact so saving and loading does not lose precision

	int64_t integer = 0;
	int64_t sign = 1;
	int reading = READING_SIGN;

	const char32_t* str = p_str;
	const char32_t* limit = &p_str[p_len];

	while (*str && reading != READING_DONE && str != limit) {
		char32_t c = *(str++);
		switch (reading) {
		case READING_SIGN: {
			if (is_digit(c)) {
				reading = READING_INT;
				// let it fallthrough
			}
			else if (c == '-') {
				sign = -1;
				reading = READING_INT;
				break;
			}
			else if (c == '+') {
				sign = 1;
				reading = READING_INT;
				break;
			}
			else {
				break;
			}
			[[fallthrough]];
		}
		case READING_INT: {
			if (is_digit(c)) {
				if (integer > INT64_MAX / 10) {
					String number("");
					str = p_str;
					while (*str && str != limit) {
						number += *(str++);
					}
					if (p_clamp) {
						if (sign == 1) {
							return INT64_MAX;
						}
						else {
							return INT64_MIN;
						}
					}
					else {
						ERR_FAIL_V_MSG(sign == 1 ? INT64_MAX : INT64_MIN,
							"Cannot represent " + number +
								" as a 64-bit signed integer, since the value is " +
								(sign == 1 ? "too large." : "too small."));
					}
				}
				integer *= 10;
				integer += c - '0';
			}
			else {
				reading = READING_DONE;
			}

		} break;
		}
	}

	return sign * integer;
}
#undef READING_SIGN
#undef READING_INT
#undef READING_DEC
#undef READING_EXP
#undef READING_DONE

double String::to_float() const
{
	if (is_empty()) {
		return 0;
	}
	return built_in_strtod<char32_t>(get_data());
}

uint32_t String::hash(const char* p_cstr)
{
	// static_cast: avoid negative values on platforms where char is signed.
	uint32_t hashv = 5381;
	uint32_t c = static_cast<uint8_t>(*p_cstr++);

	while (c) {
		hashv = ((hashv << 5) + hashv) + c; /* hash * 33 + c */
		c = static_cast<uint8_t>(*p_cstr++);
	}

	return hashv;
}

uint32_t String::hash(const char* p_cstr, int p_len)
{
	uint32_t hashv = 5381;
	for (int i = 0; i < p_len; i++) {
		// static_cast: avoid negative values on platforms where char is signed.
		hashv = ((hashv << 5) + hashv) + static_cast<uint8_t>(p_cstr[i]); /* hash * 33 + c */
	}

	return hashv;
}

uint32_t String::hash(const wchar_t* p_cstr, int p_len)
{
	// Avoid negative values on platforms where wchar_t is signed. Account for different sizes.
	using wide_unsigned = std::conditional<sizeof(wchar_t) == 2, uint16_t, uint32_t>::type;

	uint32_t hashv = 5381;
	for (int i = 0; i < p_len; i++) {
		hashv = ((hashv << 5) + hashv) + static_cast<wide_unsigned>(p_cstr[i]); /* hash * 33 + c */
	}

	return hashv;
}

uint32_t String::hash(const wchar_t* p_cstr)
{
	// Avoid negative values on platforms where wchar_t is signed. Account for different sizes.
	using wide_unsigned = std::conditional<sizeof(wchar_t) == 2, uint16_t, uint32_t>::type;

	uint32_t hashv = 5381;
	uint32_t c = static_cast<wide_unsigned>(*p_cstr++);

	while (c) {
		hashv = ((hashv << 5) + hashv) + c; /* hash * 33 + c */
		c = static_cast<wide_unsigned>(*p_cstr++);
	}

	return hashv;
}

uint32_t String::hash(const char32_t* p_cstr, int p_len)
{
	uint32_t hashv = 5381;
	for (int i = 0; i < p_len; i++) {
		hashv = ((hashv << 5) + hashv) + p_cstr[i]; /* hash * 33 + c */
	}

	return hashv;
}

uint32_t String::hash(const char32_t* p_cstr)
{
	uint32_t hashv = 5381;
	uint32_t c = *p_cstr++;

	while (c) {
		hashv = ((hashv << 5) + hashv) + c; /* hash * 33 + c */
		c = *p_cstr++;
	}

	return hashv;
}

uint32_t String::hash() const
{
	/* simple djb2 hashing */

	const char32_t* chr = get_data();
	uint32_t hashv = 5381;
	uint32_t c = *chr++;

	while (c) {
		hashv = ((hashv << 5) + hashv) + c; /* hash * 33 + c */
		c = *chr++;
	}

	return hashv;
}

uint64_t String::hash64() const
{
	/* simple djb2 hashing */

	const char32_t* chr = get_data();
	uint64_t hashv = 5381;
	uint64_t c = *chr++;

	while (c) {
		hashv = ((hashv << 5) + hashv) + c; /* hash * 33 + c */
		c = *chr++;
	}

	return hashv;
}

String String::md5_text() const
{
	CharString cs = utf8();
	unsigned char hash[16];
	CryptoCore::md5((unsigned char*)cs.ptr(), cs.length(), hash);
	return String::hex_encode_buffer(hash, 16);
}

String String::sha1_text() const
{
	CharString cs = utf8();
	unsigned char hash[20];
	CryptoCore::sha1((unsigned char*)cs.ptr(), cs.length(), hash);
	return String::hex_encode_buffer(hash, 20);
}

String String::sha256_text() const
{
	CharString cs = utf8();
	unsigned char hash[32];
	CryptoCore::sha256((unsigned char*)cs.ptr(), cs.length(), hash);
	return String::hex_encode_buffer(hash, 32);
}

Vector<uint8_t> String::md5_buffer() const
{
	CharString cs = utf8();
	unsigned char hash[16];
	CryptoCore::md5((unsigned char*)cs.ptr(), cs.length(), hash);

	Vector<uint8_t> ret;
	ret.resize_uninitialized(16);
	uint8_t* ret_ptrw = ret.ptrw();
	for (int i = 0; i < 16; i++) {
		ret_ptrw[i] = hash[i];
	}
	return ret;
}

Vector<uint8_t> String::sha1_buffer() const
{
	CharString cs = utf8();
	unsigned char hash[20];
	CryptoCore::sha1((unsigned char*)cs.ptr(), cs.length(), hash);

	Vector<uint8_t> ret;
	ret.resize_uninitialized(20);
	uint8_t* ret_ptrw = ret.ptrw();
	for (int i = 0; i < 20; i++) {
		ret_ptrw[i] = hash[i];
	}

	return ret;
}

Vector<uint8_t> String::sha256_buffer() const
{
	CharString cs = utf8();
	unsigned char hash[32];
	CryptoCore::sha256((unsigned char*)cs.ptr(), cs.length(), hash);

	Vector<uint8_t> ret;
	ret.resize_uninitialized(32);
	uint8_t* ret_ptrw = ret.ptrw();
	for (int i = 0; i < 32; i++) {
		ret_ptrw[i] = hash[i];
	}
	return ret;
}

String String::insert(int p_at_pos, const String& p_string) const
{
	if (p_string.is_empty() || p_at_pos < 0) {
		return *this;
	}

	if (p_at_pos > length()) {
		p_at_pos = length();
	}

	String ret;
	ret.resize_uninitialized(length() + p_string.length() + 1);
	char32_t* ret_ptrw = ret.ptrw();
	const char32_t* this_ptr = ptr();

	if (p_at_pos > 0) {
		memcpy(ret_ptrw, this_ptr, p_at_pos * sizeof(char32_t));
		ret_ptrw += p_at_pos;
	}

	memcpy(ret_ptrw, p_string.ptr(), p_string.length() * sizeof(char32_t));
	ret_ptrw += p_string.length();

	if (p_at_pos < length()) {
		memcpy(ret_ptrw, this_ptr + p_at_pos, (length() - p_at_pos) * sizeof(char32_t));
		ret_ptrw += length() - p_at_pos;
	}

	*ret_ptrw = 0;

	return ret;
}

String String::erase(int p_pos, int p_chars) const
{
	ERR_FAIL_COND_V_MSG(p_pos < 0, "",
		vformat("Invalid starting position for `String.erase()`: %d. Starting position must be "
				"positive or zero.",
			p_pos));
	ERR_FAIL_COND_V_MSG(p_chars < 0, "",
		vformat("Invalid character count for `String.erase()`: %d. Character count must be "
				"positive or zero.",
			p_chars));
	return left(p_pos) + substr(p_pos + p_chars);
}

template <class T> static bool _contains_char(char32_t p_c, const T* p_chars, int p_chars_len)
{
	for (int i = 0; i < p_chars_len; ++i) {
		if (p_c == (char32_t)p_chars[i]) {
			return true;
		}
	}

	return false;
}

String String::remove_char(char32_t p_char) const
{
	if (p_char == 0) {
		return *this;
	}

	int len = length();
	if (len == 0) {
		return *this;
	}

	int index = 0;
	const char32_t* old_ptr = ptr();
	for (; index < len; ++index) {
		if (old_ptr[index] == p_char) {
			break;
		}
	}

	// If no occurrence of `char` was found, return this.
	if (index == len) {
		return *this;
	}

	// If we found at least one occurrence of `char`, create new string, allocating enough space for
	// the current length minus one.
	String new_string;
	new_string.resize_uninitialized(len);
	char32_t* new_ptr = new_string.ptrw();

	// Copy part of input before `char`.
	memcpy(new_ptr, old_ptr, index * sizeof(char32_t));

	int new_size = index;

	// Copy rest, skipping `char`.
	for (++index; index < len; ++index) {
		const char32_t old_char = old_ptr[index];
		if (old_char != p_char) {
			new_ptr[new_size] = old_char;
			++new_size;
		}
	}

	new_ptr[new_size] = _null;

	// Shrink new string to fit.
	new_string.resize_uninitialized(new_size + 1);

	return new_string;
}

template <class T>
static String _remove_chars_common(const String& p_this, const T* p_chars, int p_chars_len)
{
	// Delegate if p_chars has a single element.
	if (p_chars_len == 1) {
		return p_this.remove_char(*p_chars);
	}
	else if (p_chars_len == 0) {
		return p_this;
	}

	int len = p_this.length();

	if (len == 0) {
		return p_this;
	}

	int index = 0;
	const char32_t* old_ptr = p_this.ptr();
	for (; index < len; ++index) {
		if (_contains_char(old_ptr[index], p_chars, p_chars_len)) {
			break;
		}
	}

	// If no occurrence of `chars` was found, return this.
	if (index == len) {
		return p_this;
	}

	// If we found at least one occurrence of `chars`, create new string, allocating enough space
	// for the current length minus one.
	String new_string;
	new_string.resize_uninitialized(len);
	char32_t* new_ptr = new_string.ptrw();

	// Copy part of input before `char`.
	memcpy(new_ptr, old_ptr, index * sizeof(char32_t));

	int new_size = index;

	// Copy rest, skipping `chars`.
	for (++index; index < len; ++index) {
		const char32_t old_char = old_ptr[index];
		if (!_contains_char(old_char, p_chars, p_chars_len)) {
			new_ptr[new_size] = old_char;
			++new_size;
		}
	}

	new_ptr[new_size] = 0;

	// Shrink new string to fit.
	new_string.resize_uninitialized(new_size + 1);

	return new_string;
}

String String::remove_chars(const String& p_chars) const
{
	return _remove_chars_common(*this, p_chars.ptr(), p_chars.length());
}

String String::remove_chars(const char* p_chars) const
{
	return _remove_chars_common(*this, p_chars, strlen(p_chars));
}

String String::substr(int p_from, int p_chars) const
{
	if (p_chars == -1) {
		p_chars = length() - p_from;
	}

	if (is_empty() || p_from < 0 || p_from >= length() || p_chars <= 0) {
		return "";
	}

	if ((p_from + p_chars) > length()) {
		p_chars = length() - p_from;
	}

	if (p_from == 0 && p_chars >= length()) {
		return String(*this);
	}

	String s;
	s.append_utf32_unchecked(Span(ptr() + p_from, p_chars));
	return s;
}

int String::find(const String& p_str, int p_from) const
{
	const int str_len = p_str.length();
	const int len = length();

	if (p_from < 0) {
		p_from = len - str_len + p_from + 1;
	}
	if (p_from < 0 || p_from > len - str_len || p_str.is_empty()) {
		return -1; // Still out of bounds
	}

	if (p_str.length() == 1) {
		// Optimize with single-char implementation.
		return span().find(p_str[0], p_from);
	}

	return span().find_sequence(p_str.span(), p_from);
}

int String::find(const char* p_str, int p_from) const
{
	const int str_len = strlen(p_str);
	const int len = length();

	if (p_from < 0) {
		p_from = len - str_len + p_from + 1;
	}
	if (p_from < 0 || p_from > len - str_len || str_len == 0) {
		return -1; // Still out of bounds
	}

	if (str_len == 1) {
		return find_char(*p_str, p_from); // Optimize with single-char find.
	}

	return span().find_sequence(Span((const unsigned char*)p_str, str_len), p_from);
}

int String::find_char(char32_t p_char, int p_from) const
{
	if (p_from < 0) {
		p_from = length() + p_from;
	}
	if (p_from < 0 || p_from >= length()) {
		return -1;
	}
	return span().find(p_char, p_from);
}

int String::findmk(const Vector<String>& p_keys, int p_from, int* r_key) const
{
	if (p_from < 0) {
		return -1;
	}
	if (p_keys.is_empty()) {
		return -1;
	}

	// int str_len=p_str.length();
	const String* keys = &p_keys[0];
	int key_count = p_keys.size();
	int len = length();

	if (len == 0) {
		return -1; // won't find anything!
	}

	const char32_t* src = get_data();

	for (int i = p_from; i < len; i++) {
		for (int k = 0; k < key_count; k++) {
			const int str_len = keys[k].length();

			if (i + str_len > len) {
				continue; // Can't find this key here.
			}

			const char32_t* str = keys[k].get_data();
			if (are_spans_equal(src + i, str, str_len)) {
				if (r_key) {
					*r_key = k;
				}
				return i;
			}
		}
	}

	return -1;
}

int String::findn(const String& p_str, int p_from) const
{
	const int str_len = p_str.length();
	const int len = length();

	if (p_from < 0) {
		p_from = len - str_len + p_from + 1;
	}
	if (p_from < 0 || p_from > len - str_len || p_str.is_empty()) {
		return -1; // Still out of bounds
	}

	const char32_t* src = get_data();
	const char32_t* str = p_str.get_data();

	for (int i = p_from; i <= (len - str_len); i++) {
		if (strings_equal_lower(src + i, str, str_len)) {
			return i;
		}
	}

	return -1;
}

int String::findn(const char* p_str, int p_from) const
{
	const int str_len = strlen(p_str);
	const int len = length();

	if (p_from < 0) {
		p_from = len - str_len + p_from + 1;
	}
	if (p_from < 0 || p_from > len - str_len || str_len == 0) {
		return -1; // Still out of bounds
	}

	const char32_t* src = get_data();

	for (int i = p_from; i <= (len - str_len); i++) {
		if (strings_equal_lower(src + i, p_str, str_len)) {
			return i;
		}
	}

	return -1;
}

int String::rfind(const String& p_str, int p_from) const
{
	const int str_len = p_str.length();
	const int len = length();

	if (p_from < 0) {
		p_from = len - str_len + p_from + 1;
	}
	if (p_from < 0 || p_from > len - str_len || p_str.is_empty()) {
		return -1; // Still out of bounds
	}

	if (p_str.length() == 1) {
		// Optimize with single-char implementation.
		return span().rfind(p_str[0], p_from);
	}

	return span().rfind_sequence(p_str.span(), p_from);
}

int String::rfind(const char* p_str, int p_from) const
{
	const int str_len = strlen(p_str);
	const int len = length();

	if (p_from < 0) {
		p_from = len - str_len + p_from + 1;
	}
	if (p_from < 0 || p_from > len - str_len || str_len == 0) {
		return -1; // Still out of bounds
	}

	if (str_len == 1) {
		// Optimize with single-char implementation.
		return span().rfind(p_str[0], p_from);
	}

	return span().rfind_sequence(Span((const unsigned char*)p_str, str_len), p_from);
}

int String::rfind_char(char32_t p_char, int p_from) const
{
	if (p_from < 0) {
		p_from = length() + p_from;
	}
	if (p_from < 0 || p_from >= length()) {
		return -1;
	}
	return span().rfind(p_char, p_from);
}

int String::rfindn(const String& p_str, int p_from) const
{
	const int str_len = p_str.length();
	const int len = length();

	if (p_from < 0) {
		p_from = len - str_len + p_from + 1;
	}
	if (p_from < 0 || p_from > len - str_len || p_str.is_empty()) {
		return -1; // Still out of bounds
	}

	const char32_t* src = get_data();
	const char32_t* str = p_str.get_data();

	for (int i = p_from; i >= 0; i--) {
		if (strings_equal_lower(src + i, str, str_len)) {
			return i;
		}
	}

	return -1;
}

int String::rfindn(const char* p_str, int p_from) const
{
	const int str_len = strlen(p_str);
	const int len = length();

	if (p_from < 0) {
		p_from = len - str_len + p_from + 1;
	}
	if (p_from < 0 || p_from > len - str_len || str_len == 0) {
		return -1; // Still out of bounds
	}

	const char32_t* src = get_data();

	for (int i = p_from; i >= 0; i--) {
		if (strings_equal_lower(src + i, p_str, str_len)) {
			return i;
		}
	}

	return -1;
}

bool String::ends_with(const String& p_string) const
{
	const int l = p_string.length();
	if (l > length()) {
		return false;
	}
	if (l == 0) {
		return true;
	}

	return memcmp(ptr() + (length() - l), p_string.ptr(), l * sizeof(char32_t)) == 0;
}

bool String::ends_with(const char* p_string) const
{
	if (!p_string) {
		return false;
	}

	int l = strlen(p_string);
	if (l > length()) {
		return false;
	}

	if (l == 0) {
		return true;
	}

	const char32_t* s = &operator[](length() - l);

	for (int i = 0; i < l; i++) {
		if (static_cast<char32_t>(p_string[i]) != s[i]) {
			return false;
		}
	}

	return true;
}

bool String::begins_with(const String& p_string) const
{
	const int l = p_string.length();
	if (l > length()) {
		return false;
	}
	if (l == 0) {
		return true;
	}

	return memcmp(ptr(), p_string.ptr(), l * sizeof(char32_t)) == 0;
}

bool String::begins_with(const char* p_string) const
{
	if (!p_string) {
		return false;
	}

	int l = length();
	if (l == 0) {
		return *p_string == 0;
	}

	const char32_t* str = &operator[](0);
	int i = 0;

	while (*p_string && i < l) {
		if ((char32_t)*p_string != str[i]) {
			return false;
		}
		i++;
		p_string++;
	}

	return *p_string == 0;
}

bool String::is_enclosed_in(const String& p_string) const
{
	return begins_with(p_string) && ends_with(p_string);
}

bool String::is_subsequence_of(const String& p_string) const
{
	return _base_is_subsequence_of(p_string, false);
}

bool String::is_subsequence_ofn(const String& p_string) const
{
	return _base_is_subsequence_of(p_string, true);
}

bool String::is_quoted() const { return is_enclosed_in("\"") || is_enclosed_in("'"); }

bool String::is_lowercase() const
{
	for (const char32_t* str = &operator[](0); *str; str++) {
		if (is_unicode_upper_case(*str)) {
			return false;
		}
	}
	return true;
}

int String::_count(const String& p_string, int p_from, int p_to, bool p_case_insensitive) const
{
	if (p_string.is_empty()) {
		return 0;
	}
	int len = length();
	int slen = p_string.length();
	if (len < slen) {
		return 0;
	}
	String str;
	if (p_from >= 0 && p_to >= 0) {
		if (p_to == 0) {
			p_to = len;
		}
		else if (p_from >= p_to) {
			return 0;
		}
		if (p_from == 0 && p_to == len) {
			str = *this;
		}
		else {
			str = substr(p_from, p_to - p_from);
		}
	}
	else {
		return 0;
	}
	int c = 0;
	int idx = 0;
	while ((idx = p_case_insensitive ? str.findn(p_string, idx) : str.find(p_string, idx)) != -1) {
		// Skip the occurrence itself.
		idx += slen;
		++c;
	}
	return c;
}

int String::_count(const char* p_string, int p_from, int p_to, bool p_case_insensitive) const
{
	int substring_length = strlen(p_string);
	if (substring_length == 0) {
		return 0;
	}
	const int source_length = length();

	if (source_length < substring_length) {
		return 0;
	}
	String str;
	int search_limit = p_to;
	if (p_from >= 0 && p_to >= 0) {
		if (p_to == 0) {
			search_limit = source_length;
		}
		else if (p_from >= p_to) {
			return 0;
		}
		if (p_from == 0 && search_limit == source_length) {
			str = *this;
		}
		else {
			str = substr(p_from, search_limit - p_from);
		}
	}
	else {
		return 0;
	}
	int c = 0;
	int idx = 0;
	while ((idx = p_case_insensitive ? str.findn(p_string, idx) : str.find(p_string, idx)) != -1) {
		// Skip the occurrence itself.
		idx += substring_length;
		++c;
	}
	return c;
}

int String::count(const String& p_string, int p_from, int p_to) const
{
	return _count(p_string, p_from, p_to, false);
}

int String::count(const char* p_string, int p_from, int p_to) const
{
	return _count(p_string, p_from, p_to, false);
}

int String::countn(const String& p_string, int p_from, int p_to) const
{
	return _count(p_string, p_from, p_to, true);
}

int String::countn(const char* p_string, int p_from, int p_to) const
{
	return _count(p_string, p_from, p_to, true);
}

bool String::_base_is_subsequence_of(const String& p_string, bool p_case_insensitive) const
{
	int len = length();
	if (len == 0) {
		// Technically an empty string is subsequence of any string
		return true;
	}

	if (len > p_string.length()) {
		return false;
	}

	const char32_t* src = &operator[](0);
	const char32_t* tgt = &p_string[0];

	for (; *src && *tgt; tgt++) {
		bool match = false;
		if (p_case_insensitive) {
			char32_t srcc = _find_lower(*src);
			char32_t tgtc = _find_lower(*tgt);
			match = srcc == tgtc;
		}
		else {
			match = *src == *tgt;
		}
		if (match) {
			src++;
			if (!*src) {
				return true;
			}
		}
	}

	return false;
}

Vector<String> String::bigrams() const
{
	int n_pairs = length() - 1;
	Vector<String> b;
	if (n_pairs <= 0) {
		return b;
	}
	b.resize_initialized(n_pairs);
	String* b_ptrw = b.ptrw();
	for (int i = 0; i < n_pairs; i++) {
		b_ptrw[i] = substr(i, 2);
	}
	return b;
}

// Similarity according to Sorensen-Dice coefficient
float String::similarity(const String& p_string) const
{
	if (operator==(p_string)) {
		// Equal strings are totally similar
		return 1.0f;
	}
	if (length() < 2 || p_string.length() < 2) {
		// No way to calculate similarity without a single bigram
		return 0.0f;
	}

	const int src_size = length() - 1;
	const int tgt_size = p_string.length() - 1;

	const int sum = src_size + tgt_size;
	int inter = 0;
	for (int i = 0; i < src_size; i++) {
		const char32_t i0 = get(i);
		const char32_t i1 = get(i + 1);

		for (int j = 0; j < tgt_size; j++) {
			if (i0 == p_string.get(j) && i1 == p_string.get(j + 1)) {
				inter++;
				break;
			}
		}
	}

	return (2.0f * inter) / sum;
}

static bool _wildcard_match(
	const char32_t* p_pattern, const char32_t* p_string, bool p_case_sensitive)
{
	switch (*p_pattern) {
	case '\0':
		return !*p_string;
	case '*':
		return _wildcard_match(p_pattern + 1, p_string, p_case_sensitive) ||
			   (*p_string && _wildcard_match(p_pattern, p_string + 1, p_case_sensitive));
	case '?':
		return *p_string && (*p_string != '.') &&
			   _wildcard_match(p_pattern + 1, p_string + 1, p_case_sensitive);
	default:

		return (p_case_sensitive ? (*p_string == *p_pattern)
								 : (_find_upper(*p_string) == _find_upper(*p_pattern))) &&
			   _wildcard_match(p_pattern + 1, p_string + 1, p_case_sensitive);
	}
}

bool String::match(const String& p_wildcard) const
{
	if (!p_wildcard.length() || !length()) {
		return false;
	}

	return _wildcard_match(p_wildcard.get_data(), get_data(), true);
}

bool String::matchn(const String& p_wildcard) const
{
	if (!p_wildcard.length() || !length()) {
		return false;
	}
	return _wildcard_match(p_wildcard.get_data(), get_data(), false);
}

static String _replace_common(
	const String& p_this, const String& p_key, const String& p_with, bool p_case_insensitive)
{
	if (p_key.is_empty() || p_this.is_empty()) {
		return p_this;
	}

	const size_t key_length = p_key.length();

	int search_from = 0;
	int result = 0;

	LocalVector<int> found;

	while ((result = (p_case_insensitive ? p_this.findn(p_key, search_from)
										 : p_this.find(p_key, search_from))) >= 0) {
		found.push_back(result);
		ERR_FAIL_COND_V_MSG((result + key_length) > INT32_MAX, p_this, "Key length too long");
		search_from = result + key_length;
	}

	if (found.is_empty()) {
		return p_this;
	}

	String new_string;

	const int with_length = p_with.length();
	const int old_length = p_this.length();

	new_string.resize_uninitialized(
		old_length + int(found.size()) * (with_length - key_length) + 1);

	char32_t* new_ptrw = new_string.ptrw();
	const char32_t* old_ptr = p_this.ptr();
	const char32_t* with_ptr = p_with.ptr();

	int last_pos = 0;

	for (const int& pos : found) {
		if (last_pos != pos) {
			memcpy(new_ptrw, old_ptr + last_pos, (pos - last_pos) * sizeof(char32_t));
			new_ptrw += (pos - last_pos);
		}
		if (with_length) {
			memcpy(new_ptrw, with_ptr, with_length * sizeof(char32_t));
			new_ptrw += with_length;
		}
		last_pos = pos + key_length;
	}

	if (last_pos != old_length) {
		memcpy(new_ptrw, old_ptr + last_pos, (old_length - last_pos) * sizeof(char32_t));
		new_ptrw += old_length - last_pos;
	}

	*new_ptrw = 0;

	return new_string;
}

static String _replace_common(
	const String& p_this, const char* p_key, const char* p_with, bool p_case_insensitive)
{
	size_t key_length = strlen(p_key);

	if (key_length == 0 || p_this.is_empty()) {
		return p_this;
	}

	int search_from = 0;
	int result = 0;

	LocalVector<int> found;

	while ((result = (p_case_insensitive ? p_this.findn(p_key, search_from)
										 : p_this.find(p_key, search_from))) >= 0) {
		found.push_back(result);
		ERR_FAIL_COND_V_MSG((result + key_length) > INT32_MAX, p_this, "Key length too long");
		search_from = result + key_length;
	}

	if (found.is_empty()) {
		return p_this;
	}

	String new_string;

	// Create string to speed up copying as we can't do `memcopy` between `char32_t` and `char`.
	const String with_string(p_with);
	const int with_length = with_string.length();
	const int old_length = p_this.length();

	new_string.resize_uninitialized(
		old_length + int(found.size()) * (with_length - key_length) + 1);

	char32_t* new_ptrw = new_string.ptrw();
	const char32_t* old_ptr = p_this.ptr();
	const char32_t* with_ptr = with_string.ptr();

	int last_pos = 0;

	for (const int& pos : found) {
		if (last_pos != pos) {
			memcpy(new_ptrw, old_ptr + last_pos, (pos - last_pos) * sizeof(char32_t));
			new_ptrw += (pos - last_pos);
		}
		if (with_length) {
			memcpy(new_ptrw, with_ptr, with_length * sizeof(char32_t));
			new_ptrw += with_length;
		}
		last_pos = pos + key_length;
	}

	if (last_pos != old_length) {
		memcpy(new_ptrw, old_ptr + last_pos, (old_length - last_pos) * sizeof(char32_t));
		new_ptrw += old_length - last_pos;
	}

	*new_ptrw = 0;

	return new_string;
}

String String::replace(const String& p_key, const String& p_with) const
{
	return _replace_common(*this, p_key, p_with, false);
}

String String::replace(const char* p_key, const char* p_with) const
{
	return _replace_common(*this, p_key, p_with, false);
}

String String::replace_first(const String& p_key, const String& p_with) const
{
	int pos = find(p_key);
	if (pos >= 0) {
		const int old_length = length();
		const int key_length = p_key.length();
		const int with_length = p_with.length();

		String new_string;
		new_string.resize_uninitialized(old_length + (with_length - key_length) + 1);

		char32_t* new_ptrw = new_string.ptrw();
		const char32_t* old_ptr = ptr();
		const char32_t* with_ptr = p_with.ptr();

		if (pos > 0) {
			memcpy(new_ptrw, old_ptr, pos * sizeof(char32_t));
			new_ptrw += pos;
		}

		if (with_length) {
			memcpy(new_ptrw, with_ptr, with_length * sizeof(char32_t));
			new_ptrw += with_length;
		}
		pos += key_length;

		if (pos != old_length) {
			memcpy(new_ptrw, old_ptr + pos, (old_length - pos) * sizeof(char32_t));
			new_ptrw += (old_length - pos);
		}

		*new_ptrw = 0;

		return new_string;
	}

	return *this;
}

String String::replace_first(const char* p_key, const char* p_with) const
{
	int pos = find(p_key);
	if (pos >= 0) {
		const int old_length = length();
		const int key_length = strlen(p_key);
		const int with_length = strlen(p_with);

		String new_string;
		new_string.resize_uninitialized(old_length + (with_length - key_length) + 1);

		char32_t* new_ptrw = new_string.ptrw();
		const char32_t* old_ptr = ptr();

		if (pos > 0) {
			memcpy(new_ptrw, old_ptr, pos * sizeof(char32_t));
			new_ptrw += pos;
		}

		for (int i = 0; i < with_length; ++i) {
			*new_ptrw++ = p_with[i];
		}
		pos += key_length;

		if (pos != old_length) {
			memcpy(new_ptrw, old_ptr + pos, (old_length - pos) * sizeof(char32_t));
			new_ptrw += (old_length - pos);
		}

		*new_ptrw = 0;

		return new_string;
	}

	return *this;
}

String String::replace_char(char32_t p_key, char32_t p_with) const
{
	ERR_FAIL_COND_V_MSG(p_with == 0, *this, "`with` must not be the NUL character.");

	if (p_key == 0) {
		return *this;
	}

	int len = length();
	if (len == 0) {
		return *this;
	}

	int index = 0;
	const char32_t* old_ptr = ptr();
	for (; index < len; ++index) {
		if (old_ptr[index] == p_key) {
			break;
		}
	}

	// If no occurrence of `key` was found, return this.
	if (index == len) {
		return *this;
	}

	// If we found at least one occurrence of `key`, create new string.
	String new_string;
	new_string.resize_uninitialized(len + 1);
	char32_t* new_ptr = new_string.ptrw();

	// Copy part of input before `key`.
	memcpy(new_ptr, old_ptr, index * sizeof(char32_t));

	new_ptr[index] = p_with;

	// Copy or replace rest of input.
	for (++index; index < len; ++index) {
		if (old_ptr[index] == p_key) {
			new_ptr[index] = p_with;
		}
		else {
			new_ptr[index] = old_ptr[index];
		}
	}

	new_ptr[index] = _null;

	return new_string;
}

template <class T>
static String _replace_chars_common(
	const String& p_this, const T* p_keys, int p_keys_len, char32_t p_with)
{
	ERR_FAIL_COND_V_MSG(p_with == 0, p_this, "`with` must not be the NUL character.");

	// Delegate if p_keys is a single element.
	if (p_keys_len == 1) {
		return p_this.replace_char(*p_keys, p_with);
	}
	else if (p_keys_len == 0) {
		return p_this;
	}

	int len = p_this.length();
	if (len == 0) {
		return p_this;
	}

	int index = 0;
	const char32_t* old_ptr = p_this.ptr();
	for (; index < len; ++index) {
		if (_contains_char(old_ptr[index], p_keys, p_keys_len)) {
			break;
		}
	}

	// If no occurrence of `keys` was found, return this.
	if (index == len) {
		return p_this;
	}

	// If we found at least one occurrence of `keys`, create new string.
	String new_string;
	new_string.resize_uninitialized(len + 1);
	char32_t* new_ptr = new_string.ptrw();

	// Copy part of input before `key`.
	memcpy(new_ptr, old_ptr, index * sizeof(char32_t));

	new_ptr[index] = p_with;

	// Copy or replace rest of input.
	for (++index; index < len; ++index) {
		const char32_t old_char = old_ptr[index];
		if (_contains_char(old_char, p_keys, p_keys_len)) {
			new_ptr[index] = p_with;
		}
		else {
			new_ptr[index] = old_char;
		}
	}

	new_ptr[index] = 0;

	return new_string;
}

String String::replace_chars(const String& p_keys, char32_t p_with) const
{
	return _replace_chars_common(*this, p_keys.ptr(), p_keys.length(), p_with);
}

String String::replace_chars(const char* p_keys, char32_t p_with) const
{
	return _replace_chars_common(*this, p_keys, strlen(p_keys), p_with);
}

String String::replacen(const String& p_key, const String& p_with) const
{
	return _replace_common(*this, p_key, p_with, true);
}

String String::replacen(const char* p_key, const char* p_with) const
{
	return _replace_common(*this, p_key, p_with, true);
}

String String::repeat(int p_count) const
{
	ERR_FAIL_COND_V_MSG(p_count < 0, "", "Parameter count should be a positive number.");

	if (p_count == 0) {
		return "";
	}

	if (p_count == 1) {
		return *this;
	}

	int len = length();
	String new_string = *this;
	new_string.resize_uninitialized(p_count * len + 1);

	char32_t* dst = new_string.ptrw();
	int offset = 1;
	int stride = 1;
	while (offset < p_count) {
		memcpy(dst + offset * len, dst, stride * len * sizeof(char32_t));
		offset += stride;
		stride = MIN(stride * 2, p_count - offset);
	}
	dst[p_count * len] = _null;
	return new_string;
}

String String::reverse() const
{
	int len = length();
	if (len <= 1) {
		return *this;
	}
	String new_string;
	new_string.resize_uninitialized(len + 1);

	const char32_t* src = ptr();
	char32_t* dst = new_string.ptrw();
	for (int i = 0; i < len; i++) {
		dst[i] = src[len - i - 1];
	}
	dst[len] = _null;
	return new_string;
}

String String::left(int p_len) const
{
	if (p_len < 0) {
		p_len = length() + p_len;
	}

	if (p_len <= 0) {
		return "";
	}

	if (p_len >= length()) {
		return *this;
	}

	String s;
	s.append_utf32_unchecked(Span(ptr(), p_len));
	return s;
}

String String::right(int p_len) const
{
	if (p_len < 0) {
		p_len = length() + p_len;
	}

	if (p_len <= 0) {
		return "";
	}

	if (p_len >= length()) {
		return *this;
	}

	String s;
	s.append_utf32_unchecked(Span(ptr() + length() - p_len, p_len));
	return s;
}

char32_t String::unicode_at(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, length(), 0);
	return operator[](p_idx);
}

String String::indent(const String& p_prefix) const
{
	String new_string;
	int line_start = 0;

	for (int i = 0; i < length(); i++) {
		const char32_t c = operator[](i);
		if (c == '\n') {
			if (i == line_start) {
				new_string += c; // Leave empty lines empty.
			}
			else {
				new_string += p_prefix + substr(line_start, i - line_start + 1);
			}
			line_start = i + 1;
		}
	}
	if (line_start != length()) {
		new_string += p_prefix + substr(line_start);
	}
	return new_string;
}

String String::dedent() const
{
	String new_string;
	String indent;
	bool has_indent = false;
	bool has_text = false;
	int line_start = 0;
	int indent_stop = -1;

	for (int i = 0; i < length(); i++) {
		char32_t c = operator[](i);
		if (c == '\n') {
			if (has_text) {
				new_string += substr(indent_stop, i - indent_stop);
			}
			new_string += "\n";
			has_text = false;
			line_start = i + 1;
			indent_stop = -1;
		}
		else if (!has_text) {
			if (c > 32) {
				has_text = true;
				if (!has_indent) {
					has_indent = true;
					indent = substr(line_start, i - line_start);
					indent_stop = i;
				}
			}
			if (has_indent && indent_stop < 0) {
				int j = i - line_start;
				if (j >= indent.length() || c != indent[j]) {
					indent_stop = i;
				}
			}
		}
	}

	if (has_text) {
		new_string += substr(indent_stop, length() - indent_stop);
	}

	return new_string;
}

String String::strip_edges(bool p_left, bool p_right) const
{
	int len = length();
	int beg = 0, end = len;

	if (p_left) {
		for (int i = 0; i < len; i++) {
			if (operator[](i) <= 32) {
				beg++;
			}
			else {
				break;
			}
		}
	}

	if (p_right) {
		for (int i = len - 1; i >= 0; i--) {
			if (operator[](i) <= 32) {
				end--;
			}
			else {
				break;
			}
		}
	}

	if (beg == 0 && end == len) {
		return *this;
	}

	return substr(beg, end - beg);
}

String String::strip_escapes() const
{
	String new_string;
	for (int i = 0; i < length(); i++) {
		// Escape characters on first page of the ASCII table, before 32 (Space).
		if (operator[](i) < 32) {
			continue;
		}
		new_string += operator[](i);
	}

	return new_string;
}

String String::lstrip(const String& p_chars) const
{
	int len = length();
	int beg;

	for (beg = 0; beg < len; beg++) {
		if (p_chars.find_char(get(beg)) == -1) {
			break;
		}
	}

	if (beg == 0) {
		return *this;
	}

	return substr(beg, len - beg);
}

String String::rstrip(const String& p_chars) const
{
	int len = length();
	int end;

	for (end = len - 1; end >= 0; end--) {
		if (p_chars.find_char(get(end)) == -1) {
			break;
		}
	}

	if (end == len - 1) {
		return *this;
	}

	return substr(0, end + 1);
}

bool String::is_network_share_path() const { return begins_with("//") || begins_with("\\\\"); }

String String::simplify_path() const
{
	String s = *this;
	String drive;

	// Check if we have a special path (like res://) or a protocol identifier.
	int p = s.find("://");
	bool found = false;
	if (p > 0) {
		bool only_chars = true;
		for (int i = 0; i < p; i++) {
			if (!is_ascii_alphanumeric_char(s[i])) {
				only_chars = false;
				break;
			}
		}
		if (only_chars) {
			found = true;
			drive = s.substr(0, p + 3);
			s = s.substr(p + 3);
		}
	}
	if (!found) {
		if (is_network_share_path()) {
			// Network path, beginning with // or \\.
			drive = s.substr(0, 2);
			s = s.substr(2);
		}
		else if (s.begins_with("/") || s.begins_with("\\")) {
			// Absolute path.
			drive = s.substr(0, 1);
			s = s.substr(1);
		}
		else {
			// Windows-style drive path, like C:/ or C:\.
			p = s.find(":/");
			if (p == -1) {
				p = s.find(":\\");
			}
			if (p != -1 && p < s.find_char('/')) {
				drive = s.substr(0, p + 2);
				s = s.substr(p + 2);
			}
		}
	}

	s = s.replace_char('\\', '/');
	while (true) { // in case of using 2 or more slash
		String compare = s.replace("//", "/");
		if (s == compare) {
			break;
		}
		else {
			s = compare;
		}
	}
	Vector<String> dirs = s.split("/", false);
	bool absolute_path = is_absolute_path();

	absolute_path =
		absolute_path &&
		!begins_with("res://"); // FIXME: Some code (GLTF importer) rely on accessing files up from
								// `res://`, this probably should be disabled in the future.

	for (int i = 0; i < dirs.size(); i++) {
		String d = dirs[i];
		if (d == ".") {
			dirs.remove_at(i);
			i--;
		}
		else if (d == "..") {
			if (i != 0 && dirs[i - 1] != "..") {
				dirs.remove_at(i);
				dirs.remove_at(i - 1);
				i -= 2;
			}
			else if (absolute_path && i == 0) {
				dirs.remove_at(i);
				i--;
			}
		}
	}

	s = "";

	for (int i = 0; i < dirs.size(); i++) {
		if (i > 0) {
			s += "/";
		}
		s += dirs[i];
	}

	return drive + s;
}

static int _humanize_digits(int p_num)
{
	if (p_num < 100) {
		return 2;
	}
	else if (p_num < 1024) {
		return 1;
	}
	else {
		return 0;
	}
}

String String::humanize_size(uint64_t p_size)
{
	int magnitude = 0;
	uint64_t _div = 1;
	while (p_size > _div * 1024 && magnitude < 6) {
		_div *= 1024;
		magnitude++;
	}

	if (magnitude == 0) {
		return String::num_uint64(p_size) + " " + RTR("B");
	}
	else {
		String suffix;
		switch (magnitude) {
		case 1:
			suffix = RTR("KiB");
			break;
		case 2:
			suffix = RTR("MiB");
			break;
		case 3:
			suffix = RTR("GiB");
			break;
		case 4:
			suffix = RTR("TiB");
			break;
		case 5:
			suffix = RTR("PiB");
			break;
		case 6:
			suffix = RTR("EiB");
			break;
		}

		const double divisor = _div;
		const int digits = _humanize_digits(p_size / _div);
		return String::num(p_size / divisor).pad_decimals(digits) + " " + suffix;
	}
}

bool String::is_absolute_path() const
{
	if (length() > 1) {
		return (operator[](0) == '/' || operator[](0) == '\\' || find(":/") != -1 ||
				find(":\\") != -1);
	}
	else if ((length()) == 1) {
		return (operator[](0) == '/' || operator[](0) == '\\');
	}
	else {
		return false;
	}
}

String String::validate_ascii_identifier() const
{
	if (is_empty()) {
		return "_"; // Empty string is not a valid identifier.
	}

	String result;
	if (is_digit(operator[](0))) {
		result = "_" + *this;
	}
	else {
		result = *this;
	}

	int len = result.length();
	char32_t* buffer = result.ptrw();
	for (int i = 0; i < len; i++) {
		if (!is_ascii_identifier_char(buffer[i])) {
			buffer[i] = '_';
		}
	}

	return result;
}

String String::validate_unicode_identifier() const
{
	if (is_empty()) {
		return "_"; // Empty string is not a valid identifier.
	}

	String result;
	if (is_unicode_identifier_start(operator[](0))) {
		result = *this;
	}
	else {
		result = "_" + *this;
	}

	int len = result.length();
	char32_t* buffer = result.ptrw();
	for (int i = 0; i < len; i++) {
		if (!is_unicode_identifier_continue(buffer[i])) {
			buffer[i] = '_';
		}
	}

	return result;
}

bool String::is_valid_ascii_identifier() const
{
	int len = length();

	if (len == 0) {
		return false;
	}

	if (is_digit(operator[](0))) {
		return false;
	}

	const char32_t* str = &operator[](0);

	for (int i = 0; i < len; i++) {
		if (!is_ascii_identifier_char(str[i])) {
			return false;
		}
	}

	return true;
}

bool String::is_valid_unicode_identifier() const
{
	const char32_t* str = ptr();
	int len = length();

	if (len == 0) {
		return false; // Empty string.
	}

	if (!is_unicode_identifier_start(str[0])) {
		return false;
	}

	for (int i = 1; i < len; i++) {
		if (!is_unicode_identifier_continue(str[i])) {
			return false;
		}
	}
	return true;
}

bool String::is_valid_string() const
{
	int l = length();
	const char32_t* src = get_data();
	bool valid = true;
	for (int i = 0; i < l; i++) {
		valid = valid && (src[i] < 0xd800 || (src[i] > 0xdfff && src[i] <= 0x10ffff));
	}
	return valid;
}

String String::uri_encode() const
{
	const CharString temp = utf8();
	String res;

	for (int i = 0; i < temp.length(); ++i) {
		uint8_t ord = uint8_t(temp[i]);
		if (ord == '.' || ord == '-' || ord == '~' || is_ascii_identifier_char(ord)) {
			res += ord;
		}
		else {
			char p[4] = {'%', 0, 0, 0};
			p[1] = hex_char_table_upper[ord >> 4];
			p[2] = hex_char_table_upper[ord & 0xF];
			res += p;
		}
	}
	return res;
}

String String::uri_decode() const
{
	CharString src = utf8();
	CharString res;
	for (int i = 0; i < src.length(); ++i) {
		if (src[i] == '%' && i + 2 < src.length()) {
			char ord1 = src[i + 1];
			if (is_digit(ord1) || is_ascii_upper_case(ord1)) {
				char ord2 = src[i + 2];
				if (is_digit(ord2) || is_ascii_upper_case(ord2)) {
					char bytes[3] = {(char)ord1, (char)ord2, 0};
					res += (char)strtol(bytes, nullptr, 16);
					i += 2;
				}
			}
			else {
				res += src[i];
			}
		}
		else if (src[i] == '+') {
			res += ' ';
		}
		else {
			res += src[i];
		}
	}
	return String::utf8(res);
}

String String::uri_file_decode() const
{
	CharString src = utf8();
	CharString res;
	for (int i = 0; i < src.length(); ++i) {
		if (src[i] == '%' && i + 2 < src.length()) {
			char ord1 = src[i + 1];
			if (is_digit(ord1) || is_ascii_upper_case(ord1)) {
				char ord2 = src[i + 2];
				if (is_digit(ord2) || is_ascii_upper_case(ord2)) {
					char bytes[3] = {(char)ord1, (char)ord2, 0};
					res += (char)strtol(bytes, nullptr, 16);
					i += 2;
				}
			}
			else {
				res += src[i];
			}
		}
		else {
			res += src[i];
		}
	}
	return String::utf8(res);
}

String String::c_unescape() const
{
	String escaped = *this;
	escaped = escaped.replace("\\a", "\a");
	escaped = escaped.replace("\\b", "\b");
	escaped = escaped.replace("\\f", "\f");
	escaped = escaped.replace("\\n", "\n");
	escaped = escaped.replace("\\r", "\r");
	escaped = escaped.replace("\\t", "\t");
	escaped = escaped.replace("\\v", "\v");
	escaped = escaped.replace("\\'", "\'");
	escaped = escaped.replace("\\\"", "\"");
	escaped = escaped.replace("\\\\", "\\");

	return escaped;
}

String String::c_escape() const
{
	String escaped = *this;
	escaped = escaped.replace("\\", "\\\\");
	escaped = escaped.replace("\a", "\\a");
	escaped = escaped.replace("\b", "\\b");
	escaped = escaped.replace("\f", "\\f");
	escaped = escaped.replace("\n", "\\n");
	escaped = escaped.replace("\r", "\\r");
	escaped = escaped.replace("\t", "\\t");
	escaped = escaped.replace("\v", "\\v");
	escaped = escaped.replace("\'", "\\'");
	escaped = escaped.replace("\"", "\\\"");

	return escaped;
}

String String::c_escape_multiline() const
{
	String escaped = *this;
	escaped = escaped.replace("\\", "\\\\");
	escaped = escaped.replace("\"", "\\\"");

	return escaped;
}

String String::json_escape() const
{
	String escaped = *this;
	escaped = escaped.replace("\\", "\\\\");
	escaped = escaped.replace("\b", "\\b");
	escaped = escaped.replace("\f", "\\f");
	escaped = escaped.replace("\n", "\\n");
	escaped = escaped.replace("\r", "\\r");
	escaped = escaped.replace("\t", "\\t");
	escaped = escaped.replace("\v", "\\v");
	escaped = escaped.replace("\"", "\\\"");

	return escaped;
}

String String::xml_escape(bool p_escape_quotes) const
{
	String str = *this;
	str = str.replace("&", "&amp;");
	str = str.replace("<", "&lt;");
	str = str.replace(">", "&gt;");
	if (p_escape_quotes) {
		str = str.replace("'", "&apos;");
		str = str.replace("\"", "&quot;");
	}
	/*
for (int i=1;i<32;i++) {
	char chr[2]={i,0};
	str=str.replace(chr,"&#"+String::num(i)+";");
}*/
	return str;
}

static _FORCE_INLINE_ int _xml_unescape(const char32_t* p_src, int p_src_len, char32_t* p_dst)
{
	int len = 0;
	while (p_src_len) {
		if (*p_src == '&') {
			int eat = 0;

			if (p_src_len >= 4 && p_src[1] == '#') {
				char32_t c = 0;
				bool overflow = false;
				if (p_src[2] == 'x') {
					// Hex entity &#x<num>;
					for (int i = 3; i < p_src_len; i++) {
						eat = i + 1;
						char32_t ct = p_src[i];
						if (ct == ';') {
							break;
						}
						else if (is_digit(ct)) {
							ct = ct - '0';
						}
						else if (ct >= 'a' && ct <= 'f') {
							ct = (ct - 'a') + 10;
						}
						else if (ct >= 'A' && ct <= 'F') {
							ct = (ct - 'A') + 10;
						}
						else {
							break;
						}
						if (c > (UINT32_MAX >> 4)) {
							overflow = true;
							break;
						}
						c <<= 4;
						c |= ct;
					}
				}
				else {
					// Decimal entity &#<num>;
					for (int i = 2; i < p_src_len; i++) {
						eat = i + 1;
						char32_t ct = p_src[i];
						if (ct == ';' || !is_digit(ct)) {
							break;
						}
					}
					if (p_src[eat - 1] == ';') {
						int64_t val = String::to_int(p_src + 2, eat - 3);
						if (val > 0 && val <= UINT32_MAX) {
							c = (char32_t)val;
						}
						else {
							overflow = true;
						}
					}
				}

				// Value must be non-zero, in the range of char32_t,
				// actually end with ';'. If invalid, leave the entity as-is
				if (c == '\0' || overflow || p_src[eat - 1] != ';') {
					eat = 1;
					c = *p_src;
				}
				if (p_dst) {
					*p_dst = c;
				}

			}
			else if (p_src_len >= 4 && p_src[1] == 'g' && p_src[2] == 't' && p_src[3] == ';') {
				if (p_dst) {
					*p_dst = '>';
				}
				eat = 4;
			}
			else if (p_src_len >= 4 && p_src[1] == 'l' && p_src[2] == 't' && p_src[3] == ';') {
				if (p_dst) {
					*p_dst = '<';
				}
				eat = 4;
			}
			else if (p_src_len >= 5 && p_src[1] == 'a' && p_src[2] == 'm' && p_src[3] == 'p' &&
					   p_src[4] == ';') {
				if (p_dst) {
					*p_dst = '&';
				}
				eat = 5;
			}
			else if (p_src_len >= 6 && p_src[1] == 'q' && p_src[2] == 'u' && p_src[3] == 'o' &&
					   p_src[4] == 't' && p_src[5] == ';') {
				if (p_dst) {
					*p_dst = '"';
				}
				eat = 6;
			}
			else if (p_src_len >= 6 && p_src[1] == 'a' && p_src[2] == 'p' && p_src[3] == 'o' &&
					   p_src[4] == 's' && p_src[5] == ';') {
				if (p_dst) {
					*p_dst = '\'';
				}
				eat = 6;
			}
			else {
				if (p_dst) {
					*p_dst = *p_src;
				}
				eat = 1;
			}

			if (p_dst) {
				p_dst++;
			}

			len++;
			p_src += eat;
			p_src_len -= eat;
		}
		else {
			if (p_dst) {
				*p_dst = *p_src;
				p_dst++;
			}
			len++;
			p_src++;
			p_src_len--;
		}
	}

	return len;
}

String String::xml_unescape() const
{
	String str;
	int l = length();
	int len = _xml_unescape(get_data(), l, nullptr);
	if (len == 0) {
		return String();
	}
	str.resize_uninitialized(len + 1);
	char32_t* str_ptrw = str.ptrw();
	_xml_unescape(get_data(), l, str_ptrw);
	str_ptrw[len] = 0;
	return str;
}

String String::pad_decimals(int p_digits) const
{
	String s = *this;
	int c = s.find_char('.');

	if (c == -1) {
		if (p_digits <= 0) {
			return s;
		}
		s += ".";
		c = s.length() - 1;
	}
	else {
		if (p_digits <= 0) {
			return s.substr(0, c);
		}
	}

	if (s.length() - (c + 1) > p_digits) {
		return s.substr(0, c + p_digits + 1);
	}
	else {
		int zeros_to_add = p_digits - s.length() + (c + 1);
		return s + String("0").repeat(zeros_to_add);
	}
}

String String::pad_zeros(int p_digits) const
{
	String s = *this;
	int end = s.find_char('.');

	if (end == -1) {
		end = s.length();
	}

	if (end == 0) {
		return s;
	}

	int begin = 0;

	while (begin < end && !is_digit(s[begin])) {
		begin++;
	}

	int zeros_to_add = p_digits - (end - begin);

	if (zeros_to_add <= 0) {
		return s;
	}
	else {
		return s.insert(begin, String("0").repeat(zeros_to_add));
	}
}

String String::trim_prefix(const String& p_prefix) const
{
	String s = *this;
	if (s.begins_with(p_prefix)) {
		return s.substr(p_prefix.length());
	}
	return s;
}

String String::trim_prefix(const char* p_prefix) const
{
	String s = *this;
	if (s.begins_with(p_prefix)) {
		int prefix_length = strlen(p_prefix);
		return s.substr(prefix_length);
	}
	return s;
}

String String::trim_suffix(const String& p_suffix) const
{
	String s = *this;
	if (s.ends_with(p_suffix)) {
		return s.substr(0, s.length() - p_suffix.length());
	}
	return s;
}

String String::trim_suffix(const char* p_suffix) const
{
	String s = *this;
	if (s.ends_with(p_suffix)) {
		return s.substr(0, s.length() - strlen(p_suffix));
	}
	return s;
}

bool String::is_valid_int() const
{
	int len = length();

	if (len == 0) {
		return false;
	}

	int from = 0;
	if (len != 1 && (operator[](0) == '+' || operator[](0) == '-')) {
		from++;
	}

	for (int i = from; i < len; i++) {
		if (!is_digit(operator[](i))) {
			return false; // no start with number plz
		}
	}

	return true;
}

bool String::is_valid_hex_number(bool p_with_prefix) const
{
	int len = length();

	if (len == 0) {
		return false;
	}

	int from = 0;
	if (len != 1 && (operator[](0) == '+' || operator[](0) == '-')) {
		from++;
	}

	if (p_with_prefix) {
		if (len < 3) {
			return false;
		}
		if (operator[](from) != '0' || operator[](from + 1) != 'x') {
			return false;
		}
		from += 2;
	}

	if (from == len) {
		return false;
	}

	for (int i = from; i < len; i++) {
		char32_t c = operator[](i);
		if (is_hex_digit(c)) {
			continue;
		}
		return false;
	}

	return true;
}

bool String::is_valid_float() const
{
	int len = length();

	if (len == 0) {
		return false;
	}

	int from = 0;
	if (operator[](0) == '+' || operator[](0) == '-') {
		from++;
	}

	bool exponent_found = false;
	bool period_found = false;
	bool sign_found = false;
	bool exponent_values_found = false;
	bool numbers_found = false;

	for (int i = from; i < len; i++) {
		const char32_t c = operator[](i);
		if (is_digit(c)) {
			if (exponent_found) {
				exponent_values_found = true;
			}
			else {
				numbers_found = true;
			}
		}
		else if (numbers_found && !exponent_found && (c == 'e' || c == 'E')) {
			exponent_found = true;
		}
		else if (!period_found && !exponent_found && c == '.') {
			period_found = true;
		}
		else if ((c == '-' || c == '+') && exponent_found && !exponent_values_found &&
				   !sign_found) {
			sign_found = true;
		}
		else {
			return false; // no start with number plz
		}
	}

	return numbers_found;
}

String String::path_to_file(const String& p_path) const
{
	// Don't get base dir for src, this is expected to be a dir already.
	String src = replace_char('\\', '/');
	String dst = p_path.replace_char('\\', '/').get_base_dir();
	String rel = src.path_to(dst);
	if (rel == dst) { // failed
		return p_path;
	}
	else {
		return rel + p_path.get_file();
	}
}

String String::path_to(const String& p_path) const
{
	String src = replace_char('\\', '/');
	String dst = p_path.replace_char('\\', '/');
	if (!src.ends_with("/")) {
		src += "/";
	}
	if (!dst.ends_with("/")) {
		dst += "/";
	}

	if (src.begins_with("res://") && dst.begins_with("res://")) {
		src = src.replace("res://", "/");
		dst = dst.replace("res://", "/");

	}
	else if (src.begins_with("user://") && dst.begins_with("user://")) {
		src = src.replace("user://", "/");
		dst = dst.replace("user://", "/");

	}
	else if (src.begins_with("/") && dst.begins_with("/")) {
		// nothing
	}
	else {
		// dos style
		String src_begin = src.get_slicec('/', 0);
		String dst_begin = dst.get_slicec('/', 0);

		if (src_begin != dst_begin) {
			return p_path; // impossible to do this
		}

		src = src.substr(src_begin.length());
		dst = dst.substr(dst_begin.length());
	}

	// remove leading and trailing slash and split
	Vector<String> src_dirs = src.substr(1, src.length() - 2).split("/");
	Vector<String> dst_dirs = dst.substr(1, dst.length() - 2).split("/");

	// find common parent
	int common_parent = 0;

	while (true) {
		if (src_dirs.size() == common_parent) {
			break;
		}
		if (dst_dirs.size() == common_parent) {
			break;
		}
		if (src_dirs[common_parent] != dst_dirs[common_parent]) {
			break;
		}
		common_parent++;
	}

	common_parent--;

	int dirs_to_backtrack = (src_dirs.size() - 1) - common_parent;
	String dir = String("../").repeat(dirs_to_backtrack);

	for (int i = common_parent + 1; i < dst_dirs.size(); i++) {
		dir += dst_dirs[i] + "/";
	}

	if (dir.length() == 0) {
		dir = "./";
	}
	return dir;
}

bool String::is_valid_html_color() const { return Color::html_is_valid(*this); }

// Changes made to the set of invalid filename characters must also be reflected in the String
// documentation for is_valid_filename.
static const char* invalid_filename_characters[] = {
	":", "/", "\\", "?", "*", "\"", "|", "%", "<", ">"};

bool String::is_valid_filename() const
{
	String stripped = strip_edges();
	if (*this != stripped) {
		return false;
	}

	if (stripped.is_empty()) {
		return false;
	}

	for (const char* ch : invalid_filename_characters) {
		if (contains(ch)) {
			return false;
		}
	}
	return true;
}

String String::validate_filename() const
{
	String name = strip_edges();
	for (const char* ch : invalid_filename_characters) {
		name = name.replace(ch, "_");
	}
	return name;
}

bool String::is_valid_ip_address() const { return IPAddress::is_valid_ip_address(*this); }

bool String::is_resource_file() const { return begins_with("res://") && find("::") == -1; }

bool String::is_relative_path() const { return !is_absolute_path(); }

String String::get_base_dir() const
{
	int end = 0;

	// URL scheme style base.
	int basepos = find("://");
	if (basepos != -1) {
		end = basepos + 3;
	}

	// Windows top level directory base.
	if (end == 0) {
		basepos = find(":/");
		if (basepos == -1) {
			basepos = find(":\\");
		}
		if (basepos != -1) {
			end = basepos + 2;
		}
	}

	// Windows UNC network share path.
	if (end == 0) {
		if (is_network_share_path()) {
			basepos = find_char('/', 2);
			if (basepos == -1) {
				basepos = find_char('\\', 2);
			}
			int servpos = find_char('/', basepos + 1);
			if (servpos == -1) {
				servpos = find_char('\\', basepos + 1);
			}
			if (servpos != -1) {
				end = servpos + 1;
			}
		}
	}

	// Unix root directory base.
	if (end == 0) {
		if (begins_with("/")) {
			end = 1;
		}
	}

	String rs;
	String base;
	if (end != 0) {
		rs = substr(end, length());
		base = substr(0, end);
	}
	else {
		rs = *this;
	}

	int sep = MAX(rs.rfind_char('/'), rs.rfind_char('\\'));
	if (sep == -1) {
		return base;
	}

	return base + rs.substr(0, sep);
}

String String::get_file() const
{
	int sep = MAX(rfind_char('/'), rfind_char('\\'));
	if (sep == -1) {
		return *this;
	}

	return substr(sep + 1, length());
}

String String::get_extension() const
{
	int pos = rfind_char('.');
	if (pos < 0 || pos < MAX(rfind_char('/'), rfind_char('\\'))) {
		return "";
	}

	return substr(pos + 1, length());
}

String String::path_join(const String& p_file) const
{
	if (is_empty()) {
		return p_file;
	}
	if (operator[](length() - 1) == '/' || (p_file.size() > 0 && p_file.operator[](0) == '/')) {
		return *this + p_file;
	}
	return *this + "/" + p_file;
}

String String::property_name_encode() const
{
	// Escape and quote strings with extended ASCII or further Unicode characters
	// as well as '"', '=' or ' ' (32)
	const char32_t* cstr = get_data();
	for (int i = 0; cstr[i]; i++) {
		if (cstr[i] == '=' || cstr[i] == '"' || cstr[i] == ';' || cstr[i] == '[' ||
			cstr[i] == ']' || cstr[i] < 33 || cstr[i] > 126) {
			return "\"" + c_escape_multiline() + "\"";
		}
	}
	// Keep as is
	return *this;
}

// Changes made to the set of invalid characters must also be reflected in the String documentation.

static const char32_t invalid_node_name_characters[] = {
	'.', ':', '@', '/', '\"', UNIQUE_NODE_PREFIX[0], 0};

String String::get_invalid_node_name_characters(bool p_allow_internal)
{
	// Do not use this function for critical validation.
	String r;
	const char32_t* c = invalid_node_name_characters;
	while (*c) {
		if (p_allow_internal && *c == '@') {
			c++;
			continue;
		}

		if (c != invalid_node_name_characters) {
			r += " ";
		}
		r += String::chr(*c);
		c++;
	}
	return r;
}

String String::validate_node_name() const
{
	// This is a critical validation in node addition, so it must be optimized.
	const char32_t* cn = ptr();
	if (cn == nullptr) {
		return String();
	}
	bool valid = true;
	uint32_t idx = 0;
	while (cn[idx]) {
		const char32_t* c = invalid_node_name_characters;
		while (*c) {
			if (cn[idx] == *c) {
				valid = false;
				break;
			}
			c++;
		}
		if (!valid) {
			break;
		}
		idx++;
	}

	if (valid) {
		return *this;
	}

	String validated = *this;
	char32_t* nn = validated.ptrw();
	while (nn[idx]) {
		const char32_t* c = invalid_node_name_characters;
		while (*c) {
			if (nn[idx] == *c) {
				nn[idx] = '_';
				break;
			}
			c++;
		}
		idx++;
	}

	return validated;
}

String String::get_basename() const
{
	int pos = rfind_char('.');
	if (pos < 0 || pos < MAX(rfind_char('/'), rfind_char('\\'))) {
		return *this;
	}

	return substr(0, pos);
}

String itos(int64_t p_val) { return String::num_int64(p_val); }

String uitos(uint64_t p_val) { return String::num_uint64(p_val); }

String rtos(double p_val) { return String::num(p_val); }

String rtoss(double p_val) { return String::num_scientific(p_val); }

// Right-pad with a character.
String String::rpad(int p_min_length, const String& p_character) const
{
	String s = *this;
	int padding = p_min_length - s.length();
	if (padding > 0) {
		s += p_character.repeat(padding);
	}
	return s;
}

// Left-pad with a character.
String String::lpad(int p_min_length, const String& p_character) const
{
	String s = *this;
	int padding = p_min_length - s.length();
	if (padding > 0) {
		s = p_character.repeat(padding) + s;
	}
	return s;
}

String String::quote(const String& p_quotechar) const { return p_quotechar + *this + p_quotechar; }

String String::unquote() const
{
	if (!is_quoted()) {
		return *this;
	}

	return substr(1, length() - 2);
}

Vector<uint8_t> String::to_ascii_buffer() const
{
	const String* s = this;
	if (s->is_empty()) {
		return Vector<uint8_t>();
	}
	CharString charstr = s->ascii();

	Vector<uint8_t> retval;
	size_t len = charstr.length();
	retval.resize_uninitialized(len);
	uint8_t* w = retval.ptrw();
	memcpy(w, charstr.ptr(), len);

	return retval;
}

Vector<uint8_t> String::to_utf8_buffer() const
{
	const String* s = this;
	if (s->is_empty()) {
		return Vector<uint8_t>();
	}
	CharString charstr = s->utf8();

	Vector<uint8_t> retval;
	size_t len = charstr.length();
	retval.resize_uninitialized(len);
	uint8_t* w = retval.ptrw();
	memcpy(w, charstr.ptr(), len);

	return retval;
}

Vector<uint8_t> String::to_utf16_buffer() const
{
	const String* s = this;
	if (s->is_empty()) {
		return Vector<uint8_t>();
	}
	Char16String charstr = s->utf16();

	Vector<uint8_t> retval;
	size_t len = charstr.length() * sizeof(char16_t);
	retval.resize_uninitialized(len);
	uint8_t* w = retval.ptrw();
	memcpy(w, (const void*)charstr.ptr(), len);

	return retval;
}

Vector<uint8_t> String::to_utf32_buffer() const
{
	const String* s = this;
	if (s->is_empty()) {
		return Vector<uint8_t>();
	}

	Vector<uint8_t> retval;
	size_t len = s->length() * sizeof(char32_t);
	retval.resize_uninitialized(len);
	uint8_t* w = retval.ptrw();
	memcpy(w, (const void*)s->ptr(), len);

	return retval;
}

Vector<uint8_t> String::to_wchar_buffer() const
{
#ifdef WINDOWS_ENABLED
	return to_utf16_buffer();
#else
	return to_utf32_buffer();
#endif
}

Vector<uint8_t> String::to_multibyte_char_buffer(const String& p_encoding) const
{
	return OS::string_to_multibyte(p_encoding, *this);
}

