/**************************************************************************/
/*  rendering_device_canvas.cc                                            */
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
// RenderingDeviceCommons, RDShaderFile & RenderingContextDriver
// ---------------------------------------------------------------------------

#include <thirdparty/spirv-reflect/spirv_reflect.h>

/*****************/
/**** GENERIC ****/
/*****************/

const char* const RenderingDeviceCommons::FORMAT_NAMES[DATA_FORMAT_MAX] = {
	"R4G4_Unorm_Pack8",
	"R4G4B4A4_Unorm_Pack16",
	"B4G4R4A4_Unorm_Pack16",
	"R5G6B5_Unorm_Pack16",
	"B5G6R5_Unorm_Pack16",
	"R5G5B5A1_Unorm_Pack16",
	"B5G5R5A1_Unorm_Pack16",
	"A1R5G5B5_Unorm_Pack16",
	"R8_Unorm",
	"R8_Snorm",
	"R8_Uscaled",
	"R8_Sscaled",
	"R8_Uint",
	"R8_Sint",
	"R8_Srgb",
	"R8G8_Unorm",
	"R8G8_Snorm",
	"R8G8_Uscaled",
	"R8G8_Sscaled",
	"R8G8_Uint",
	"R8G8_Sint",
	"R8G8_Srgb",
	"R8G8B8_Unorm",
	"R8G8B8_Snorm",
	"R8G8B8_Uscaled",
	"R8G8B8_Sscaled",
	"R8G8B8_Uint",
	"R8G8B8_Sint",
	"R8G8B8_Srgb",
	"B8G8R8_Unorm",
	"B8G8R8_Snorm",
	"B8G8R8_Uscaled",
	"B8G8R8_Sscaled",
	"B8G8R8_Uint",
	"B8G8R8_Sint",
	"B8G8R8_Srgb",
	"R8G8B8A8_Unorm",
	"R8G8B8A8_Snorm",
	"R8G8B8A8_Uscaled",
	"R8G8B8A8_Sscaled",
	"R8G8B8A8_Uint",
	"R8G8B8A8_Sint",
	"R8G8B8A8_Srgb",
	"B8G8R8A8_Unorm",
	"B8G8R8A8_Snorm",
	"B8G8R8A8_Uscaled",
	"B8G8R8A8_Sscaled",
	"B8G8R8A8_Uint",
	"B8G8R8A8_Sint",
	"B8G8R8A8_Srgb",
	"A8B8G8R8_Unorm_Pack32",
	"A8B8G8R8_Snorm_Pack32",
	"A8B8G8R8_Uscaled_Pack32",
	"A8B8G8R8_Sscaled_Pack32",
	"A8B8G8R8_Uint_Pack32",
	"A8B8G8R8_Sint_Pack32",
	"A8B8G8R8_Srgb_Pack32",
	"A2R10G10B10_Unorm_Pack32",
	"A2R10G10B10_Snorm_Pack32",
	"A2R10G10B10_Uscaled_Pack32",
	"A2R10G10B10_Sscaled_Pack32",
	"A2R10G10B10_Uint_Pack32",
	"A2R10G10B10_Sint_Pack32",
	"A2B10G10R10_Unorm_Pack32",
	"A2B10G10R10_Snorm_Pack32",
	"A2B10G10R10_Uscaled_Pack32",
	"A2B10G10R10_Sscaled_Pack32",
	"A2B10G10R10_Uint_Pack32",
	"A2B10G10R10_Sint_Pack32",
	"R16_Unorm",
	"R16_Snorm",
	"R16_Uscaled",
	"R16_Sscaled",
	"R16_Uint",
	"R16_Sint",
	"R16_Sfloat",
	"R16G16_Unorm",
	"R16G16_Snorm",
	"R16G16_Uscaled",
	"R16G16_Sscaled",
	"R16G16_Uint",
	"R16G16_Sint",
	"R16G16_Sfloat",
	"R16G16B16_Unorm",
	"R16G16B16_Snorm",
	"R16G16B16_Uscaled",
	"R16G16B16_Sscaled",
	"R16G16B16_Uint",
	"R16G16B16_Sint",
	"R16G16B16_Sfloat",
	"R16G16B16A16_Unorm",
	"R16G16B16A16_Snorm",
	"R16G16B16A16_Uscaled",
	"R16G16B16A16_Sscaled",
	"R16G16B16A16_Uint",
	"R16G16B16A16_Sint",
	"R16G16B16A16_Sfloat",
	"R32_Uint",
	"R32_Sint",
	"R32_Sfloat",
	"R32G32_Uint",
	"R32G32_Sint",
	"R32G32_Sfloat",
	"R32G32B32_Uint",
	"R32G32B32_Sint",
	"R32G32B32_Sfloat",
	"R32G32B32A32_Uint",
	"R32G32B32A32_Sint",
	"R32G32B32A32_Sfloat",
	"R64_Uint",
	"R64_Sint",
	"R64_Sfloat",
	"R64G64_Uint",
	"R64G64_Sint",
	"R64G64_Sfloat",
	"R64G64B64_Uint",
	"R64G64B64_Sint",
	"R64G64B64_Sfloat",
	"R64G64B64A64_Uint",
	"R64G64B64A64_Sint",
	"R64G64B64A64_Sfloat",
	"B10G11R11_Ufloat_Pack32",
	"E5B9G9R9_Ufloat_Pack32",
	"D16_Unorm",
	"X8_D24_Unorm_Pack32",
	"D32_Sfloat",
	"S8_Uint",
	"D16_Unorm_S8_Uint",
	"D24_Unorm_S8_Uint",
	"D32_Sfloat_S8_Uint",
	"Bc1_Rgb_Unorm_Block",
	"Bc1_Rgb_Srgb_Block",
	"Bc1_Rgba_Unorm_Block",
	"Bc1_Rgba_Srgb_Block",
	"Bc2_Unorm_Block",
	"Bc2_Srgb_Block",
	"Bc3_Unorm_Block",
	"Bc3_Srgb_Block",
	"Bc4_Unorm_Block",
	"Bc4_Snorm_Block",
	"Bc5_Unorm_Block",
	"Bc5_Snorm_Block",
	"Bc6H_Ufloat_Block",
	"Bc6H_Sfloat_Block",
	"Bc7_Unorm_Block",
	"Bc7_Srgb_Block",
	"Etc2_R8G8B8_Unorm_Block",
	"Etc2_R8G8B8_Srgb_Block",
	"Etc2_R8G8B8A1_Unorm_Block",
	"Etc2_R8G8B8A1_Srgb_Block",
	"Etc2_R8G8B8A8_Unorm_Block",
	"Etc2_R8G8B8A8_Srgb_Block",
	"Eac_R11_Unorm_Block",
	"Eac_R11_Snorm_Block",
	"Eac_R11G11_Unorm_Block",
	"Eac_R11G11_Snorm_Block",
	"Astc_4X4_Unorm_Block",
	"Astc_4X4_Srgb_Block",
	"Astc_5X4_Unorm_Block",
	"Astc_5X4_Srgb_Block",
	"Astc_5X5_Unorm_Block",
	"Astc_5X5_Srgb_Block",
	"Astc_6X5_Unorm_Block",
	"Astc_6X5_Srgb_Block",
	"Astc_6X6_Unorm_Block",
	"Astc_6X6_Srgb_Block",
	"Astc_8X5_Unorm_Block",
	"Astc_8X5_Srgb_Block",
	"Astc_8X6_Unorm_Block",
	"Astc_8X6_Srgb_Block",
	"Astc_8X8_Unorm_Block",
	"Astc_8X8_Srgb_Block",
	"Astc_10X5_Unorm_Block",
	"Astc_10X5_Srgb_Block",
	"Astc_10X6_Unorm_Block",
	"Astc_10X6_Srgb_Block",
	"Astc_10X8_Unorm_Block",
	"Astc_10X8_Srgb_Block",
	"Astc_10X10_Unorm_Block",
	"Astc_10X10_Srgb_Block",
	"Astc_12X10_Unorm_Block",
	"Astc_12X10_Srgb_Block",
	"Astc_12X12_Unorm_Block",
	"Astc_12X12_Srgb_Block",
	"G8B8G8R8_422_Unorm",
	"B8G8R8G8_422_Unorm",
	"G8_B8_R8_3Plane_420_Unorm",
	"G8_B8R8_2Plane_420_Unorm",
	"G8_B8_R8_3Plane_422_Unorm",
	"G8_B8R8_2Plane_422_Unorm",
	"G8_B8_R8_3Plane_444_Unorm",
	"R10X6_Unorm_Pack16",
	"R10X6G10X6_Unorm_2Pack16",
	"R10X6G10X6B10X6A10X6_Unorm_4Pack16",
	"G10X6B10X6G10X6R10X6_422_Unorm_4Pack16",
	"B10X6G10X6R10X6G10X6_422_Unorm_4Pack16",
	"G10X6_B10X6_R10X6_3Plane_420_Unorm_3Pack16",
	"G10X6_B10X6R10X6_2Plane_420_Unorm_3Pack16",
	"G10X6_B10X6_R10X6_3Plane_422_Unorm_3Pack16",
	"G10X6_B10X6R10X6_2Plane_422_Unorm_3Pack16",
	"G10X6_B10X6_R10X6_3Plane_444_Unorm_3Pack16",
	"R12X4_Unorm_Pack16",
	"R12X4G12X4_Unorm_2Pack16",
	"R12X4G12X4B12X4A12X4_Unorm_4Pack16",
	"G12X4B12X4G12X4R12X4_422_Unorm_4Pack16",
	"B12X4G12X4R12X4G12X4_422_Unorm_4Pack16",
	"G12X4_B12X4_R12X4_3Plane_420_Unorm_3Pack16",
	"G12X4_B12X4R12X4_2Plane_420_Unorm_3Pack16",
	"G12X4_B12X4_R12X4_3Plane_422_Unorm_3Pack16",
	"G12X4_B12X4R12X4_2Plane_422_Unorm_3Pack16",
	"G12X4_B12X4_R12X4_3Plane_444_Unorm_3Pack16",
	"G16B16G16R16_422_Unorm",
	"B16G16R16G16_422_Unorm",
	"G16_B16_R16_3Plane_420_Unorm",
	"G16_B16R16_2Plane_420_Unorm",
	"G16_B16_R16_3Plane_422_Unorm",
	"G16_B16R16_2Plane_422_Unorm",
	"G16_B16_R16_3Plane_444_Unorm",
	"Astc_4X4_Sfloat_Block",
	"Astc_5X4_Sfloat_Block",
	"Astc_5X5_Sfloat_Block",
	"Astc_6X5_Sfloat_Block",
	"Astc_6X6_Sfloat_Block",
	"Astc_8X5_Sfloat_Block",
	"Astc_8X6_Sfloat_Block",
	"Astc_8X8_Sfloat_Block",
	"Astc_10X5_Sfloat_Block",
	"Astc_10X6_Sfloat_Block",
	"Astc_10X8_Sfloat_Block",
	"Astc_10X10_Sfloat_Block",
	"Astc_12X10_Sfloat_Block",
	"Astc_12X12_Sfloat_Block",
};

/*****************/
/**** TEXTURE ****/
/*****************/

const char* const RenderingDeviceCommons::TEXTURE_TYPE_NAMES[TEXTURE_TYPE_MAX] = {
	"1D",
	"2D",
	"3D",
	"Cube",
	"1DArray",
	"2DArray",
	"CubeArray",
};

const uint32_t RenderingDeviceCommons::TEXTURE_SAMPLES_COUNT[TEXTURE_SAMPLES_MAX] = {
	1, 2, 4, 8, 16, 32, 64};

uint32_t RenderingDeviceCommons::get_image_format_pixel_size(DataFormat p_format)
{
	switch (p_format) {
	case DATA_FORMAT_R4G4_UNORM_PACK8:
		return 1;
	case DATA_FORMAT_R4G4B4A4_UNORM_PACK16:
	case DATA_FORMAT_B4G4R4A4_UNORM_PACK16:
	case DATA_FORMAT_R5G6B5_UNORM_PACK16:
	case DATA_FORMAT_B5G6R5_UNORM_PACK16:
	case DATA_FORMAT_R5G5B5A1_UNORM_PACK16:
	case DATA_FORMAT_B5G5R5A1_UNORM_PACK16:
	case DATA_FORMAT_A1R5G5B5_UNORM_PACK16:
		return 2;
	case DATA_FORMAT_R8_UNORM:
	case DATA_FORMAT_R8_SNORM:
	case DATA_FORMAT_R8_USCALED:
	case DATA_FORMAT_R8_SSCALED:
	case DATA_FORMAT_R8_UINT:
	case DATA_FORMAT_R8_SINT:
	case DATA_FORMAT_R8_SRGB:
		return 1;
	case DATA_FORMAT_R8G8_UNORM:
	case DATA_FORMAT_R8G8_SNORM:
	case DATA_FORMAT_R8G8_USCALED:
	case DATA_FORMAT_R8G8_SSCALED:
	case DATA_FORMAT_R8G8_UINT:
	case DATA_FORMAT_R8G8_SINT:
	case DATA_FORMAT_R8G8_SRGB:
		return 2;
	case DATA_FORMAT_R8G8B8_UNORM:
	case DATA_FORMAT_R8G8B8_SNORM:
	case DATA_FORMAT_R8G8B8_USCALED:
	case DATA_FORMAT_R8G8B8_SSCALED:
	case DATA_FORMAT_R8G8B8_UINT:
	case DATA_FORMAT_R8G8B8_SINT:
	case DATA_FORMAT_R8G8B8_SRGB:
	case DATA_FORMAT_B8G8R8_UNORM:
	case DATA_FORMAT_B8G8R8_SNORM:
	case DATA_FORMAT_B8G8R8_USCALED:
	case DATA_FORMAT_B8G8R8_SSCALED:
	case DATA_FORMAT_B8G8R8_UINT:
	case DATA_FORMAT_B8G8R8_SINT:
	case DATA_FORMAT_B8G8R8_SRGB:
		return 3;
	case DATA_FORMAT_R8G8B8A8_UNORM:
	case DATA_FORMAT_R8G8B8A8_SNORM:
	case DATA_FORMAT_R8G8B8A8_USCALED:
	case DATA_FORMAT_R8G8B8A8_SSCALED:
	case DATA_FORMAT_R8G8B8A8_UINT:
	case DATA_FORMAT_R8G8B8A8_SINT:
	case DATA_FORMAT_R8G8B8A8_SRGB:
	case DATA_FORMAT_B8G8R8A8_UNORM:
	case DATA_FORMAT_B8G8R8A8_SNORM:
	case DATA_FORMAT_B8G8R8A8_USCALED:
	case DATA_FORMAT_B8G8R8A8_SSCALED:
	case DATA_FORMAT_B8G8R8A8_UINT:
	case DATA_FORMAT_B8G8R8A8_SINT:
	case DATA_FORMAT_B8G8R8A8_SRGB:
		return 4;
	case DATA_FORMAT_A8B8G8R8_UNORM_PACK32:
	case DATA_FORMAT_A8B8G8R8_SNORM_PACK32:
	case DATA_FORMAT_A8B8G8R8_USCALED_PACK32:
	case DATA_FORMAT_A8B8G8R8_SSCALED_PACK32:
	case DATA_FORMAT_A8B8G8R8_UINT_PACK32:
	case DATA_FORMAT_A8B8G8R8_SINT_PACK32:
	case DATA_FORMAT_A8B8G8R8_SRGB_PACK32:
	case DATA_FORMAT_A2R10G10B10_UNORM_PACK32:
	case DATA_FORMAT_A2R10G10B10_SNORM_PACK32:
	case DATA_FORMAT_A2R10G10B10_USCALED_PACK32:
	case DATA_FORMAT_A2R10G10B10_SSCALED_PACK32:
	case DATA_FORMAT_A2R10G10B10_UINT_PACK32:
	case DATA_FORMAT_A2R10G10B10_SINT_PACK32:
	case DATA_FORMAT_A2B10G10R10_UNORM_PACK32:
	case DATA_FORMAT_A2B10G10R10_SNORM_PACK32:
	case DATA_FORMAT_A2B10G10R10_USCALED_PACK32:
	case DATA_FORMAT_A2B10G10R10_SSCALED_PACK32:
	case DATA_FORMAT_A2B10G10R10_UINT_PACK32:
	case DATA_FORMAT_A2B10G10R10_SINT_PACK32:
		return 4;
	case DATA_FORMAT_R16_UNORM:
	case DATA_FORMAT_R16_SNORM:
	case DATA_FORMAT_R16_USCALED:
	case DATA_FORMAT_R16_SSCALED:
	case DATA_FORMAT_R16_UINT:
	case DATA_FORMAT_R16_SINT:
	case DATA_FORMAT_R16_SFLOAT:
		return 2;
	case DATA_FORMAT_R16G16_UNORM:
	case DATA_FORMAT_R16G16_SNORM:
	case DATA_FORMAT_R16G16_USCALED:
	case DATA_FORMAT_R16G16_SSCALED:
	case DATA_FORMAT_R16G16_UINT:
	case DATA_FORMAT_R16G16_SINT:
	case DATA_FORMAT_R16G16_SFLOAT:
		return 4;
	case DATA_FORMAT_R16G16B16_UNORM:
	case DATA_FORMAT_R16G16B16_SNORM:
	case DATA_FORMAT_R16G16B16_USCALED:
	case DATA_FORMAT_R16G16B16_SSCALED:
	case DATA_FORMAT_R16G16B16_UINT:
	case DATA_FORMAT_R16G16B16_SINT:
	case DATA_FORMAT_R16G16B16_SFLOAT:
		return 6;
	case DATA_FORMAT_R16G16B16A16_UNORM:
	case DATA_FORMAT_R16G16B16A16_SNORM:
	case DATA_FORMAT_R16G16B16A16_USCALED:
	case DATA_FORMAT_R16G16B16A16_SSCALED:
	case DATA_FORMAT_R16G16B16A16_UINT:
	case DATA_FORMAT_R16G16B16A16_SINT:
	case DATA_FORMAT_R16G16B16A16_SFLOAT:
		return 8;
	case DATA_FORMAT_R32_UINT:
	case DATA_FORMAT_R32_SINT:
	case DATA_FORMAT_R32_SFLOAT:
		return 4;
	case DATA_FORMAT_R32G32_UINT:
	case DATA_FORMAT_R32G32_SINT:
	case DATA_FORMAT_R32G32_SFLOAT:
		return 8;
	case DATA_FORMAT_R32G32B32_UINT:
	case DATA_FORMAT_R32G32B32_SINT:
	case DATA_FORMAT_R32G32B32_SFLOAT:
		return 12;
	case DATA_FORMAT_R32G32B32A32_UINT:
	case DATA_FORMAT_R32G32B32A32_SINT:
	case DATA_FORMAT_R32G32B32A32_SFLOAT:
		return 16;
	case DATA_FORMAT_R64_UINT:
	case DATA_FORMAT_R64_SINT:
	case DATA_FORMAT_R64_SFLOAT:
		return 8;
	case DATA_FORMAT_R64G64_UINT:
	case DATA_FORMAT_R64G64_SINT:
	case DATA_FORMAT_R64G64_SFLOAT:
		return 16;
	case DATA_FORMAT_R64G64B64_UINT:
	case DATA_FORMAT_R64G64B64_SINT:
	case DATA_FORMAT_R64G64B64_SFLOAT:
		return 24;
	case DATA_FORMAT_R64G64B64A64_UINT:
	case DATA_FORMAT_R64G64B64A64_SINT:
	case DATA_FORMAT_R64G64B64A64_SFLOAT:
		return 32;
	case DATA_FORMAT_B10G11R11_UFLOAT_PACK32:
	case DATA_FORMAT_E5B9G9R9_UFLOAT_PACK32:
		return 4;
	case DATA_FORMAT_D16_UNORM:
		return 2;
	case DATA_FORMAT_X8_D24_UNORM_PACK32:
		return 4;
	case DATA_FORMAT_D32_SFLOAT:
		return 4;
	case DATA_FORMAT_S8_UINT:
		return 1;
	case DATA_FORMAT_D16_UNORM_S8_UINT:
		return 4;
	case DATA_FORMAT_D24_UNORM_S8_UINT:
		return 4;
	case DATA_FORMAT_D32_SFLOAT_S8_UINT:
		return 5; // ?
	case DATA_FORMAT_BC1_RGB_UNORM_BLOCK:
	case DATA_FORMAT_BC1_RGB_SRGB_BLOCK:
	case DATA_FORMAT_BC1_RGBA_UNORM_BLOCK:
	case DATA_FORMAT_BC1_RGBA_SRGB_BLOCK:
	case DATA_FORMAT_BC2_UNORM_BLOCK:
	case DATA_FORMAT_BC2_SRGB_BLOCK:
	case DATA_FORMAT_BC3_UNORM_BLOCK:
	case DATA_FORMAT_BC3_SRGB_BLOCK:
	case DATA_FORMAT_BC4_UNORM_BLOCK:
	case DATA_FORMAT_BC4_SNORM_BLOCK:
	case DATA_FORMAT_BC5_UNORM_BLOCK:
	case DATA_FORMAT_BC5_SNORM_BLOCK:
	case DATA_FORMAT_BC6H_UFLOAT_BLOCK:
	case DATA_FORMAT_BC6H_SFLOAT_BLOCK:
	case DATA_FORMAT_BC7_UNORM_BLOCK:
	case DATA_FORMAT_BC7_SRGB_BLOCK:
		return 1;
	case DATA_FORMAT_ETC2_R8G8B8_UNORM_BLOCK:
	case DATA_FORMAT_ETC2_R8G8B8_SRGB_BLOCK:
	case DATA_FORMAT_ETC2_R8G8B8A1_UNORM_BLOCK:
	case DATA_FORMAT_ETC2_R8G8B8A1_SRGB_BLOCK:
	case DATA_FORMAT_ETC2_R8G8B8A8_UNORM_BLOCK:
	case DATA_FORMAT_ETC2_R8G8B8A8_SRGB_BLOCK:
		return 1;
	case DATA_FORMAT_EAC_R11_UNORM_BLOCK:
	case DATA_FORMAT_EAC_R11_SNORM_BLOCK:
	case DATA_FORMAT_EAC_R11G11_UNORM_BLOCK:
	case DATA_FORMAT_EAC_R11G11_SNORM_BLOCK:
		return 1;
	case DATA_FORMAT_ASTC_4x4_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_4x4_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_5x4_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_5x4_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_5x5_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_5x5_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_6x5_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_6x5_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_6x6_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_6x6_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_8x5_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_8x5_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_8x6_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_8x6_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_8x8_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_8x8_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_10x5_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_10x5_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_10x6_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_10x6_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_10x8_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_10x8_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_10x10_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_10x10_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_12x10_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_12x10_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_12x12_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_12x12_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_4x4_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_5x4_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_5x5_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_6x5_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_6x6_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_8x5_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_8x6_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_8x8_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_10x5_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_10x6_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_10x8_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_10x10_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_12x10_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_12x12_SFLOAT_BLOCK:
		return 1;
	case DATA_FORMAT_G8B8G8R8_422_UNORM:
	case DATA_FORMAT_B8G8R8G8_422_UNORM:
		return 4;
	case DATA_FORMAT_G8_B8_R8_3PLANE_420_UNORM:
	case DATA_FORMAT_G8_B8R8_2PLANE_420_UNORM:
	case DATA_FORMAT_G8_B8_R8_3PLANE_422_UNORM:
	case DATA_FORMAT_G8_B8R8_2PLANE_422_UNORM:
	case DATA_FORMAT_G8_B8_R8_3PLANE_444_UNORM:
		return 4;
	case DATA_FORMAT_R10X6_UNORM_PACK16:
	case DATA_FORMAT_R10X6G10X6_UNORM_2PACK16:
	case DATA_FORMAT_R10X6G10X6B10X6A10X6_UNORM_4PACK16:
	case DATA_FORMAT_G10X6B10X6G10X6R10X6_422_UNORM_4PACK16:
	case DATA_FORMAT_B10X6G10X6R10X6G10X6_422_UNORM_4PACK16:
	case DATA_FORMAT_G10X6_B10X6_R10X6_3PLANE_420_UNORM_3PACK16:
	case DATA_FORMAT_G10X6_B10X6R10X6_2PLANE_420_UNORM_3PACK16:
	case DATA_FORMAT_G10X6_B10X6_R10X6_3PLANE_422_UNORM_3PACK16:
	case DATA_FORMAT_G10X6_B10X6R10X6_2PLANE_422_UNORM_3PACK16:
	case DATA_FORMAT_G10X6_B10X6_R10X6_3PLANE_444_UNORM_3PACK16:
	case DATA_FORMAT_R12X4_UNORM_PACK16:
	case DATA_FORMAT_R12X4G12X4_UNORM_2PACK16:
	case DATA_FORMAT_R12X4G12X4B12X4A12X4_UNORM_4PACK16:
	case DATA_FORMAT_G12X4B12X4G12X4R12X4_422_UNORM_4PACK16:
	case DATA_FORMAT_B12X4G12X4R12X4G12X4_422_UNORM_4PACK16:
	case DATA_FORMAT_G12X4_B12X4_R12X4_3PLANE_420_UNORM_3PACK16:
	case DATA_FORMAT_G12X4_B12X4R12X4_2PLANE_420_UNORM_3PACK16:
	case DATA_FORMAT_G12X4_B12X4_R12X4_3PLANE_422_UNORM_3PACK16:
	case DATA_FORMAT_G12X4_B12X4R12X4_2PLANE_422_UNORM_3PACK16:
	case DATA_FORMAT_G12X4_B12X4_R12X4_3PLANE_444_UNORM_3PACK16:
		return 2;
	case DATA_FORMAT_G16B16G16R16_422_UNORM:
	case DATA_FORMAT_B16G16R16G16_422_UNORM:
	case DATA_FORMAT_G16_B16_R16_3PLANE_420_UNORM:
	case DATA_FORMAT_G16_B16R16_2PLANE_420_UNORM:
	case DATA_FORMAT_G16_B16_R16_3PLANE_422_UNORM:
	case DATA_FORMAT_G16_B16R16_2PLANE_422_UNORM:
	case DATA_FORMAT_G16_B16_R16_3PLANE_444_UNORM:
		return 8;
	default: {
		ERR_PRINT("Format not handled, bug");
	}
	}

	return 1;
}

// https://www.khronos.org/registry/DataFormat/specs/1.1/dataformat.1.1.pdf
void RenderingDeviceCommons::get_compressed_image_format_block_dimensions(
	DataFormat p_format, uint32_t& r_w, uint32_t& r_h)
{
	switch (p_format) {
	case DATA_FORMAT_BC1_RGB_UNORM_BLOCK:
	case DATA_FORMAT_BC1_RGB_SRGB_BLOCK:
	case DATA_FORMAT_BC1_RGBA_UNORM_BLOCK:
	case DATA_FORMAT_BC1_RGBA_SRGB_BLOCK:
	case DATA_FORMAT_BC2_UNORM_BLOCK:
	case DATA_FORMAT_BC2_SRGB_BLOCK:
	case DATA_FORMAT_BC3_UNORM_BLOCK:
	case DATA_FORMAT_BC3_SRGB_BLOCK:
	case DATA_FORMAT_BC4_UNORM_BLOCK:
	case DATA_FORMAT_BC4_SNORM_BLOCK:
	case DATA_FORMAT_BC5_UNORM_BLOCK:
	case DATA_FORMAT_BC5_SNORM_BLOCK:
	case DATA_FORMAT_BC6H_UFLOAT_BLOCK:
	case DATA_FORMAT_BC6H_SFLOAT_BLOCK:
	case DATA_FORMAT_BC7_UNORM_BLOCK:
	case DATA_FORMAT_BC7_SRGB_BLOCK:
	case DATA_FORMAT_ETC2_R8G8B8_UNORM_BLOCK:
	case DATA_FORMAT_ETC2_R8G8B8_SRGB_BLOCK:
	case DATA_FORMAT_ETC2_R8G8B8A1_UNORM_BLOCK:
	case DATA_FORMAT_ETC2_R8G8B8A1_SRGB_BLOCK:
	case DATA_FORMAT_ETC2_R8G8B8A8_UNORM_BLOCK:
	case DATA_FORMAT_ETC2_R8G8B8A8_SRGB_BLOCK:
	case DATA_FORMAT_EAC_R11_UNORM_BLOCK:
	case DATA_FORMAT_EAC_R11_SNORM_BLOCK:
	case DATA_FORMAT_EAC_R11G11_UNORM_BLOCK:
	case DATA_FORMAT_EAC_R11G11_SNORM_BLOCK:
	case DATA_FORMAT_ASTC_4x4_UNORM_BLOCK: // Again, not sure about astc.
	case DATA_FORMAT_ASTC_4x4_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_4x4_SFLOAT_BLOCK: {
		r_w = 4;
		r_h = 4;
	} break;
	case DATA_FORMAT_ASTC_6x6_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_6x6_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_6x6_SFLOAT_BLOCK: {
		r_w = 6;
		r_h = 6;
	} break;
	case DATA_FORMAT_ASTC_5x4_UNORM_BLOCK: // Unsupported
	case DATA_FORMAT_ASTC_5x4_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_5x4_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_5x5_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_5x5_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_5x5_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_6x5_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_6x5_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_6x5_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_8x5_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_8x5_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_8x5_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_8x6_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_8x6_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_8x6_SFLOAT_BLOCK: {
		r_w = 4;
		r_h = 4;
	} break;
	case DATA_FORMAT_ASTC_8x8_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_8x8_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_8x8_SFLOAT_BLOCK: {
		r_w = 8;
		r_h = 8;
	} break;
	case DATA_FORMAT_ASTC_10x5_UNORM_BLOCK: // Unsupported
	case DATA_FORMAT_ASTC_10x5_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_10x5_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_10x6_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_10x6_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_10x6_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_10x8_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_10x8_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_10x8_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_10x10_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_10x10_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_10x10_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_12x10_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_12x10_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_12x10_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_12x12_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_12x12_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_12x12_SFLOAT_BLOCK:
		r_w = 4;
		r_h = 4;
		return;
	default: {
		r_w = 1;
		r_h = 1;
	}
	}
}

uint32_t RenderingDeviceCommons::get_compressed_image_format_block_byte_size(DataFormat p_format)
{
	switch (p_format) {
	case DATA_FORMAT_BC1_RGB_UNORM_BLOCK:
	case DATA_FORMAT_BC1_RGB_SRGB_BLOCK:
	case DATA_FORMAT_BC1_RGBA_UNORM_BLOCK:
	case DATA_FORMAT_BC1_RGBA_SRGB_BLOCK:
		return 8;
	case DATA_FORMAT_BC2_UNORM_BLOCK:
	case DATA_FORMAT_BC2_SRGB_BLOCK:
		return 16;
	case DATA_FORMAT_BC3_UNORM_BLOCK:
	case DATA_FORMAT_BC3_SRGB_BLOCK:
		return 16;
	case DATA_FORMAT_BC4_UNORM_BLOCK:
	case DATA_FORMAT_BC4_SNORM_BLOCK:
		return 8;
	case DATA_FORMAT_BC5_UNORM_BLOCK:
	case DATA_FORMAT_BC5_SNORM_BLOCK:
		return 16;
	case DATA_FORMAT_BC6H_UFLOAT_BLOCK:
	case DATA_FORMAT_BC6H_SFLOAT_BLOCK:
		return 16;
	case DATA_FORMAT_BC7_UNORM_BLOCK:
	case DATA_FORMAT_BC7_SRGB_BLOCK:
		return 16;
	case DATA_FORMAT_ETC2_R8G8B8_UNORM_BLOCK:
	case DATA_FORMAT_ETC2_R8G8B8_SRGB_BLOCK:
		return 8;
	case DATA_FORMAT_ETC2_R8G8B8A1_UNORM_BLOCK:
	case DATA_FORMAT_ETC2_R8G8B8A1_SRGB_BLOCK:
		return 8;
	case DATA_FORMAT_ETC2_R8G8B8A8_UNORM_BLOCK:
	case DATA_FORMAT_ETC2_R8G8B8A8_SRGB_BLOCK:
		return 16;
	case DATA_FORMAT_EAC_R11_UNORM_BLOCK:
	case DATA_FORMAT_EAC_R11_SNORM_BLOCK:
		return 8;
	case DATA_FORMAT_EAC_R11G11_UNORM_BLOCK:
	case DATA_FORMAT_EAC_R11G11_SNORM_BLOCK:
		return 16;
	case DATA_FORMAT_ASTC_4x4_UNORM_BLOCK: // Again, not sure about astc.
	case DATA_FORMAT_ASTC_4x4_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_4x4_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_5x4_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_5x4_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_5x4_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_5x5_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_5x5_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_5x5_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_6x5_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_6x5_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_6x5_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_6x6_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_6x6_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_6x6_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_8x5_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_8x5_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_8x5_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_8x6_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_8x6_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_8x6_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_8x8_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_8x8_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_8x8_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_10x5_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_10x5_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_10x5_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_10x6_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_10x6_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_10x6_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_10x8_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_10x8_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_10x8_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_10x10_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_10x10_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_10x10_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_12x10_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_12x10_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_12x10_SFLOAT_BLOCK:
	case DATA_FORMAT_ASTC_12x12_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_12x12_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_12x12_SFLOAT_BLOCK:
		return 16;
	default: {
	}
	}
	return 1;
}

uint32_t RenderingDeviceCommons::get_compressed_image_format_pixels_shifted(
	DataFormat p_format, uint32_t p_pixels)
{
	switch (p_format) {
	case DATA_FORMAT_BC1_RGB_UNORM_BLOCK: // These formats are half byte size, so rshift is 1.
	case DATA_FORMAT_BC1_RGB_SRGB_BLOCK:
	case DATA_FORMAT_BC1_RGBA_UNORM_BLOCK:
	case DATA_FORMAT_BC1_RGBA_SRGB_BLOCK:
	case DATA_FORMAT_BC4_UNORM_BLOCK:
	case DATA_FORMAT_BC4_SNORM_BLOCK:
	case DATA_FORMAT_ETC2_R8G8B8_UNORM_BLOCK:
	case DATA_FORMAT_ETC2_R8G8B8_SRGB_BLOCK:
	case DATA_FORMAT_ETC2_R8G8B8A1_UNORM_BLOCK:
	case DATA_FORMAT_ETC2_R8G8B8A1_SRGB_BLOCK:
	case DATA_FORMAT_EAC_R11_UNORM_BLOCK:
	case DATA_FORMAT_EAC_R11_SNORM_BLOCK:
		return (p_pixels >> 1);
	case DATA_FORMAT_ASTC_6x6_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_6x6_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_6x6_SFLOAT_BLOCK:
		return (p_pixels * 4) / 9;
	case DATA_FORMAT_ASTC_8x8_SRGB_BLOCK:
	case DATA_FORMAT_ASTC_8x8_UNORM_BLOCK:
	case DATA_FORMAT_ASTC_8x8_SFLOAT_BLOCK:
		return (p_pixels >> 2);
	default:
		return p_pixels;
	}
}

uint32_t RenderingDeviceCommons::get_image_format_required_size(DataFormat p_format,
	uint32_t p_width, uint32_t p_height, uint32_t p_depth, uint32_t p_mipmaps, uint32_t* r_blockw,
	uint32_t* r_blockh, uint32_t* r_depth)
{
	ERR_FAIL_COND_V(p_mipmaps == 0, 0);
	uint32_t w = p_width;
	uint32_t h = p_height;
	uint32_t d = p_depth;

	uint32_t size = 0;

	uint32_t pixel_size = get_image_format_pixel_size(p_format);
	uint32_t blockw = 0;
	uint32_t blockh = 0;
	get_compressed_image_format_block_dimensions(p_format, blockw, blockh);

	for (uint32_t i = 0; i < p_mipmaps; i++) {
		uint32_t bw = STEPIFY(w, blockw);
		uint32_t bh = STEPIFY(h, blockh);

		uint32_t s = bw * bh;

		s *= pixel_size;
		s = get_compressed_image_format_pixels_shifted(p_format, s);
		size += s * d;
		if (r_blockw) {
			*r_blockw = bw;
		}
		if (r_blockh) {
			*r_blockh = bh;
		}
		if (r_depth) {
			*r_depth = d;
		}
		w = MAX(blockw, w >> 1);
		h = MAX(blockh, h >> 1);
		d = MAX(1u, d >> 1);
	}

	return size;
}

uint32_t RenderingDeviceCommons::get_image_required_mipmaps(
	uint32_t p_width, uint32_t p_height, uint32_t p_depth)
{
	// Formats and block size don't really matter here since they can all go down to 1px (even if
	// block is larger).
	uint32_t w = p_width;
	uint32_t h = p_height;
	uint32_t d = p_depth;

	uint32_t mipmaps = 1;

	while (true) {
		if (w == 1 && h == 1 && d == 1) {
			break;
		}

		w = MAX(1u, w >> 1);
		h = MAX(1u, h >> 1);
		d = MAX(1u, d >> 1);

		mipmaps++;
	}

	return mipmaps;
}

bool RenderingDeviceCommons::format_has_depth(DataFormat p_format)
{
	switch (p_format) {
	case DATA_FORMAT_D16_UNORM:
	case DATA_FORMAT_X8_D24_UNORM_PACK32:
	case DATA_FORMAT_D32_SFLOAT:
	case DATA_FORMAT_D16_UNORM_S8_UINT:
	case DATA_FORMAT_D24_UNORM_S8_UINT:
	case DATA_FORMAT_D32_SFLOAT_S8_UINT:
		return true;
	default: {
	}
	}
	return false;
}

bool RenderingDeviceCommons::format_has_stencil(DataFormat p_format)
{
	switch (p_format) {
	case DATA_FORMAT_S8_UINT:
	case DATA_FORMAT_D16_UNORM_S8_UINT:
	case DATA_FORMAT_D24_UNORM_S8_UINT:
	case DATA_FORMAT_D32_SFLOAT_S8_UINT: {
		return true;
	}
	default: {
	}
	}
	return false;
}

uint32_t RenderingDeviceCommons::format_get_plane_count(DataFormat p_format)
{
	uint32_t planes = 1;
	switch (p_format) {
	case DATA_FORMAT_D16_UNORM_S8_UINT:
	case DATA_FORMAT_D24_UNORM_S8_UINT:
	case DATA_FORMAT_D32_SFLOAT_S8_UINT: {
		planes = 2;
		break;
	}
	default: {
	}
	}
	DEV_ASSERT(planes <= MAX_IMAGE_FORMAT_PLANES);
	return planes;
}

/*****************/
/**** SAMPLER ****/
/*****************/

const Color RenderingDeviceCommons::SAMPLER_BORDER_COLOR_VALUE[SAMPLER_BORDER_COLOR_MAX] = {
	Color(0, 0, 0, 0),
	Color(0, 0, 0, 0),
	Color(0, 0, 0, 1),
	Color(0, 0, 0, 1),
	Color(1, 1, 1, 1),
	Color(1, 1, 1, 1),
};

/**********************/
/**** VERTEX ARRAY ****/
/**********************/

uint32_t RenderingDeviceCommons::get_format_vertex_size(DataFormat p_format)
{
	switch (p_format) {
	case DATA_FORMAT_R8_UNORM:
	case DATA_FORMAT_R8_SNORM:
	case DATA_FORMAT_R8_UINT:
	case DATA_FORMAT_R8_SINT:
	case DATA_FORMAT_R8G8_UNORM:
	case DATA_FORMAT_R8G8_SNORM:
	case DATA_FORMAT_R8G8_UINT:
	case DATA_FORMAT_R8G8_SINT:
	case DATA_FORMAT_R8G8B8_UNORM:
	case DATA_FORMAT_R8G8B8_SNORM:
	case DATA_FORMAT_R8G8B8_UINT:
	case DATA_FORMAT_R8G8B8_SINT:
	case DATA_FORMAT_B8G8R8_UNORM:
	case DATA_FORMAT_B8G8R8_SNORM:
	case DATA_FORMAT_B8G8R8_UINT:
	case DATA_FORMAT_B8G8R8_SINT:
	case DATA_FORMAT_R8G8B8A8_UNORM:
	case DATA_FORMAT_R8G8B8A8_SNORM:
	case DATA_FORMAT_R8G8B8A8_UINT:
	case DATA_FORMAT_R8G8B8A8_SINT:
	case DATA_FORMAT_B8G8R8A8_UNORM:
	case DATA_FORMAT_B8G8R8A8_SNORM:
	case DATA_FORMAT_B8G8R8A8_UINT:
	case DATA_FORMAT_B8G8R8A8_SINT:
	case DATA_FORMAT_A2B10G10R10_UNORM_PACK32:
		return 4;
	case DATA_FORMAT_R16_UNORM:
	case DATA_FORMAT_R16_SNORM:
	case DATA_FORMAT_R16_UINT:
	case DATA_FORMAT_R16_SINT:
	case DATA_FORMAT_R16_SFLOAT:
		return 4;
	case DATA_FORMAT_R16G16_UNORM:
	case DATA_FORMAT_R16G16_SNORM:
	case DATA_FORMAT_R16G16_UINT:
	case DATA_FORMAT_R16G16_SINT:
	case DATA_FORMAT_R16G16_SFLOAT:
		return 4;
	case DATA_FORMAT_R16G16B16_UNORM:
	case DATA_FORMAT_R16G16B16_SNORM:
	case DATA_FORMAT_R16G16B16_UINT:
	case DATA_FORMAT_R16G16B16_SINT:
	case DATA_FORMAT_R16G16B16_SFLOAT:
		return 8;
	case DATA_FORMAT_R16G16B16A16_UNORM:
	case DATA_FORMAT_R16G16B16A16_SNORM:
	case DATA_FORMAT_R16G16B16A16_UINT:
	case DATA_FORMAT_R16G16B16A16_SINT:
	case DATA_FORMAT_R16G16B16A16_SFLOAT:
		return 8;
	case DATA_FORMAT_R32_UINT:
	case DATA_FORMAT_R32_SINT:
	case DATA_FORMAT_R32_SFLOAT:
		return 4;
	case DATA_FORMAT_R32G32_UINT:
	case DATA_FORMAT_R32G32_SINT:
	case DATA_FORMAT_R32G32_SFLOAT:
		return 8;
	case DATA_FORMAT_R32G32B32_UINT:
	case DATA_FORMAT_R32G32B32_SINT:
	case DATA_FORMAT_R32G32B32_SFLOAT:
		return 12;
	case DATA_FORMAT_R32G32B32A32_UINT:
	case DATA_FORMAT_R32G32B32A32_SINT:
	case DATA_FORMAT_R32G32B32A32_SFLOAT:
		return 16;
	case DATA_FORMAT_R64_UINT:
	case DATA_FORMAT_R64_SINT:
	case DATA_FORMAT_R64_SFLOAT:
		return 8;
	case DATA_FORMAT_R64G64_UINT:
	case DATA_FORMAT_R64G64_SINT:
	case DATA_FORMAT_R64G64_SFLOAT:
		return 16;
	case DATA_FORMAT_R64G64B64_UINT:
	case DATA_FORMAT_R64G64B64_SINT:
	case DATA_FORMAT_R64G64B64_SFLOAT:
		return 24;
	case DATA_FORMAT_R64G64B64A64_UINT:
	case DATA_FORMAT_R64G64B64A64_SINT:
	case DATA_FORMAT_R64G64B64A64_SFLOAT:
		return 32;
	default:
		return 0;
	}
}

/****************/
/**** SHADER ****/
/****************/

const char* RenderingDeviceCommons::SHADER_STAGE_NAMES[SHADER_STAGE_MAX] = {
	"Vertex",
	"Fragment",
	"TesselationControl",
	"TesselationEvaluation",
	"Compute",
};

Error RDShaderFile::parse_versions_from_text(const String& p_text, const String p_defines,
	OpenIncludeFunction p_include_func, void* p_include_func_userdata)
{
	Vector<String> lines = p_text.split("\n");

	bool reading_versions = false;
	bool stage_found[RDC::SHADER_STAGE_MAX] = {};
	RDC::ShaderStage stage = RDC::SHADER_STAGE_MAX;
	static const char* stage_str[RDC::SHADER_STAGE_MAX] = {
		"vertex",
		"fragment",
		"tesselation_control",
		"tesselation_evaluation",
		"compute",
		"raygen",
		"any_hit",
		"closest_hit",
		"miss",
		"intersection",
	};
	String stage_code[RDC::SHADER_STAGE_MAX];
	int stages_found = 0;
	HashMap<String, String> version_texts;

	versions.clear();
	base_error = "";

	for (int lidx = 0; lidx < lines.size(); lidx++) {
		String line = lines[lidx];

		{
			String ls = line.strip_edges();
			if (ls.begins_with("#[") && ls.ends_with("]")) {
				String section = ls.substr(2, ls.length() - 3).strip_edges();
				if (section == "versions") {
					if (stages_found) {
						base_error =
							"Invalid shader file, #[versions] must be the first section found.";
						break;
					}
					reading_versions = true;
				}
				else {
					for (int i = 0; i < RDC::SHADER_STAGE_MAX; i++) {
						if (section == stage_str[i]) {
							if (stage_found[i]) {
								base_error = "Invalid shader file, stage appears twice: " + section;
								break;
							}

							stage_found[i] = true;
							stages_found++;

							stage = RDC::ShaderStage(i);
							reading_versions = false;
							break;
						}
					}

					if (!base_error.is_empty()) {
						break;
					}
				}

				continue;
			}
		}

		if (stage == RDC::SHADER_STAGE_MAX && !line.strip_edges().is_empty()) {
			line = line.strip_edges();
			if (line.begins_with("//") || line.begins_with("/*")) {
				continue; // assuming comment (single line)
			}
		}

		if (reading_versions) {
			String l = line.strip_edges();
			if (!l.is_empty()) {
				if (!l.contains_char('=')) {
					base_error = "Missing `=` in '" + l +
								 "'. Version syntax is `version = \"<defines with C escaping>\";`.";
					break;
				}
				if (!l.contains_char(';')) {
					// We don't require a semicolon per se, but it's needed for clang-format to
					// handle things properly.
					base_error = "Missing `;` in '" + l +
								 "'. Version syntax is `version = \"<defines with C escaping>\";`.";
					break;
				}
				Vector<String> slices = l.get_slicec(';', 0).split("=");
				String version = slices[0].strip_edges();
				if (!version.is_valid_ascii_identifier()) {
					base_error =
						"Version names must be valid identifiers, found '" + version + "' instead.";
					break;
				}
				String define = slices[1].strip_edges();
				if (!define.begins_with("\"") || !define.ends_with("\"")) {
					base_error =
						"Version text must be quoted using \"\", instead found '" + define + "'.";
					break;
				}
				define = "\n" + define.substr(1, define.length() - 2).c_unescape() +
						 "\n"; // Add newline before and after just in case.

				version_texts[version] = define + "\n" + p_defines;
			}
		}
		else {
			if (stage == RDC::SHADER_STAGE_MAX && !line.strip_edges().is_empty()) {
				base_error = "Text was found that does not belong to a valid section: " + line;
				break;
			}

			if (stage != RDC::SHADER_STAGE_MAX) {
				if (line.strip_edges().begins_with("#include")) {
					if (p_include_func) {
						// process include
						String include = line.replace("#include", "").strip_edges();
						if (!include.begins_with("\"") || !include.ends_with("\"")) {
							base_error = "Malformed #include syntax, expected #include \"<path>\", "
										 "found instead: " +
										 include;
							break;
						}
						include = include.substr(1, include.length() - 2).strip_edges();

						String include_code = ShaderIncludeDB::get_built_in_include_file(include);
						if (!include_code.is_empty()) {
							stage_code[stage] += "\n" + include_code + "\n";
						}
						else {
							String include_text = p_include_func(include, p_include_func_userdata);
							if (!include_text.is_empty()) {
								stage_code[stage] += "\n" + include_text + "\n";
							}
							else {
								base_error = "#include failed for file '" + include + "'.";
							}
						}
					}
					else {
						base_error = "#include used, but no include function provided.";
					}
				}
				else {
					stage_code[stage] += line + "\n";
				}
			}
		}
	}

	if (base_error.is_empty()) {
		if (stage_found[RDC::SHADER_STAGE_COMPUTE] && stages_found > 1) {
			ERR_FAIL_V_MSG(ERR_PARSE_ERROR,
				"When writing compute shaders, [compute] mustbe the only stage present.");
		}

		if (version_texts.is_empty()) {
			version_texts[""] = ""; // make sure a default version exists
		}

		bool errors_found = false;

		/* STEP 2, Compile the versions, add to shader file */

		for (const KeyValue<String, String>& E : version_texts) {
			RDShaderSPIRV bytecode;

			for (int i = 0; i < RDC::SHADER_STAGE_MAX; i++) {
				String code = stage_code[i];
				if (code.is_empty()) {
					continue;
				}
				code = code.replace("VERSION_DEFINES", E.value);
				String error;
#ifdef MODULE_GLSLANG_ENABLED
				Vector<uint8_t> spirv = compile_glslang_shader(RDC::ShaderStage(i),
					ShaderIncludeDB::parse_include_files(code),
					RDC::SHADER_LANGUAGE_VULKAN_VERSION_1_1, RDC::SHADER_SPIRV_VERSION_1_4, &error);
				bytecode.first[i] = spirv;
#else
				error = "Shader compilation is not supported because glslang was not enabled.";
#endif
				if (!error.is_empty()) {
					error += String() + "\n\nStage '" + stage_str[i] + "' source code: \n\n";
					Vector<String> sclines = code.split("\n");
					for (int j = 0; j < sclines.size(); j++) {
						error += itos(j + 1) + "\t\t" + sclines[j] + "\n";
					}
					errors_found = true;
				}
				bytecode.second[i] = error;
			}

			set_bytecode(bytecode, E.key);
		}

		return errors_found ? ERR_PARSE_ERROR : OK;
	}
	else {
		return ERR_PARSE_ERROR;
	}
}

/**************/
/**** MISC ****/
/**************/

uint64_t RenderingDeviceDriver::api_trait_get(ApiTrait p_trait)
{
	// Sensible canonical defaults.
	switch (p_trait) {
	case API_TRAIT_HONORS_PIPELINE_BARRIERS:
		return 1;
	case API_TRAIT_SHADER_CHANGE_INVALIDATION:
		return SHADER_CHANGE_INVALIDATION_ALL_BOUND_UNIFORM_SETS;
	case API_TRAIT_TEXTURE_TRANSFER_ALIGNMENT:
		return 1;
	case API_TRAIT_TEXTURE_DATA_ROW_PITCH_STEP:
		return 1;
	case API_TRAIT_SECONDARY_VIEWPORT_SCISSOR:
		return 1;
	case API_TRAIT_CLEARS_WITH_COPY_ENGINE:
		return true;
	case API_TRAIT_USE_GENERAL_IN_COPY_QUEUES:
		return false;
	case API_TRAIT_BUFFERS_REQUIRE_TRANSITIONS:
		return false;
	case API_TRAIT_TEXTURE_OUTPUTS_REQUIRE_CLEARS:
		return false;
	default:
		ERR_FAIL_V(0);
	}
}

RenderingDeviceDriver::~RenderingDeviceDriver() {}

RenderingContextDriver::~RenderingContextDriver() {}

RenderingContextDriver::SurfaceID RenderingContextDriver::surface_get_from_window(
	DisplayServerEnums::WindowID p_window) const
{
	HashMap<DisplayServerEnums::WindowID, SurfaceID>::ConstIterator it =
		window_surface_map.find(p_window);
	if (it != window_surface_map.end()) {
		return it->value;
	}
	else {
		return SurfaceID();
	}
}

Error RenderingContextDriver::window_create(
	DisplayServerEnums::WindowID p_window, const void* p_platform_data)
{
	SurfaceID surface = surface_create(p_platform_data);
	if (surface != 0) {
		window_surface_map[p_window] = surface;
		return OK;
	}
	else {
		return ERR_CANT_CREATE;
	}
}

void RenderingContextDriver::window_set_size(
	DisplayServerEnums::WindowID p_window, uint32_t p_width, uint32_t p_height)
{
	SurfaceID surface = surface_get_from_window(p_window);
	if (surface) {
		surface_set_size(surface, p_width, p_height);
	}
}

void RenderingContextDriver::window_set_vsync_mode(
	DisplayServerEnums::WindowID p_window, DisplayServerEnums::VSyncMode p_vsync_mode)
{
	SurfaceID surface = surface_get_from_window(p_window);
	if (surface) {
		surface_set_vsync_mode(surface, p_vsync_mode);
	}
}

DisplayServerEnums::VSyncMode RenderingContextDriver::window_get_vsync_mode(
	DisplayServerEnums::WindowID p_window) const
{
	SurfaceID surface = surface_get_from_window(p_window);
	if (surface) {
		return surface_get_vsync_mode(surface);
	}
	else {
		return DisplayServerEnums::VSYNC_DISABLED;
	}
}

void RenderingContextDriver::window_set_hdr_output_enabled(
	DisplayServerEnums::WindowID p_window, bool p_enabled)
{
	SurfaceID surface = surface_get_from_window(p_window);
	if (surface) {
		surface_set_hdr_output_enabled(surface, p_enabled);
	}
}

bool RenderingContextDriver::window_get_hdr_output_enabled(
	DisplayServerEnums::WindowID p_window) const
{
	SurfaceID surface = surface_get_from_window(p_window);
	if (surface) {
		return surface_get_hdr_output_enabled(surface);
	}
	else {
		return false;
	}
}

void RenderingContextDriver::window_set_hdr_output_reference_luminance(
	DisplayServerEnums::WindowID p_window, float p_reference_luminance)
{
	SurfaceID surface = surface_get_from_window(p_window);
	if (surface) {
		surface_set_hdr_output_reference_luminance(surface, p_reference_luminance);
	}
}

float RenderingContextDriver::window_get_hdr_output_reference_luminance(
	DisplayServerEnums::WindowID p_window) const
{
	SurfaceID surface = surface_get_from_window(p_window);
	if (surface) {
		return surface_get_hdr_output_reference_luminance(surface);
	}
	else {
		return 0.0f;
	}
}

void RenderingContextDriver::window_set_hdr_output_max_luminance(
	DisplayServerEnums::WindowID p_window, float p_max_luminance)
{
	SurfaceID surface = surface_get_from_window(p_window);
	if (surface) {
		surface_set_hdr_output_max_luminance(surface, p_max_luminance);
	}
}

float RenderingContextDriver::window_get_hdr_output_max_luminance(
	DisplayServerEnums::WindowID p_window) const
{
	SurfaceID surface = surface_get_from_window(p_window);
	if (surface) {
		return surface_get_hdr_output_max_luminance(surface);
	}
	else {
		return 0.0f;
	}
}

void RenderingContextDriver::window_set_hdr_output_linear_luminance_scale(
	DisplayServerEnums::WindowID p_window, float p_linear_luminance_scale)
{
	SurfaceID surface = surface_get_from_window(p_window);
	if (surface) {
		surface_set_hdr_output_linear_luminance_scale(surface, p_linear_luminance_scale);
	}
}

float RenderingContextDriver::window_get_hdr_output_linear_luminance_scale(
	DisplayServerEnums::WindowID p_window) const
{
	SurfaceID surface = surface_get_from_window(p_window);
	if (surface) {
		return surface_get_hdr_output_linear_luminance_scale(surface);
	}
	else {
		return 0.0f;
	}
}

float RenderingContextDriver::window_get_output_max_linear_value(
	DisplayServerEnums::WindowID p_window) const
{
	SurfaceID surface = surface_get_from_window(p_window);
	if (surface) {
		if (surface_get_hdr_output_enabled(surface)) {
			return surface_get_hdr_output_max_value(surface);
		}
	}
	return 1.0f; // SDR
}

void RenderingContextDriver::window_destroy(DisplayServerEnums::WindowID p_window)
{
	SurfaceID surface = surface_get_from_window(p_window);
	if (surface) {
		surface_destroy(surface);
	}

	window_surface_map.erase(p_window);
}

String RenderingContextDriver::get_driver_and_device_memory_report() const
{
	String report;

	const uint32_t num_tracked_obj_types = static_cast<uint32_t>(get_tracked_object_type_count());

	report += "=== Driver Memory Report ===";

	report += "\nLaunch with --extra-gpu-memory-tracking and build with "
			  "DEBUG_ENABLED for this functionality to work.";
	report += "\nDevice memory may be unavailable if the API does not support it"
			  "(e.g. VK_EXT_device_memory_report is unsupported).";
	report += "\n";

	report += "\nTotal Driver Memory:";
	report += String::num_real(double(get_driver_total_memory()) / (1024.0 * 1024.0));
	report += " MB";
	report += "\nTotal Driver Num Allocations: ";
	report += String::num_uint64(get_driver_allocation_count());

	report += "\nTotal Device Memory:";
	report += String::num_real(double(get_device_total_memory()) / (1024.0 * 1024.0));
	report += " MB";
	report += "\nTotal Device Num Allocations: ";
	report += String::num_uint64(get_device_allocation_count());

	report += "\n\nMemory use by object type (CSV format):";
	report += "\n\nCategory; Driver memory in MB; Driver Allocation Count; "
			  "Device memory in MB; Device Allocation Count";

	for (uint32_t i = 0u; i < num_tracked_obj_types; ++i) {
		report += "\n";
		report += get_tracked_object_name(i);
		report += ";";
		report += String::num_real(double(get_driver_memory_by_object_type(i)) / (1024.0 * 1024.0));
		report += ";";
		report += String::num_uint64(get_driver_allocs_by_object_type(i));
		report += ";";
		report += String::num_real(double(get_device_memory_by_object_type(i)) / (1024.0 * 1024.0));
		report += ";";
		report += String::num_uint64(get_device_allocs_by_object_type(i));
	}

	return report;
}

const char* RenderingContextDriver::get_tracked_object_name(uint32_t p_type_index) const
{
	return "Tracking Unsupported by API";
}

uint64_t RenderingContextDriver::get_tracked_object_type_count() const { return 0; }

uint64_t RenderingContextDriver::get_driver_total_memory() const { return 0; }

uint64_t RenderingContextDriver::get_driver_allocation_count() const { return 0; }

uint64_t RenderingContextDriver::get_driver_memory_by_object_type(uint32_t) const { return 0; }

uint64_t RenderingContextDriver::get_driver_allocs_by_object_type(uint32_t) const { return 0; }

uint64_t RenderingContextDriver::get_device_total_memory() const { return 0; }

uint64_t RenderingContextDriver::get_device_allocation_count() const { return 0; }

uint64_t RenderingContextDriver::get_device_memory_by_object_type(uint32_t) const { return 0; }

uint64_t RenderingContextDriver::get_device_allocs_by_object_type(uint32_t) const { return 0; }

static inline uint32_t aligned_to(uint32_t p_size, uint32_t p_alignment)
{
	if (p_size % p_alignment) {
		return p_size + (p_alignment - (p_size % p_alignment));
	}
	else {
		return p_size;
	}
}

// ---------------------------------------------------------------------------
// RenderingShaderContainer
// ---------------------------------------------------------------------------

template <class T>
const T& RenderingShaderContainer::ReflectSymbol<T>::get_spv_reflect(RDC::ShaderStage p_stage) const
{
	const T* info = _spv_reflect[get_index_for_stage(p_stage)];
	DEV_ASSERT(info != nullptr); // Caller is expected to specify valid shader stages
	return *info;
}

template <typename T>
void RenderingShaderContainer::ReflectSymbol<T>::set_spv_reflect(
	RDC::ShaderStage p_stage, const T* p_spv)
{
}

RenderingShaderContainer::ReflectShaderStage::ReflectShaderStage()
{
	_module = memnew(SpvReflectShaderModule);
	memset(_module, 0, sizeof(SpvReflectShaderModule));
}

RenderingShaderContainer::ReflectShaderStage::~ReflectShaderStage()
{
	spvReflectDestroyShaderModule(_module);
	memdelete(_module);
	_module = nullptr;
}

const SpvReflectShaderModule& RenderingShaderContainer::ReflectShaderStage::module() const
{
	return *_module;
}

const Span<uint32_t> RenderingShaderContainer::ReflectShaderStage::spirv() const
{
	return _spirv_data.span().reinterpret<uint32_t>();
}

uint32_t RenderingShaderContainer::_from_bytes_header_extra_data(const uint8_t* p_bytes)
{
	return 0;
}

uint32_t RenderingShaderContainer::_from_bytes_reflection_extra_data(const uint8_t* p_bytes)
{
	return 0;
}

uint32_t RenderingShaderContainer::_from_bytes_reflection_binding_uniform_extra_data_start(
	const uint8_t* p_bytes)
{
	return 0;
}

uint32_t RenderingShaderContainer::_from_bytes_reflection_binding_uniform_extra_data(
	const uint8_t* p_bytes, uint32_t p_index)
{
	return 0;
}

uint32_t RenderingShaderContainer::_from_bytes_reflection_specialization_extra_data_start(
	const uint8_t* p_bytes)
{
	return 0;
}

uint32_t RenderingShaderContainer::_from_bytes_reflection_specialization_extra_data(
	const uint8_t* p_bytes, uint32_t p_index)
{
	return 0;
}

uint32_t RenderingShaderContainer::_from_bytes_shader_extra_data_start(const uint8_t* p_bytes)
{
	return 0;
}

uint32_t RenderingShaderContainer::_from_bytes_shader_extra_data(
	const uint8_t* p_bytes, uint32_t p_index)
{
	return 0;
}

uint32_t RenderingShaderContainer::_from_bytes_footer_extra_data(const uint8_t* p_bytes)
{
	return 0;
}

uint32_t RenderingShaderContainer::_to_bytes_header_extra_data(uint8_t*) const { return 0; }

uint32_t RenderingShaderContainer::_to_bytes_reflection_extra_data(uint8_t*) const { return 0; }

uint32_t RenderingShaderContainer::_to_bytes_reflection_binding_uniform_extra_data(
	uint8_t*, uint32_t) const
{
	return 0;
}

uint32_t RenderingShaderContainer::_to_bytes_reflection_specialization_extra_data(
	uint8_t*, uint32_t) const
{
	return 0;
}

uint32_t RenderingShaderContainer::_to_bytes_shader_extra_data(uint8_t*, uint32_t) const
{
	return 0;
}

uint32_t RenderingShaderContainer::_to_bytes_footer_extra_data(uint8_t*) const { return 0; }

void RenderingShaderContainer::_set_from_shader_reflection_post(const ReflectShader& p_shader)
{
	// Do nothing.
}

static RenderingDeviceCommons::TextureType _spv_image_dim_to_texture_type(
	SpvDim p_dim, bool p_arrayed)
{
	switch (p_dim) {
	case SpvDim1D:
		return p_arrayed ? RenderingDeviceCommons::TEXTURE_TYPE_1D_ARRAY
						 : RenderingDeviceCommons::TEXTURE_TYPE_1D;
	case SpvDim2D:
		return p_arrayed ? RenderingDeviceCommons::TEXTURE_TYPE_2D_ARRAY
						 : RenderingDeviceCommons::TEXTURE_TYPE_2D;
	case SpvDim3D:
		return RenderingDeviceCommons::TEXTURE_TYPE_3D;
	case SpvDimCube:
		return p_arrayed ? RenderingDeviceCommons::TEXTURE_TYPE_CUBE_ARRAY
						 : RenderingDeviceCommons::TEXTURE_TYPE_CUBE;
	default:
		return RenderingDeviceCommons::TEXTURE_TYPE_MAX;
	}
}

static RenderingDeviceCommons::DataFormat _spv_image_format_to_data_format(
	const SpvImageFormat p_format)
{
	using RDC = RenderingDeviceCommons;
	switch (p_format) {
	case SpvImageFormatUnknown:
		return RDC::DATA_FORMAT_MAX;
	case SpvImageFormatRgba32f:
		return RDC::DATA_FORMAT_R32G32B32A32_SFLOAT;
	case SpvImageFormatRgba16f:
		return RDC::DATA_FORMAT_R16G16B16A16_SFLOAT;
	case SpvImageFormatR32f:
		return RDC::DATA_FORMAT_R32_SFLOAT;
	case SpvImageFormatRgba8:
		return RDC::DATA_FORMAT_R8G8B8A8_UNORM;
	case SpvImageFormatRgba8Snorm:
		return RDC::DATA_FORMAT_R8G8B8A8_SNORM;
	case SpvImageFormatRg32f:
		return RDC::DATA_FORMAT_R32G32_SFLOAT;
	case SpvImageFormatRg16f:
		return RDC::DATA_FORMAT_R16G16_SFLOAT;
	case SpvImageFormatR11fG11fB10f:
		return RDC::DATA_FORMAT_B10G11R11_UFLOAT_PACK32;
	case SpvImageFormatR16f:
		return RDC::DATA_FORMAT_R16_SFLOAT;
	case SpvImageFormatRgba16:
		return RDC::DATA_FORMAT_R16G16B16A16_UNORM;
	case SpvImageFormatRgb10A2:
		return RDC::DATA_FORMAT_A2B10G10R10_UNORM_PACK32;
	case SpvImageFormatRg16:
		return RDC::DATA_FORMAT_R16G16_UNORM;
	case SpvImageFormatRg8:
		return RDC::DATA_FORMAT_R8G8_UNORM;
	case SpvImageFormatR16:
		return RDC::DATA_FORMAT_R16_UNORM;
	case SpvImageFormatR8:
		return RDC::DATA_FORMAT_R8_UNORM;
	case SpvImageFormatRgba16Snorm:
		return RDC::DATA_FORMAT_R16G16B16A16_SNORM;
	case SpvImageFormatRg16Snorm:
		return RDC::DATA_FORMAT_R16G16_SNORM;
	case SpvImageFormatRg8Snorm:
		return RDC::DATA_FORMAT_R8G8_SNORM;
	case SpvImageFormatR16Snorm:
		return RDC::DATA_FORMAT_R16_SNORM;
	case SpvImageFormatR8Snorm:
		return RDC::DATA_FORMAT_R8_SNORM;
	case SpvImageFormatRgba32i:
		return RDC::DATA_FORMAT_R32G32B32A32_SINT;
	case SpvImageFormatRgba16i:
		return RDC::DATA_FORMAT_R16G16B16A16_SINT;
	case SpvImageFormatRgba8i:
		return RDC::DATA_FORMAT_R8G8B8A8_SINT;
	case SpvImageFormatR32i:
		return RDC::DATA_FORMAT_R32_SINT;
	case SpvImageFormatRg32i:
		return RDC::DATA_FORMAT_R32G32_SINT;
	case SpvImageFormatRg16i:
		return RDC::DATA_FORMAT_R16G16_SINT;
	case SpvImageFormatRg8i:
		return RDC::DATA_FORMAT_R8G8_SINT;
	case SpvImageFormatR16i:
		return RDC::DATA_FORMAT_R16_SINT;
	case SpvImageFormatR8i:
		return RDC::DATA_FORMAT_R8_SINT;
	case SpvImageFormatRgba32ui:
		return RDC::DATA_FORMAT_R32G32B32A32_UINT;
	case SpvImageFormatRgba16ui:
		return RDC::DATA_FORMAT_R16G16B16A16_UINT;
	case SpvImageFormatRgba8ui:
		return RDC::DATA_FORMAT_R8G8B8A8_UINT;
	case SpvImageFormatR32ui:
		return RDC::DATA_FORMAT_R32_UINT;
	case SpvImageFormatRgb10a2ui:
		return RDC::DATA_FORMAT_A2B10G10R10_UINT_PACK32;
	case SpvImageFormatRg32ui:
		return RDC::DATA_FORMAT_R32G32_UINT;
	case SpvImageFormatRg16ui:
		return RDC::DATA_FORMAT_R16G16_UINT;
	case SpvImageFormatRg8ui:
		return RDC::DATA_FORMAT_R8G8_UINT;
	case SpvImageFormatR16ui:
		return RDC::DATA_FORMAT_R16_UINT;
	case SpvImageFormatR8ui:
		return RDC::DATA_FORMAT_R8_UINT;
	case SpvImageFormatR64ui:
		return RDC::DATA_FORMAT_R64_UINT;
	case SpvImageFormatR64i:
		return RDC::DATA_FORMAT_R64_SINT;
	case SpvImageFormatMax:
		return RDC::DATA_FORMAT_MAX;
	}
	return RDC::DATA_FORMAT_MAX;
}

Error RenderingShaderContainer::reflect_spirv(
	const String& p_shader_name, Span<RDC::ShaderStageSPIRVData> p_spirv, ReflectShader& r_shader)
{
	ReflectShader& reflection = r_shader;

	shader_name = p_shader_name.utf8();

	const uint32_t spirv_size = p_spirv.size() + 0;

	LocalVector<ReflectShaderStage>& r_refl = r_shader.shader_stages;
	r_refl.resize(spirv_size);

	bool pipeline_type_detected = false;
	for (uint32_t i = 0; i < spirv_size; i++) {
		RDC::ShaderStage stage = p_spirv[i].first;
		RDC::ShaderStage stage_flag = (RDC::ShaderStage)(1 << stage);
		r_refl[i].shader_stage = stage;
		r_refl[i]._spirv_data = p_spirv[i].second.first;

		RDC::PipelineType pipeline_type = {};
		switch (stage) {
		case RDC::SHADER_STAGE_VERTEX:
		case RDC::SHADER_STAGE_FRAGMENT:
		case RDC::SHADER_STAGE_TESSELATION_CONTROL:
		case RDC::SHADER_STAGE_TESSELATION_EVALUATION:
			pipeline_type = RDC::PIPELINE_TYPE_RASTERIZATION;
			break;
		case RDC::SHADER_STAGE_COMPUTE:
			pipeline_type = RDC::PIPELINE_TYPE_COMPUTE;
			break;
		case RDC::SHADER_STAGE_RAYGEN:
		case RDC::SHADER_STAGE_ANY_HIT:
		case RDC::SHADER_STAGE_CLOSEST_HIT:
		case RDC::SHADER_STAGE_MISS:
		case RDC::SHADER_STAGE_INTERSECTION:
			pipeline_type = RDC::PIPELINE_TYPE_RAYTRACING;
			break;
		default:
			DEV_ASSERT(false && "Unknown shader stage.");
		}

		if (pipeline_type_detected) {
			ERR_FAIL_COND_V_MSG(r_shader.pipeline_type != pipeline_type, FAILED,
				"Shader stages of different pipeline types cannot be mixed in the same shader "
				"container.");
		}
		else {
			r_shader.pipeline_type = pipeline_type;
			pipeline_type_detected = true;
		}

		const Vector<uint64_t>& dynamic_buffers = p_spirv[i].second.second;

		if (stage == RDC::SHADER_STAGE_COMPUTE) {
			ERR_FAIL_COND_V_MSG(spirv_size != 1, FAILED,
				"Compute shaders can only receive one stage, dedicated to compute.");
		}
		reflection.stages_bits |= (1 << stage);

		// We make all raytracing stages visible to make our lives easier when creating raytracing
		// pipelines. This makes no practical difference in current graphics drivers, since Vulkan
		// is the outlier.
		uint32_t uniform_stage_flags;
		if (pipeline_type == RDC::PIPELINE_TYPE_RAYTRACING) {
			uniform_stage_flags = RDC::SHADER_STAGE_RAYGEN | RDC::SHADER_STAGE_ANY_HIT |
								  RDC::SHADER_STAGE_CLOSEST_HIT | RDC::SHADER_STAGE_MISS |
								  RDC::SHADER_STAGE_INTERSECTION;
		}
		else {
			uniform_stage_flags = stage_flag;
		}

		{
			SpvReflectShaderModule& module = *r_refl.ptr()[i]._module;
			const uint8_t* spirv = p_spirv[i].second.first.ptr();
			SpvReflectResult result = spvReflectCreateShaderModule2(
				SPV_REFLECT_MODULE_FLAG_NO_COPY, p_spirv[i].second.first.size(), spirv, &module);
			ERR_FAIL_COND_V_MSG(result != SPV_REFLECT_RESULT_SUCCESS, FAILED,
				"Reflection of SPIR-V shader stage '" +
					String(RDC::SHADER_STAGE_NAMES[p_spirv[i].first]) +
					"' failed parsing shader.");

			for (uint32_t j = 0; j < module.capability_count; j++) {
				if (module.capabilities[j].value == SpvCapabilityMultiView) {
					reflection.has_multiview = true;
					break;
				}
			}

			if (reflection.is_compute()) {
				reflection.compute_local_size[0] = module.entry_points->local_size.x;
				reflection.compute_local_size[1] = module.entry_points->local_size.y;
				reflection.compute_local_size[2] = module.entry_points->local_size.z;
			}
			uint32_t binding_count = 0;
			result = spvReflectEnumerateDescriptorBindings(&module, &binding_count, nullptr);
			ERR_FAIL_COND_V_MSG(result != SPV_REFLECT_RESULT_SUCCESS, FAILED,
				"Reflection of SPIR-V shader stage '" +
					String(RDC::SHADER_STAGE_NAMES[p_spirv[i].first]) +
					"' failed enumerating descriptor bindings.");

			if (binding_count > 0) {
				// Parse bindings.

				Vector<SpvReflectDescriptorBinding*> bindings;
				bindings.resize(binding_count);
				result =
					spvReflectEnumerateDescriptorBindings(&module, &binding_count, bindings.ptrw());

				ERR_FAIL_COND_V_MSG(result != SPV_REFLECT_RESULT_SUCCESS, FAILED,
					"Reflection of SPIR-V shader stage '" +
						String(RDC::SHADER_STAGE_NAMES[p_spirv[i].first]) +
						"' failed getting descriptor bindings.");

				for (uint32_t j = 0; j < binding_count; j++) {
					const SpvReflectDescriptorBinding& binding = *bindings[j];

					ReflectUniform uniform;
					uniform.set_spv_reflect(stage, &binding);

					bool need_array_dimensions = false;
					bool need_block_size = false;
					bool may_be_writable = false;
					bool is_image = false;

					switch (binding.descriptor_type) {
					case SPV_REFLECT_DESCRIPTOR_TYPE_SAMPLER: {
						uniform.type = RDC::UNIFORM_TYPE_SAMPLER;
						need_array_dimensions = true;
					} break;
					case SPV_REFLECT_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER: {
						uniform.type = RDC::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE;
						need_array_dimensions = true;
						is_image = true;
					} break;
					case SPV_REFLECT_DESCRIPTOR_TYPE_SAMPLED_IMAGE: {
						uniform.type = RDC::UNIFORM_TYPE_TEXTURE;
						need_array_dimensions = true;
						is_image = true;
					} break;
					case SPV_REFLECT_DESCRIPTOR_TYPE_STORAGE_IMAGE: {
						uniform.type = RDC::UNIFORM_TYPE_IMAGE;
						need_array_dimensions = true;
						may_be_writable = true;
						is_image = true;
					} break;
					case SPV_REFLECT_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER: {
						uniform.type = RDC::UNIFORM_TYPE_TEXTURE_BUFFER;
						need_array_dimensions = true;
						is_image = true;
					} break;
					case SPV_REFLECT_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER: {
						uniform.type = RDC::UNIFORM_TYPE_IMAGE_BUFFER;
						need_array_dimensions = true;
						may_be_writable = true;
						is_image = true;
					} break;
					case SPV_REFLECT_DESCRIPTOR_TYPE_UNIFORM_BUFFER: {
						const uint64_t key =
							ShaderRD::encode_dynamic_buffer(binding.set, binding.binding);
						if (dynamic_buffers.has(key)) {
							uniform.type = RDC::UNIFORM_TYPE_UNIFORM_BUFFER_DYNAMIC;
							reflection.has_dynamic_buffers = true;
						}
						else {
							uniform.type = RDC::UNIFORM_TYPE_UNIFORM_BUFFER;
						}
						need_block_size = true;
					} break;
					case SPV_REFLECT_DESCRIPTOR_TYPE_STORAGE_BUFFER: {
						const uint64_t key =
							ShaderRD::encode_dynamic_buffer(binding.set, binding.binding);
						if (dynamic_buffers.has(key)) {
							uniform.type = RDC::UNIFORM_TYPE_STORAGE_BUFFER_DYNAMIC;
							reflection.has_dynamic_buffers = true;
						}
						else {
							uniform.type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
						}
						need_block_size = true;
						may_be_writable = true;
					} break;
					case SPV_REFLECT_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC: {
						ERR_PRINT("Dynamic uniform buffer not supported.");
						continue;
					} break;
					case SPV_REFLECT_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC: {
						ERR_PRINT("Dynamic storage buffer not supported.");
						continue;
					} break;
					case SPV_REFLECT_DESCRIPTOR_TYPE_INPUT_ATTACHMENT: {
						uniform.type = RDC::UNIFORM_TYPE_INPUT_ATTACHMENT;
						need_array_dimensions = true;
						is_image = true;
					} break;
					case SPV_REFLECT_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR: {
						uniform.type = RDC::UNIFORM_TYPE_ACCELERATION_STRUCTURE;
					} break;
					}

					if (need_array_dimensions) {
						uniform.length = 1;
						for (uint32_t k = 0; k < binding.array.dims_count; k++) {
							uniform.length *= binding.array.dims[k];
						}
					}
					else if (need_block_size) {
						uniform.length = binding.block.size;
					}
					else {
						uniform.length = 0;
					}

					if (may_be_writable) {
						if (binding.descriptor_type == SPV_REFLECT_DESCRIPTOR_TYPE_STORAGE_IMAGE) {
							uniform.writable =
								!(binding.decoration_flags & SPV_REFLECT_DECORATION_NON_WRITABLE);
						}
						else {
							uniform.writable =
								!(binding.decoration_flags & SPV_REFLECT_DECORATION_NON_WRITABLE) &&
								!(binding.block.decoration_flags &
									SPV_REFLECT_DECORATION_NON_WRITABLE);
						}
					}
					else {
						uniform.writable = false;
					}

					// Gather the texture type and format for runtime validation when creating
					// uniform sets. We cannot enforce the type for input attachments since they do
					// not indicate whether the texture is 2D or 2D array for multiview.
					if (is_image &&
						binding.descriptor_type != SPV_REFLECT_DESCRIPTOR_TYPE_INPUT_ATTACHMENT) {
						uniform.texture_type = _spv_image_dim_to_texture_type(
							binding.image.dim, binding.image.arrayed);
						uniform.texture_format =
							_spv_image_format_to_data_format(binding.image.image_format);

						ERR_FAIL_COND_V_MSG(uniform.texture_type == RDC::TEXTURE_TYPE_MAX, FAILED,
							"On shader stage '" + String(RDC::SHADER_STAGE_NAMES[stage]) +
								"', uniform '" + binding.name +
								"' does not have a valid texture type.");
					}

					uniform.binding = binding.binding;
					uint32_t set = binding.set;

					ERR_FAIL_COND_V_MSG(set >= RDC::MAX_UNIFORM_SETS, FAILED,
						"On shader stage '" + String(RDC::SHADER_STAGE_NAMES[stage]) +
							"', uniform '" + binding.name + "' uses a set (" + itos(set) +
							") index larger than what is supported (" +
							itos(RDC::MAX_UNIFORM_SETS) + ").");

					if (set < (uint32_t)reflection.uniform_sets.size()) {
						// Check if this already exists.
						bool exists = false;
						for (uint32_t k = 0; k < reflection.uniform_sets[set].size(); k++) {
							if (reflection.uniform_sets[set][k].binding == uniform.binding) {
								// Already exists, verify that it's the same type.
								ERR_FAIL_COND_V_MSG(
									reflection.uniform_sets[set][k].type != uniform.type, FAILED,
									"On shader stage '" + String(RDC::SHADER_STAGE_NAMES[stage]) +
										"', uniform '" + binding.name +
										"' trying to reuse location for set=" + itos(set) +
										", binding=" + itos(uniform.binding) +
										" with different uniform type.");

								// Also, verify that it's the same size.
								ERR_FAIL_COND_V_MSG(
									reflection.uniform_sets[set][k].length != uniform.length,
									FAILED,
									"On shader stage '" + String(RDC::SHADER_STAGE_NAMES[stage]) +
										"', uniform '" + binding.name +
										"' trying to reuse location for set=" + itos(set) +
										", binding=" + itos(uniform.binding) +
										" with different uniform size.");

								// Also, verify that it has the same writability.
								ERR_FAIL_COND_V_MSG(
									reflection.uniform_sets[set][k].writable != uniform.writable,
									FAILED,
									"On shader stage '" + String(RDC::SHADER_STAGE_NAMES[stage]) +
										"', uniform '" + binding.name +
										"' trying to reuse location for set=" + itos(set) +
										", binding=" + itos(uniform.binding) +
										" with different writability.");

								// Just append stage mask and return.
								reflection.uniform_sets[set][k].stages |= uniform_stage_flags;
								exists = true;
								break;
							}
						}

						if (exists) {
							continue; // Merged.
						}
					}

					uniform.stages |= uniform_stage_flags;

					if (set >= (uint32_t)reflection.uniform_sets.size()) {
						reflection.uniform_sets.resize(set + 1);
					}

					reflection.uniform_sets[set].push_back(uniform);
				}
			}

			{
				// Specialization constants.

				uint32_t sc_count = 0;
				result = spvReflectEnumerateSpecializationConstants(&module, &sc_count, nullptr);
				ERR_FAIL_COND_V_MSG(result != SPV_REFLECT_RESULT_SUCCESS, FAILED,
					"Reflection of SPIR-V shader stage '" +
						String(RDC::SHADER_STAGE_NAMES[p_spirv[i].first]) +
						"' failed enumerating specialization constants.");

				if (sc_count) {
					Vector<SpvReflectSpecializationConstant*> spec_constants;
					spec_constants.resize(sc_count);

					result = spvReflectEnumerateSpecializationConstants(
						&module, &sc_count, spec_constants.ptrw());
					ERR_FAIL_COND_V_MSG(result != SPV_REFLECT_RESULT_SUCCESS, FAILED,
						"Reflection of SPIR-V shader stage '" +
							String(RDC::SHADER_STAGE_NAMES[p_spirv[i].first]) +
							"' failed obtaining specialization constants.");

					for (uint32_t j = 0; j < sc_count; j++) {
						int32_t existing = -1;
						ReflectSpecializationConstant sconst;
						SpvReflectSpecializationConstant* spc = spec_constants[j];
						sconst.set_spv_reflect(stage, spc);

						if (spc->default_value_size != 4) {
							ERR_FAIL_V_MSG(FAILED,
								vformat("Reflection of SPIR-V shader stage '%s' failed because the "
										"specialization constant #%d's default value is not 4 "
										"bytes long (%d) and is currently not supported.",
									RDC::SHADER_STAGE_NAMES[p_spirv[i].first],
									spc->constant_id, spc->default_value_size));
						}

						sconst.constant_id = spc->constant_id;
						sconst.int_value = 0; // Clear previous value JIC.

						switch (spc->type_description->op) {
						case SpvOpTypeBool:
							sconst.type = RDC::PIPELINE_SPECIALIZATION_CONSTANT_TYPE_BOOL;
							sconst.bool_value = *(uint32_t*)(spc->default_value);
							break;
						case SpvOpTypeInt:
							sconst.type = RDC::PIPELINE_SPECIALIZATION_CONSTANT_TYPE_INT;
							sconst.int_value = *(uint32_t*)(spc->default_value);
							break;
						case SpvOpTypeFloat:
							sconst.type = RDC::PIPELINE_SPECIALIZATION_CONSTANT_TYPE_FLOAT;
							sconst.float_value = *(float*)(spc->default_value);
							break;
						default:
							ERR_FAIL_V_MSG(
								FAILED, vformat("Reflection of SPIR-V shader stage '%s' failed "
												"because the specialization constant #%d does not "
												"use a known operation (%d).",
											RDC::SHADER_STAGE_NAMES[p_spirv[i].first],
											spc->constant_id, spc->type_description->op));
							break;
						}

						sconst.stages |= (1 << stage);

						for (uint32_t k = 0; k < reflection.specialization_constants.size(); k++) {
							if (reflection.specialization_constants[k].constant_id ==
								sconst.constant_id) {
								ERR_FAIL_COND_V_MSG(
									reflection.specialization_constants[k].type != sconst.type,
									FAILED,
									"More than one specialization constant used for id (" +
										itos(sconst.constant_id) + "), but their types differ.");
								ERR_FAIL_COND_V_MSG(
									reflection.specialization_constants[k].int_value !=
										sconst.int_value,
									FAILED,
									"More than one specialization constant used for id (" +
										itos(sconst.constant_id) +
										"), but their default values differ.");
								existing = k;
								break;
							}
						}

						if (existing >= 0) {
							reflection.specialization_constants[existing].stages |= (1 << stage);
						}
						else {
							reflection.specialization_constants.push_back(sconst);
						}
					}

					reflection.specialization_constants.sort();
				}
			}

			if (stage == RDC::SHADER_STAGE_VERTEX || stage == RDC::SHADER_STAGE_FRAGMENT) {
				uint32_t iv_count = 0;
				result = spvReflectEnumerateInputVariables(&module, &iv_count, nullptr);
				ERR_FAIL_COND_V_MSG(result != SPV_REFLECT_RESULT_SUCCESS, FAILED,
					"Reflection of SPIR-V shader stage '" +
						String(RDC::SHADER_STAGE_NAMES[p_spirv[i].first]) +
						"' failed enumerating input variables.");

				if (iv_count) {
					Vector<SpvReflectInterfaceVariable*> input_vars;
					input_vars.resize(iv_count);

					result =
						spvReflectEnumerateInputVariables(&module, &iv_count, input_vars.ptrw());
					ERR_FAIL_COND_V_MSG(result != SPV_REFLECT_RESULT_SUCCESS, FAILED,
						"Reflection of SPIR-V shader stage '" +
							String(RDC::SHADER_STAGE_NAMES[p_spirv[i].first]) +
							"' failed obtaining input variables.");

					for (const SpvReflectInterfaceVariable* v : input_vars) {
						if (!v) {
							continue;
						}
						if (stage == RDC::SHADER_STAGE_VERTEX) {
							if (v->decoration_flags == 0) { // Regular input.
								reflection.vertex_input_mask |= (((uint64_t)1) << v->location);
							}
						}
						if (v->built_in == SpvBuiltInViewIndex) {
							reflection.has_multiview = true;
						}
					}
				}
			}

			if (stage == RDC::SHADER_STAGE_FRAGMENT) {
				uint32_t ov_count = 0;
				result = spvReflectEnumerateOutputVariables(&module, &ov_count, nullptr);
				ERR_FAIL_COND_V_MSG(result != SPV_REFLECT_RESULT_SUCCESS, FAILED,
					"Reflection of SPIR-V shader stage '" +
						String(RDC::SHADER_STAGE_NAMES[p_spirv[i].first]) +
						"' failed enumerating output variables.");

				if (ov_count) {
					Vector<SpvReflectInterfaceVariable*> output_vars;
					output_vars.resize(ov_count);

					result =
						spvReflectEnumerateOutputVariables(&module, &ov_count, output_vars.ptrw());
					ERR_FAIL_COND_V_MSG(result != SPV_REFLECT_RESULT_SUCCESS, FAILED,
						"Reflection of SPIR-V shader stage '" +
							String(RDC::SHADER_STAGE_NAMES[p_spirv[i].first]) +
							"' failed obtaining output variables.");

					for (const SpvReflectInterfaceVariable* refvar : output_vars) {
						if (!refvar) {
							continue;
						}
						if (refvar->built_in != SpvBuiltInFragDepth) {
							reflection.fragment_output_mask |= 1 << refvar->location;
						}
					}
				}
			}

			uint32_t pc_count = 0;
			result = spvReflectEnumeratePushConstantBlocks(&module, &pc_count, nullptr);
			ERR_FAIL_COND_V_MSG(result != SPV_REFLECT_RESULT_SUCCESS, FAILED,
				"Reflection of SPIR-V shader stage '" +
					String(RDC::SHADER_STAGE_NAMES[p_spirv[i].first]) +
					"' failed enumerating push constants.");

			if (pc_count) {
				ERR_FAIL_COND_V_MSG(pc_count > 1, FAILED,
					"Reflection of SPIR-V shader stage '" +
						String(RDC::SHADER_STAGE_NAMES[p_spirv[i].first]) +
						"': Only one push constant is supported, which should be the same across "
						"shader stages.");

				Vector<SpvReflectBlockVariable*> pconstants;
				pconstants.resize(pc_count);
				result =
					spvReflectEnumeratePushConstantBlocks(&module, &pc_count, pconstants.ptrw());
				ERR_FAIL_COND_V_MSG(result != SPV_REFLECT_RESULT_SUCCESS, FAILED,
					"Reflection of SPIR-V shader stage '" +
						String(RDC::SHADER_STAGE_NAMES[p_spirv[i].first]) +
						"' failed obtaining push constants.");

				ERR_FAIL_COND_V_MSG(reflection.push_constant_size &&
										reflection.push_constant_size != pconstants[0]->size,
					FAILED,
					"Reflection of SPIR-V shader stage '" +
						String(RDC::SHADER_STAGE_NAMES[p_spirv[i].first]) +
						"': Push constant block must be the same across shader stages.");

				reflection.push_constant_size = pconstants[0]->size;
				reflection.push_constant_stages |= uniform_stage_flags;
			}
		}
	}

	// Sort all uniform_sets by binding.
	for (uint32_t i = 0; i < reflection.uniform_sets.size(); i++) {
		reflection.uniform_sets[i].sort();
	}

	set_from_shader_reflection(reflection);

	return OK;
}

void RenderingShaderContainer::set_from_shader_reflection(const ReflectShader& p_reflection)
{
	reflection_binding_set_uniforms_count.clear();
	reflection_binding_set_uniforms_data.clear();
	reflection_specialization_data.clear();
	reflection_shader_stages.clear();

	reflection_data.vertex_input_mask = p_reflection.vertex_input_mask;
	reflection_data.fragment_output_mask = p_reflection.fragment_output_mask;
	reflection_data.specialization_constants_count = p_reflection.specialization_constants.size();
	reflection_data.pipeline_type = p_reflection.pipeline_type;
	reflection_data.has_multiview = p_reflection.has_multiview;
	reflection_data.has_dynamic_buffers = p_reflection.has_dynamic_buffers;
	reflection_data.compute_local_size[0] = p_reflection.compute_local_size[0];
	reflection_data.compute_local_size[1] = p_reflection.compute_local_size[1];
	reflection_data.compute_local_size[2] = p_reflection.compute_local_size[2];
	reflection_data.set_count = p_reflection.uniform_sets.size();
	reflection_data.push_constant_size = p_reflection.push_constant_size;
	reflection_data.push_constant_stages_mask = uint32_t(p_reflection.push_constant_stages);
	reflection_data.shader_name_len = shader_name.length();

	ReflectionBindingData binding_data;
	for (const ReflectDescriptorSet& uniform_set : p_reflection.uniform_sets) {
		for (const ReflectUniform& uniform : uniform_set) {
			binding_data.type = uint32_t(uniform.type);
			binding_data.binding = uniform.binding;
			binding_data.stages = uint32_t(uniform.stages);
			binding_data.length = uniform.length;
			binding_data.writable = uint32_t(uniform.writable);
			binding_data.texture_type = uniform.texture_type;
			binding_data.texture_format = uniform.texture_format;
			reflection_binding_set_uniforms_data.push_back(binding_data);
		}

		reflection_binding_set_uniforms_count.push_back(uniform_set.size());
	}

	ReflectionSpecializationData specialization_data;
	for (const ReflectSpecializationConstant& spec : p_reflection.specialization_constants) {
		specialization_data.type = uint32_t(spec.type);
		specialization_data.constant_id = spec.constant_id;
		specialization_data.int_value = spec.int_value;
		specialization_data.stage_flags = uint32_t(spec.stages);
		reflection_specialization_data.push_back(specialization_data);
	}

	for (uint32_t i = 0; i < RDC::SHADER_STAGE_MAX; i++) {
		if ((p_reflection.stages_bits & (1U << i)) != 0) {
			reflection_shader_stages.push_back(RDC::ShaderStage(i));
		}
	}

	reflection_data.stage_count = reflection_shader_stages.size();

	_set_from_shader_reflection_post(p_reflection);
}

bool RenderingShaderContainer::set_code_from_spirv(
	const String& p_shader_name, Span<RDC::ShaderStageSPIRVData> p_spirv)
{
	ReflectShader shader;
	ERR_FAIL_COND_V(reflect_spirv(p_shader_name, p_spirv, shader) != OK, false);
	return _set_code_from_spirv(shader);
}

RenderingDeviceCommons::ShaderReflection RenderingShaderContainer::get_shader_reflection() const
{
	RDC::ShaderReflection shader_refl;
	shader_refl.push_constant_size = reflection_data.push_constant_size;
	shader_refl.push_constant_stages = reflection_data.push_constant_stages_mask;
	shader_refl.vertex_input_mask = reflection_data.vertex_input_mask;
	shader_refl.fragment_output_mask = reflection_data.fragment_output_mask;
	shader_refl.pipeline_type = reflection_data.pipeline_type;
	shader_refl.has_multiview = reflection_data.has_multiview;
	shader_refl.has_dynamic_buffers = reflection_data.has_dynamic_buffers;
	shader_refl.compute_local_size[0] = reflection_data.compute_local_size[0];
	shader_refl.compute_local_size[1] = reflection_data.compute_local_size[1];
	shader_refl.compute_local_size[2] = reflection_data.compute_local_size[2];
	shader_refl.uniform_sets.resize(reflection_data.set_count);
	shader_refl.specialization_constants.resize(reflection_data.specialization_constants_count);
	shader_refl.stages_vector.resize(reflection_data.stage_count);

	DEV_ASSERT(
		reflection_binding_set_uniforms_count.size() == reflection_data.set_count &&
		"The amount of elements in the reflection and the shader container can't be different.");
	uint32_t uniform_index = 0;
	for (uint32_t i = 0; i < reflection_data.set_count; i++) {
		Vector<RDC::ShaderUniform>& uniform_set = shader_refl.uniform_sets.ptrw()[i];
		uint32_t uniforms_count = reflection_binding_set_uniforms_count[i];
		uniform_set.resize(uniforms_count);
		for (uint32_t j = 0; j < uniforms_count; j++) {
			const ReflectionBindingData& binding =
				reflection_binding_set_uniforms_data[uniform_index++];
			RDC::ShaderUniform& uniform = uniform_set.ptrw()[j];
			uniform.type = RDC::UniformType(binding.type);
			uniform.writable = binding.writable;
			uniform.length = binding.length;
			uniform.binding = binding.binding;
			uniform.stages = binding.stages;
			uniform.texture_type = binding.texture_type;
			uniform.texture_format = binding.texture_format;
		}
	}

	shader_refl.specialization_constants.resize(reflection_data.specialization_constants_count);
	for (uint32_t i = 0; i < reflection_data.specialization_constants_count; i++) {
		const ReflectionSpecializationData& spec = reflection_specialization_data[i];
		RDC::ShaderSpecializationConstant& sc = shader_refl.specialization_constants.ptrw()[i];
		sc.type = RDC::PipelineSpecializationConstantType(spec.type);
		sc.constant_id = spec.constant_id;
		sc.int_value = spec.int_value;
		sc.stages = spec.stage_flags;
	}

	shader_refl.stages_vector.resize(reflection_data.stage_count);
	for (uint32_t i = 0; i < reflection_data.stage_count; i++) {
		shader_refl.stages_vector.set(i, reflection_shader_stages[i]);
		shader_refl.stages_bits |= (1U << reflection_shader_stages[i]);
	}

	return shader_refl;
}

bool RenderingShaderContainer::from_bytes(const PackedByteArray& p_bytes)
{
	const uint64_t alignment = sizeof(uint32_t);
	const uint8_t* bytes_ptr = p_bytes.ptr();
	uint64_t bytes_offset = 0;

	// Read container header.
	ERR_FAIL_COND_V_MSG(int64_t(bytes_offset + sizeof(ContainerHeader)) > p_bytes.size(), false,
		"Not enough bytes for a container header in shader container.");
	const ContainerHeader& container_header = *(const ContainerHeader*)(&bytes_ptr[bytes_offset]);
	bytes_offset += sizeof(ContainerHeader);
	bytes_offset += _from_bytes_header_extra_data(&bytes_ptr[bytes_offset]);

	ERR_FAIL_COND_V_MSG(container_header.magic_number != CONTAINER_MAGIC_NUMBER, false,
		"Incorrect magic number in shader container.");
	ERR_FAIL_COND_V_MSG(container_header.version > CONTAINER_VERSION, false,
		"Unsupported version in shader container.");
	ERR_FAIL_COND_V_MSG(
		container_header.format != _format(), false, "Incorrect format in shader container.");
	ERR_FAIL_COND_V_MSG(container_header.format_version > _format_version(), false,
		"Unsupported format version in shader container.");

	// Adjust shaders to the size indicated by the container header.
	shaders.resize(container_header.shader_count);

	// Read reflection data.
	ERR_FAIL_COND_V_MSG(int64_t(bytes_offset + sizeof(ReflectionData)) > p_bytes.size(), false,
		"Not enough bytes for reflection data in shader container.");
	reflection_data = *(const ReflectionData*)(&bytes_ptr[bytes_offset]);
	bytes_offset += sizeof(ReflectionData);
	bytes_offset += _from_bytes_reflection_extra_data(&bytes_ptr[bytes_offset]);

	// Read shader name.
	ERR_FAIL_COND_V_MSG(int64_t(bytes_offset + reflection_data.shader_name_len) > p_bytes.size(),
		false, "Not enough bytes for shader name in shader container.");
	if (reflection_data.shader_name_len > 0) {
		String shader_name_str;
		shader_name_str.append_utf8(
			(const char*)(&bytes_ptr[bytes_offset]), reflection_data.shader_name_len);
		shader_name = shader_name_str.utf8();
		bytes_offset = aligned_to(bytes_offset + reflection_data.shader_name_len, alignment);
	}
	else {
		shader_name = CharString();
	}

	reflection_binding_set_uniforms_count.resize(reflection_data.set_count);
	reflection_binding_set_uniforms_data.clear();

	uint32_t uniform_index = 0;
	for (uint32_t i = 0; i < reflection_data.set_count; i++) {
		ERR_FAIL_COND_V_MSG(int64_t(bytes_offset + sizeof(uint32_t)) > p_bytes.size(), false,
			"Not enough bytes for uniform set count in shader container.");
		uint32_t uniforms_count = *(uint32_t*)(&bytes_ptr[bytes_offset]);
		reflection_binding_set_uniforms_count.ptrw()[i] = uniforms_count;
		bytes_offset += sizeof(uint32_t);

		reflection_binding_set_uniforms_data.resize(
			reflection_binding_set_uniforms_data.size() + uniforms_count);
		bytes_offset +=
			_from_bytes_reflection_binding_uniform_extra_data_start(&bytes_ptr[bytes_offset]);

		for (uint32_t j = 0; j < uniforms_count; j++) {
			ERR_FAIL_COND_V_MSG(
				int64_t(bytes_offset + sizeof(ReflectionBindingData)) > p_bytes.size(), false,
				"Not enough bytes for uniform in shader container.");
			memcpy(&reflection_binding_set_uniforms_data.ptrw()[uniform_index],
				&bytes_ptr[bytes_offset], sizeof(ReflectionBindingData));
			bytes_offset += sizeof(ReflectionBindingData);
			bytes_offset += _from_bytes_reflection_binding_uniform_extra_data(
				&bytes_ptr[bytes_offset], uniform_index);
			uniform_index++;
		}
	}

	reflection_specialization_data.resize(reflection_data.specialization_constants_count);
	bytes_offset +=
		_from_bytes_reflection_specialization_extra_data_start(&bytes_ptr[bytes_offset]);

	for (uint32_t i = 0; i < reflection_data.specialization_constants_count; i++) {
		ERR_FAIL_COND_V_MSG(
			int64_t(bytes_offset + sizeof(ReflectionSpecializationData)) > p_bytes.size(), false,
			"Not enough bytes for specialization in shader container.");
		memcpy(&reflection_specialization_data.ptrw()[i], &bytes_ptr[bytes_offset],
			sizeof(ReflectionSpecializationData));
		bytes_offset += sizeof(ReflectionSpecializationData);
		bytes_offset +=
			_from_bytes_reflection_specialization_extra_data(&bytes_ptr[bytes_offset], i);
	}

	const uint32_t stage_count = reflection_data.stage_count;
	if (stage_count > 0) {
		ERR_FAIL_COND_V_MSG(
			int64_t(bytes_offset + stage_count * sizeof(RDC::ShaderStage)) > p_bytes.size(), false,
			"Not enough bytes for stages in shader container.");
		reflection_shader_stages.resize(stage_count);
		bytes_offset += _from_bytes_shader_extra_data_start(&bytes_ptr[bytes_offset]);
		memcpy(reflection_shader_stages.ptrw(), &bytes_ptr[bytes_offset],
			stage_count * sizeof(RDC::ShaderStage));
		bytes_offset += stage_count * sizeof(RDC::ShaderStage);
	}

	// Read shaders.
	for (int64_t i = 0; i < shaders.size(); i++) {
		ERR_FAIL_COND_V_MSG(int64_t(bytes_offset + sizeof(ShaderHeader)) > p_bytes.size(), false,
			"Not enough bytes for shader header in shader container.");
		const ShaderHeader& header = *(const ShaderHeader*)(&bytes_ptr[bytes_offset]);
		bytes_offset += sizeof(ShaderHeader);

		ERR_FAIL_COND_V_MSG(int64_t(bytes_offset + header.code_compressed_size) > p_bytes.size(),
			false, "Not enough bytes for a shader in shader container.");
		Shader& shader = shaders.ptrw()[i];
		shader.shader_stage = RDC::ShaderStage(header.shader_stage);
		shader.code_compression_flags = header.code_compression_flags;
		shader.code_decompressed_size = header.code_decompressed_size;
		shader.code_compressed_bytes.resize(header.code_compressed_size);
		memcpy(shader.code_compressed_bytes.ptrw(), &bytes_ptr[bytes_offset],
			header.code_compressed_size);
		bytes_offset = aligned_to(bytes_offset + header.code_compressed_size, alignment);
		bytes_offset += _from_bytes_shader_extra_data(&bytes_ptr[bytes_offset], i);
	}

	bytes_offset += _from_bytes_footer_extra_data(&bytes_ptr[bytes_offset]);

	ERR_FAIL_COND_V_MSG(bytes_offset != (uint64_t)p_bytes.size(), false,
		"Amount of bytes in the container does not match the amount of bytes read.");
	return true;
}

PackedByteArray RenderingShaderContainer::to_bytes() const
{
	// Compute the exact size the container will require for writing everything out.
	const uint64_t alignment = sizeof(uint32_t);
	uint64_t total_size = 0;
	total_size += sizeof(ContainerHeader) + _to_bytes_header_extra_data(nullptr);
	total_size += sizeof(ReflectionData) + _to_bytes_reflection_extra_data(nullptr);
	total_size += aligned_to(reflection_data.shader_name_len, alignment);
	total_size += reflection_binding_set_uniforms_count.size() * sizeof(uint32_t);
	total_size += reflection_binding_set_uniforms_data.size() * sizeof(ReflectionBindingData);
	total_size += reflection_specialization_data.size() * sizeof(ReflectionSpecializationData);
	total_size += reflection_shader_stages.size() * sizeof(RDC::ShaderStage);

	for (uint32_t i = 0; i < reflection_binding_set_uniforms_data.size(); i++) {
		total_size += _to_bytes_reflection_binding_uniform_extra_data(nullptr, i);
	}

	for (uint32_t i = 0; i < reflection_specialization_data.size(); i++) {
		total_size += _to_bytes_reflection_specialization_extra_data(nullptr, i);
	}

	for (uint32_t i = 0; i < shaders.size(); i++) {
		total_size += sizeof(ShaderHeader);
		total_size += shaders[i].code_compressed_bytes.size();
		total_size = aligned_to(total_size, alignment);
		total_size += _to_bytes_shader_extra_data(nullptr, i);
	}

	total_size += _to_bytes_footer_extra_data(nullptr);

	// Create the array that will hold all of the data.
	PackedByteArray bytes;
	bytes.resize_initialized(total_size);

	// Write out the data to the array.
	uint64_t bytes_offset = 0;
	uint8_t* bytes_ptr = bytes.ptrw();
	ContainerHeader& container_header = *(ContainerHeader*)(&bytes_ptr[bytes_offset]);
	container_header.magic_number = CONTAINER_MAGIC_NUMBER;
	container_header.version = CONTAINER_VERSION;
	container_header.format = _format();
	container_header.format_version = _format_version();
	container_header.shader_count = shaders.size();
	bytes_offset += sizeof(ContainerHeader);
	bytes_offset += _to_bytes_header_extra_data(&bytes_ptr[bytes_offset]);

	memcpy(&bytes_ptr[bytes_offset], &reflection_data, sizeof(ReflectionData));
	bytes_offset += sizeof(ReflectionData);
	bytes_offset += _to_bytes_reflection_extra_data(&bytes_ptr[bytes_offset]);

	if (shader_name.size() > 0) {
		memcpy(&bytes_ptr[bytes_offset], shader_name.ptr(), reflection_data.shader_name_len);
		bytes_offset = aligned_to(bytes_offset + reflection_data.shader_name_len, alignment);
	}

	uint32_t uniform_index = 0;
	for (uint32_t uniform_count : reflection_binding_set_uniforms_count) {
		memcpy(&bytes_ptr[bytes_offset], &uniform_count, sizeof(uniform_count));
		bytes_offset += sizeof(uint32_t);

		for (uint32_t i = 0; i < uniform_count; i++) {
			memcpy(&bytes_ptr[bytes_offset], &reflection_binding_set_uniforms_data[uniform_index],
				sizeof(ReflectionBindingData));
			bytes_offset += sizeof(ReflectionBindingData);
			bytes_offset += _to_bytes_reflection_binding_uniform_extra_data(
				&bytes_ptr[bytes_offset], uniform_index);
			uniform_index++;
		}
	}

	for (uint32_t i = 0; i < reflection_specialization_data.size(); i++) {
		memcpy(&bytes_ptr[bytes_offset], &reflection_specialization_data.ptr()[i],
			sizeof(ReflectionSpecializationData));
		bytes_offset += sizeof(ReflectionSpecializationData);
		bytes_offset += _to_bytes_reflection_specialization_extra_data(&bytes_ptr[bytes_offset], i);
	}

	if (!reflection_shader_stages.is_empty()) {
		uint32_t stage_count = reflection_shader_stages.size();
		memcpy(&bytes_ptr[bytes_offset], reflection_shader_stages.ptr(),
			stage_count * sizeof(RDC::ShaderStage));
		bytes_offset += stage_count * sizeof(RDC::ShaderStage);
	}

	for (uint32_t i = 0; i < shaders.size(); i++) {
		const Shader& shader = shaders[i];
		ShaderHeader& header = *(ShaderHeader*)(&bytes.ptr()[bytes_offset]);
		header.shader_stage = shader.shader_stage;
		header.code_compressed_size = uint32_t(shader.code_compressed_bytes.size());
		header.code_compression_flags = shader.code_compression_flags;
		header.code_decompressed_size = shader.code_decompressed_size;
		bytes_offset += sizeof(ShaderHeader);
		memcpy(&bytes.ptrw()[bytes_offset], shader.code_compressed_bytes.ptr(),
			shader.code_compressed_bytes.size());
		bytes_offset = aligned_to(bytes_offset + shader.code_compressed_bytes.size(), alignment);
		bytes_offset += _to_bytes_shader_extra_data(&bytes_ptr[bytes_offset], i);
	}

	bytes_offset += _to_bytes_footer_extra_data(&bytes_ptr[bytes_offset]);

	ERR_FAIL_COND_V_MSG(bytes_offset != total_size, PackedByteArray(),
		"Amount of bytes written does not match the amount of bytes reserved for the container.");
	return bytes;
}

bool RenderingShaderContainer::compress_code(const uint8_t* p_decompressed_bytes,
	uint32_t p_decompressed_size, uint8_t* p_compressed_bytes, uint32_t* r_compressed_size,
	uint32_t* r_compressed_flags) const
{
	DEV_ASSERT(p_decompressed_bytes != nullptr);
	DEV_ASSERT(p_decompressed_size > 0);
	DEV_ASSERT(p_compressed_bytes != nullptr);
	DEV_ASSERT(r_compressed_size != nullptr);
	DEV_ASSERT(r_compressed_flags != nullptr);

	*r_compressed_flags = 0;

	PackedByteArray zstd_bytes;
	const int64_t zstd_max_bytes =
		Compression::get_max_compressed_buffer_size(p_decompressed_size, Compression::MODE_ZSTD);
	zstd_bytes.resize(zstd_max_bytes);

	const int64_t zstd_size = Compression::compress(
		zstd_bytes.ptrw(), p_decompressed_bytes, p_decompressed_size, Compression::MODE_ZSTD);
	if (zstd_size > 0 && (uint32_t)(zstd_size) < p_decompressed_size) {
		// Only choose Zstd if it results in actual compression.
		memcpy(p_compressed_bytes, zstd_bytes.ptr(), zstd_size);
		*r_compressed_size = zstd_size;
		*r_compressed_flags |= COMPRESSION_FLAG_ZSTD;
	}
	else {
		// Just copy the input to the output directly.
		memcpy(p_compressed_bytes, p_decompressed_bytes, p_decompressed_size);
		*r_compressed_size = p_decompressed_size;
	}

	return true;
}

bool RenderingShaderContainer::decompress_code(const uint8_t* p_compressed_bytes,
	uint32_t p_compressed_size, uint32_t p_compressed_flags, uint8_t* p_decompressed_bytes,
	uint32_t p_decompressed_size) const
{
	DEV_ASSERT(p_compressed_bytes != nullptr);
	DEV_ASSERT(p_compressed_size > 0);
	DEV_ASSERT(p_decompressed_bytes != nullptr);
	DEV_ASSERT(p_decompressed_size > 0);

	bool uses_zstd = p_compressed_flags & COMPRESSION_FLAG_ZSTD;
	if (uses_zstd) {
		if (!Compression::decompress(p_decompressed_bytes, p_decompressed_size, p_compressed_bytes,
				p_compressed_size, Compression::MODE_ZSTD)) {
			ERR_FAIL_V_MSG(false, "Malformed zstd input for decompressing shader code.");
		}
	}
	else {
		memcpy(
			p_decompressed_bytes, p_compressed_bytes, MIN(p_compressed_size, p_decompressed_size));
	}

	return true;
}

RenderingShaderContainer::RenderingShaderContainer(bool p_debug_info_enabled) : debug_info_enabled(p_debug_info_enabled) {}

RenderingShaderContainer::~RenderingShaderContainer() {}

Ref<RenderingShaderContainer> RenderingShaderContainerFormat::create_container() const
{
#if defined(D3D12_ENABLED)
	if (backend == BACKEND_D3D12) {
		return memnew(RenderingShaderContainerD3D12(lib_d3d12));
	}
#endif
#if defined(METAL_ENABLED)
	if (backend == BACKEND_METAL) {
		Ref<RenderingShaderContainerMetal> result;
		result.instantiate();
		result->set_export_mode(export_mode);
		result->set_device_profile(static_cast<const MetalDeviceProfile*>(device_profile));
		return result;
	}
#endif
	return memnew(RenderingShaderContainer(debug_info_enabled));
}

// ---------------------------------------------------------------------------
// RenderingDeviceGraph
// ---------------------------------------------------------------------------

#define PRINT_RENDER_GRAPH 0
#define FORCE_FULL_ACCESS_BITS 0
#define PRINT_RESOURCE_TRACKER_TOTAL 0
#define PRINT_COMMAND_RECORDING 0

// Prints the total number of bytes used for draw lists in a frame.
#define PRINT_DRAW_LIST_STATS 0

RenderingDeviceGraph::RenderingDeviceGraph()
{
	driver_honors_barriers = false;
	driver_clears_with_copy_engine = false;
	driver_buffers_require_transitions = false;
}

RenderingDeviceGraph::~RenderingDeviceGraph() {}

String RenderingDeviceGraph::_usage_to_string(ResourceUsage p_usage)
{
	switch (p_usage) {
	case RESOURCE_USAGE_NONE:
		return "None";
	case RESOURCE_USAGE_COPY_FROM:
		return "Copy From";
	case RESOURCE_USAGE_COPY_TO:
		return "Copy To";
	case RESOURCE_USAGE_RESOLVE_FROM:
		return "Resolve From";
	case RESOURCE_USAGE_RESOLVE_TO:
		return "Resolve To";
	case RESOURCE_USAGE_UNIFORM_BUFFER_READ:
		return "Uniform Buffer Read";
	case RESOURCE_USAGE_INDIRECT_BUFFER_READ:
		return "Indirect Buffer Read";
	case RESOURCE_USAGE_TEXTURE_BUFFER_READ:
		return "Texture Buffer Read";
	case RESOURCE_USAGE_TEXTURE_BUFFER_READ_WRITE:
		return "Texture Buffer Read Write";
	case RESOURCE_USAGE_STORAGE_BUFFER_READ:
		return "Storage Buffer Read";
	case RESOURCE_USAGE_STORAGE_BUFFER_READ_WRITE:
		return "Storage Buffer Read Write";
	case RESOURCE_USAGE_VERTEX_BUFFER_READ:
		return "Vertex Buffer Read";
	case RESOURCE_USAGE_INDEX_BUFFER_READ:
		return "Index Buffer Read";
	case RESOURCE_USAGE_TEXTURE_SAMPLE:
		return "Texture Sample";
	case RESOURCE_USAGE_STORAGE_IMAGE_READ:
		return "Storage Image Read";
	case RESOURCE_USAGE_STORAGE_IMAGE_READ_WRITE:
		return "Storage Image Read Write";
	case RESOURCE_USAGE_ATTACHMENT_COLOR_READ_WRITE:
		return "Attachment Color Read Write";
	case RESOURCE_USAGE_ATTACHMENT_DEPTH_STENCIL_READ_WRITE:
		return "Attachment Depth Stencil Read Write";
	case RESOURCE_USAGE_GENERAL:
		return "General";
	default:
		ERR_FAIL_V_MSG("Invalid", vformat("Invalid resource usage %d.", p_usage));
	}
}

bool RenderingDeviceGraph::_is_write_usage(ResourceUsage p_usage)
{
	switch (p_usage) {
	case RESOURCE_USAGE_COPY_FROM:
	case RESOURCE_USAGE_RESOLVE_FROM:
	case RESOURCE_USAGE_UNIFORM_BUFFER_READ:
	case RESOURCE_USAGE_INDIRECT_BUFFER_READ:
	case RESOURCE_USAGE_TEXTURE_BUFFER_READ:
	case RESOURCE_USAGE_STORAGE_BUFFER_READ:
	case RESOURCE_USAGE_VERTEX_BUFFER_READ:
	case RESOURCE_USAGE_INDEX_BUFFER_READ:
	case RESOURCE_USAGE_TEXTURE_SAMPLE:
	case RESOURCE_USAGE_STORAGE_IMAGE_READ:
	case RESOURCE_USAGE_ATTACHMENT_FRAGMENT_SHADING_RATE_READ:
	case RESOURCE_USAGE_ATTACHMENT_FRAGMENT_DENSITY_MAP_READ:
	case RESOURCE_USAGE_ACCELERATION_STRUCTURE_READ:
		return false;
	case RESOURCE_USAGE_COPY_TO:
	case RESOURCE_USAGE_RESOLVE_TO:
	case RESOURCE_USAGE_TEXTURE_BUFFER_READ_WRITE:
	case RESOURCE_USAGE_STORAGE_BUFFER_READ_WRITE:
	case RESOURCE_USAGE_STORAGE_IMAGE_READ_WRITE:
	case RESOURCE_USAGE_ATTACHMENT_COLOR_READ_WRITE:
	case RESOURCE_USAGE_ATTACHMENT_DEPTH_STENCIL_READ_WRITE:
	case RESOURCE_USAGE_GENERAL:
	case RESOURCE_USAGE_ACCELERATION_STRUCTURE_READ_WRITE:
		return true;
	default:
		DEV_ASSERT(false && "Invalid resource tracker usage.");
		return false;
	}
}

RDD::TextureLayout RenderingDeviceGraph::_usage_to_image_layout(ResourceUsage p_usage)
{
	switch (p_usage) {
	case RESOURCE_USAGE_COPY_FROM:
		return RDD::TEXTURE_LAYOUT_COPY_SRC_OPTIMAL;
	case RESOURCE_USAGE_COPY_TO:
		return RDD::TEXTURE_LAYOUT_COPY_DST_OPTIMAL;
	case RESOURCE_USAGE_RESOLVE_FROM:
		return RDD::TEXTURE_LAYOUT_RESOLVE_SRC_OPTIMAL;
	case RESOURCE_USAGE_RESOLVE_TO:
		return RDD::TEXTURE_LAYOUT_RESOLVE_DST_OPTIMAL;
	case RESOURCE_USAGE_TEXTURE_SAMPLE:
		return RDD::TEXTURE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
	case RESOURCE_USAGE_STORAGE_IMAGE_READ:
	case RESOURCE_USAGE_STORAGE_IMAGE_READ_WRITE:
		return RDD::TEXTURE_LAYOUT_STORAGE_OPTIMAL;
	case RESOURCE_USAGE_ATTACHMENT_COLOR_READ_WRITE:
		return RDD::TEXTURE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
	case RESOURCE_USAGE_ATTACHMENT_DEPTH_STENCIL_READ_WRITE:
		return RDD::TEXTURE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
	case RESOURCE_USAGE_ATTACHMENT_FRAGMENT_SHADING_RATE_READ:
		return RDD::TEXTURE_LAYOUT_FRAGMENT_SHADING_RATE_ATTACHMENT_OPTIMAL;
	case RESOURCE_USAGE_ATTACHMENT_FRAGMENT_DENSITY_MAP_READ:
		return RDD::TEXTURE_LAYOUT_FRAGMENT_DENSITY_MAP_ATTACHMENT_OPTIMAL;
	case RESOURCE_USAGE_GENERAL:
		return RDD::TEXTURE_LAYOUT_GENERAL;
	case RESOURCE_USAGE_NONE:
		return RDD::TEXTURE_LAYOUT_UNDEFINED;
	default:
		DEV_ASSERT(false && "Invalid resource tracker usage or not an image usage.");
		return RDD::TEXTURE_LAYOUT_UNDEFINED;
	}
}

RDD::BarrierAccessBits RenderingDeviceGraph::_usage_to_access_bits(ResourceUsage p_usage)
{
#if FORCE_FULL_ACCESS_BITS
	return RDD::BarrierAccessBits(
		RDD::BARRIER_ACCESS_MEMORY_READ_BIT | RDD::BARRIER_ACCESS_MEMORY_WRIT
E_BIT);
#else
	switch (p_usage) {
	case RESOURCE_USAGE_NONE:
		return RDD::BarrierAccessBits(0);
	case RESOURCE_USAGE_COPY_FROM:
		return RDD::BARRIER_ACCESS_COPY_READ_BIT;
	case RESOURCE_USAGE_COPY_TO:
		return RDD::BARRIER_ACCESS_COPY_WRITE_BIT;
	case RESOURCE_USAGE_RESOLVE_FROM:
		return RDD::BARRIER_ACCESS_RESOLVE_READ_BIT;
	case RESOURCE_USAGE_RESOLVE_TO:
		return RDD::BARRIER_ACCESS_RESOLVE_WRITE_BIT;
	case RESOURCE_USAGE_UNIFORM_BUFFER_READ:
		return RDD::BARRIER_ACCESS_UNIFORM_READ_BIT;
	case RESOURCE_USAGE_INDIRECT_BUFFER_READ:
		return RDD::BARRIER_ACCESS_INDIRECT_COMMAND_READ_BIT;
	case RESOURCE_USAGE_ACCELERATION_STRUCTURE_READ:
		return RDD::BARRIER_ACCESS_ACCELERATION_STRUCTURE_READ_BIT;
	case RESOURCE_USAGE_STORAGE_BUFFER_READ:
	case RESOURCE_USAGE_STORAGE_IMAGE_READ:
	case RESOURCE_USAGE_TEXTURE_BUFFER_READ:
	case RESOURCE_USAGE_TEXTURE_SAMPLE:
		return RDD::BARRIER_ACCESS_SHADER_READ_BIT;
	case RESOURCE_USAGE_TEXTURE_BUFFER_READ_WRITE:
	case RESOURCE_USAGE_STORAGE_BUFFER_READ_WRITE:
	case RESOURCE_USAGE_STORAGE_IMAGE_READ_WRITE:
		return RDD::BarrierAccessBits(
			RDD::BARRIER_ACCESS_SHADER_READ_BIT | RDD::BARRIER_ACCESS_SHADER_WRITE_BIT);
	case RESOURCE_USAGE_VERTEX_BUFFER_READ:
		return RDD::BARRIER_ACCESS_VERTEX_ATTRIBUTE_READ_BIT;
	case RESOURCE_USAGE_INDEX_BUFFER_READ:
		return RDD::BARRIER_ACCESS_INDEX_READ_BIT;
	case RESOURCE_USAGE_ATTACHMENT_COLOR_READ_WRITE:
		return RDD::BarrierAccessBits(RDD::BARRIER_ACCESS_COLOR_ATTACHMENT_READ_BIT |
									  RDD::BARRIER_ACCESS_COLOR_ATTACHMENT_WRITE_BIT);
	case RESOURCE_USAGE_ATTACHMENT_DEPTH_STENCIL_READ_WRITE:
		return RDD::BarrierAccessBits(RDD::BARRIER_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT |
									  RDD::BARRIER_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT);
	case RESOURCE_USAGE_ATTACHMENT_FRAGMENT_SHADING_RATE_READ:
		return RDD::BARRIER_ACCESS_FRAGMENT_SHADING_RATE_ATTACHMENT_READ_BIT;
	case RESOURCE_USAGE_ATTACHMENT_FRAGMENT_DENSITY_MAP_READ:
		return RDD::BARRIER_ACCESS_FRAGMENT_DENSITY_MAP_ATTACHMENT_READ_BIT;
	case RESOURCE_USAGE_GENERAL:
		return RDD::BarrierAccessBits(
			RDD::BARRIER_ACCESS_MEMORY_READ_BIT | RDD::BARRIER_ACCESS_MEMORY_WRITE_BIT);
	case RESOURCE_USAGE_ACCELERATION_STRUCTURE_READ_WRITE:
		return RDD::BarrierAccessBits(RDD::BARRIER_ACCESS_ACCELERATION_STRUCTURE_READ_BIT |
									  RDD::BARRIER_ACCESS_ACCELERATION_STRUCTURE_WRITE_BIT);
	default:
		DEV_ASSERT(false && "Invalid usage.");
		return RDD::BarrierAccessBits(0);
	}
#endif
}

bool RenderingDeviceGraph::_check_command_intersection(ResourceTracker* p_resource_tracker,
	int32_t p_previous_command_index, int32_t p_command_index) const
{
	if (p_resource_tracker->usage != RESOURCE_USAGE_ATTACHMENT_COLOR_READ_WRITE &&
		p_resource_tracker->usage != RESOURCE_USAGE_ATTACHMENT_DEPTH_STENCIL_READ_WRITE) {
		// We don't check possible intersections for usages that aren't consecutive color or depth
		// writes.
		return true;
	}

	const uint32_t previous_command_data_offset = command_data_offsets[p_previous_command_index];
	const uint32_t current_command_data_offset = command_data_offsets[p_command_index];
	const RecordedCommand& previous_draw_list_command =
		*reinterpret_cast<const RecordedCommand*>(
			&command_data[previous_command_data_offset]);
	const RecordedCommand& current_draw_list_command =
		*reinterpret_cast<const RecordedCommand*>(
			&command_data[current_command_data_offset]);
	if (previous_draw_list_command.type != RecordedCommand::TYPE_DRAW_LIST ||
		current_draw_list_command.type != RecordedCommand::TYPE_DRAW_LIST) {
		// We don't check possible intersections if both commands aren't draw lists.
		return true;
	}

	// We check if the region used by both draw lists have an intersection.
	return previous_draw_list_command.region.intersects(current_draw_list_command.region);
}

bool RenderingDeviceGraph::_check_command_partial_coverage(
	ResourceTracker* p_resource_tracker, int32_t p_command_index) const
{
	if (p_resource_tracker->usage != RESOURCE_USAGE_ATTACHMENT_COLOR_READ_WRITE &&
		p_resource_tracker->usage != RESOURCE_USAGE_ATTACHMENT_DEPTH_STENCIL_READ_WRITE) {
		// We don't check for partial coverage in usages that aren't attachment writes.
		return false;
	}

	const uint32_t command_data_offset = command_data_offsets[p_command_index];
	const RecordedCommand& draw_list_command =
		*reinterpret_cast<const RecordedCommand*>(&command_data[command_data_offset]);
	if (draw_list_command.type != RecordedCommand::TYPE_DRAW_LIST) {
		// We don't check for partial coverage on commands that aren't draw lists.
		return false;
	}

	Rect2i texture_region(Point2i(0, 0), p_resource_tracker->texture_size);
	return !draw_list_command.region.encloses(texture_region);
}

int32_t RenderingDeviceGraph::_add_to_command_list(int32_t p_command_index, int32_t p_list_index)
{
	DEV_ASSERT(p_command_index < int32_t(command_count));
	DEV_ASSERT(p_list_index < int32_t(command_list_nodes.size()));

	int32_t next_index = int32_t(command_list_nodes.size());
	command_list_nodes.resize(next_index + 1);

	RecordedCommandListNode& new_node = command_list_nodes[next_index];
	new_node.first = p_command_index;
	new_node.second = p_list_index;
	return next_index;
}

void RenderingDeviceGraph::_add_adjacent_command(
	int32_t p_previous_command_index, int32_t p_command_index, RecordedCommand* r_command)
{
	const uint32_t previous_command_data_offset = command_data_offsets[p_previous_command_index];
	RecordedCommand& previous_command =
		*reinterpret_cast<RecordedCommand*>(&command_data[previous_command_data_offset]);
	previous_command.adjacent_command_list_index =
		_add_to_command_list(p_command_index, previous_command.adjacent_command_list_index);
	previous_command.next_stages = previous_command.next_stages | r_command->self_stages;
	r_command->previous_stages = r_command->previous_stages | previous_command.self_stages;
}

int32_t RenderingDeviceGraph::_add_to_slice_read_list(
	int32_t p_command_index, Rect2i p_subresources, int32_t p_list_index)
{
	DEV_ASSERT(p_command_index < int32_t(command_count));
	DEV_ASSERT(p_list_index < int32_t(read_slice_list_nodes.size()));

	int32_t next_index = int32_t(read_slice_list_nodes.size());
	read_slice_list_nodes.resize(next_index + 1);

	RecordedSliceListNode& new_node = read_slice_list_nodes[next_index];
	new_node.first.first = p_command_index;
	new_node.first.second = p_list_index;
	new_node.second.first = p_subresources;
	return next_index;
}

int32_t RenderingDeviceGraph::_add_to_write_list(
	int32_t p_command_index, Rect2i p_subresources, int32_t p_list_index, bool p_partial_coverage)
{
	DEV_ASSERT(p_command_index < int32_t(command_count));
	DEV_ASSERT(p_list_index < int32_t(write_slice_list_nodes.size()));

	int32_t next_index = int32_t(write_slice_list_nodes.size());
	write_slice_list_nodes.resize(next_index + 1);

	RecordedSliceListNode& new_node = write_slice_list_nodes[next_index];
	new_node.first.first = p_command_index;
	new_node.first.second = p_list_index;
	new_node.second.first = p_subresources;
	new_node.second.second = p_partial_coverage;
	return next_index;
}

// Ensures all commands are 8-byte aligned.
#define GRAPH_ALIGN(x) (((x) + 7u) & 0xFFFFFFF8u)

RenderingDeviceGraph::RecordedCommand* RenderingDeviceGraph::_allocate_command(
	uint32_t p_command_size, int32_t& r_command_index)
{
	uint32_t command_data_offset = command_data.size();
	command_data_offset = GRAPH_ALIGN(command_data_offset);
	command_data_offsets.push_back(command_data_offset);
	command_data.resize(command_data_offset + p_command_size);
	r_command_index = command_count++;
	RecordedCommand* new_command =
		reinterpret_cast<RecordedCommand*>(&command_data[command_data_offset]);
	*new_command = RecordedCommand();
	return new_command;
}

RenderingDeviceGraph::DrawListInstruction* RenderingDeviceGraph::_allocate_draw_list_instruction(
	uint32_t p_instruction_size)
{
	uint32_t draw_list_data_offset = draw_instruction_list.data.size();
	draw_list_data_offset = GRAPH_ALIGN(draw_list_data_offset);
	draw_instruction_list.data.resize(draw_list_data_offset + p_instruction_size);
	return reinterpret_cast<DrawListInstruction*>(
		&draw_instruction_list.data[draw_list_data_offset]);
}

RenderingDeviceGraph::ComputeListInstruction*
RenderingDeviceGraph::_allocate_compute_list_instruction(uint32_t p_instruction_size)
{
	uint32_t compute_list_data_offset = compute_instruction_list.data.size();
	compute_list_data_offset = GRAPH_ALIGN(compute_list_data_offset);
	compute_instruction_list.data.resize(compute_list_data_offset + p_instruction_size);
	return reinterpret_cast<ComputeListInstruction*>(
		&compute_instruction_list.data[compute_list_data_offset]);
}

void RenderingDeviceGraph::_check_discardable_attachment_dependency(
	ResourceTracker* p_resource_tracker, int32_t p_previous_command_index, int32_t p_command_index)
{
	if (!p_resource_tracker->is_discardable) {
		return;
	}

	// Check if the command is a a draw list that clears the attachment completely. If it is, we
	// don't need to modify the previous draw list.
	uint32_t command_offset = command_data_offsets[p_command_index];
	RecordedCommand* draw_list_command =
		reinterpret_cast<RecordedCommand*>(&command_data[command_offset]);
	if (draw_list_command->type == RecordedCommand::TYPE_DRAW_LIST) {
		ResourceTracker** trackers = draw_list_command->trackers();
		for (uint32_t i = 0; i < draw_list_command->trackers_count; i++) {
			if (trackers[i] == p_resource_tracker &&
				draw_list_command->load_ops()[i] == RDD::ATTACHMENT_LOAD_OP_CLEAR) {
				return;
			}
		}
	}

	// Check if the previous command is a draw list.
	uint32_t previous_command_offset = command_data_offsets[p_previous_command_index];
	RecordedCommand* previous_draw_list_command =
		reinterpret_cast<RecordedCommand*>(&command_data[previous_command_offset]);
	if (previous_draw_list_command->type != RecordedCommand::TYPE_DRAW_LIST) {
		return;
	}

	// Search for the tracker inside the draw list command and modify the store operation
	// accordingly.
	ResourceTracker** trackers = previous_draw_list_command->trackers();
	for (uint32_t i = 0; i < previous_draw_list_command->trackers_count; i++) {
		if (trackers[i] == p_resource_tracker) {
			previous_draw_list_command->store_ops()[i] = RDD::ATTACHMENT_STORE_OP_STORE;
			return;
		}
	}
}

void RenderingDeviceGraph::_run_compute_list_command(RDD::CommandBufferID p_command_buffer,
	const uint8_t* p_instruction_data, uint32_t p_instruction_data_size)
{
	uint32_t instruction_data_cursor = 0;
	while (instruction_data_cursor < p_instruction_data_size) {
		DEV_ASSERT(
			(instruction_data_cursor + sizeof(ComputeListInstruction)) <= p_instruction_data_size);

		const ComputeListInstruction* instruction = reinterpret_cast<const ComputeListInstruction*>(
			&p_instruction_data[instruction_data_cursor]);
		switch (instruction->type) {
		case ComputeListInstruction::TYPE_BIND_PIPELINE: {
			const ComputeListInstruction* bind_pipeline_instruction =
				reinterpret_cast<const ComputeListInstruction*>(instruction);
			driver->command_bind_compute_pipeline(
				p_command_buffer, bind_pipeline_instruction->pipeline);
			instruction_data_cursor += sizeof(ComputeListInstruction);
		} break;
		case ComputeListInstruction::TYPE_BIND_UNIFORM_SETS: {
			const ComputeListInstruction* bind_uniform_sets_instruction =
				reinterpret_cast<const ComputeListInstruction*>(instruction);
			driver->command_bind_compute_uniform_sets(p_command_buffer,
				VectorView<RDD::UniformSetID>(bind_uniform_sets_instruction->uniform_set_ids(),
					bind_uniform_sets_instruction->set_count),
				bind_uniform_sets_instruction->shader,
				bind_uniform_sets_instruction->first_set_index,
				bind_uniform_sets_instruction->set_count,
				bind_uniform_sets_instruction->dynamic_offsets_mask);
			instruction_data_cursor +=
				sizeof(ComputeListInstruction) +
				sizeof(RDD::UniformSetID) * bind_uniform_sets_instruction->set_count;
		} break;
		case ComputeListInstruction::TYPE_DISPATCH: {
			const ComputeListInstruction* dispatch_instruction =
				reinterpret_cast<const ComputeListInstruction*>(instruction);
			driver->command_compute_dispatch(p_command_buffer, dispatch_instruction->x_groups,
				dispatch_instruction->y_groups, dispatch_instruction->z_groups);
			instruction_data_cursor += sizeof(ComputeListInstruction);
		} break;
		case ComputeListInstruction::TYPE_DISPATCH_INDIRECT: {
			const ComputeListInstruction* dispatch_indirect_instruction =
				reinterpret_cast<const ComputeListInstruction*>(instruction);
			driver->command_compute_dispatch_indirect(p_command_buffer,
				dispatch_indirect_instruction->buffer, dispatch_indirect_instruction->offset);
			instruction_data_cursor += sizeof(ComputeListInstruction);
		} break;
		case ComputeListInstruction::TYPE_SET_PUSH_CONSTANT: {
			const ComputeListInstruction* set_push_constant_instruction =
				reinterpret_cast<const ComputeListInstruction*>(instruction);
			const VectorView push_constant_data_view(
				reinterpret_cast<const uint32_t*>(set_push_constant_instruction->data()),
				set_push_constant_instruction->size / sizeof(uint32_t));
			driver->command_bind_push_constants(p_command_buffer,
				set_push_constant_instruction->shader, 0, push_constant_data_view);
			instruction_data_cursor += sizeof(ComputeListInstruction);
			instruction_data_cursor += set_push_constant_instruction->size;
		} break;
		case ComputeListInstruction::TYPE_UNIFORM_SET_PREPARE_FOR_USE: {
			const ComputeListInstruction*
				uniform_set_prepare_for_use_instruction =
					reinterpret_cast<const ComputeListInstruction*>(
						instruction);
			driver->command_uniform_set_prepare_for_use(p_command_buffer,
				uniform_set_prepare_for_use_instruction->uniform_set,
				uniform_set_prepare_for_use_instruction->shader,
				uniform_set_prepare_for_use_instruction->set_index);
			instruction_data_cursor += sizeof(ComputeListInstruction);
		} break;
		default:
			DEV_ASSERT(false && "Unknown compute list instruction type.");
			return;
		}

		instruction_data_cursor = GRAPH_ALIGN(instruction_data_cursor);
	}
}

void RenderingDeviceGraph::_get_draw_list_render_pass_and_framebuffer(
	const RecordedCommand* p_draw_list_command, RDD::RenderPassID& r_render_pass,
	RDD::FramebufferID& r_framebuffer)
{
	DEV_ASSERT(p_draw_list_command->trackers_count <= 21 &&
			   "Max number of attachments that can be encoded into the key.");

	// Build a unique key from the load and store ops for each attachment.
	const RDD::AttachmentLoadOp* load_ops = p_draw_list_command->load_ops();
	const RDD::AttachmentStoreOp* store_ops = p_draw_list_command->store_ops();
	uint64_t key = 0;
	for (uint32_t i = 0; i < p_draw_list_command->trackers_count; i++) {
		key |= uint64_t(load_ops[i]) << (i * 3);
		key |= uint64_t(store_ops[i]) << (i * 3 + 2);
	}

	// Check the storage map if the render pass and the framebuffer needs to be created.
	FramebufferCache* framebuffer_cache = p_draw_list_command->framebuffer_cache;
	HashMap<uint64_t, FramebufferStorage>::Iterator it = tuple_get<4>(*framebuffer_cache).find(key);
	if (it == tuple_get<4>(*framebuffer_cache).end()) {
		FramebufferStorage storage;
		VectorView<RDD::AttachmentLoadOp> load_ops_view(
			load_ops, p_draw_list_command->trackers_count);
		VectorView<RDD::AttachmentStoreOp> store_ops_view(
			store_ops, p_draw_list_command->trackers_count);
		storage.second = render_pass_creation_function(driver, load_ops_view, store_ops_view,
			tuple_get<5>(*framebuffer_cache));
		ERR_FAIL_COND(!storage.second);

		storage.first = driver->framebuffer_create(storage.second,
			tuple_get<2>(*framebuffer_cache), tuple_get<0>(*framebuffer_cache), tuple_get<1>(*framebuffer_cache));
		ERR_FAIL_COND(!storage.first);

		it = tuple_get<4>(*framebuffer_cache).insert(key, storage);
	}

	r_render_pass = it->value.second;
	r_framebuffer = it->value.first;
}

#if PRINT_DRAW_LIST_STATS
static uint32_t draw_list_total_size = 0;
#endif

void RenderingDeviceGraph::_run_draw_list_command(RDD::CommandBufferID p_command_buffer,
	const uint8_t* p_instruction_data, uint32_t p_instruction_data_size)
{
#if PRINT_DRAW_LIST_STATS
	draw_list_total_size += p_instruction_data_size;
#endif

	uint32_t instruction_data_cursor = 0;
	while (instruction_data_cursor < p_instruction_data_size) {
		DEV_ASSERT(
			(instruction_data_cursor + sizeof(DrawListInstruction)) <= p_instruction_data_size);

		const DrawListInstruction* instruction = reinterpret_cast<const DrawListInstruction*>(
			&p_instruction_data[instruction_data_cursor]);
		switch (instruction->type) {
		case DrawListInstruction::TYPE_BIND_INDEX_BUFFER: {
			const DrawListInstruction* bind_index_buffer_instruction =
				reinterpret_cast<const DrawListInstruction*>(instruction);
			driver->command_render_bind_index_buffer(p_command_buffer,
				bind_index_buffer_instruction->buffer, bind_index_buffer_instruction->format,
				bind_index_buffer_instruction->offset);
			instruction_data_cursor += sizeof(DrawListInstruction);
		} break;
		case DrawListInstruction::TYPE_BIND_PIPELINE: {
			const DrawListInstruction* bind_pipeline_instruction =
				reinterpret_cast<const DrawListInstruction*>(instruction);
			driver->command_bind_render_pipeline(
				p_command_buffer, bind_pipeline_instruction->pipeline);
			instruction_data_cursor += sizeof(DrawListInstruction);
		} break;
		case DrawListInstruction::TYPE_BIND_UNIFORM_SETS: {
			const DrawListInstruction* bind_uniform_sets_instruction =
				reinterpret_cast<const DrawListInstruction*>(instruction);
			driver->command_bind_render_uniform_sets(p_command_buffer,
				VectorView<RDD::UniformSetID>(bind_uniform_sets_instruction->uniform_set_ids(),
					bind_uniform_sets_instruction->set_count),
				bind_uniform_sets_instruction->shader,
				bind_uniform_sets_instruction->first_set_index,
				bind_uniform_sets_instruction->set_count,
				bind_uniform_sets_instruction->dynamic_offsets_mask);
			instruction_data_cursor +=
				sizeof(DrawListInstruction) +
				sizeof(RDD::UniformSetID) * bind_uniform_sets_instruction->set_count;
		} break;
		case DrawListInstruction::TYPE_BIND_VERTEX_BUFFERS: {
			const DrawListInstruction* bind_vertex_buffers_instruction =
				reinterpret_cast<const DrawListInstruction*>(instruction);
			driver->command_render_bind_vertex_buffers(p_command_buffer,
				bind_vertex_buffers_instruction->vertex_buffers_count,
				bind_vertex_buffers_instruction->vertex_buffers(),
				bind_vertex_buffers_instruction->vertex_buffer_offsets(),
				bind_vertex_buffers_instruction->vertex_buffers_dynamic_offsets_mask);
			instruction_data_cursor += sizeof(DrawListInstruction);
			instruction_data_cursor +=
				sizeof(RDD::BufferID) * bind_vertex_buffers_instruction->vertex_buffers_count;
			instruction_data_cursor +=
				sizeof(uint64_t) * bind_vertex_buffers_instruction->vertex_buffers_count;
		} break;
		case DrawListInstruction::TYPE_CLEAR_ATTACHMENTS: {
			const DrawListInstruction* clear_attachments_instruction =
				reinterpret_cast<const DrawListInstruction*>(instruction);
			const VectorView attachments_clear_view(
				clear_attachments_instruction->attachments_clear(),
				clear_attachments_instruction->attachments_clear_count);
			const VectorView attachments_clear_rect_view(
				clear_attachments_instruction->attachments_clear_rect(),
				clear_attachments_instruction->attachments_clear_rect_count);
			driver->command_render_clear_attachments(
				p_command_buffer, attachments_clear_view, attachments_clear_rect_view);
			instruction_data_cursor += sizeof(DrawListInstruction);
			instruction_data_cursor += sizeof(RDD::AttachmentClear) *
									   clear_attachments_instruction->attachments_clear_count;
			instruction_data_cursor +=
				sizeof(Rect2i) * clear_attachments_instruction->attachments_clear_rect_count;
		} break;
		case DrawListInstruction::TYPE_DRAW: {
			const DrawListInstruction* draw_instruction =
				reinterpret_cast<const DrawListInstruction*>(instruction);
			driver->command_render_draw(p_command_buffer, draw_instruction->vertex_count,
				draw_instruction->instance_count, 0, 0);
			instruction_data_cursor += sizeof(DrawListInstruction);
		} break;
		case DrawListInstruction::TYPE_DRAW_INDEXED: {
			const DrawListInstruction* draw_indexed_instruction =
				reinterpret_cast<const DrawListInstruction*>(instruction);
			driver->command_render_draw_indexed(p_command_buffer,
				draw_indexed_instruction->index_count, draw_indexed_instruction->instance_count,
				draw_indexed_instruction->first_index, 0, 0);
			instruction_data_cursor += sizeof(DrawListInstruction);
		} break;
		case DrawListInstruction::TYPE_DRAW_INDIRECT: {
			const DrawListInstruction* draw_indirect_instruction =
				reinterpret_cast<const DrawListInstruction*>(instruction);
			driver->command_render_draw_indirect(p_command_buffer,
				draw_indirect_instruction->buffer, draw_indirect_instruction->offset,
				draw_indirect_instruction->draw_count, draw_indirect_instruction->stride);
			instruction_data_cursor += sizeof(DrawListInstruction);
		} break;
		case DrawListInstruction::TYPE_DRAW_INDEXED_INDIRECT: {
			const DrawListInstruction* draw_indexed_indirect_instruction =
				reinterpret_cast<const DrawListInstruction*>(instruction);
			driver->command_render_draw_indexed_indirect(p_command_buffer,
				draw_indexed_indirect_instruction->buffer,
				draw_indexed_indirect_instruction->offset,
				draw_indexed_indirect_instruction->draw_count,
				draw_indexed_indirect_instruction->stride);
			instruction_data_cursor += sizeof(DrawListInstruction);
		} break;
		case DrawListInstruction::TYPE_EXECUTE_COMMANDS: {
			const DrawListInstruction* execute_commands_instruction =
				reinterpret_cast<const DrawListInstruction*>(instruction);
			driver->command_buffer_execute_secondary(
				p_command_buffer, execute_commands_instruction->command_buffer);
			instruction_data_cursor += sizeof(DrawListInstruction);
		} break;
		case DrawListInstruction::TYPE_NEXT_SUBPASS: {
			const DrawListInstruction* next_subpass_instruction =
				reinterpret_cast<const DrawListInstruction*>(instruction);
			driver->command_next_render_subpass(
				p_command_buffer, next_subpass_instruction->command_buffer_type);
			instruction_data_cursor += sizeof(DrawListInstruction);
		} break;
		case DrawListInstruction::TYPE_SET_BLEND_CONSTANTS: {
			const DrawListInstruction* set_blend_constants_instruction =
				reinterpret_cast<const DrawListInstruction*>(instruction);
			driver->command_render_set_blend_constants(
				p_command_buffer, set_blend_constants_instruction->color);
			instruction_data_cursor += sizeof(DrawListInstruction);
		} break;
		case DrawListInstruction::TYPE_SET_LINE_WIDTH: {
			const DrawListInstruction* set_line_width_instruction =
				reinterpret_cast<const DrawListInstruction*>(instruction);
			driver->command_render_set_line_width(
				p_command_buffer, set_line_width_instruction->width);
			instruction_data_cursor += sizeof(DrawListInstruction);
		} break;
		case DrawListInstruction::TYPE_SET_PUSH_CONSTANT: {
			const DrawListInstruction* set_push_constant_instruction =
				reinterpret_cast<const DrawListInstruction*>(instruction);
			const VectorView push_constant_data_view(
				reinterpret_cast<const uint32_t*>(set_push_constant_instruction->data()),
				set_push_constant_instruction->size / sizeof(uint32_t));
			driver->command_bind_push_constants(p_command_buffer,
				set_push_constant_instruction->shader, 0, push_constant_data_view);
			instruction_data_cursor += sizeof(DrawListInstruction);
			instruction_data_cursor += set_push_constant_instruction->size;
		} break;
		case DrawListInstruction::TYPE_SET_SCISSOR: {
			const DrawListInstruction* set_scissor_instruction =
				reinterpret_cast<const DrawListInstruction*>(instruction);
			driver->command_render_set_scissor(p_command_buffer, set_scissor_instruction->rect);
			instruction_data_cursor += sizeof(DrawListInstruction);
		} break;
		case DrawListInstruction::TYPE_SET_VIEWPORT: {
			const DrawListInstruction* set_viewport_instruction =
				reinterpret_cast<const DrawListInstruction*>(instruction);
			driver->command_render_set_viewport(p_command_buffer, set_viewport_instruction->rect);
			instruction_data_cursor += sizeof(DrawListInstruction);
		} break;
		case DrawListInstruction::TYPE_UNIFORM_SET_PREPARE_FOR_USE: {
			const DrawListInstruction*
				uniform_set_prepare_for_use_instruction =
					reinterpret_cast<const DrawListInstruction*>(
						instruction);
			driver->command_uniform_set_prepare_for_use(p_command_buffer,
				uniform_set_prepare_for_use_instruction->uniform_set,
				uniform_set_prepare_for_use_instruction->shader,
				uniform_set_prepare_for_use_instruction->set_index);
			instruction_data_cursor += sizeof(DrawListInstruction);
		} break;
		default:
			DEV_ASSERT(false && "Unknown draw list instruction type.");
			return;
		}

		instruction_data_cursor = GRAPH_ALIGN(instruction_data_cursor);
	}
}

void RenderingDeviceGraph::_add_draw_list_begin(FramebufferCache* p_framebuffer_cache,
	RDD::RenderPassID p_render_pass, RDD::FramebufferID p_framebuffer, Rect2i p_region,
	VectorView<AttachmentOperation> p_attachment_operations,
	VectorView<RDD::RenderPassClearValue> p_attachment_clear_values, uint32_t p_stages,
	uint32_t p_breadcrumb, bool p_split_cmd_buffer)
{
	DEV_ASSERT(p_attachment_operations.size() == p_attachment_clear_values.size());

	draw_instruction_list.clear();
	draw_instruction_list.index++;
	draw_instruction_list.framebuffer_cache = p_framebuffer_cache;
	draw_instruction_list.render_pass = p_render_pass;
	draw_instruction_list.framebuffer = p_framebuffer;
	draw_instruction_list.region = p_region;
	draw_instruction_list.stages = p_stages;
	draw_instruction_list.attachment_operations.resize(p_attachment_operations.size());
	draw_instruction_list.attachment_clear_values.resize(p_attachment_clear_values.size());

	for (uint32_t i = 0; i < p_attachment_operations.size(); i++) {
		draw_instruction_list.attachment_operations[i] = p_attachment_operations[i];
		draw_instruction_list.attachment_clear_values[i] = p_attachment_clear_values[i];
	}

	draw_instruction_list.split_cmd_buffer = p_split_cmd_buffer;

#if defined(DEBUG_ENABLED) || defined(DEV_ENABLED)
	draw_instruction_list.breadcrumb = p_breadcrumb;
#endif
}

void RenderingDeviceGraph::_run_secondary_command_buffer_task(
	const SecondaryCommandBuffer* p_secondary)
{
	driver->command_buffer_begin_secondary(
		p_secondary->second.first.first, p_secondary->second.second.first, 0, p_secondary->second.second.second);
	_run_draw_list_command(p_secondary->second.first.first, p_secondary->first.ptr(),
		p_secondary->first.size());
	driver->command_buffer_end(p_secondary->second.first.first);
}

void RenderingDeviceGraph::_run_render_commands(int32_t p_level,
	const RecordedCommandSort* p_sorted_commands, uint32_t p_sorted_commands_count,
	RDD::CommandBufferID& r_command_buffer, CommandBufferPool& r_command_buffer_pool,
	int32_t& r_current_label_index, int32_t& r_current_label_level)
{
	for (uint32_t i = 0; i < p_sorted_commands_count; i++) {
		const uint32_t command_index = tuple_get<2>(p_sorted_commands[i]);
		const uint32_t command_data_offset = command_data_offsets[command_index];
		const RecordedCommand* command =
			reinterpret_cast<const RecordedCommand*>(&command_data[command_data_offset]);
		_run_label_command_change(r_command_buffer, command->label_index, p_level, false, true,
			&p_sorted_commands[i], p_sorted_commands_count - i, r_current_label_index,
			r_current_label_level);

		switch (command->type) {
		case RecordedCommand::TYPE_BUFFER_CLEAR: {
			const RecordedCommand* buffer_clear_command =
				reinterpret_cast<const RecordedCommand*>(command);
			driver->command_clear_buffer(r_command_buffer, buffer_clear_command->buffer,
				buffer_clear_command->offset, buffer_clear_command->size);
		} break;
		case RecordedCommand::TYPE_BUFFER_COPY: {
			const RecordedCommand* buffer_copy_command =
				reinterpret_cast<const RecordedCommand*>(command);
			driver->command_copy_buffer(r_command_buffer, buffer_copy_command->source,
				buffer_copy_command->destination, buffer_copy_command->buffer_copy_region);
		} break;
		case RecordedCommand::TYPE_BUFFER_GET_DATA: {
			const RecordedCommand* buffer_get_data_command =
				reinterpret_cast<const RecordedCommand*>(command);
			driver->command_copy_buffer(r_command_buffer, buffer_get_data_command->source,
				buffer_get_data_command->destination, buffer_get_data_command->buffer_copy_region);
		} break;
		case RecordedCommand::TYPE_BUFFER_UPDATE: {
			const RecordedCommand* buffer_update_command =
				reinterpret_cast<const RecordedCommand*>(command);
			const RecordedBufferCopy* command_buffer_copies =
				buffer_update_command->buffer_copies();
			for (uint32_t j = 0; j < buffer_update_command->buffer_copies_count; j++) {
				driver->command_copy_buffer(r_command_buffer, command_buffer_copies[j].first,
					buffer_update_command->destination, command_buffer_copies[j].second);
			}
		} break;
		case RecordedCommand::TYPE_DRIVER_CALLBACK: {
			const RecordedCommand* driver_callback_command =
				reinterpret_cast<const RecordedCommand*>(command);
			driver_callback_command->callback(
				driver, r_command_buffer, driver_callback_command->userdata);
		} break;
		case RecordedCommand::TYPE_COMPUTE_LIST: {
			if (driver_workarounds[0] && workarounds_draw_list_found) {
				// Avoid compute after draw workaround. Refer to the comment that enables this in
				// the Vulkan driver for more information.
				workarounds_draw_list_found = false;

				// Create or reuse a command buffer and finish recording the current one.
				driver->command_buffer_end(r_command_buffer);

				while (r_command_buffer_pool.first.second >= r_command_buffer_pool.second.first.size()) {
					RDD::CommandBufferID command_buffer =
						driver->command_buffer_create(r_command_buffer_pool.first.first);
					RDD::SemaphoreID command_semaphore = driver->semaphore_create();
					r_command_buffer_pool.second.first.push_back(command_buffer);
					r_command_buffer_pool.second.second.push_back(command_semaphore);
				}

				// Start recording on the next usable command buffer from the pool.
				uint32_t command_buffer_index = r_command_buffer_pool.first.second++;
				r_command_buffer = r_command_buffer_pool.second.first[command_buffer_index];
				driver->command_buffer_begin(r_command_buffer);
			}

			const RecordedCommand* compute_list_command =
				reinterpret_cast<const RecordedCommand*>(command);
			_run_compute_list_command(r_command_buffer, compute_list_command->instruction_data(),
				compute_list_command->instruction_data_size);
		} break;
		case RecordedCommand::TYPE_DRAW_LIST: {
			if (driver_workarounds[0]) {
				// Indicate that a draw list was encountered for the workaround.
				workarounds_draw_list_found = true;
			}

			const RecordedCommand* draw_list_command =
				reinterpret_cast<const RecordedCommand*>(command);

			if (draw_list_command->split_cmd_buffer) {
				// Create or reuse a command buffer and finish recording the current one.
				driver->command_buffer_end(r_command_buffer);

				while (r_command_buffer_pool.first.second >= r_command_buffer_pool.second.first.size()) {
					RDD::CommandBufferID command_buffer =
						driver->command_buffer_create(r_command_buffer_pool.first.first);
					RDD::SemaphoreID command_semaphore = driver->semaphore_create();
					r_command_buffer_pool.second.first.push_back(command_buffer);
					r_command_buffer_pool.second.second.push_back(command_semaphore);
				}

				// Start recording on the next usable command buffer from the pool.
				uint32_t command_buffer_index = r_command_buffer_pool.first.second++;
				r_command_buffer = r_command_buffer_pool.second.first[command_buffer_index];
				driver->command_buffer_begin(r_command_buffer);
			}

			const VectorView clear_values(
				draw_list_command->clear_values(), draw_list_command->clear_values_count);
#if defined(DEBUG_ENABLED) || defined(DEV_ENABLED)
			driver->command_insert_breadcrumb(r_command_buffer, draw_list_command->breadcrumb);
#endif
			RDD::RenderPassID render_pass;
			RDD::FramebufferID framebuffer;
			if (draw_list_command->framebuffer_cache != nullptr) {
				_get_draw_list_render_pass_and_framebuffer(
					draw_list_command, render_pass, framebuffer);
			}
			else {
				render_pass = draw_list_command->render_pass;
				framebuffer = draw_list_command->framebuffer;
			}

			if (framebuffer && render_pass) {
				driver->command_begin_render_pass(r_command_buffer, render_pass, framebuffer,
					draw_list_command->command_buffer_type, draw_list_command->region,
					clear_values);
				_run_draw_list_command(r_command_buffer, draw_list_command->draw_list_instruction_data(),
					draw_list_command->instruction_data_size);
				driver->command_end_render_pass(r_command_buffer);
			}
		} break;
		case RecordedCommand::TYPE_TEXTURE_CLEAR_COLOR: {
			const RecordedCommand* texture_clear_color_command =
				reinterpret_cast<const RecordedCommand*>(command);
			driver->command_clear_color_texture(r_command_buffer,
				texture_clear_color_command->texture, RDD::TEXTURE_LAYOUT_COPY_DST_OPTIMAL,
				texture_clear_color_command->color, texture_clear_color_command->range);
		} break;
		case RecordedCommand::TYPE_TEXTURE_CLEAR_DEPTH_STENCIL: {
			const RecordedCommand* texture_clear_depth_stencil_command =
				reinterpret_cast<const RecordedCommand*>(command);
			driver->command_clear_depth_stencil_texture(r_command_buffer,
				texture_clear_depth_stencil_command->texture, RDD::TEXTURE_LAYOUT_COPY_DST_OPTIMAL,
				texture_clear_depth_stencil_command->depth,
				texture_clear_depth_stencil_command->stencil,
				texture_clear_depth_stencil_command->range);
		} break;
		case RecordedCommand::TYPE_TEXTURE_COPY: {
			const RecordedCommand* texture_copy_command =
				reinterpret_cast<const RecordedCommand*>(command);
			const VectorView<RDD::TextureCopyRegion> command_texture_copy_regions_view(
				texture_copy_command->texture_copy_regions(),
				texture_copy_command->texture_copy_regions_count);
			driver->command_copy_texture(r_command_buffer, texture_copy_command->from_texture,
				RDD::TEXTURE_LAYOUT_COPY_SRC_OPTIMAL, texture_copy_command->to_texture,
				RDD::TEXTURE_LAYOUT_COPY_DST_OPTIMAL, command_texture_copy_regions_view);
		} break;
		case RecordedCommand::TYPE_TEXTURE_GET_DATA: {
			const RecordedCommand* texture_get_data_command =
				reinterpret_cast<const RecordedCommand*>(command);
			const VectorView<RDD::BufferTextureCopyRegion> command_buffer_texture_copy_regions_view(
				texture_get_data_command->buffer_texture_copy_regions(),
				texture_get_data_command->buffer_texture_copy_regions_count);
			driver->command_copy_texture_to_buffer(r_command_buffer,
				texture_get_data_command->from_texture, RDD::TEXTURE_LAYOUT_COPY_SRC_OPTIMAL,
				texture_get_data_command->to_buffer, command_buffer_texture_copy_regions_view);
		} break;
		case RecordedCommand::TYPE_TEXTURE_RESOLVE: {
			const RecordedCommand* texture_resolve_command =
				reinterpret_cast<const RecordedCommand*>(command);
			driver->command_resolve_texture(r_command_buffer, texture_resolve_command->from_texture,
				RDD::TEXTURE_LAYOUT_RESOLVE_SRC_OPTIMAL, texture_resolve_command->src_layer,
				texture_resolve_command->src_mipmap, texture_resolve_command->to_texture,
				RDD::TEXTURE_LAYOUT_RESOLVE_DST_OPTIMAL, texture_resolve_command->dst_layer,
				texture_resolve_command->dst_mipmap);
		} break;
		case RecordedCommand::TYPE_TEXTURE_UPDATE: {
			const RecordedCommand* texture_update_command =
				reinterpret_cast<const RecordedCommand*>(command);
			const RecordedBufferToTextureCopy* command_buffer_to_texture_copies =
				texture_update_command->buffer_to_texture_copies();
			for (uint32_t j = 0; j < texture_update_command->buffer_to_texture_copies_count; j++) {
				driver->command_copy_buffer_to_texture(r_command_buffer,
					command_buffer_to_texture_copies[j].first,
					texture_update_command->to_texture, RDD::TEXTURE_LAYOUT_COPY_DST_OPTIMAL,
					command_buffer_to_texture_copies[j].second);
			}
		} break;
		case RecordedCommand::TYPE_CAPTURE_TIMESTAMP: {
			const RecordedCommand* texture_capture_timestamp_command =
				reinterpret_cast<const RecordedCommand*>(command);
			driver->command_timestamp_write(r_command_buffer,
				texture_capture_timestamp_command->pool, texture_capture_timestamp_command->index);
		} break;
		default: {
			DEV_ASSERT(false && "Unknown recorded command type.");
			return;
		}
		}
	}
}

void RenderingDeviceGraph::_run_label_command_change(RDD::CommandBufferID p_command_buffer,
	int32_t p_new_label_index, int32_t p_new_level, bool p_ignore_previous_value,
	bool p_use_label_for_empty, const RecordedCommandSort* p_sorted_commands,
	uint32_t p_sorted_commands_count, int32_t& r_current_label_index,
	int32_t& r_current_label_level)
{
	if (command_label_count == 0) {
		// Ignore any label operations if no labels were pushed.
		return;
	}

	if (p_ignore_previous_value || p_new_label_index != r_current_label_index ||
		p_new_level != r_current_label_level) {
		if (!p_ignore_previous_value &&
			(p_use_label_for_empty || r_current_label_index >= 0 || r_current_label_level >= 0)) {
			// End the current label.
			driver->command_end_label(p_command_buffer);
		}

		String label_name;
		Color label_color;
		if (p_new_label_index >= 0) {
			const char* label_chars =
				&command_label_chars[command_label_offsets[p_new_label_index]];
			label_name.append_utf8(label_chars);
			label_color = command_label_colors[p_new_label_index];
		}
		else if (p_use_label_for_empty) {
			label_name = "Command Graph";
			label_color = Color(1, 1, 1, 1);
		}
		else {
			return;
		}

		// Add the level to the name.
		label_name += " (L" + itos(p_new_level) + ")";

		if (p_sorted_commands != nullptr && p_sorted_commands_count > 0) {
			// Analyze the commands in the level that have the same label to detect what type of
			// operations are performed.
			bool copy_commands = false;
			bool compute_commands = false;
			bool draw_commands = false;
			bool custom_commands = false;
			for (uint32_t i = 0; i < p_sorted_commands_count; i++) {
				const uint32_t command_index = tuple_get<2>(p_sorted_commands[i]);
				const uint32_t command_data_offset = command_data_offsets[command_index];
				const RecordedCommand* command =
					reinterpret_cast<RecordedCommand*>(&command_data[command_data_offset]);
				if (command->label_index != p_new_label_index) {
					break;
				}

				switch (command->type) {
				case RecordedCommand::TYPE_BUFFER_CLEAR:
				case RecordedCommand::TYPE_BUFFER_COPY:
				case RecordedCommand::TYPE_BUFFER_GET_DATA:
				case RecordedCommand::TYPE_BUFFER_UPDATE:
				case RecordedCommand::TYPE_TEXTURE_CLEAR_COLOR:
				case RecordedCommand::TYPE_TEXTURE_CLEAR_DEPTH_STENCIL:
				case RecordedCommand::TYPE_TEXTURE_COPY:
				case RecordedCommand::TYPE_TEXTURE_GET_DATA:
				case RecordedCommand::TYPE_TEXTURE_RESOLVE:
				case RecordedCommand::TYPE_TEXTURE_UPDATE: {
					copy_commands = true;
				} break;
				case RecordedCommand::TYPE_COMPUTE_LIST: {
					compute_commands = true;
				} break;
				case RecordedCommand::TYPE_DRAW_LIST: {
					draw_commands = true;
				} break;
				case RecordedCommand::TYPE_DRIVER_CALLBACK: {
					custom_commands = true;
				} break;
				default: {
					// Ignore command.
				} break;
				}

				if (copy_commands && compute_commands && draw_commands && custom_commands) {
					// There's no more command types to find.
					break;
				}
			}

			if (copy_commands || compute_commands || draw_commands || custom_commands) {
				// Add the operations to the name.
				bool plus_after_copy =
					copy_commands && (compute_commands || draw_commands || custom_commands);
				bool plus_after_compute = compute_commands && (draw_commands || custom_commands);
				bool plus_after_draw = draw_commands && custom_commands;
				label_name += " (";
				label_name += copy_commands ? "Copy" : "";
				label_name += plus_after_copy ? "+" : "";
				label_name += compute_commands ? "Compute" : "";
				label_name += plus_after_compute ? "+" : "";
				label_name += draw_commands ? "Draw" : "";
				label_name += plus_after_draw ? "+" : "";
				label_name += custom_commands ? "Custom" : "";
				label_name += ")";
			}
		}

		// Start the new label.
		CharString label_name_utf8 = label_name.utf8();
		driver->command_begin_label(p_command_buffer, label_name_utf8.get_data(), label_color);

		r_current_label_index = p_new_label_index;
		r_current_label_level = p_new_level;
	}
}

void RenderingDeviceGraph::_boost_priority_for_render_commands(
	RecordedCommandSort* p_sorted_commands, uint32_t p_sorted_commands_count,
	uint32_t& r_boosted_priority)
{
	if (p_sorted_commands_count == 0) {
		return;
	}

	const uint32_t boosted_priority_value = 0;
	if (r_boosted_priority > 0) {
		bool perform_sort = false;
		for (uint32_t j = 0; j < p_sorted_commands_count; j++) {
			if (tuple_get<1>(p_sorted_commands[j]) == r_boosted_priority) {
				tuple_get<1>(p_sorted_commands[j]) = boosted_priority_value;
				perform_sort = true;
			}
		}

		if (perform_sort) {
			SortArray<RecordedCommandSort> command_sorter;
			command_sorter.sort(p_sorted_commands, p_sorted_commands_count);
		}
	}

	if (tuple_get<1>(p_sorted_commands[p_sorted_commands_count - 1]) != boosted_priority_value) {
		r_boosted_priority = tuple_get<1>(p_sorted_commands[p_sorted_commands_count - 1]);
	}
}

void RenderingDeviceGraph::finalize()
{
	if (!frames.is_empty()) {
		_wait_for_secondary_command_buffer_tasks();
	}

	for (Frame& f : frames) {
		for (SecondaryCommandBuffer& secondary : f.first) {
			if (secondary.second.first.second.id != 0) {
				driver->command_pool_free(secondary.second.first.second);
			}
		}
	}

	frames.clear();
}

void RenderingDeviceGraph::begin()
{
	command_data.clear();
	command_data_offsets.clear();
	command_normalization_barriers.clear();
	command_transition_barriers.clear();
	command_buffer_barriers.clear();
	command_label_chars.clear();
	command_label_colors.clear();
	command_label_offsets.clear();
	command_list_nodes.clear();
	read_slice_list_nodes.clear();
	write_slice_list_nodes.clear();
	command_count = 0;
	command_label_count = 0;
	command_timestamp_index = -1;
	command_synchronization_index = -1;
	command_synchronization_pending = false;
	command_label_index = -1;
	frames[frame].second = 0;
	draw_instruction_list.index = 0;
	compute_instruction_list.index = 0;
	tracking_frame++;

#ifdef DEV_ENABLED
	write_dependency_counters.clear();
#endif
}

void RenderingDeviceGraph::add_buffer_clear(
	RDD::BufferID p_dst, ResourceTracker* p_dst_tracker, uint32_t p_offset, uint32_t p_size)
{
	DEV_ASSERT(p_dst_tracker != nullptr);

	int32_t command_index;
	RecordedCommand* command = reinterpret_cast<RecordedCommand*>(
		_allocate_command(sizeof(RecordedCommand), command_index));
	command->type = RecordedCommand::TYPE_BUFFER_CLEAR;
	command->buffer = p_dst;
	command->offset = p_offset;
	command->size = p_size;

	ResourceUsage usage;
	if (driver_clears_with_copy_engine) {
		command->self_stages = RDD::PIPELINE_STAGE_COPY_BIT;
		usage = RESOURCE_USAGE_COPY_TO;
	}
	else {
		// If the driver is uncapable of using the copy engine for clearing the buffer (e.g. D3D12),
		// we must transition it to storage buffer read/write usage.
		command->self_stages = RDD::PIPELINE_STAGE_CLEAR_STORAGE_BIT;
		usage = RESOURCE_USAGE_STORAGE_BUFFER_READ_WRITE;
	}

	_add_command_to_graph(&p_dst_tracker, &usage, 1, command_index, command);
}

void RenderingDeviceGraph::add_buffer_copy(RDD::BufferID p_src, ResourceTracker* p_src_tracker,
	RDD::BufferID p_dst, ResourceTracker* p_dst_tracker, RDD::BufferCopyRegion p_region)
{
	// Source tracker is allowed to be null as it could be a read-only buffer.
	DEV_ASSERT(p_dst_tracker != nullptr);

	int32_t command_index;
	RecordedCommand* command = reinterpret_cast<RecordedCommand*>(
		_allocate_command(sizeof(RecordedCommand), command_index));
	command->type = RecordedCommand::TYPE_BUFFER_COPY;
	command->self_stages = RDD::PIPELINE_STAGE_COPY_BIT;
	command->source = p_src;
	command->destination = p_dst;
	command->buffer_copy_region = p_region;

	ResourceTracker* trackers[2] = {p_dst_tracker, p_src_tracker};
	ResourceUsage usages[2] = {RESOURCE_USAGE_COPY_TO, RESOURCE_USAGE_COPY_FROM};
	_add_command_to_graph(
		trackers, usages, p_src_tracker != nullptr ? 2 : 1, command_index, command);
}

void RenderingDeviceGraph::add_buffer_get_data(RDD::BufferID p_src, ResourceTracker* p_src_tracker,
	RDD::BufferID p_dst, RDD::BufferCopyRegion p_region)
{
	// Source tracker is allowed to be null as it could be a read-only buffer.
	int32_t command_index;
	RecordedCommand* command = reinterpret_cast<RecordedCommand*>(
		_allocate_command(sizeof(RecordedCommand), command_index));
	command->type = RecordedCommand::TYPE_BUFFER_GET_DATA;
	command->self_stages = RDD::PIPELINE_STAGE_COPY_BIT;
	command->source = p_src;
	command->destination = p_dst;
	command->buffer_copy_region = p_region;

	if (p_src_tracker != nullptr) {
		ResourceUsage usage = RESOURCE_USAGE_COPY_FROM;
		_add_command_to_graph(&p_src_tracker, &usage, 1, command_index, command);
	}
	else {
		_add_command_to_graph(nullptr, nullptr, 0, command_index, command);
	}
}

void RenderingDeviceGraph::add_buffer_update(RDD::BufferID p_dst, ResourceTracker* p_dst_tracker,
	VectorView<RecordedBufferCopy> p_buffer_copies)
{
	DEV_ASSERT(p_dst_tracker != nullptr);

	size_t buffer_copies_size = p_buffer_copies.size() * sizeof(RecordedBufferCopy);
	uint64_t command_size = sizeof(RecordedCommand) + buffer_copies_size;
	int32_t command_index;
	RecordedCommand* command = reinterpret_cast<RecordedCommand*>(
		_allocate_command(command_size, command_index));
	command->type = RecordedCommand::TYPE_BUFFER_UPDATE;
	command->self_stages = RDD::PIPELINE_STAGE_COPY_BIT;
	command->destination = p_dst;
	command->buffer_copies_count = p_buffer_copies.size();

	RecordedBufferCopy* buffer_copies = command->buffer_copies();
	for (uint32_t i = 0; i < command->buffer_copies_count; i++) {
		buffer_copies[i] = p_buffer_copies[i];
	}

	ResourceUsage buffer_usage = RESOURCE_USAGE_COPY_TO;
	_add_command_to_graph(&p_dst_tracker, &buffer_usage, 1, command_index, command);
}

void RenderingDeviceGraph::add_driver_callback(RDD::DriverCallback p_callback, void* p_userdata,
	VectorView<ResourceTracker*> p_trackers,
	VectorView<RenderingDeviceGraph::ResourceUsage> p_usages)
{
	DEV_ASSERT(p_trackers.size() == p_usages.size());

	int32_t command_index;
	RecordedCommand* command = reinterpret_cast<RecordedCommand*>(
		_allocate_command(sizeof(RecordedCommand), command_index));
	command->type = RecordedCommand::TYPE_DRIVER_CALLBACK;
	command->callback = p_callback;
	command->userdata = p_userdata;
	_add_command_to_graph((ResourceTracker**)p_trackers.ptr(), (ResourceUsage*)p_usages.ptr(),
		p_trackers.size(), command_index, command);
}

void RenderingDeviceGraph::add_compute_list_begin(
	RDC::BreadcrumbMarker p_phase, uint32_t p_breadcrumb_data)
{
	compute_instruction_list.clear();
#if defined(DEBUG_ENABLED) || defined(DEV_ENABLED)
	compute_instruction_list.breadcrumb = p_breadcrumb_data | (p_phase & ((1 << 16) - 1));
#endif
	compute_instruction_list.index++;
}

void RenderingDeviceGraph::add_compute_list_bind_pipeline(RDD::PipelineID p_pipeline)
{
	ComputeListInstruction* instruction =
		reinterpret_cast<ComputeListInstruction*>(
			_allocate_compute_list_instruction(sizeof(ComputeListInstruction)));
	instruction->type = ComputeListInstruction::TYPE_BIND_PIPELINE;
	instruction->pipeline = p_pipeline;
	compute_instruction_list.stages |= RDD::PIPELINE_STAGE_COMPUTE_SHADER_BIT;
}

void RenderingDeviceGraph::add_compute_list_bind_uniform_set(
	RDD::ShaderID p_shader, RDD::UniformSetID p_uniform_set, uint32_t set_index)
{
	add_compute_list_bind_uniform_sets(p_shader, VectorView(&p_uniform_set, 1), set_index, 1);
}

void RenderingDeviceGraph::add_compute_list_bind_uniform_sets(RDD::ShaderID p_shader,
	VectorView<RDD::UniformSetID> p_uniform_sets, uint32_t p_first_set_index, uint32_t p_set_count)
{
	DEV_ASSERT(p_uniform_sets.size() >= p_set_count);

	uint32_t instruction_size =
		sizeof(ComputeListInstruction) + sizeof(RDD::UniformSetID) * p_set_count;
	ComputeListInstruction* instruction =
		reinterpret_cast<ComputeListInstruction*>(
			_allocate_compute_list_instruction(instruction_size));
	instruction->type = ComputeListInstruction::TYPE_BIND_UNIFORM_SETS;
	instruction->shader = p_shader;
	instruction->first_set_index = p_first_set_index;
	instruction->set_count = p_set_count;
	instruction->dynamic_offsets_mask = driver->uniform_sets_get_dynamic_offsets(
		p_uniform_sets, p_shader, p_first_set_index, p_set_count);

	RDD::UniformSetID* ids = instruction->uniform_set_ids();
	for (uint32_t i = 0; i < p_set_count; i++) {
		ids[i] = p_uniform_sets[i];
	}
}

void RenderingDeviceGraph::add_compute_list_dispatch(
	uint32_t p_x_groups, uint32_t p_y_groups, uint32_t p_z_groups)
{
	ComputeListInstruction* instruction = reinterpret_cast<ComputeListInstruction*>(
		_allocate_compute_list_instruction(sizeof(ComputeListInstruction)));
	instruction->type = ComputeListInstruction::TYPE_DISPATCH;
	instruction->x_groups = p_x_groups;
	instruction->y_groups = p_y_groups;
	instruction->z_groups = p_z_groups;
}

void RenderingDeviceGraph::add_compute_list_dispatch_indirect(
	RDD::BufferID p_buffer, uint32_t p_offset)
{
	ComputeListInstruction* instruction =
		reinterpret_cast<ComputeListInstruction*>(
			_allocate_compute_list_instruction(sizeof(ComputeListInstruction)));
	instruction->type = ComputeListInstruction::TYPE_DISPATCH_INDIRECT;
	instruction->buffer = p_buffer;
	instruction->offset = p_offset;
	compute_instruction_list.stages |= RDD::PIPELINE_STAGE_DRAW_INDIRECT_BIT;
}

void RenderingDeviceGraph::add_compute_list_set_push_constant(
	RDD::ShaderID p_shader, const void* p_data, uint32_t p_data_size)
{
	uint32_t instruction_size = sizeof(ComputeListInstruction) + p_data_size;
	ComputeListInstruction* instruction =
		reinterpret_cast<ComputeListInstruction*>(
			_allocate_compute_list_instruction(instruction_size));
	instruction->type = ComputeListInstruction::TYPE_SET_PUSH_CONSTANT;
	instruction->size = p_data_size;
	instruction->shader = p_shader;
	memcpy(instruction->data(), p_data, p_data_size);
}

void RenderingDeviceGraph::add_compute_list_uniform_set_prepare_for_use(
	RDD::ShaderID p_shader, RDD::UniformSetID p_uniform_set, uint32_t set_index)
{
	ComputeListInstruction* instruction =
		reinterpret_cast<ComputeListInstruction*>(
			_allocate_compute_list_instruction(
				sizeof(ComputeListInstruction)));
	instruction->type = ComputeListInstruction::TYPE_UNIFORM_SET_PREPARE_FOR_USE;
	instruction->shader = p_shader;
	instruction->uniform_set = p_uniform_set;
	instruction->set_index = set_index;
}

void RenderingDeviceGraph::add_compute_list_usage(ResourceTracker* p_tracker, ResourceUsage p_usage)
{
	DEV_ASSERT(p_tracker != nullptr);

	p_tracker->reset_if_outdated(tracking_frame);

	if (p_tracker->compute_list_index != compute_instruction_list.index) {
		compute_instruction_list.command_trackers.push_back(p_tracker);
		compute_instruction_list.command_tracker_usages.push_back(p_usage);
		p_tracker->compute_list_index = compute_instruction_list.index;
		p_tracker->compute_list_usage = p_usage;
	}
#ifdef DEV_ENABLED
	else if (p_tracker->compute_list_usage != p_usage) {
		ERR_FAIL_MSG(vformat("Tracker can't have more than one type of usage in the same compute "
							 "list. Compute list usage is %s and the requested usage is %s.",
			_usage_to_string(p_tracker->compute_list_usage), _usage_to_string(p_usage)));
	}
#endif
}

void RenderingDeviceGraph::add_compute_list_usages(
	VectorView<ResourceTracker*> p_trackers, VectorView<ResourceUsage> p_usages)
{
	DEV_ASSERT(p_trackers.size() == p_usages.size());

	for (uint32_t i = 0; i < p_trackers.size(); i++) {
		add_compute_list_usage(p_trackers[i], p_usages[i]);
	}
}

void RenderingDeviceGraph::add_compute_list_end()
{
	int32_t command_index;
	uint32_t instruction_data_size = compute_instruction_list.data.size();
	uint32_t command_size = sizeof(RecordedCommand) + instruction_data_size;
	RecordedCommand* command = reinterpret_cast<RecordedCommand*>(
		_allocate_command(command_size, command_index));
	command->type = RecordedCommand::TYPE_COMPUTE_LIST;
	command->self_stages = compute_instruction_list.stages;
	command->instruction_data_size = instruction_data_size;
	memcpy(command->instruction_data(), compute_instruction_list.data.ptr(),
		instruction_data_size);
	_add_command_to_graph(compute_instruction_list.command_trackers.ptr(),
		compute_instruction_list.command_tracker_usages.ptr(),
		compute_instruction_list.command_trackers.size(), command_index, command);
}

void RenderingDeviceGraph::add_draw_list_begin(FramebufferCache* p_framebuffer_cache,
	Rect2i p_region, VectorView<AttachmentOperation> p_attachment_operations,
	VectorView<RDD::RenderPassClearValue> p_attachment_clear_values, uint32_t p_stages,
	uint32_t p_breadcrumb, bool p_split_cmd_buffer)
{
	_add_draw_list_begin(p_framebuffer_cache, RDD::RenderPassID(), RDD::FramebufferID(), p_region,
		p_attachment_operations, p_attachment_clear_values, p_stages, p_breadcrumb,
		p_split_cmd_buffer);
}

void RenderingDeviceGraph::add_draw_list_begin(RDD::RenderPassID p_render_pass,
	RDD::FramebufferID p_framebuffer, Rect2i p_region,
	VectorView<AttachmentOperation> p_attachment_operations,
	VectorView<RDD::RenderPassClearValue> p_attachment_clear_values, uint32_t p_stages,
	uint32_t p_breadcrumb, bool p_split_cmd_buffer)
{
	_add_draw_list_begin(nullptr, p_render_pass, p_framebuffer, p_region, p_attachment_operations,
		p_attachment_clear_values, p_stages, p_breadcrumb, p_split_cmd_buffer);
}

void RenderingDeviceGraph::add_draw_list_bind_index_buffer(
	RDD::BufferID p_buffer, RenderingDeviceCommons::IndexBufferFormat p_format, uint32_t p_offset)
{
	DrawListInstruction* instruction =
		reinterpret_cast<DrawListInstruction*>(
			_allocate_draw_list_instruction(sizeof(DrawListInstruction)));
	instruction->type = DrawListInstruction::TYPE_BIND_INDEX_BUFFER;
	instruction->buffer = p_buffer;
	instruction->format = p_format;
	instruction->offset = p_offset;
	draw_instruction_list.stages |= RDD::PIPELINE_STAGE_VERTEX_INPUT_BIT;
}

void RenderingDeviceGraph::add_draw_list_bind_pipeline(
	RDD::PipelineID p_pipeline, uint32_t p_pipeline_stage_bits)
{
	DrawListInstruction* instruction =
		reinterpret_cast<DrawListInstruction*>(
			_allocate_draw_list_instruction(sizeof(DrawListInstruction)));
	instruction->type = DrawListInstruction::TYPE_BIND_PIPELINE;
	instruction->pipeline = p_pipeline;
	draw_instruction_list.stages = draw_instruction_list.stages | p_pipeline_stage_bits;
}

void RenderingDeviceGraph::add_draw_list_bind_uniform_set(
	RDD::ShaderID p_shader, RDD::UniformSetID p_uniform_set, uint32_t set_index)
{
	add_draw_list_bind_uniform_sets(p_shader, VectorView(&p_uniform_set, 1), set_index, 1);
}

void RenderingDeviceGraph::add_draw_list_bind_uniform_sets(RDD::ShaderID p_shader,
	VectorView<RDD::UniformSetID> p_uniform_sets, uint32_t p_first_index, uint32_t p_set_count)
{
	DEV_ASSERT(p_uniform_sets.size() >= p_set_count);

	uint32_t instruction_size =
		sizeof(DrawListInstruction) + sizeof(RDD::UniformSetID) * p_set_count;
	DrawListInstruction* instruction =
		reinterpret_cast<DrawListInstruction*>(
			_allocate_draw_list_instruction(instruction_size));
	instruction->type = DrawListInstruction::TYPE_BIND_UNIFORM_SETS;
	instruction->shader = p_shader;
	instruction->first_set_index = p_first_index;
	instruction->set_count = p_set_count;
	instruction->dynamic_offsets_mask = driver->uniform_sets_get_dynamic_offsets(
		p_uniform_sets, p_shader, p_first_index, p_set_count);

	for (uint32_t i = 0; i < p_set_count; i++) {
		instruction->uniform_set_ids()[i] = p_uniform_sets[i];
	}
}

void RenderingDeviceGraph::add_draw_list_bind_vertex_buffers(
	Span<RDD::BufferID> p_vertex_buffers, Span<uint64_t> p_vertex_buffer_offsets)
{
	DEV_ASSERT(p_vertex_buffers.size() == p_vertex_buffer_offsets.size());

	uint32_t instruction_size = sizeof(DrawListInstruction) +
								sizeof(RDD::BufferID) * p_vertex_buffers.size() +
								sizeof(uint64_t) * p_vertex_buffer_offsets.size();
	DrawListInstruction* instruction =
		reinterpret_cast<DrawListInstruction*>(
			_allocate_draw_list_instruction(instruction_size));
	instruction->type = DrawListInstruction::TYPE_BIND_VERTEX_BUFFERS;
	instruction->vertex_buffers_count = p_vertex_buffers.size();
	instruction->vertex_buffers_dynamic_offsets_mask = driver->buffer_get_dynamic_offsets(p_vertex_buffers);

	RDD::BufferID* vertex_buffers = instruction->vertex_buffers();
	uint64_t* vertex_buffer_offsets = instruction->vertex_buffer_offsets();
	for (uint32_t i = 0; i < instruction->vertex_buffers_count; i++) {
		vertex_buffers[i] = p_vertex_buffers[i];
		vertex_buffer_offsets[i] = p_vertex_buffer_offsets[i];
	}

	if (instruction->vertex_buffers_count > 0) {
		draw_instruction_list.stages |= RDD::PIPELINE_STAGE_VERTEX_INPUT_BIT;
	}
}

void RenderingDeviceGraph::add_draw_list_clear_attachments(
	VectorView<RDD::AttachmentClear> p_attachments_clear,
	VectorView<Rect2i> p_attachments_clear_rect)
{
	uint32_t instruction_size = sizeof(DrawListInstruction) +
								sizeof(RDD::AttachmentClear) * p_attachments_clear.size() +
								sizeof(Rect2i) * p_attachments_clear_rect.size();
	DrawListInstruction* instruction =
		reinterpret_cast<DrawListInstruction*>(
			_allocate_draw_list_instruction(instruction_size));
	instruction->type = DrawListInstruction::TYPE_CLEAR_ATTACHMENTS;
	instruction->attachments_clear_count = p_attachments_clear.size();
	instruction->attachments_clear_rect_count = p_attachments_clear_rect.size();

	RDD::AttachmentClear* attachments_clear = instruction->attachments_clear();
	Rect2i* attachments_clear_rect = instruction->attachments_clear_rect();
	for (uint32_t i = 0; i < instruction->attachments_clear_count; i++) {
		attachments_clear[i] = p_attachments_clear[i];
	}

	for (uint32_t i = 0; i < instruction->attachments_clear_rect_count; i++) {
		attachments_clear_rect[i] = p_attachments_clear_rect[i];
	}
}

void RenderingDeviceGraph::add_draw_list_draw(uint32_t p_vertex_count, uint32_t p_instance_count)
{
	DrawListInstruction* instruction = reinterpret_cast<DrawListInstruction*>(
		_allocate_draw_list_instruction(sizeof(DrawListInstruction)));
	instruction->type = DrawListInstruction::TYPE_DRAW;
	instruction->vertex_count = p_vertex_count;
	instruction->instance_count = p_instance_count;
}

void RenderingDeviceGraph::add_draw_list_draw_indexed(
	uint32_t p_index_count, uint32_t p_instance_count, uint32_t p_first_index)
{
	DrawListInstruction* instruction = reinterpret_cast<DrawListInstruction*>(
		_allocate_draw_list_instruction(sizeof(DrawListInstruction)));
	instruction->type = DrawListInstruction::TYPE_DRAW_INDEXED;
	instruction->index_count = p_index_count;
	instruction->instance_count = p_instance_count;
	instruction->first_index = p_first_index;
}

void RenderingDeviceGraph::add_draw_list_draw_indirect(
	RDD::BufferID p_buffer, uint32_t p_offset, uint32_t p_draw_count, uint32_t p_stride)
{
	DrawListInstruction* instruction =
		reinterpret_cast<DrawListInstruction*>(
			_allocate_draw_list_instruction(sizeof(DrawListInstruction)));
	instruction->type = DrawListInstruction::TYPE_DRAW_INDIRECT;
	instruction->buffer = p_buffer;
	instruction->offset = p_offset;
	instruction->draw_count = p_draw_count;
	instruction->stride = p_stride;
	draw_instruction_list.stages |= RDD::PIPELINE_STAGE_DRAW_INDIRECT_BIT;
}

void RenderingDeviceGraph::add_draw_list_draw_indexed_indirect(
	RDD::BufferID p_buffer, uint32_t p_offset, uint32_t p_draw_count, uint32_t p_stride)
{
	DrawListInstruction* instruction =
		reinterpret_cast<DrawListInstruction*>(
			_allocate_draw_list_instruction(sizeof(DrawListInstruction)));
	instruction->type = DrawListInstruction::TYPE_DRAW_INDEXED_INDIRECT;
	instruction->buffer = p_buffer;
	instruction->offset = p_offset;
	instruction->draw_count = p_draw_count;
	instruction->stride = p_stride;
	draw_instruction_list.stages |= RDD::PIPELINE_STAGE_DRAW_INDIRECT_BIT;
}

void RenderingDeviceGraph::add_draw_list_execute_commands(RDD::CommandBufferID p_command_buffer)
{
	DrawListInstruction* instruction =
		reinterpret_cast<DrawListInstruction*>(
			_allocate_draw_list_instruction(sizeof(DrawListInstruction)));
	instruction->type = DrawListInstruction::TYPE_EXECUTE_COMMANDS;
	instruction->command_buffer = p_command_buffer;
}

void RenderingDeviceGraph::add_draw_list_next_subpass(RDD::CommandBufferType p_command_buffer_type)
{
	DrawListInstruction* instruction = reinterpret_cast<DrawListInstruction*>(
		_allocate_draw_list_instruction(sizeof(DrawListInstruction)));
	instruction->type = DrawListInstruction::TYPE_NEXT_SUBPASS;
	instruction->command_buffer_type = p_command_buffer_type;
}

void RenderingDeviceGraph::add_draw_list_set_blend_constants(const Color& p_color)
{
	DrawListInstruction* instruction =
		reinterpret_cast<DrawListInstruction*>(
			_allocate_draw_list_instruction(sizeof(DrawListInstruction)));
	instruction->type = DrawListInstruction::TYPE_SET_BLEND_CONSTANTS;
	instruction->color = p_color;
}

void RenderingDeviceGraph::add_draw_list_set_line_width(float p_width)
{
	DrawListInstruction* instruction =
		reinterpret_cast<DrawListInstruction*>(
			_allocate_draw_list_instruction(sizeof(DrawListInstruction)));
	instruction->type = DrawListInstruction::TYPE_SET_LINE_WIDTH;
	instruction->width = p_width;
}

void RenderingDeviceGraph::add_draw_list_set_push_constant(
	RDD::ShaderID p_shader, const void* p_data, uint32_t p_data_size)
{
	uint32_t instruction_size = sizeof(DrawListInstruction) + p_data_size;
	DrawListInstruction* instruction =
		reinterpret_cast<DrawListInstruction*>(
			_allocate_draw_list_instruction(instruction_size));
	instruction->type = DrawListInstruction::TYPE_SET_PUSH_CONSTANT;
	instruction->size = p_data_size;
	instruction->shader = p_shader;
	memcpy(instruction->data(), p_data, p_data_size);
}

void RenderingDeviceGraph::add_draw_list_set_scissor(Rect2i p_rect)
{
	DrawListInstruction* instruction = reinterpret_cast<DrawListInstruction*>(
		_allocate_draw_list_instruction(sizeof(DrawListInstruction)));
	instruction->type = DrawListInstruction::TYPE_SET_SCISSOR;
	instruction->rect = p_rect;
}

void RenderingDeviceGraph::add_draw_list_set_viewport(Rect2i p_rect)
{
	DrawListInstruction* instruction = reinterpret_cast<DrawListInstruction*>(
		_allocate_draw_list_instruction(sizeof(DrawListInstruction)));
	instruction->type = DrawListInstruction::TYPE_SET_VIEWPORT;
	instruction->rect = p_rect;
}

void RenderingDeviceGraph::add_draw_list_uniform_set_prepare_for_use(
	RDD::ShaderID p_shader, RDD::UniformSetID p_uniform_set, uint32_t set_index)
{
	DrawListInstruction* instruction =
		reinterpret_cast<DrawListInstruction*>(
			_allocate_draw_list_instruction(sizeof(DrawListInstruction)));
	instruction->type = DrawListInstruction::TYPE_UNIFORM_SET_PREPARE_FOR_USE;
	instruction->shader = p_shader;
	instruction->uniform_set = p_uniform_set;
	instruction->set_index = set_index;
}

void RenderingDeviceGraph::add_draw_list_usage(ResourceTracker* p_tracker, ResourceUsage p_usage)
{
	p_tracker->reset_if_outdated(tracking_frame);

	if (p_tracker->draw_list_index != draw_instruction_list.index) {
		draw_instruction_list.command_trackers.push_back(p_tracker);
		draw_instruction_list.command_tracker_usages.push_back(p_usage);
		p_tracker->draw_list_index = draw_instruction_list.index;
		p_tracker->draw_list_usage = p_usage;
	}
#ifdef DEV_ENABLED
	else if (p_tracker->draw_list_usage != p_usage) {
		ERR_FAIL_MSG(vformat("Tracker can't have more than one type of usage in the same draw "
							 "list. Draw list usage is %s and the requested usage is %s.",
			_usage_to_string(p_tracker->draw_list_usage), _usage_to_string(p_usage)));
	}
#endif
}

void RenderingDeviceGraph::add_draw_list_usages(
	VectorView<ResourceTracker*> p_trackers, VectorView<ResourceUsage> p_usages)
{
	DEV_ASSERT(p_trackers.size() == p_usages.size());

	for (uint32_t i = 0; i < p_trackers.size(); i++) {
		add_draw_list_usage(p_trackers[i], p_usages[i]);
	}
}

void RenderingDeviceGraph::add_draw_list_end()
{
	FramebufferCache* framebuffer_cache = draw_instruction_list.framebuffer_cache;
	int32_t command_index;
	uint32_t clear_values_size =
		sizeof(RDD::RenderPassClearValue) * draw_instruction_list.attachment_clear_values.size();
	uint32_t trackers_count = framebuffer_cache != nullptr ? tuple_get<3>(*framebuffer_cache).size() : 0;
	uint32_t trackers_and_ops_size = (sizeof(ResourceTracker*) + sizeof(RDD::AttachmentLoadOp) +
										 sizeof(RDD::AttachmentStoreOp)) *
									 trackers_count;
	uint32_t instruction_data_size = draw_instruction_list.data.size();
	uint32_t command_size = sizeof(RecordedCommand) + clear_values_size +
							trackers_and_ops_size + instruction_data_size;
	RecordedCommand* command =
		reinterpret_cast<RecordedCommand*>(_allocate_command(command_size, command_index));
	command->type = RecordedCommand::TYPE_DRAW_LIST;
	command->self_stages = draw_instruction_list.stages;
	command->framebuffer_cache = framebuffer_cache;
	command->render_pass = draw_instruction_list.render_pass;
	command->framebuffer = draw_instruction_list.framebuffer;
	command->instruction_data_size = instruction_data_size;
	command->command_buffer_type = RDD::COMMAND_BUFFER_TYPE_PRIMARY;
	command->region = draw_instruction_list.region;
#if defined(DEBUG_ENABLED) || defined(DEV_ENABLED)
	command->breadcrumb = draw_instruction_list.breadcrumb;
#endif
	command->split_cmd_buffer = draw_instruction_list.split_cmd_buffer;
	command->clear_values_count = draw_instruction_list.attachment_clear_values.size();
	command->trackers_count = trackers_count;

	// Initialize the load and store operations to their default behaviors. The store behavior will
	// be modified if a command depends on the result of this render pass.
	uint32_t attachment_op_count = draw_instruction_list.attachment_operations.size();
	ResourceTracker** trackers = command->trackers();
	RDD::AttachmentLoadOp* load_ops = command->load_ops();
	RDD::AttachmentStoreOp* store_ops = command->store_ops();
	for (uint32_t i = 0; i < command->trackers_count; i++) {
		ResourceTracker* resource_tracker = tuple_get<3>(*framebuffer_cache)[i];
		if (resource_tracker != nullptr) {
			if (i < command->clear_values_count && i < attachment_op_count &&
				draw_instruction_list.attachment_operations[i] == ATTACHMENT_OPERATION_CLEAR) {
				load_ops[i] = RDD::ATTACHMENT_LOAD_OP_CLEAR;
			}
			else if (i < attachment_op_count && draw_instruction_list.attachment_operations[i] ==
													  ATTACHMENT_OPERATION_IGNORE) {
				load_ops[i] = RDD::ATTACHMENT_LOAD_OP_DONT_CARE;
			}
			else if (resource_tracker->is_discardable) {
				bool resource_has_parent = resource_tracker->parent != nullptr;
				ResourceTracker* search_tracker =
					resource_has_parent ? resource_tracker->parent : resource_tracker;
				search_tracker->reset_if_outdated(tracking_frame);
				bool resource_was_modified_this_frame =
					search_tracker->write_command_or_list_index >= 0;
				load_ops[i] = resource_was_modified_this_frame ? RDD::ATTACHMENT_LOAD_OP_LOAD
															   : RDD::ATTACHMENT_LOAD_OP_DONT_CARE;
			}
			else {
				load_ops[i] = RDD::ATTACHMENT_LOAD_OP_LOAD;
			}

			store_ops[i] = resource_tracker->is_discardable ? RDD::ATTACHMENT_STORE_OP_DONT_CARE
															: RDD::ATTACHMENT_STORE_OP_STORE;
		}
		else {
			load_ops[i] = RDD::ATTACHMENT_LOAD_OP_DONT_CARE;
			store_ops[i] = RDD::ATTACHMENT_STORE_OP_DONT_CARE;
		}

		trackers[i] = resource_tracker;
	}

	RDD::RenderPassClearValue* clear_values = command->clear_values();
	for (uint32_t i = 0; i < command->clear_values_count; i++) {
		clear_values[i] = draw_instruction_list.attachment_clear_values[i];
	}

	memcpy(
		command->draw_list_instruction_data(), draw_instruction_list.data.ptr(), instruction_data_size);
	_add_command_to_graph(draw_instruction_list.command_trackers.ptr(),
		draw_instruction_list.command_tracker_usages.ptr(),
		draw_instruction_list.command_trackers.size(), command_index, command);
}

void RenderingDeviceGraph::add_texture_clear_color(RDD::TextureID p_dst,
	ResourceTracker* p_dst_tracker, const Color& p_color,
	const RDD::TextureSubresourceRange& p_range)
{
	DEV_ASSERT(p_dst_tracker != nullptr);

	int32_t command_index;
	RecordedCommand* command = reinterpret_cast<RecordedCommand*>(
		_allocate_command(sizeof(RecordedCommand), command_index));
	command->type = RecordedCommand::TYPE_TEXTURE_CLEAR_COLOR;
	command->texture = p_dst;
	command->color = p_color;
	command->range = p_range;

	ResourceUsage usage;
	if (driver_clears_with_copy_engine) {
		command->self_stages = RDD::PIPELINE_STAGE_COPY_BIT;
		usage = RESOURCE_USAGE_COPY_TO;
	}
	else {
		// If the driver is uncapable of using the copy engine for clearing the image (e.g. D3D12),
		// we must either transition the resource to a render target or a storage image as that's
		// the only two ways it can perform the operation.
		if (p_dst_tracker->texture_usage & RDC::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT) {
			command->self_stages = RDD::PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
			usage = RESOURCE_USAGE_ATTACHMENT_COLOR_READ_WRITE;
		}
		else {
			command->self_stages = RDD::PIPELINE_STAGE_CLEAR_STORAGE_BIT;
			usage = RESOURCE_USAGE_STORAGE_IMAGE_READ_WRITE;
		}
	}

	_add_command_to_graph(&p_dst_tracker, &usage, 1, command_index, command);
}

void RenderingDeviceGraph::add_texture_clear_depth_stencil(RDD::TextureID p_dst,
	ResourceTracker* p_dst_tracker, float p_depth, uint8_t p_stencil,
	const RDD::TextureSubresourceRange& p_range)
{
	DEV_ASSERT(p_dst_tracker != nullptr);

	int32_t command_index;
	RecordedCommand* command =
		reinterpret_cast<RecordedCommand*>(
			_allocate_command(sizeof(RecordedCommand), command_index));
	command->type = RecordedCommand::TYPE_TEXTURE_CLEAR_DEPTH_STENCIL;
	command->texture = p_dst;
	command->depth = p_depth;
	command->stencil = p_stencil;
	command->range = p_range;

	ResourceUsage usage;
	if (driver_clears_with_copy_engine) {
		command->self_stages = RDD::PIPELINE_STAGE_COPY_BIT;
		usage = RESOURCE_USAGE_COPY_TO;
	}
	else {
		// If the driver is uncapable of using the copy engine for clearing the image (e.g. D3D12),
		// we must transition the resource to a depth stencil as that's the only way it can perform
		// the operation.
		command->self_stages = RDD::PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT |
									  RDD::PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
		usage = RESOURCE_USAGE_ATTACHMENT_DEPTH_STENCIL_READ_WRITE;
	}

	_add_command_to_graph(&p_dst_tracker, &usage, 1, command_index, command);
}

void RenderingDeviceGraph::add_texture_copy(RDD::TextureID p_src, ResourceTracker* p_src_tracker,
	RDD::TextureID p_dst, ResourceTracker* p_dst_tracker,
	VectorView<RDD::TextureCopyRegion> p_texture_copy_regions)
{
	DEV_ASSERT(p_src_tracker != nullptr);
	DEV_ASSERT(p_dst_tracker != nullptr);

	int32_t command_index;
	uint64_t command_size = sizeof(RecordedCommand) +
							p_texture_copy_regions.size() * sizeof(RDD::TextureCopyRegion);
	RecordedCommand* command = reinterpret_cast<RecordedCommand*>(
		_allocate_command(command_size, command_index));
	command->type = RecordedCommand::TYPE_TEXTURE_COPY;
	command->self_stages = RDD::PIPELINE_STAGE_COPY_BIT;
	command->from_texture = p_src;
	command->to_texture = p_dst;
	command->texture_copy_regions_count = p_texture_copy_regions.size();

	RDD::TextureCopyRegion* texture_copy_regions = command->texture_copy_regions();
	for (uint32_t i = 0; i < command->texture_copy_regions_count; i++) {
		texture_copy_regions[i] = p_texture_copy_regions[i];
	}

	ResourceTracker* trackers[2] = {p_dst_tracker, p_src_tracker};
	ResourceUsage usages[2] = {RESOURCE_USAGE_COPY_TO, RESOURCE_USAGE_COPY_FROM};
	_add_command_to_graph(trackers, usages, 2, command_index, command);
}

void RenderingDeviceGraph::add_texture_get_data(RDD::TextureID p_src,
	ResourceTracker* p_src_tracker, RDD::BufferID p_dst,
	VectorView<RDD::BufferTextureCopyRegion> p_buffer_texture_copy_regions,
	ResourceTracker* p_dst_tracker)
{
	DEV_ASSERT(p_src_tracker != nullptr);

	int32_t command_index;
	uint64_t command_size =
		sizeof(RecordedCommand) +
		p_buffer_texture_copy_regions.size() * sizeof(RDD::BufferTextureCopyRegion);
	RecordedCommand* command = reinterpret_cast<RecordedCommand*>(
		_allocate_command(command_size, command_index));
	command->type = RecordedCommand::TYPE_TEXTURE_GET_DATA;
	command->self_stages = RDD::PIPELINE_STAGE_COPY_BIT;
	command->from_texture = p_src;
	command->to_buffer = p_dst;
	command->buffer_texture_copy_regions_count = p_buffer_texture_copy_regions.size();

	RDD::BufferTextureCopyRegion* buffer_texture_copy_regions =
		command->buffer_texture_copy_regions();
	for (uint32_t i = 0; i < command->buffer_texture_copy_regions_count; i++) {
		buffer_texture_copy_regions[i] = p_buffer_texture_copy_regions[i];
	}

	if (p_dst_tracker != nullptr) {
		// Add the optional destination tracker if it was provided.
		ResourceTracker* trackers[2] = {p_dst_tracker, p_src_tracker};
		ResourceUsage usages[2] = {RESOURCE_USAGE_COPY_TO, RESOURCE_USAGE_COPY_FROM};
		_add_command_to_graph(trackers, usages, 2, command_index, command);
	}
	else {
		ResourceUsage usage = RESOURCE_USAGE_COPY_FROM;
		_add_command_to_graph(&p_src_tracker, &usage, 1, command_index, command);
	}
}

void RenderingDeviceGraph::add_texture_resolve(RDD::TextureID p_src, ResourceTracker* p_src_tracker,
	RDD::TextureID p_dst, ResourceTracker* p_dst_tracker, uint32_t p_src_layer,
	uint32_t p_src_mipmap, uint32_t p_dst_layer, uint32_t p_dst_mipmap)
{
	DEV_ASSERT(p_src_tracker != nullptr);
	DEV_ASSERT(p_dst_tracker != nullptr);

	int32_t command_index;
	RecordedCommand* command = reinterpret_cast<RecordedCommand*>(
		_allocate_command(sizeof(RecordedCommand), command_index));
	command->type = RecordedCommand::TYPE_TEXTURE_RESOLVE;
	command->self_stages = RDD::PIPELINE_STAGE_RESOLVE_BIT;
	command->from_texture = p_src;
	command->to_texture = p_dst;
	command->src_layer = p_src_layer;
	command->src_mipmap = p_src_mipmap;
	command->dst_layer = p_dst_layer;
	command->dst_mipmap = p_dst_mipmap;

	ResourceTracker* trackers[2] = {p_dst_tracker, p_src_tracker};
	ResourceUsage usages[2] = {RESOURCE_USAGE_RESOLVE_TO, RESOURCE_USAGE_RESOLVE_FROM};
	_add_command_to_graph(trackers, usages, 2, command_index, command);
}

void RenderingDeviceGraph::add_texture_update(RDD::TextureID p_dst, ResourceTracker* p_dst_tracker,
	VectorView<RecordedBufferToTextureCopy> p_buffer_copies,
	VectorView<ResourceTracker*> p_buffer_trackers)
{
	DEV_ASSERT(p_dst_tracker != nullptr);

	int32_t command_index;
	uint64_t command_size = sizeof(RecordedCommand) +
							p_buffer_copies.size() * sizeof(RecordedBufferToTextureCopy);
	RecordedCommand* command = reinterpret_cast<RecordedCommand*>(
		_allocate_command(command_size, command_index));
	command->type = RecordedCommand::TYPE_TEXTURE_UPDATE;
	command->self_stages = RDD::PIPELINE_STAGE_COPY_BIT;
	command->to_texture = p_dst;
	command->buffer_to_texture_copies_count = p_buffer_copies.size();

	RecordedBufferToTextureCopy* buffer_to_texture_copies = command->buffer_to_texture_copies();
	for (uint32_t i = 0; i < command->buffer_to_texture_copies_count; i++) {
		buffer_to_texture_copies[i] = p_buffer_copies[i];
	}

	if (p_buffer_trackers.size() > 0) {
		// Add the optional buffer trackers if they were provided.
		thread_local LocalVector<ResourceTracker*> trackers;
		thread_local LocalVector<ResourceUsage> usages;
		trackers.clear();
		usages.clear();
		for (uint32_t i = 0; i < p_buffer_trackers.size(); i++) {
			trackers.push_back(p_buffer_trackers[i]);
			usages.push_back(RESOURCE_USAGE_COPY_FROM);
		}

		trackers.push_back(p_dst_tracker);
		usages.push_back(RESOURCE_USAGE_COPY_TO);

		_add_command_to_graph(
			trackers.ptr(), usages.ptr(), trackers.size(), command_index, command);
	}
	else {
		ResourceUsage usage = RESOURCE_USAGE_COPY_TO;
		_add_command_to_graph(&p_dst_tracker, &usage, 1, command_index, command);
	}
}

void RenderingDeviceGraph::add_capture_timestamp(RDD::QueryPoolID p_query_pool, uint32_t p_index)
{
	int32_t command_index;
	RecordedCommand* command = reinterpret_cast<RecordedCommand*>(
		_allocate_command(sizeof(RecordedCommand), command_index));
	command->type = RecordedCommand::TYPE_CAPTURE_TIMESTAMP;
	command->self_stages = 0;
	command->pool = p_query_pool;
	command->index = p_index;
	_add_command_to_graph(nullptr, nullptr, 0, command_index, command);
}

void RenderingDeviceGraph::add_synchronization()
{
	// Synchronization is only acknowledged if commands have been recorded on the graph already.
	if (command_count > 0) {
		command_synchronization_pending = true;
	}
}

void RenderingDeviceGraph::begin_label(const Span<char>& p_label_name, const Color& p_color)
{
	uint32_t command_label_offset = command_label_chars.size();
	int command_label_size = p_label_name.size();
	command_label_chars.resize(command_label_offset + command_label_size + 1);
	memcpy(&command_label_chars[command_label_offset], p_label_name.ptr(), command_label_size);
	command_label_chars[command_label_offset + command_label_size] = '\0';
	command_label_colors.push_back(p_color);
	command_label_offsets.push_back(command_label_offset);
	command_label_index = command_label_count;
	command_label_count++;
}

void RenderingDeviceGraph::end_label() { command_label_index = -1; }

void RenderingDeviceGraph::end(bool p_reorder_commands, bool p_full_barriers,
	RDD::CommandBufferID& r_command_buffer, CommandBufferPool& r_command_buffer_pool)
{
	if (command_count == 0) {
		// No commands have been logged, do nothing.
		return;
	}

	thread_local LocalVector<RecordedCommandSort> commands_sorted;
	if (p_reorder_commands) {
		thread_local LocalVector<int64_t> command_stack;
		thread_local LocalVector<int32_t> sorted_command_indices;
		thread_local LocalVector<uint32_t> command_degrees;
		int32_t adjacency_list_index = 0;
		int32_t command_index;

		// Count all the incoming connections to every node by traversing their adjacency list.
		command_degrees.resize(command_count);
		memset(command_degrees.ptr(), 0, sizeof(uint32_t) * command_degrees.size());
		for (uint32_t i = 0; i < command_count; i++) {
			const RecordedCommand& recorded_command =
				*reinterpret_cast<const RecordedCommand*>(&command_data[command_data_offsets[i]]);
			adjacency_list_index = recorded_command.adjacent_command_list_index;
			while (adjacency_list_index >= 0) {
				const RecordedCommandListNode& command_list_node =
					command_list_nodes[adjacency_list_index];
				DEV_ASSERT((command_list_node.first != int32_t(i)) &&
						   "Command can't have itself as a dependency.");
				command_degrees[command_list_node.first] += 1;
				adjacency_list_index = command_list_node.second;
			}
		}

		// Push to the stack all nodes that have no incoming connections.
		command_stack.clear();
		for (uint32_t i = 0; i < command_count; i++) {
			if (command_degrees[i] == 0) {
				command_stack.push_back(i);
			}
		}

		sorted_command_indices.clear();
		while (!command_stack.is_empty()) {
			// Pop command from the stack.
			command_index = command_stack[command_stack.size() - 1];
			command_stack.resize(command_stack.size() - 1);

			// Add it to the sorted commands.
			sorted_command_indices.push_back(command_index);

			// Search for its adjacents and lower their degree for every visit. If the degree
			// reaches zero, we push the command to the stack.
			const uint32_t command_data_offset = command_data_offsets[command_index];
			const RecordedCommand& recorded_command =
				*reinterpret_cast<const RecordedCommand*>(&command_data[command_data_offset]);
			adjacency_list_index = recorded_command.adjacent_command_list_index;
			while (adjacency_list_index >= 0) {
				const RecordedCommandListNode& command_list_node =
					command_list_nodes[adjacency_list_index];
				uint32_t& command_degree = command_degrees[command_list_node.first];
				DEV_ASSERT(command_degree > 0);
				command_degree--;
				if (command_degree == 0) {
					command_stack.push_back(command_list_node.first);
				}

				adjacency_list_index = command_list_node.second;
			}
		}

		// Batch buffer, texture, draw lists and compute operations together.
		const uint32_t PriorityTable[] = {
			0, // TYPE_NONE
			6, // TYPE_BOTTOM_LEVEL_ACCELERATION_STRUCTURE_BUILD
			6, // TYPE_TOP_LEVEL_ACCELERATION_STRUCTURE_BUILD
			1, // TYPE_BUFFER_CLEAR
			1, // TYPE_BUFFER_COPY
			1, // TYPE_BUFFER_GET_DATA
			1, // TYPE_BUFFER_UPDATE
			4, // TYPE_COMPUTE_LIST
			7, // TYPE_RAYTRACING_LIST
			3, // TYPE_DRAW_LIST
			2, // TYPE_TEXTURE_CLEAR_COLOR
			2, // TYPE_TEXTURE_CLEAR_DEPTH_STENCIL
			2, // TYPE_TEXTURE_COPY
			2, // TYPE_TEXTURE_GET_DATA
			2, // TYPE_TEXTURE_RESOLVE
			2, // TYPE_TEXTURE_UPDATE
			2, // TYPE_CAPTURE_TIMESTAMP
			5, // TYPE_DRIVER_CALLBACK
		};
		static_assert(std_size(PriorityTable) == RecordedCommand::TYPE_MAX,
			"PriorityTable must have one entry per RecordedCommand::Type");

		commands_sorted.clear();
		commands_sorted.resize(command_count);

		for (uint32_t i = 0; i < command_count; i++) {
			const int32_t sorted_command_index = sorted_command_indices[i];
			const uint32_t command_data_offset = command_data_offsets[sorted_command_index];
			const RecordedCommand recorded_command =
				*reinterpret_cast<const RecordedCommand*>(&command_data[command_data_offset]);
			const uint32_t next_command_level = tuple_get<0>(commands_sorted[sorted_command_index]) + 1;
			adjacency_list_index = recorded_command.adjacent_command_list_index;
			while (adjacency_list_index >= 0) {
				const RecordedCommandListNode& command_list_node =
					command_list_nodes[adjacency_list_index];
				uint32_t& adjacent_command_level =
					tuple_get<0>(commands_sorted[command_list_node.first]);
				if (adjacent_command_level < next_command_level) {
					adjacent_command_level = next_command_level;
				}

				adjacency_list_index = command_list_node.second;
			}

			tuple_get<2>(commands_sorted[sorted_command_index]) = sorted_command_index;
			tuple_get<1>(commands_sorted[sorted_command_index]) = PriorityTable[recorded_command.type];
		}
	}
	else {
		commands_sorted.clear();
		commands_sorted.resize(command_count);

		for (uint32_t i = 0; i < command_count; i++) {
			tuple_get<2>(commands_sorted[i]) = i;
		}
	}

	_wait_for_secondary_command_buffer_tasks();

	if (command_count > 0) {
		int32_t current_label_index = -1;
		int32_t current_label_level = -1;
		_run_label_command_change(r_command_buffer, -1, -1, true, true, nullptr, 0,
			current_label_index, current_label_level);

		if (driver_workarounds[0]) {
			// Reset the state of the workaround.
			workarounds_draw_list_found = false;
		}

#if PRINT_DRAW_LIST_STATS
		draw_list_total_size = 0;
#endif

		if (p_reorder_commands) {
#if PRINT_RENDER_GRAPH
			print_line("BEFORE SORT");
			_print_render_commands(commands_sorted.ptr(), command_count);
#endif

			commands_sorted.sort();

#if PRINT_RENDER_GRAPH
			print_line("AFTER SORT");
			_print_render_commands(commands_sorted.ptr(), command_count);
#endif

#if PRINT_COMMAND_RECORDING
			print_line(vformat("Recording %d commands", command_count));
#endif

			uint32_t boosted_priority = 0;
			uint32_t current_level = tuple_get<0>(commands_sorted[0]);
			uint32_t current_level_start = 0;
			for (uint32_t i = 0; i < command_count; i++) {
				if (current_level != tuple_get<0>(commands_sorted[i])) {
					RecordedCommandSort* level_command_ptr = &commands_sorted[current_level_start];
					uint32_t level_command_count = i - current_level_start;
					_boost_priority_for_render_commands(
						level_command_ptr, level_command_count, boosted_priority);
					_group_barriers_for_render_commands(
						r_command_buffer, level_command_ptr, level_command_count, p_full_barriers);
					_run_render_commands(current_level, level_command_ptr, level_command_count,
						r_command_buffer, r_command_buffer_pool, current_label_index,
						current_label_level);
					current_level = tuple_get<0>(commands_sorted[i]);
					current_level_start = i;
				}
			}

			RecordedCommandSort* level_command_ptr = &commands_sorted[current_level_start];
			uint32_t level_command_count = command_count - current_level_start;
			_boost_priority_for_render_commands(
				level_command_ptr, level_command_count, boosted_priority);
			_group_barriers_for_render_commands(
				r_command_buffer, level_command_ptr, level_command_count, p_full_barriers);
			_run_render_commands(current_level, level_command_ptr, level_command_count,
				r_command_buffer, r_command_buffer_pool, current_label_index, current_label_level);

#if PRINT_RENDER_GRAPH
			print_line("COMMANDS", command_count, "LEVELS", current_level + 1);
#endif
		}
		else {
			for (uint32_t i = 0; i < command_count; i++) {
				_group_barriers_for_render_commands(
					r_command_buffer, &commands_sorted[i], 1, p_full_barriers);
				_run_render_commands(i, &commands_sorted[i], 1, r_command_buffer,
					r_command_buffer_pool, current_label_index, current_label_level);
			}
		}

		_run_label_command_change(r_command_buffer, -1, -1, false, false, nullptr, 0,
			current_label_index, current_label_level);

#if PRINT_DRAW_LIST_STATS
		print_line(vformat("Draw list %d bytes", draw_list_total_size));
#endif
#if PRINT_COMMAND_RECORDING
		print_line(vformat("Recorded %d commands", command_count));
#endif
	}

	// Advance the frame counter. It's not necessary to do this if no commands are recorded because
	// that means no secondary command buffers were used.
	frame = (frame + 1) % frames.size();
}

#if PRINT_RESOURCE_TRACKER_TOTAL
static uint32_t resource_tracker_total = 0;
#endif

RenderingDeviceGraph::ResourceTracker* RenderingDeviceGraph::resource_tracker_create()
{
#if PRINT_RESOURCE_TRACKER_TOTAL
	print_line("Resource trackers:", ++resource_tracker_total);
#endif
	return memnew(ResourceTracker);
}

void RenderingDeviceGraph::resource_tracker_free(ResourceTracker* p_tracker)
{
	if (p_tracker == nullptr) {
		return;
	}

	if (p_tracker->in_parent_dirty_list) {
		// Delete the tracker from the parent's dirty linked list.
		if (p_tracker->parent->dirty_shared_list == p_tracker) {
			p_tracker->parent->dirty_shared_list = p_tracker->next_shared;
		}
		else {
			ResourceTracker* node = p_tracker->parent->dirty_shared_list;
			while (node != nullptr) {
				if (node->next_shared == p_tracker) {
					node->next_shared = p_tracker->next_shared;
					node = nullptr;
				}
				else {
					node = node->next_shared;
				}
			}
		}
	}

	memdelete(p_tracker);

#if PRINT_RESOURCE_TRACKER_TOTAL
	print_line("Resource trackers:", --resource_tracker_total);
#endif
}

RenderingDeviceGraph::FramebufferCache* RenderingDeviceGraph::framebuffer_cache_create()
{
	return memnew(FramebufferCache);
}

void RenderingDeviceGraph::framebuffer_cache_free(RDD* p_driver, FramebufferCache* p_cache)
{
	DEV_ASSERT(p_driver != nullptr);

	if (p_cache == nullptr) {
		return;
	}

	for (KeyValue<uint64_t, FramebufferStorage>& E : tuple_get<4>(*p_cache)) {
		p_driver->framebuffer_free(E.value.first);
		p_driver->render_pass_free(E.value.second);
	}

	memdelete(p_cache);
}

void RenderingDeviceGraph::_add_texture_barrier_to_command(RDD::TextureID p_texture_id,
	uint32_t p_src_access, uint32_t p_dst_access, ResourceUsage p_prev_usage,
	ResourceUsage p_next_usage, RDD::TextureSubresourceRange p_subresources,
	LocalVector<RDD::TextureBarrier>& r_barrier_vector, int32_t& r_barrier_index,
	int32_t& r_barrier_count)
{
	if (!driver_honors_barriers) {
		return;
	}

	if (r_barrier_index < 0) {
		r_barrier_index = r_barrier_vector.size();
	}

	RDD::TextureBarrier texture_barrier;
	texture_barrier.texture = p_texture_id;
	texture_barrier.src_access = p_src_access;
	texture_barrier.dst_access = p_dst_access;
	texture_barrier.prev_layout = _usage_to_image_layout(p_prev_usage);
	texture_barrier.next_layout = _usage_to_image_layout(p_next_usage);
	texture_barrier.subresources = p_subresources;
	r_barrier_vector.push_back(texture_barrier);
	r_barrier_count++;
}

#if USE_BUFFER_BARRIERS
void RenderingDeviceGraph::_add_buffer_barrier_to_command(RDD::BufferID p_buffer_id,
	uint32_t p_src_access, uint32_t p_dst_access, int32_t& r_barrier_index,
	int32_t& r_barrier_count)
{
	if (!driver_honors_barriers) {
		return;
	}

	if (r_barrier_index < 0) {
		r_barrier_index = command_buffer_barriers.size();
	}

	RDD::BufferBarrier buffer_barrier;
	buffer_barrier.buffer = p_buffer_id;
	buffer_barrier.src_access = p_src_access;
	buffer_barrier.dst_access = p_dst_access;
	buffer_barrier.offset = 0;
	buffer_barrier.size = RDD::BUFFER_WHOLE_SIZE;
	command_buffer_barriers.push_back(buffer_barrier);
	r_barrier_count++;
}
#endif

void RenderingDeviceGraph::_add_command_to_graph(ResourceTracker** p_resource_trackers,
	ResourceUsage* p_resource_usages, uint32_t p_resource_count, int32_t p_command_index,
	RecordedCommand* r_command)
{
	// Assign the next stages derived from the stages the command requires first.
	r_command->next_stages = r_command->self_stages;

	if (command_label_index >= 0) {
		// If a label is active, tag the command with the label.
		r_command->label_index = command_label_index;
	}

	if (r_command->type == RecordedCommand::TYPE_CAPTURE_TIMESTAMP) {
		// All previous commands starting from the previous timestamp should be adjacent to this
		// command.
		int32_t start_command_index = uint32_t(MAX(command_timestamp_index, 0));
		for (int32_t i = start_command_index; i < p_command_index; i++) {
			_add_adjacent_command(i, p_command_index, r_command);
		}

		// Make this command the new active timestamp command.
		command_timestamp_index = p_command_index;
	}
	else if (command_timestamp_index >= 0) {
		// Timestamp command should be adjacent to this command.
		_add_adjacent_command(command_timestamp_index, p_command_index, r_command);
	}

	if (command_synchronization_pending) {
		// All previous commands should be adjacent to this command.
		int32_t start_command_index = uint32_t(MAX(command_synchronization_index, 0));
		for (int32_t i = start_command_index; i < p_command_index; i++) {
			_add_adjacent_command(i, p_command_index, r_command);
		}

		command_synchronization_index = p_command_index;
		command_synchronization_pending = false;
	}
	else if (command_synchronization_index >= 0) {
		// Synchronization command should be adjacent to this command.
		_add_adjacent_command(command_synchronization_index, p_command_index, r_command);
	}

	for (uint32_t i = 0; i < p_resource_count; i++) {
		ResourceTracker* resource_tracker = p_resource_trackers[i];
		DEV_ASSERT(resource_tracker != nullptr);

		resource_tracker->reset_if_outdated(tracking_frame);

		resource_tracker->command_index = p_command_index;
		resource_tracker->usage_index = i;
	}

	for (uint32_t i = 0; i < p_resource_count; i++) {
		ResourceTracker* resource_tracker = p_resource_trackers[i];

		const RDD::TextureSubresourceRange& subresources = resource_tracker->texture_subresources;
		const Rect2i resource_tracker_rect(subresources.base_mipmap, subresources.base_layer,
			subresources.mipmap_count, subresources.layer_count);
		Rect2i search_tracker_rect = resource_tracker_rect;

		ResourceUsage new_resource_usage = p_resource_usages[i];
		bool write_usage = _is_write_usage(new_resource_usage);
		uint32_t new_usage_access = _usage_to_access_bits(new_resource_usage);
		bool is_resource_a_slice = resource_tracker->parent != nullptr;
		if (is_resource_a_slice) {
			// This resource depends on a parent resource.
			resource_tracker->parent->reset_if_outdated(tracking_frame);

			// Quit early if the parent is already in this command.
			if (resource_tracker->parent->command_index == p_command_index) {
				DEV_ASSERT(resource_tracker->parent->usage_index != UINT32_MAX);

				ERR_FAIL_COND_MSG(
					p_resource_usages[resource_tracker->parent->usage_index] != new_resource_usage,
					"Using a full texture and its slices at the same time with different usages is "
					"not allowed.");

				continue;
			}

			if (resource_tracker->texture_slice_command_index != p_command_index) {
				// Indicate this slice has been used by this command.
				resource_tracker->texture_slice_command_index = p_command_index;
			}

			if (resource_tracker->parent->usage == RESOURCE_USAGE_NONE) {
				if (resource_tracker->parent->texture_driver_id.id != 0) {
					// If the resource is a texture, we transition it entirely to the layout
					// determined by the first slice that uses it.
					_add_texture_barrier_to_command(resource_tracker->parent->texture_driver_id, 0,
						new_usage_access, RDG::RESOURCE_USAGE_NONE, new_resource_usage,
						resource_tracker->parent->texture_subresources,
						command_normalization_barriers, r_command->normalization_barrier_index,
						r_command->normalization_barrier_count);
				}

				// If the parent hasn't been used yet, we assign the usage of the slice to the
				// entire resource.
				resource_tracker->parent->usage = new_resource_usage;

				// Also assign the usage to the slice and consider it a write operation. Consider
				// the parent's current usage access as its own.
				resource_tracker->usage = new_resource_usage;
				resource_tracker->usage_access = resource_tracker->parent->usage_access;
				write_usage = true;

				// Indicate the area that should be tracked is the entire resource.
				const RDD::TextureSubresourceRange& parent_subresources =
					resource_tracker->parent->texture_subresources;
				search_tracker_rect =
					Rect2i(parent_subresources.base_mipmap, parent_subresources.base_layer,
						parent_subresources.mipmap_count, parent_subresources.layer_count);
			}
			else if (resource_tracker->in_parent_dirty_list) {
				if (resource_tracker->parent->usage == new_resource_usage) {
					// The slice will be transitioned to the resource of the parent and can be
					// deleted from the dirty list.
					ResourceTracker* previous_tracker = nullptr;
					ResourceTracker* current_tracker = resource_tracker->parent->dirty_shared_list;
					bool initialized_dirty_rect = false;
					while (current_tracker != nullptr) {
						current_tracker->reset_if_outdated(tracking_frame);

						if (current_tracker == resource_tracker) {
							current_tracker->in_parent_dirty_list = false;

							if (previous_tracker != nullptr) {
								previous_tracker->next_shared = current_tracker->next_shared;
							}
							else {
								resource_tracker->parent->dirty_shared_list =
									current_tracker->next_shared;
							}

							current_tracker = current_tracker->next_shared;
						}
						else {
							if (initialized_dirty_rect) {
								resource_tracker->parent->texture_slice_or_dirty_rect =
									resource_tracker->parent->texture_slice_or_dirty_rect.merge(
										current_tracker->texture_slice_or_dirty_rect);
							}
							else {
								resource_tracker->parent->texture_slice_or_dirty_rect =
									current_tracker->texture_slice_or_dirty_rect;
								initialized_dirty_rect = true;
							}

							previous_tracker = current_tracker;
							current_tracker = current_tracker->next_shared;
						}
					}
				}
			}
			else {
				if (resource_tracker->parent->dirty_shared_list != nullptr &&
					resource_tracker->parent->texture_slice_or_dirty_rect.intersects(
						resource_tracker->texture_slice_or_dirty_rect)) {
					// There's an intersection with the current dirty area of the parent and the
					// slice. We must verify if the intersection is against a slice that was used in
					// this command or not. Any slice we can find that wasn't used by this command
					// must be reverted to the layout of the parent.
					ResourceTracker* previous_tracker = nullptr;
					ResourceTracker* current_tracker = resource_tracker->parent->dirty_shared_list;
					bool initialized_dirty_rect = false;
					while (current_tracker != nullptr) {
						current_tracker->reset_if_outdated(tracking_frame);

						if (current_tracker->texture_slice_or_dirty_rect.intersects(
								resource_tracker->texture_slice_or_dirty_rect)) {
							if (current_tracker->command_frame == tracking_frame &&
								current_tracker->texture_slice_command_index == p_command_index) {
								ERR_FAIL_MSG(
									"Texture slices that overlap can't be used in the same "
									"command.");
							}
							else {
								// Delete the slice from the dirty list and revert it to the usage
								// of the parent.
								if (current_tracker->texture_driver_id.id != 0) {
									_add_texture_barrier_to_command(
										current_tracker->texture_driver_id,
										current_tracker->usage_access, new_usage_access,
										current_tracker->usage, resource_tracker->parent->usage,
										current_tracker->texture_subresources,
										command_normalization_barriers,
										r_command->normalization_barrier_index,
										r_command->normalization_barrier_count);

									// Merge the area of the slice with the current tracking area of
									// the command and indicate it's a write usage as well.
									search_tracker_rect = search_tracker_rect.merge(
										current_tracker->texture_slice_or_dirty_rect);
									write_usage = true;
								}

								current_tracker->in_parent_dirty_list = false;

								if (previous_tracker != nullptr) {
									previous_tracker->next_shared = current_tracker->next_shared;
								}
								else {
									resource_tracker->parent->dirty_shared_list =
										current_tracker->next_shared;
								}

								current_tracker = current_tracker->next_shared;
							}
						}
						else {
							// Recalculate the dirty rect of the parent so the deleted slices are
							// excluded.
							if (initialized_dirty_rect) {
								resource_tracker->parent->texture_slice_or_dirty_rect =
									resource_tracker->parent->texture_slice_or_dirty_rect.merge(
										current_tracker->texture_slice_or_dirty_rect);
							}
							else {
								resource_tracker->parent->texture_slice_or_dirty_rect =
									current_tracker->texture_slice_or_dirty_rect;
								initialized_dirty_rect = true;
							}

							previous_tracker = current_tracker;
							current_tracker = current_tracker->next_shared;
						}
					}
				}

				// If it wasn't in the list, assume the usage is the same as the parent. Consider
				// the parent's current usage access as its own.
				resource_tracker->usage = resource_tracker->parent->usage;
				resource_tracker->usage_access = resource_tracker->parent->usage_access;

				if (resource_tracker->usage != new_resource_usage) {
					// Insert to the dirty list if the requested usage is different.
					resource_tracker->next_shared = resource_tracker->parent->dirty_shared_list;
					resource_tracker->parent->dirty_shared_list = resource_tracker;
					resource_tracker->in_parent_dirty_list = true;
					if (resource_tracker->parent->dirty_shared_list != nullptr) {
						resource_tracker->parent->texture_slice_or_dirty_rect =
							resource_tracker->parent->texture_slice_or_dirty_rect.merge(
								resource_tracker->texture_slice_or_dirty_rect);
					}
					else {
						resource_tracker->parent->texture_slice_or_dirty_rect =
							resource_tracker->texture_slice_or_dirty_rect;
					}
				}
			}
		}
		else {
			ResourceTracker* current_tracker = resource_tracker->dirty_shared_list;
			if (current_tracker != nullptr) {
				// Consider the usage as write if we must transition any of the slices.
				write_usage = true;
			}

			while (current_tracker != nullptr) {
				current_tracker->reset_if_outdated(tracking_frame);

				if (current_tracker->texture_driver_id.id != 0) {
					// Transition all slices to the layout of the parent resource.
					_add_texture_barrier_to_command(current_tracker->texture_driver_id,
						current_tracker->usage_access, new_usage_access, current_tracker->usage,
						resource_tracker->usage, current_tracker->texture_subresources,
						command_normalization_barriers, r_command->normalization_barrier_index,
						r_command->normalization_barrier_count);
				}

				current_tracker->in_parent_dirty_list = false;
				current_tracker = current_tracker->next_shared;
			}

			resource_tracker->dirty_shared_list = nullptr;
		}

		// Use the resource's parent tracker directly for all search operations.
		bool resource_has_parent = resource_tracker->parent != nullptr;
		ResourceTracker* search_tracker =
			resource_has_parent ? resource_tracker->parent : resource_tracker;
		bool different_usage = resource_tracker->usage != new_resource_usage;
		bool write_usage_after_write =
			(write_usage && search_tracker->write_command_or_list_index >= 0);
		if (different_usage || write_usage_after_write) {
			// A barrier must be pushed if the usage is different or it's a write usage and there
			// was already a command that wrote to this resource previously.
			if (resource_tracker->texture_driver_id.id != 0) {
				if (resource_tracker->usage_access == 0) {
					resource_tracker->usage_access = RDD::BARRIER_ACCESS_MEMORY_WRITE_BIT;
				}

				_add_texture_barrier_to_command(resource_tracker->texture_driver_id,
					resource_tracker->usage_access, new_usage_access, resource_tracker->usage,
					new_resource_usage, resource_tracker->texture_subresources,
					command_transition_barriers, r_command->transition_barrier_index,
					r_command->transition_barrier_count);
			}
			else if (resource_tracker->buffer_driver_id.id != 0) {
#if USE_BUFFER_BARRIERS
				_add_buffer_barrier_to_command(resource_tracker->buffer_driver_id,
					resource_tracker->usage_access, new_usage_access,
					r_command->buffer_barrier_index, r_command->buffer_barrier_count);
#endif
				// Memory barriers are pushed regardless of buffer barriers being used or not.
				r_command->memory_barrier.first =
					r_command->memory_barrier.first | resource_tracker->usage_access;
				r_command->memory_barrier.second =
					r_command->memory_barrier.second | new_usage_access;
			}
			else if (resource_tracker->acceleration_structure_driver_id.id != 0) {
				// Make sure the acceleration structure has been built before accessing it from
				// raytracing shaders.
				r_command->memory_barrier.first =
					r_command->memory_barrier.first | resource_tracker->usage_access;
				r_command->memory_barrier.second =
					r_command->memory_barrier.second | new_usage_access;
			}
			else {
				DEV_ASSERT(
					false && "Resource tracker does not contain a valid buffer or texture ID.");
			}
		}

		// Always update the access of the tracker according to the latest usage.
		resource_tracker->usage_access = new_usage_access;

		// Always accumulate the stages of the tracker with the commands that use it.
		search_tracker->current_frame_stages =
			search_tracker->current_frame_stages | r_command->self_stages;

		if (search_tracker->previous_frame_stages != 0) {
			// Add to the command the stages the tracker was used on in the previous frame.
			r_command->previous_stages =
				r_command->previous_stages | search_tracker->previous_frame_stages;
			search_tracker->previous_frame_stages = 0;
		}

		if (different_usage) {
			// Even if the usage of the resource isn't a write usage explicitly, a different usage
			// implies a transition and it should therefore be considered a write.
			write_usage = write_usage || (resource_tracker->texture_driver_id.id != 0) ||
						  driver_buffers_require_transitions;
			resource_tracker->usage = new_resource_usage;
		}

		bool write_usage_has_partial_coverage =
			!different_usage && _check_command_partial_coverage(resource_tracker, p_command_index);
		if (search_tracker->write_command_or_list_index >= 0) {
			if (search_tracker->write_command_list_enabled) {
				// Make this command adjacent to any commands that wrote to this resource and
				// intersect with the slice if it applies.
				int32_t previous_write_list_index = -1;
				int32_t write_list_index = search_tracker->write_command_or_list_index;
				while (write_list_index >= 0) {
					const RecordedSliceListNode& write_list_node =
						write_slice_list_nodes[write_list_index];
					if (!resource_has_parent ||
						search_tracker_rect.intersects(write_list_node.second.first)) {
						if (write_list_node.first.first == p_command_index) {
							ERR_FAIL_COND_MSG(
								!resource_has_parent, "Command can't have itself as a dependency.");
						}
						else if (!write_list_node.second.second ||
								   _check_command_intersection(resource_tracker,
									   write_list_node.first.first, p_command_index)) {
							_check_discardable_attachment_dependency(
								search_tracker, write_list_node.first.first, p_command_index);

							// Command is dependent on this command. Add this command to the
							// adjacency list of the write command.
							_add_adjacent_command(
								write_list_node.first.first, p_command_index, r_command);

							if (resource_has_parent && write_usage &&
								search_tracker_rect.encloses(write_list_node.second.first) &&
								!write_usage_has_partial_coverage) {
								// Eliminate redundant writes from the list.
								if (previous_write_list_index >= 0) {
									RecordedSliceListNode& previous_list_node =
										write_slice_list_nodes[previous_write_list_index];
									previous_list_node.first.second =
										write_list_node.first.second;
								}
								else {
									search_tracker->write_command_or_list_index =
										write_list_node.first.second;
								}

								write_list_index = write_list_node.first.second;
								continue;
							}
						}
					}

					previous_write_list_index = write_list_index;
					write_list_index = write_list_node.first.second;
				}
			}
			else {
				// The index is just the latest command index that wrote to the resource.
				if (search_tracker->write_command_or_list_index == p_command_index) {
					ERR_FAIL_MSG("Command can't have itself as a dependency.");
				}
				else {
					_check_discardable_attachment_dependency(search_tracker,
						search_tracker->write_command_or_list_index, p_command_index);
					_add_adjacent_command(
						search_tracker->write_command_or_list_index, p_command_index, r_command);
				}
			}
		}

		if (write_usage) {
			bool use_write_list = resource_has_parent || write_usage_has_partial_coverage;
			if (use_write_list) {
				if (!search_tracker->write_command_list_enabled &&
					search_tracker->write_command_or_list_index >= 0) {
					const RDD::TextureSubresourceRange& tracker_subresources =
						search_tracker->texture_subresources;
					Rect2i tracker_rect(tracker_subresources.base_mipmap,
						tracker_subresources.base_layer, tracker_subresources.mipmap_count,
						tracker_subresources.layer_count);
					search_tracker->write_command_or_list_index = _add_to_write_list(
						search_tracker->write_command_or_list_index, tracker_rect, -1, false);
				}

				search_tracker->write_command_or_list_index = _add_to_write_list(p_command_index,
					search_tracker_rect, search_tracker->write_command_or_list_index,
					write_usage_has_partial_coverage);
				search_tracker->write_command_list_enabled = true;
			}
			else {
				search_tracker->write_command_or_list_index = p_command_index;
				search_tracker->write_command_list_enabled = false;
			}

			// We add this command to the adjacency list of all commands that were reading from the
			// entire resource.
			int32_t read_full_command_list_index = search_tracker->read_full_command_list_index;
			while (read_full_command_list_index >= 0) {
				int32_t read_full_command_index =
					command_list_nodes[read_full_command_list_index].first;
				int32_t read_full_next_index =
					command_list_nodes[read_full_command_list_index].second;
				if (read_full_command_index == p_command_index) {
					if (!resource_has_parent) {
						ERR_FAIL_MSG("Command can't have itself as a dependency.");
					}
				}
				else {
					_add_adjacent_command(read_full_command_index, p_command_index, r_command);
				}

				read_full_command_list_index = read_full_next_index;
			}

			if (!use_write_list) {
				search_tracker->read_full_command_list_index = -1;
			}

			// We add this command to the adjacency list of all commands that were reading from
			// resource slices.
			int32_t previous_slice_command_list_index = -1;
			int32_t read_slice_command_list_index = search_tracker->read_slice_command_list_index;
			while (read_slice_command_list_index >= 0) {
				const RecordedSliceListNode& read_list_node =
					read_slice_list_nodes[read_slice_command_list_index];
				if (!use_write_list || search_tracker_rect.encloses(read_list_node.second.first)) {
					if (previous_slice_command_list_index >= 0) {
						read_slice_list_nodes[previous_slice_command_list_index].first.second =
							read_list_node.first.second;
					}
					else {
						DEV_ASSERT(search_tracker->read_slice_command_list_index ==
								   read_slice_command_list_index);
						search_tracker->read_slice_command_list_index =
							read_list_node.first.second;
					}

					read_slice_command_list_index = read_list_node.first.second;
				}
				else {
					previous_slice_command_list_index = read_slice_command_list_index;
					read_slice_command_list_index = read_list_node.first.second;
				}

				if (!resource_has_parent ||
					search_tracker_rect.intersects(read_list_node.second.first)) {
					_add_adjacent_command(read_list_node.first.first, p_command_index, r_command);
				}
			}
		}
		else if (resource_has_parent) {
			search_tracker->read_slice_command_list_index = _add_to_slice_read_list(p_command_index,
				resource_tracker_rect, search_tracker->read_slice_command_list_index);
		}
		else {
			search_tracker->read_full_command_list_index =
				_add_to_command_list(p_command_index, search_tracker->read_full_command_list_index);
		}
	}
}

void RenderingDeviceGraph::_group_barriers_for_render_commands(
	RDD::CommandBufferID p_command_buffer, const RecordedCommandSort* p_sorted_commands,
	uint32_t p_sorted_commands_count, bool p_full_memory_barrier)
{
	if (!driver_honors_barriers) {
		return;
	}

	_clear_barrier_group();
	barrier_group_src_stages = RDD::PIPELINE_STAGE_TOP_OF_PIPE_BIT;
	barrier_group_dst_stages = RDD::PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT;

	for (uint32_t i = 0; i < p_sorted_commands_count; i++) {
		const uint32_t command_index = tuple_get<2>(p_sorted_commands[i]);
		const uint32_t command_data_offset = command_data_offsets[command_index];
		const RecordedCommand* command =
			reinterpret_cast<RecordedCommand*>(&command_data[command_data_offset]);

#if PRINT_COMMAND_RECORDING
		print_line(vformat("Grouping barriers for #%d", command_index));
#endif

		// Merge command's stage bits with the barrier group.
		barrier_group_src_stages = barrier_group_src_stages | command->previous_stages;
		barrier_group_dst_stages = barrier_group_dst_stages | command->next_stages;

		// Merge command's memory barrier bits with the barrier group.
		barrier_group_memory_barrier.first =
			barrier_group_memory_barrier.first | command->memory_barrier.first;
		barrier_group_memory_barrier.second =
			barrier_group_memory_barrier.second | command->memory_barrier.second;

		// Gather texture barriers.
		for (int32_t j = 0; j < command->normalization_barrier_count; j++) {
			const RDD::TextureBarrier& recorded_barrier =
				command_normalization_barriers[command->normalization_barrier_index + j];
			barrier_group_normalization_barriers.push_back(recorded_barrier);
#if PRINT_COMMAND_RECORDING
			print_line(vformat(
				"Normalization Barrier #%d", barrier_group_normalization_barriers.size() - 1));
#endif
		}

		for (int32_t j = 0; j < command->transition_barrier_count; j++) {
			const RDD::TextureBarrier& recorded_barrier =
				command_transition_barriers[command->transition_barrier_index + j];
			barrier_group_transition_barriers.push_back(recorded_barrier);
#if PRINT_COMMAND_RECORDING
			print_line(
				vformat("Transition Barrier #%d", barrier_group_transition_barriers.size() - 1));
#endif
		}

#if USE_BUFFER_BARRIERS
		// Gather buffer barriers.
		for (int32_t j = 0; j < command->buffer_barrier_count; j++) {
			const RDD::BufferBarrier& recorded_barrier =
				command_buffer_barriers[command->buffer_barrier_index + j];
			barrier_group_buffer_barriers.push_back(recorded_barrier);
		}
#endif

	}

	if (p_full_memory_barrier) {
		barrier_group_src_stages = RDD::PIPELINE_STAGE_ALL_COMMANDS_BIT;
		barrier_group_dst_stages = RDD::PIPELINE_STAGE_ALL_COMMANDS_BIT;
		barrier_group_memory_barrier.first =
			RDD::BARRIER_ACCESS_MEMORY_READ_BIT | RDD::BARRIER_ACCESS_MEMORY_WRITE_BIT;
		barrier_group_memory_barrier.second =
			RDD::BARRIER_ACCESS_MEMORY_READ_BIT | RDD::BARRIER_ACCESS_MEMORY_WRITE_BIT;
	}

	const bool is_memory_barrier_empty = (barrier_group_memory_barrier.first == 0) &&
										 (barrier_group_memory_barrier.second == 0);
	const bool are_texture_barriers_empty = barrier_group_normalization_barriers.is_empty() &&
											barrier_group_transition_barriers.is_empty();
#if USE_BUFFER_BARRIERS
	const bool are_buffer_barriers_empty = barrier_group_buffer_barriers.is_empty();
#else
	const bool are_buffer_barriers_empty = true;
#endif
	if (is_memory_barrier_empty && are_texture_barriers_empty && are_buffer_barriers_empty) {
		// Commands don't require synchronization.
		return;
	}

	const VectorView<RDD::MemoryAccessBarrier> memory_barriers =
		!is_memory_barrier_empty ? barrier_group_memory_barrier
								 : VectorView<RDD::MemoryAccessBarrier>();
	const VectorView<RDD::TextureBarrier> texture_barriers =
		barrier_group_normalization_barriers.is_empty() ? barrier_group_transition_barriers
														: barrier_group_normalization_barriers;
#if USE_BUFFER_BARRIERS
	const VectorView<RDD::BufferBarrier> buffer_barriers = !are_buffer_barriers_empty
															   ? barrier_group_buffer_barriers
															   : VectorView<RDD::BufferBarrier>();
#else
	const VectorView<RDD::BufferBarrier> buffer_barriers = VectorView<RDD::BufferBarrier>();
#endif
	driver->command_pipeline_barrier(p_command_buffer, barrier_group_src_stages,
		barrier_group_dst_stages, memory_barriers, buffer_barriers, texture_barriers);

	bool separate_texture_barriers = !barrier_group_normalization_barriers.is_empty() &&
									 !barrier_group_transition_barriers.is_empty();
	if (separate_texture_barriers) {
		driver->command_pipeline_barrier(p_command_buffer, barrier_group_src_stages,
			barrier_group_dst_stages, VectorView<RDD::MemoryAccessBarrier>(),
			VectorView<RDD::BufferBarrier>(), barrier_group_transition_barriers);
	}
}

void RenderingDeviceGraph::_wait_for_secondary_command_buffer_tasks() {}

void RenderingDeviceGraph::initialize(RDD* p_driver,
	RenderPassCreationFunction p_render_pass_creation_function, uint32_t p_frame_count,
	RDD::CommandQueueFamilyID p_secondary_command_queue_family,
	uint32_t p_secondary_command_buffers_per_frame)
{
	driver = p_driver;
	driver_workarounds = p_driver->get_driver_workarounds();
	render_pass_creation_function = p_render_pass_creation_function;
	tracking_frame = 0;

	frames.resize(p_frame_count);

	if (p_secondary_command_buffers_per_frame > 0) {
		for (uint32_t i = 0; i < p_frame_count; i++) {
			frames[i].first.resize(p_secondary_command_buffers_per_frame);
			frames[i].second = 0;

			for (uint32_t j = 0; j < p_secondary_command_buffers_per_frame; j++) {
				frames[i].first[j].second.first.second = driver->command_pool_create(
					p_secondary_command_queue_family, RDD::COMMAND_BUFFER_TYPE_SECONDARY);
				frames[i].first[j].second.first.first =
					driver->command_buffer_create(
						frames[i].first[j].second.first.second);
			}
		}
	}

	driver_honors_barriers = driver->api_trait_get(RDD::API_TRAIT_HONORS_PIPELINE_BARRIERS);
	driver_clears_with_copy_engine = driver->api_trait_get(RDD::API_TRAIT_CLEARS_WITH_COPY_ENGINE);
	driver_buffers_require_transitions =
		driver->api_trait_get(RDD::API_TRAIT_BUFFERS_REQUIRE_TRANSITIONS);
}

// ---------------------------------------------------------------------------
// RendererRD::CanvasShaderData
// ---------------------------------------------------------------------------

void RendererRD::CanvasShaderData::_clear_vertex_input_mask_cache()
{
	for (uint32_t i = 0; i < VERTEX_INPUT_MASKS_SIZE; i++) {
		vertex_input_masks[i].store(0);
	}
}

void RendererRD::CanvasShaderData::_create_pipeline(PipelineKey p_pipeline_key)
{
#if PRINT_PIPELINE_COMPILATION_KEYS
	print_line("HASH:", p_pipeline_key.hash(), "VERSION:", version,
		"VARIANT:", p_pipeline_key.variant, "FRAMEBUFFER:", p_pipeline_key.framebuffer_format_id,
		"VERTEX:", p_pipeline_key.vertex_format_id, "PRIMITIVE:", p_pipeline_key.render_primitive,
		"SPEC PACKED #0:", p_pipeline_key.shader_specialization,
		"LCD:", p_pipeline_key.lcd_blend);
#endif

	RendererRD::MaterialStorage::ShaderData::BlendMode blend_mode_rd =
		RendererRD::MaterialStorage::ShaderData::BlendMode(blend_mode);
	RDC::PipelineColorBlendState blend_state;
	RDC::PipelineColorBlendState::Attachment attachment;
	uint32_t dynamic_state_flags = 0;
	if (p_pipeline_key.lcd_blend) {
		attachment.enable_blend = true;
		attachment.alpha_blend_op = RDC::BLEND_OP_ADD;
		attachment.color_blend_op = RDC::BLEND_OP_ADD;
		attachment.src_color_blend_factor = RDC::BLEND_FACTOR_CONSTANT_COLOR;
		attachment.dst_color_blend_factor = RDC::BLEND_FACTOR_ONE_MINUS_SRC_COLOR;
		attachment.src_alpha_blend_factor = RDC::BLEND_FACTOR_ONE;
		attachment.dst_alpha_blend_factor = RDC::BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
		dynamic_state_flags = RDC::DYNAMIC_STATE_BLEND_CONSTANTS;
	}
	else {
		attachment =
			RendererRD::MaterialStorage::ShaderData::blend_mode_to_blend_attachment(blend_mode_rd);
	}

	blend_state.attachments.push_back(attachment);

	RDC::PipelineMultisampleState multisample_state;
	tuple_get<0>(multisample_state) =
		RD::framebuffer_format_get_texture_samples(p_pipeline_key.framebuffer_format_id, 0);

	// Convert the specialization from the key to pipeline specialization constants.
	Vector<RDC::PipelineSpecializationConstant> specialization_constants;
	RDC::PipelineSpecializationConstant sc;
	sc.constant_id = 0;
	sc.int_value = p_pipeline_key.shader_specialization;
	sc.type = RDC::PIPELINE_SPECIALIZATION_CONSTANT_TYPE_INT;
	specialization_constants.push_back(sc);

	RID shader_rid = get_shader(p_pipeline_key.variant, p_pipeline_key.ubershader);
	ERR_FAIL_COND(shader_rid.is_null());

	RID pipeline = RD::render_pipeline_create(shader_rid, p_pipeline_key.framebuffer_format_id,
		p_pipeline_key.vertex_format_id, p_pipeline_key.render_primitive,
		RDC::PipelineRasterizationState(), multisample_state, RDC::PipelineDepthStencilState(),
		blend_state, dynamic_state_flags, 0, specialization_constants);
	ERR_FAIL_COND(pipeline.is_null());

	pipeline_hash_map.add_compiled_pipeline(p_pipeline_key.hash(), pipeline);
}

bool RendererRD::CanvasShaderData::is_animated() const { return false; }

bool RendererRD::CanvasShaderData::casts_shadows() const { return false; }

RenderingServerTypes::ShaderNativeSourceCode
RendererRD::CanvasShaderData::get_native_source_code() const
{
	MutexLock lock(shader_mutex);
	return shader_canvas_shader.version_get_native_source_code(version);
}

Pair<ShaderRD*, RID> RendererRD::CanvasShaderData::get_native_shader_and_version() const
{
	return {&shader_canvas_shader, version};
}

uint64_t RendererRD::CanvasShaderData::get_vertex_input_mask(
	ShaderVariant p_shader_variant, bool p_ubershader)
{
	// Vertex input masks require knowledge of the shader. Since querying the shader can be
	// expensive due to high contention and the necessary mutex, we cache the result instead.
	uint32_t input_mask_index = p_shader_variant + (p_ubershader ? SHADER_VARIANT_MAX : 0);
	uint64_t input_mask = vertex_input_masks[input_mask_index].load(ATOMIC_MEM_RELAXED);
	if (input_mask == 0) {
		RID shader_rid = get_shader(p_shader_variant, p_ubershader);
		ERR_FAIL_COND_V(shader_rid.is_null(), 0);

		input_mask = RD::shader_get_vertex_input_attribute_mask(shader_rid);
		vertex_input_masks[input_mask_index].store(input_mask, ATOMIC_MEM_RELAXED);
	}

	return input_mask;
}

bool RendererRD::CanvasShaderData::is_valid() const
{
	if (version.is_valid()) {
		MutexLock lock(shader_mutex);
		return shader_canvas_shader.version_is_valid(version);
	}
	else {
		return false;
	}
}

RendererRD::CanvasShaderData::CanvasShaderData()
{
	pipeline_hash_map.set_creation_object_and_function(this, &CanvasShaderData::_create_pipeline);
	pipeline_hash_map.set_compilations(&shader_pipeline_compilations[0], &shader_mutex);
}

RID RendererRD::CanvasShaderData::get_shader(
	ShaderVariant p_shader_variant, bool p_ubershader) const
{
	if (version.is_valid()) {
		uint32_t variant_index = p_shader_variant + (p_ubershader ? SHADER_VARIANT_MAX : 0);
		MutexLock lock(shader_mutex);
		return shader_canvas_shader.version_get_shader(version, variant_index);
	}
	else {
		return RID();
	}
}

RendererRD::CanvasShaderData::~CanvasShaderData()
{
	pipeline_hash_map.clear_pipelines();

	if (version.is_valid()) {
		MutexLock lock(shader_mutex);
		shader_canvas_shader.version_free(version);
	}
}

void RendererRD::CanvasShaderData::set_code(const String& p_code)
{
	code = p_code;
	ubo_size = 0;
	uniforms.clear();
	uses_screen_texture = false;
	uses_screen_texture_mipmaps = false;
	uses_sdf = false;
	uses_time = false;
	_clear_vertex_input_mask_cache();

	if (code.is_empty()) {
		return;
	}

	ShaderCompiler::GeneratedCode gen_code;

	blend_mode = BLEND_MODE_MIX;

	ShaderCompiler::IdentifierActions actions;
	tuple_get<0>(actions)["vertex"] = ShaderCompiler::STAGE_VERTEX;
	tuple_get<0>(actions)["fragment"] = ShaderCompiler::STAGE_FRAGMENT;
	tuple_get<0>(actions)["light"] = ShaderCompiler::STAGE_FRAGMENT;

	tuple_get<1>(actions)["blend_add"] = Pair<int*, int>(&blend_mode, BLEND_MODE_ADD);
	tuple_get<1>(actions)["blend_mix"] = Pair<int*, int>(&blend_mode, BLEND_MODE_MIX);
	tuple_get<1>(actions)["blend_sub"] = Pair<int*, int>(&blend_mode, BLEND_MODE_SUB);
	tuple_get<1>(actions)["blend_mul"] = Pair<int*, int>(&blend_mode, BLEND_MODE_MUL);
	tuple_get<1>(actions)["blend_premul_alpha"] =
		Pair<int*, int>(&blend_mode, BLEND_MODE_PREMULTIPLIED_ALPHA);
	tuple_get<1>(actions)["blend_disabled"] =
		Pair<int*, int>(&blend_mode, BLEND_MODE_DISABLED);

	tuple_get<3>(actions)["texture_sdf"] = &uses_sdf;
	tuple_get<3>(actions)["texture_sdf_normal"] = &uses_sdf;
	tuple_get<3>(actions)["TIME"] = &uses_time;

	tuple_get<7>(actions) = &uniforms;

	MutexLock lock(shader_mutex);

	Error err = shader_compiler.compile(RSE::SHADER_CANVAS_ITEM, code, &actions, path, gen_code);
	if (err != OK) {
		if (version.is_valid()) {
			shader_canvas_shader.version_free(version);
			version = RID();
		}
		ERR_FAIL_MSG("Shader compilation failed.");
	}

	uses_screen_texture_mipmaps = tuple_get<10>(gen_code);
	uses_screen_texture = tuple_get<11>(gen_code);

	pipeline_hash_map.clear_pipelines();

	if (version.is_null()) {
		version = shader_canvas_shader.version_create(false);
	}

	shader_canvas_shader.version_set_code(version, tuple_get<6>(gen_code), tuple_get<4>(gen_code),
		tuple_get<5>(gen_code)[ShaderCompiler::STAGE_VERTEX],
		tuple_get<5>(gen_code)[ShaderCompiler::STAGE_FRAGMENT], tuple_get<0>(gen_code));

	ubo_size = tuple_get<3>(gen_code);
	ubo_offsets = tuple_get<2>(gen_code);
	texture_uniforms = tuple_get<1>(gen_code);
}


// ---------------------------------------------------------------------------
// RendererCanvasRenderRD
// ---------------------------------------------------------------------------

void RendererCanvasRenderRD::_update_transform_2d_to_mat4(
	const Transform2D& p_transform, float* p_mat4)
{
	p_mat4[0] = p_transform.columns[0][0];
	p_mat4[1] = p_transform.columns[0][1];
	p_mat4[2] = 0;
	p_mat4[3] = 0;
	p_mat4[4] = p_transform.columns[1][0];
	p_mat4[5] = p_transform.columns[1][1];
	p_mat4[6] = 0;
	p_mat4[7] = 0;
	p_mat4[8] = 0;
	p_mat4[9] = 0;
	p_mat4[10] = 1;
	p_mat4[11] = 0;
	p_mat4[12] = p_transform.columns[2][0];
	p_mat4[13] = p_transform.columns[2][1];
	p_mat4[14] = 0;
	p_mat4[15] = 1;
}

void RendererCanvasRenderRD::_update_transform_2d_to_mat2x4(
	const Transform2D& p_transform, float* p_mat2x4)
{
	p_mat2x4[0] = p_transform.columns[0][0];
	p_mat2x4[1] = p_transform.columns[1][0];
	p_mat2x4[2] = 0;
	p_mat2x4[3] = p_transform.columns[2][0];

	p_mat2x4[4] = p_transform.columns[0][1];
	p_mat2x4[5] = p_transform.columns[1][1];
	p_mat2x4[6] = 0;
	p_mat2x4[7] = p_transform.columns[2][1];
}

void RendererCanvasRenderRD::_update_transform_2d_to_mat2x3(
	const Transform2D& p_transform, float* p_mat2x3)
{
	p_mat2x3[0] = p_transform.columns[0][0];
	p_mat2x3[1] = p_transform.columns[0][1];
	p_mat2x3[2] = p_transform.columns[1][0];
	p_mat2x3[3] = p_transform.columns[1][1];
	p_mat2x3[4] = p_transform.columns[2][0];
	p_mat2x3[5] = p_transform.columns[2][1];
}

void RendererCanvasRenderRD::_update_transform_to_mat4(
	const Transform3D& p_transform, float* p_mat4)
{
	p_mat4[0] = p_transform.basis.rows[0][0];
	p_mat4[1] = p_transform.basis.rows[1][0];
	p_mat4[2] = p_transform.basis.rows[2][0];
	p_mat4[3] = 0;
	p_mat4[4] = p_transform.basis.rows[0][1];
	p_mat4[5] = p_transform.basis.rows[1][1];
	p_mat4[6] = p_transform.basis.rows[2][1];
	p_mat4[7] = 0;
	p_mat4[8] = p_transform.basis.rows[0][2];
	p_mat4[9] = p_transform.basis.rows[1][2];
	p_mat4[10] = p_transform.basis.rows[2][2];
	p_mat4[11] = 0;
	p_mat4[12] = p_transform.origin.x;
	p_mat4[13] = p_transform.origin.y;
	p_mat4[14] = p_transform.origin.z;
	p_mat4[15] = 1;
}

PolygonID RendererCanvasRenderRD::request_polygon(
	const Vector<int>& p_indices, const Vector<Point2>& p_points, const Vector<Color>& p_colors,
	const Vector<Point2>& p_uvs, const Vector<int>& p_bones, const Vector<float>& p_weights,
	int p_count)
{
	// Care must be taken to generate array formats
	// in ways where they could be reused, so we will
	// put single-occurring elements first, and repeated
	// elements later. This way the generated formats are
	// the same no matter the length of the arrays.
	// This dramatically reduces the amount of pipeline objects
	// that need to be created for these formats.

	uint32_t vertex_count = p_points.size();
	uint32_t stride = 2; // vertices always repeat
	if ((uint32_t)p_colors.size() == vertex_count || p_colors.size() == 1) {
		stride += 4;
	}
	if ((uint32_t)p_uvs.size() == vertex_count) {
		stride += 2;
	}
	if ((uint32_t)p_bones.size() == vertex_count * 4 &&
		(uint32_t)p_weights.size() == vertex_count * 4) {
		stride += 4;
	}

	uint32_t buffer_size = stride * p_points.size();

	Vector<uint8_t> polygon_buffer;
	polygon_buffer.resize(buffer_size * sizeof(float));
	Vector<RDC::VertexAttribute> descriptions;
	descriptions.resize(5);
	Vector<RID> buffers;
	buffers.resize(5);

	{
		uint8_t* r = polygon_buffer.ptrw();
		float* fptr = reinterpret_cast<float*>(r);
		uint32_t* uptr = reinterpret_cast<uint32_t*>(r);
		uint32_t base_offset = 0;
		{ // vertices
			RDC::VertexAttribute vd;
			vd.format = RDC::DATA_FORMAT_R32G32_SFLOAT;
			vd.offset = base_offset * sizeof(float);
			vd.location = RSE::ARRAY_VERTEX;
			vd.stride = stride * sizeof(float);

			descriptions.write[0] = vd;

			const Vector2* points_ptr = p_points.ptr();

			for (uint32_t i = 0; i < vertex_count; i++) {
				fptr[base_offset + i * stride + 0] = points_ptr[i].x;
				fptr[base_offset + i * stride + 1] = points_ptr[i].y;
			}

			base_offset += 2;
		}

		// colors
		if ((uint32_t)p_colors.size() == vertex_count || p_colors.size() == 1) {
			RDC::VertexAttribute vd;
			vd.format = RDC::DATA_FORMAT_R32G32B32A32_SFLOAT;
			vd.offset = base_offset * sizeof(float);
			vd.location = RSE::ARRAY_COLOR;
			vd.stride = stride * sizeof(float);

			descriptions.write[1] = vd;

			if (p_colors.size() == 1) {
				Color color = p_colors[0];
				for (uint32_t i = 0; i < vertex_count; i++) {
					fptr[base_offset + i * stride + 0] = color.r;
					fptr[base_offset + i * stride + 1] = color.g;
					fptr[base_offset + i * stride + 2] = color.b;
					fptr[base_offset + i * stride + 3] = color.a;
				}
			}
			else {
				const Color* color_ptr = p_colors.ptr();

				for (uint32_t i = 0; i < vertex_count; i++) {
					fptr[base_offset + i * stride + 0] = color_ptr[i].r;
					fptr[base_offset + i * stride + 1] = color_ptr[i].g;
					fptr[base_offset + i * stride + 2] = color_ptr[i].b;
					fptr[base_offset + i * stride + 3] = color_ptr[i].a;
				}
			}
			base_offset += 4;
		}
		else {
			RDC::VertexAttribute vd;
			vd.format = RDC::DATA_FORMAT_R32G32B32A32_SFLOAT;
			vd.offset = 0;
			vd.location = RSE::ARRAY_COLOR;
			vd.stride = 0;

			descriptions.write[1] = vd;
			buffers.write[1] = RendererRD::MeshStorage::mesh_get_default_rd_buffer(
				RendererRD::MeshStorage::DEFAULT_RD_BUFFER_COLOR);
		}

		// uvs
		if ((uint32_t)p_uvs.size() == vertex_count) {
			RDC::VertexAttribute vd;
			vd.format = RDC::DATA_FORMAT_R32G32_SFLOAT;
			vd.offset = base_offset * sizeof(float);
			vd.location = RSE::ARRAY_TEX_UV;
			vd.stride = stride * sizeof(float);

			descriptions.write[2] = vd;

			const Vector2* uv_ptr = p_uvs.ptr();

			for (uint32_t i = 0; i < vertex_count; i++) {
				fptr[base_offset + i * stride + 0] = uv_ptr[i].x;
				fptr[base_offset + i * stride + 1] = uv_ptr[i].y;
			}
			base_offset += 2;
		}
		else {
			RDC::VertexAttribute vd;
			vd.format = RDC::DATA_FORMAT_R32G32_SFLOAT;
			vd.offset = 0;
			vd.location = RSE::ARRAY_TEX_UV;
			vd.stride = 0;

			descriptions.write[2] = vd;
			buffers.write[2] = RendererRD::MeshStorage::mesh_get_default_rd_buffer(
				RendererRD::MeshStorage::DEFAULT_RD_BUFFER_TEX_UV);
		}

		// bones
		if ((uint32_t)p_indices.size() == vertex_count * 4 &&
			(uint32_t)p_weights.size() == vertex_count * 4) {
			RDC::VertexAttribute vd;
			vd.format = RDC::DATA_FORMAT_R16G16B16A16_UINT;
			vd.offset = base_offset * sizeof(float);
			vd.location = RSE::ARRAY_BONES;
			vd.stride = stride * sizeof(float);

			descriptions.write[3] = vd;

			const int* bone_ptr = p_bones.ptr();

			for (uint32_t i = 0; i < vertex_count; i++) {
				uint16_t* bone16w = (uint16_t*)&uptr[base_offset + i * stride];

				bone16w[0] = bone_ptr[i * 4 + 0];
				bone16w[1] = bone_ptr[i * 4 + 1];
				bone16w[2] = bone_ptr[i * 4 + 2];
				bone16w[3] = bone_ptr[i * 4 + 3];
			}

			base_offset += 2;
		}
		else {
			RDC::VertexAttribute vd;
			vd.format = RDC::DATA_FORMAT_R32G32B32A32_UINT;
			vd.offset = 0;
			vd.location = RSE::ARRAY_BONES;
			vd.stride = 0;

			descriptions.write[3] = vd;
			buffers.write[3] = RendererRD::MeshStorage::mesh_get_default_rd_buffer(
				RendererRD::MeshStorage::DEFAULT_RD_BUFFER_BONES);
		}

		// weights
		if ((uint32_t)p_weights.size() == vertex_count * 4) {
			RDC::VertexAttribute vd;
			vd.format = RDC::DATA_FORMAT_R16G16B16A16_UNORM;
			vd.offset = base_offset * sizeof(float);
			vd.location = RSE::ARRAY_WEIGHTS;
			vd.stride = stride * sizeof(float);

			descriptions.write[4] = vd;

			const float* weight_ptr = p_weights.ptr();

			for (uint32_t i = 0; i < vertex_count; i++) {
				uint16_t* weight16w = (uint16_t*)&uptr[base_offset + i * stride];

				weight16w[0] = CLAMP(weight_ptr[i * 4 + 0] * 65535, 0, 65535);
				weight16w[1] = CLAMP(weight_ptr[i * 4 + 1] * 65535, 0, 65535);
				weight16w[2] = CLAMP(weight_ptr[i * 4 + 2] * 65535, 0, 65535);
				weight16w[3] = CLAMP(weight_ptr[i * 4 + 3] * 65535, 0, 65535);
			}

			base_offset += 2;
		}
		else {
			RDC::VertexAttribute vd;
			vd.format = RDC::DATA_FORMAT_R32G32B32A32_SFLOAT;
			vd.offset = 0;
			vd.location = RSE::ARRAY_WEIGHTS;
			vd.stride = 0;

			descriptions.write[4] = vd;
			buffers.write[4] = RendererRD::MeshStorage::mesh_get_default_rd_buffer(
				RendererRD::MeshStorage::DEFAULT_RD_BUFFER_WEIGHTS);
		}

		// check that everything is as it should be
		ERR_FAIL_COND_V(base_offset != stride, 0); // bug
	}

	RD::VertexFormatID vertex_id = RD::vertex_format_create(descriptions);
	ERR_FAIL_COND_V(vertex_id == RDC::INVALID_ID, 0);

	RendererRD::PolygonBuffers pb;
	tuple_get<1>(pb) = RD::vertex_buffer_create(polygon_buffer.size(), polygon_buffer);
	for (int i = 0; i < descriptions.size(); i++) {
		if (buffers[i] == RID()) { // if put in vertex, use as vertex
			buffers.write[i] = tuple_get<1>(pb);
		}
	}

	tuple_get<2>(pb) = RD::vertex_array_create(p_points.size(), vertex_id, buffers);
	tuple_get<5>(pb) = vertex_count;

	if (p_indices.size()) {
		// create indices, as indices were requested
		Vector<uint8_t> index_buffer;
		index_buffer.resize(p_count * sizeof(int32_t));
		{
			uint8_t* w = index_buffer.ptrw();
			memcpy(w, p_indices.ptr(), sizeof(int32_t) * p_indices.size());
		}
		tuple_get<3>(pb) =
			RD::index_buffer_create(p_count, RDC::INDEX_BUFFER_FORMAT_UINT32, index_buffer);
		tuple_get<4>(pb) = RD::index_array_create(tuple_get<3>(pb), 0, p_count);
		tuple_get<5>(pb) = p_count;
	}

	tuple_get<0>(pb) = vertex_id;

	PolygonID id = RendererRD::polygon_buffers.second++;

	RendererRD::polygon_buffers.first[id] = pb;

	return id;
}

void RendererCanvasRenderRD::free_polygon(PolygonID p_polygon)
{
	RendererRD::PolygonBuffers* pb_ptr = RendererRD::polygon_buffers.first.getptr(p_polygon);
	ERR_FAIL_NULL(pb_ptr);

	RendererRD::PolygonBuffers& pb = *pb_ptr;

	if (tuple_get<4>(pb).is_valid()) {
		RD::free_rid(tuple_get<4>(pb));
	}
	if (tuple_get<3>(pb).is_valid()) {
		RD::free_rid(tuple_get<3>(pb));
	}

	RD::free_rid(tuple_get<2>(pb));
	RD::free_rid(tuple_get<1>(pb));

	RendererRD::polygon_buffers.first.erase(p_polygon);
}

static RDC::RenderPrimitive _primitive_type_to_render_primitive(RSE::PrimitiveType p_primitive)
{
	switch (p_primitive) {
	case RSE::PRIMITIVE_POINTS:
		return RDC::RENDER_PRIMITIVE_POINTS;
	case RSE::PRIMITIVE_LINES:
		return RDC::RENDER_PRIMITIVE_LINES;
	case RSE::PRIMITIVE_LINE_STRIP:
		return RDC::RENDER_PRIMITIVE_LINESTRIPS;
	case RSE::PRIMITIVE_TRIANGLES:
		return RDC::RENDER_PRIMITIVE_TRIANGLES;
	case RSE::PRIMITIVE_TRIANGLE_STRIP:
		return RDC::RENDER_PRIMITIVE_TRIANGLE_STRIPS;
	default:
		return RDC::RENDER_PRIMITIVE_MAX;
	}
}

_FORCE_INLINE_ static uint32_t _indices_to_primitives(
	RSE::PrimitiveType p_primitive, uint32_t p_indices)
{
	static const uint32_t divisor[RSE::PRIMITIVE_MAX] = {1, 2, 1, 3, 1};
	static const uint32_t subtractor[RSE::PRIMITIVE_MAX] = {0, 0, 1, 0, 2};
	return (p_indices - subtractor[p_primitive]) / divisor[p_primitive];
}

RID RendererCanvasRenderRD::_create_base_uniform_set(RID p_to_render_target, bool p_backbuffer)
{
	// re create canvas state
	thread_local LocalVector<RD::Uniform> uniforms;
	uniforms.clear();

	{
		RD::Uniform u;
		u.uniform_type = RDC::UNIFORM_TYPE_UNIFORM_BUFFER;
		u.binding = 1;
		u.append_id(RendererRD::state.canvas_state_buffer);
		uniforms.push_back(u);
	}

	{
		RD::Uniform u;
		u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
		u.binding = 2;
		u.append_id(RendererRD::state.lights_storage_buffer);
		uniforms.push_back(u);
	}

	{
		RD::Uniform u;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		u.binding = 3;
		u.append_id(RendererRD::TextureStorage::decal_atlas_get_texture());
		uniforms.push_back(u);
	}

	{
		RD::Uniform u;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		u.binding = 4;
		u.append_id(RendererRD::state.shadow_texture);
		uniforms.push_back(u);
	}

	{
		RD::Uniform u;
		u.uniform_type = RDC::UNIFORM_TYPE_SAMPLER;
		u.binding = 5;
		u.append_id(RendererRD::state.shadow_sampler);
		uniforms.push_back(u);
	}

	{
		RD::Uniform u;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		u.binding = 6;
		RID screen;
		if (p_backbuffer) {
			screen = RendererRD::TextureStorage::render_target_get_rd_texture(p_to_render_target);
		}
		else {
			screen =
				RendererRD::TextureStorage::render_target_get_rd_backbuffer(p_to_render_target);
			if (screen.is_null()) { // unallocated backbuffer
				screen = RendererRD::TextureStorage::texture_rd_get_default(
					RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_WHITE);
			}
		}
		u.append_id(screen);
		uniforms.push_back(u);
	}

	{
		RD::Uniform u;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		u.binding = 7;
		RID sdf = RendererRD::TextureStorage::render_target_get_sdf_texture(p_to_render_target);
		u.append_id(sdf);
		uniforms.push_back(u);
	}

	{
		RD::Uniform u;
		u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
		u.binding = 9;
		u.append_id(RendererRD::MaterialStorage::global_shader_uniforms_get_storage_buffer());
		uniforms.push_back(u);
	}

	RendererRD::MaterialStorage::samplers_rd_get_default().append_uniforms(
		uniforms, SAMPLERS_BINDING_FIRST_INDEX);

	RID uniform_set =
		RD::uniform_set_create(uniforms, RendererRD::shader_default_version_rd_shader, BASE_UNIFORM_SET);
	if (p_backbuffer) {
		RendererRD::TextureStorage::render_target_set_backbuffer_uniform_set(
			p_to_render_target, uniform_set);
	}
	else {
		RendererRD::TextureStorage::render_target_set_framebuffer_uniform_set(
			p_to_render_target, uniform_set);
	}

	return uniform_set;
}

void RendererCanvasRenderRD::canvas_render_items(RID p_to_render_target, RCR::Item* p_item_list,
	const Color& p_modulate, Light* p_light_list, Light* p_directional_light_list,
	const Transform2D& p_canvas_transform, RSE::CanvasItemTextureFilter p_default_filter,
	RSE::CanvasItemTextureRepeat p_default_repeat, bool p_snap_2d_vertices_to_pixel,
	bool& r_sdf_used, RenderingServerTypes::RenderInfo* r_render_info)
{
	r_sdf_used = false;
	int item_count = 0;

	// setup canvas state uniforms if needed

	Transform2D canvas_transform_inverse = p_canvas_transform.affine_inverse();

	// setup directional lights if exist

	uint32_t light_count = 0;
	uint32_t directional_light_count = 0;
	{
		Light* l = p_directional_light_list;
		uint32_t index = 0;

		while (l) {
			if (index == MAX_LIGHTS_PER_RENDER) {
				l->render_index_cache = -1;
				l = l->next_ptr;
				continue;
			}

			CanvasLight* clight = canvas_light_owner.get_or_null(l->light_internal);
			if (!clight) { // unused or invalid texture
				l->render_index_cache = -1;
				l = l->next_ptr;
				ERR_CONTINUE(!clight);
			}

			Vector2 canvas_light_dir = l->xform_cache.columns[1].normalized();

			RendererRD::state.light_uniforms[index].position[0] = -canvas_light_dir.x;
			RendererRD::state.light_uniforms[index].position[1] = -canvas_light_dir.y;

			_update_transform_2d_to_mat2x4(
				tuple_get<4>(*clight), RendererRD::state.light_uniforms[index].shadow_matrix);

			RendererRD::state.light_uniforms[index].height = l->height; // 0..1 here

			for (int i = 0; i < 4; i++) {
				RendererRD::state.light_uniforms[index].shadow_color[i] =
					uint8_t(CLAMP(int32_t(l->shadow_color[i] * 255.0), 0, 255));
				RendererRD::state.light_uniforms[index].color[i] = l->color[i];
			}

			RendererRD::state.light_uniforms[index].color[3] *=
				l->energy; // use alpha for energy, so base color can go separate

			if (RendererRD::state.shadow_fb.is_valid()) {
				RendererRD::state.light_uniforms[index].shadow_pixel_size =
					(1.0 / RendererRD::state.shadow_texture_size) * (1.0 + l->shadow_smooth);
				RendererRD::state.light_uniforms[index].shadow_z_far_inv = 1.0 / tuple_get<2>(*clight);
				RendererRD::state.light_uniforms[index].shadow_y_ofs = tuple_get<3>(*clight);
			}
			else {
				RendererRD::state.light_uniforms[index].shadow_pixel_size = 1.0;
				RendererRD::state.light_uniforms[index].shadow_z_far_inv = 1.0;
				RendererRD::state.light_uniforms[index].shadow_y_ofs = 0;
			}

			RendererRD::state.light_uniforms[index].flags = l->blend_mode << LIGHT_FLAGS_BLEND_SHIFT;
			RendererRD::state.light_uniforms[index].flags |= l->shadow_filter << LIGHT_FLAGS_FILTER_SHIFT;
			if (tuple_get<1>(*clight)) {
				RendererRD::state.light_uniforms[index].flags |= LIGHT_FLAGS_HAS_SHADOW;
			}

			l->render_index_cache = index;

			index++;
			l = l->next_ptr;
		}

		light_count = index;
		directional_light_count = light_count;
		using_directional_lights = directional_light_count > 0;
	}

	// setup lights if exist

	{
		Light* l = p_light_list;
		uint32_t index = light_count;

		while (l) {
			if (index == MAX_LIGHTS_PER_RENDER) {
				l->render_index_cache = -1;
				l = l->next_ptr;
				continue;
			}

			CanvasLight* clight = canvas_light_owner.get_or_null(l->light_internal);
			if (!clight) { // unused or invalid texture
				l->render_index_cache = -1;
				l = l->next_ptr;
				ERR_CONTINUE(!clight);
			}

			Transform2D final_xform;
			if (!Renderer::canvas->interpolation_enabled || !l->interpolated ||
				!l->on_interpolate_transform_list) {
				final_xform = l->xform_curr;
			}
			else {
				real_t f = Engine::get_physics_interpolation_fraction();
				TransformInterpolator::interpolate_transform_2d(
					l->xform_prev, l->xform_curr, final_xform, f);
			}
			// Convert light position to canvas coordinates, as all computation is done in canvas
			// coordinates to avoid precision loss.
			Vector2 canvas_light_pos = p_canvas_transform.xform(final_xform.get_origin());
			RendererRD::state.light_uniforms[index].position[0] = canvas_light_pos.x;
			RendererRD::state.light_uniforms[index].position[1] = canvas_light_pos.y;

			_update_transform_2d_to_mat2x4(
				l->light_shader_xform.affine_inverse(), RendererRD::state.light_uniforms[index].matrix);
			_update_transform_2d_to_mat2x4(
				l->xform_cache.affine_inverse(), RendererRD::state.light_uniforms[index].shadow_matrix);

			RendererRD::state.light_uniforms[index].height =
				l->height *
				(p_canvas_transform.columns[0].length() + p_canvas_transform.columns[1].length()) *
				0.5; // approximate height conversion to the canvas size, since all calculations are
					 // done in canvas coords to avoid precision loss
			for (int i = 0; i < 4; i++) {
				RendererRD::state.light_uniforms[index].shadow_color[i] =
					uint8_t(CLAMP(int32_t(l->shadow_color[i] * 255.0), 0, 255));
				RendererRD::state.light_uniforms[index].color[i] = l->color[i];
			}

			RendererRD::state.light_uniforms[index].color[3] *=
				l->energy; // use alpha for energy, so base color can go separate

			if (RendererRD::state.shadow_fb.is_valid()) {
				RendererRD::state.light_uniforms[index].shadow_pixel_size =
					(1.0 / RendererRD::state.shadow_texture_size) * (1.0 + l->shadow_smooth);
				RendererRD::state.light_uniforms[index].shadow_z_far_inv = 1.0 / tuple_get<2>(*clight);
				RendererRD::state.light_uniforms[index].shadow_y_ofs = tuple_get<3>(*clight);
			}
			else {
				RendererRD::state.light_uniforms[index].shadow_pixel_size = 1.0;
				RendererRD::state.light_uniforms[index].shadow_z_far_inv = 1.0;
				RendererRD::state.light_uniforms[index].shadow_y_ofs = 0;
			}

			RendererRD::state.light_uniforms[index].flags = l->blend_mode << LIGHT_FLAGS_BLEND_SHIFT;
			RendererRD::state.light_uniforms[index].flags |= l->shadow_filter << LIGHT_FLAGS_FILTER_SHIFT;
			if (tuple_get<1>(*clight)) {
				RendererRD::state.light_uniforms[index].flags |= LIGHT_FLAGS_HAS_SHADOW;
			}

			if (tuple_get<0>(*clight).is_valid()) {
				Rect2 atlas_rect =
					RendererRD::TextureStorage::decal_atlas_get_texture_rect(tuple_get<0>(*clight));
				RendererRD::state.light_uniforms[index].atlas_rect[0] = atlas_rect.position.x;
				RendererRD::state.light_uniforms[index].atlas_rect[1] = atlas_rect.position.y;
				RendererRD::state.light_uniforms[index].atlas_rect[2] = atlas_rect.size.width;
				RendererRD::state.light_uniforms[index].atlas_rect[3] = atlas_rect.size.height;

			}
			else {
				RendererRD::state.light_uniforms[index].atlas_rect[0] = 0;
				RendererRD::state.light_uniforms[index].atlas_rect[1] = 0;
				RendererRD::state.light_uniforms[index].atlas_rect[2] = 0;
				RendererRD::state.light_uniforms[index].atlas_rect[3] = 0;
			}

			l->render_index_cache = index;

			index++;
			l = l->next_ptr;
		}

		light_count = index;
	}

	if (light_count > 0) {
		RD::buffer_update(RendererRD::state.lights_storage_buffer, 0,
			sizeof(RendererRD::LightUniform) * light_count, &RendererRD::state.light_uniforms[0]);
	}

	bool use_linear_colors =
		RendererRD::TextureStorage::render_target_is_using_hdr(p_to_render_target);

	{
		// update canvas state uniform buffer
		RendererRD::State::Buffer state_buffer;

		Size2i ssize = RendererRD::TextureStorage::render_target_get_size(p_to_render_target);

		Transform3D screen_transform;
		screen_transform.translate_local(-(ssize.width / 2.0f), -(ssize.height / 2.0f), 0.0f);
		screen_transform.scale(Vector3(2.0f / ssize.width, 2.0f / ssize.height, 1.0f));
		_update_transform_to_mat4(screen_transform, state_buffer.screen_transform);
		_update_transform_2d_to_mat4(p_canvas_transform, state_buffer.canvas_transform);

		Transform2D normal_transform = p_canvas_transform;
		normal_transform.columns[0].normalize();
		normal_transform.columns[1].normalize();
		normal_transform.columns[2] = Vector2();
		_update_transform_2d_to_mat4(normal_transform, state_buffer.canvas_normal_transform);

		Color modulate = p_modulate;
		if (use_linear_colors) {
			modulate = p_modulate.srgb_to_linear();
		}
		state_buffer.canvas_modulate[0] = modulate.r;
		state_buffer.canvas_modulate[1] = modulate.g;
		state_buffer.canvas_modulate[2] = modulate.b;
		state_buffer.canvas_modulate[3] = modulate.a;

		Size2 render_target_size =
			RendererRD::TextureStorage::render_target_get_size(p_to_render_target);
		state_buffer.screen_pixel_size[0] = 1.0 / render_target_size.x;
		state_buffer.screen_pixel_size[1] = 1.0 / render_target_size.y;

		state_buffer.time = RendererRD::state.time;
		state_buffer.use_pixel_snap = p_snap_2d_vertices_to_pixel;

		state_buffer.directional_light_count = directional_light_count;

		Vector2 canvas_scale = p_canvas_transform.get_scale();

		state_buffer.sdf_to_screen[0] = render_target_size.width / canvas_scale.x;
		state_buffer.sdf_to_screen[1] = render_target_size.height / canvas_scale.y;

		state_buffer.screen_to_sdf[0] = 1.0 / state_buffer.sdf_to_screen[0];
		state_buffer.screen_to_sdf[1] = 1.0 / state_buffer.sdf_to_screen[1];

		Rect2 sdf_rect = RendererRD::TextureStorage::render_target_get_sdf_rect(p_to_render_target);
		Rect2 sdf_tex_rect(sdf_rect.position / canvas_scale, sdf_rect.size / canvas_scale);

		state_buffer.sdf_to_tex[0] = 1.0 / sdf_tex_rect.size.width;
		state_buffer.sdf_to_tex[1] = 1.0 / sdf_tex_rect.size.height;
		state_buffer.sdf_to_tex[2] = -sdf_tex_rect.position.x / sdf_tex_rect.size.width;
		state_buffer.sdf_to_tex[3] = -sdf_tex_rect.position.y / sdf_tex_rect.size.height;

		state_buffer.tex_to_sdf = 1.0 / ((canvas_scale.x + canvas_scale.y) * 0.5);
		state_buffer.shadow_pixel_size = 1.0f / (float)(RendererRD::state.shadow_texture_size);

		state_buffer.flags = use_linear_colors ? CANVAS_FLAGS_CONVERT_ATTRIBUTES_TO_LINEAR : 0;

		RD::buffer_update(RendererRD::state.canvas_state_buffer, 0,
			sizeof(RendererRD::State::Buffer), &state_buffer);
	}

	{ // default filter/repeat
		default_filter = p_default_filter;
		default_repeat = p_default_repeat;
	}

	RCR::Item* ci = p_item_list;

	// fill the list until rendering is possible.
	bool material_screen_texture_cached = false;
	bool material_screen_texture_mipmaps_cached = false;

	Rect2 back_buffer_rect;
	bool backbuffer_copy = false;
	bool backbuffer_gen_mipmaps = false;

	RCR::Item* canvas_group_owner = nullptr;
	bool skip_item = false;

	bool update_skeletons = false;
	bool time_used = false;

	bool backbuffer_cleared = false;

	RenderTarget to_render_target;
	to_render_target.first = p_to_render_target;
	to_render_target.second = use_linear_colors;

	while (ci) {
		if (ci->has_copy_back_buffer && canvas_group_owner == nullptr) {
			backbuffer_copy = true;

			if (ci->copy_back_buffer_full) {
				back_buffer_rect = Rect2();
			}
			else {
				back_buffer_rect = ci->copy_back_buffer_rect;
			}
		}

		RID material = ci->material_owner == nullptr ? ci->material : ci->material_owner->material;

		if (material.is_valid()) {
			RendererRD::CanvasMaterialData* md =
				static_cast<RendererRD::CanvasMaterialData*>(RendererRD::MaterialStorage::material_get_data(
					material, RendererRD::MaterialStorage::SHADER_TYPE_2D));
			if (md && md->shader_data->is_valid()) {
				if (md->shader_data->uses_screen_texture && canvas_group_owner == nullptr) {
					if (!material_screen_texture_cached) {
						backbuffer_copy = true;
						back_buffer_rect = Rect2();
						backbuffer_gen_mipmaps = md->shader_data->uses_screen_texture_mipmaps;
					}
					else if (!material_screen_texture_mipmaps_cached) {
						backbuffer_gen_mipmaps = md->shader_data->uses_screen_texture_mipmaps;
					}
				}

				if (md->shader_data->uses_sdf) {
					r_sdf_used = true;
				}
				if (md->shader_data->uses_time) {
					time_used = true;
				}
			}
		}

		if (ci->skeleton.is_valid()) {
			const RCR::Item::Command* c = ci->commands;

			while (c) {
				if (c->type == RCR::Item::Command::TYPE_MESH) {
					const RCR::Item::CommandMesh* cm = reinterpret_cast<const RCR::Item::CommandMesh*>(c);
					if (cm->mesh_instance.is_valid()) {
						RendererRD::MeshStorage::mesh_instance_check_for_update(cm->mesh_instance);
						RendererRD::MeshStorage::mesh_instance_set_canvas_item_transform(
							cm->mesh_instance, canvas_transform_inverse * ci->final_transform);
						update_skeletons = true;
					}
				}
				c = c->next;
			}
		}

		if (ci->canvas_group_owner != nullptr) {
			if (canvas_group_owner == nullptr) {
				// Canvas group begins here, render until before this item
				if (update_skeletons) {
					RendererRD::MeshStorage::update_mesh_instances();
					update_skeletons = false;
				}
				_render_batch_items(to_render_target, item_count, canvas_transform_inverse,
					p_light_list, r_sdf_used, false, r_render_info);
				item_count = 0;

				if (ci->canvas_group_owner->canvas_group->first.first !=
					RSE::CANVAS_GROUP_MODE_TRANSPARENT) {
					Rect2i group_rect = ci->canvas_group_owner->global_rect_cache;
					RendererRD::TextureStorage::render_target_copy_to_back_buffer(
						p_to_render_target, group_rect, false);
					if (ci->canvas_group_owner->canvas_group->first.first ==
						RSE::CANVAS_GROUP_MODE_CLIP_AND_DRAW) {
						ci->canvas_group_owner->use_canvas_group = false;
						items[item_count++] = ci->canvas_group_owner;
					}
				}
				else if (!backbuffer_cleared) {
					RendererRD::TextureStorage::render_target_clear_back_buffer(
						p_to_render_target, Rect2i(), Color(0, 0, 0, 0));
					backbuffer_cleared = true;
				}

				backbuffer_copy = false;
				canvas_group_owner = ci->canvas_group_owner; // continue until owner found
			}

			ci->canvas_group_owner = nullptr; // must be cleared
		}

		if (canvas_group_owner == nullptr && ci->canvas_group != nullptr &&
			ci->canvas_group->first.first != RSE::CANVAS_GROUP_MODE_CLIP_AND_DRAW) {
			skip_item = true;
		}

		if (ci == canvas_group_owner) {
			if (update_skeletons) {
				RendererRD::MeshStorage::update_mesh_instances();
				update_skeletons = false;
			}

			_render_batch_items(to_render_target, item_count, canvas_transform_inverse,
				p_light_list, r_sdf_used, true, r_render_info);
			item_count = 0;

			if (ci->canvas_group->second.second.first) {
				RendererRD::TextureStorage::render_target_gen_back_buffer_mipmaps(
					p_to_render_target, ci->global_rect_cache);
			}

			canvas_group_owner = nullptr;
			// Backbuffer is dirty now and needs to be re-cleared if another CanvasGroup needs it.
			backbuffer_cleared = false;

			// Tell the renderer to paint this as a canvas group
			ci->use_canvas_group = true;
		}
		else {
			ci->use_canvas_group = false;
		}

		if (backbuffer_copy) {
			// render anything pending, including clearing if no items
			if (update_skeletons) {
				RendererRD::MeshStorage::update_mesh_instances();
				update_skeletons = false;
			}

			_render_batch_items(to_render_target, item_count, canvas_transform_inverse,
				p_light_list, r_sdf_used, false, r_render_info);
			item_count = 0;

			RendererRD::TextureStorage::render_target_copy_to_back_buffer(
				p_to_render_target, back_buffer_rect, backbuffer_gen_mipmaps);

			backbuffer_copy = false;
			material_screen_texture_cached =
				true; // After a backbuffer copy, screen texture makes no further copies.
			material_screen_texture_mipmaps_cached = backbuffer_gen_mipmaps;
			backbuffer_gen_mipmaps = false;
		}

		if (backbuffer_gen_mipmaps) {
			RendererRD::TextureStorage::render_target_gen_back_buffer_mipmaps(
				p_to_render_target, back_buffer_rect);

			backbuffer_gen_mipmaps = false;
			material_screen_texture_mipmaps_cached = true;
		}

		if (skip_item) {
			skip_item = false;
		}
		else {
			items[item_count++] = ci;
		}

		if (!ci->next || item_count == MAX_RENDER_ITEMS - 1) {
			if (update_skeletons) {
				RendererRD::MeshStorage::update_mesh_instances();
				update_skeletons = false;
			}

			_render_batch_items(to_render_target, item_count, canvas_transform_inverse,
				p_light_list, r_sdf_used, canvas_group_owner != nullptr, r_render_info);
			// then reset
			item_count = 0;
		}

		ci = ci->next;
	}

	if (time_used) {
		Renderer::redraw_request();
	}

	texture_info_map.clear();

	// Save the previous instance data pointer in case more items are rendered in the same frame.
	RendererRD::state.prev_instance_data = RendererRD::state.instance_data;
	RendererRD::state.prev_instance_data_index = RendererRD::state.instance_data_index;

	RendererRD::state.instance_data = nullptr;
	if (RendererRD::state.instance_data_index > 0) {
		// If there was any remaining instance data, it must be flushed.
		RID buf = RendererRD::state.instance_buffers._get(0);
		RD::buffer_flush(buf);
		RendererRD::state.instance_data_index = 0;
	}
}

RID RendererCanvasRenderRD::light_create()
{
	CanvasLight canvas_light;
	return canvas_light_owner.make_rid(canvas_light);
}

void RendererCanvasRenderRD::light_set_texture(RID p_rid, RID p_texture)
{
	CanvasLight* cl = canvas_light_owner.get_or_null(p_rid);
	ERR_FAIL_NULL(cl);
	if (tuple_get<0>(*cl) == p_texture) {
		return;
	}

	ERR_FAIL_COND(p_texture.is_valid() && !RendererRD::TextureStorage::owns_texture(p_texture));

	if (tuple_get<0>(*cl).is_valid()) {
		RendererRD::TextureStorage::texture_remove_from_decal_atlas(tuple_get<0>(*cl));
	}
	tuple_get<0>(*cl) = p_texture;

	if (tuple_get<0>(*cl).is_valid()) {
		RendererRD::TextureStorage::texture_add_to_decal_atlas(tuple_get<0>(*cl));
	}
}

void RendererCanvasRenderRD::light_set_use_shadow(RID p_rid, bool p_enable)
{
	CanvasLight* cl = canvas_light_owner.get_or_null(p_rid);
	ERR_FAIL_NULL(cl);

	tuple_get<1>(*cl) = p_enable;
}

void RendererCanvasRenderRD::_update_shadow_atlas()
{
	if (RendererRD::state.shadow_fb == RID()) {
		// ah, we lack the shadow texture..
		RD::free_rid(RendererRD::state.shadow_texture); // erase placeholder

		Vector<RID> fb_textures;

		{ // texture
			RDC::TextureFormat tf;
			tf.texture_type = RDC::TEXTURE_TYPE_2D;
			tf.width = RendererRD::state.shadow_texture_size;
			tf.height = MAX_LIGHTS_PER_RENDER * 2;
			tf.usage_bits =
				RDC::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT | RDC::TEXTURE_USAGE_SAMPLING_BIT;
			tf.format = RDC::DATA_FORMAT_R32_SFLOAT;

			RendererRD::state.shadow_texture = RD::texture_create(tf, RDD::TextureView());
			fb_textures.push_back(RendererRD::state.shadow_texture);
		}
		{
			RDC::TextureFormat tf;
			tf.texture_type = RDC::TEXTURE_TYPE_2D;
			tf.width = RendererRD::state.shadow_texture_size;
			tf.height = MAX_LIGHTS_PER_RENDER * 2;
			tf.usage_bits = RDC::TEXTURE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
			tf.format = RDC::DATA_FORMAT_D32_SFLOAT;
			tf.is_discardable = true;
			// chunks to write
			RendererRD::state.shadow_depth_texture = RD::texture_create(tf, RDD::TextureView());
			fb_textures.push_back(RendererRD::state.shadow_depth_texture);
		}

		RendererRD::state.shadow_fb = RD::framebuffer_create(fb_textures);
	}
}

RID RendererCanvasRenderRD::occluder_polygon_create()
{
	OccluderPolygon occluder;
	tuple_get<1>(occluder) = 0;
	tuple_get<6>(occluder) = 0;
	tuple_get<7>(occluder) = 0;
	tuple_get<0>(occluder) = RSE::CANVAS_OCCLUDER_POLYGON_CULL_DISABLED;
	return occluder_polygon_owner.make_rid(occluder);
}

void RendererCanvasRenderRD::occluder_polygon_set_shape(
	RID p_occluder, const Vector<Vector2>& p_points, bool p_closed)
{
	OccluderPolygon* oc = occluder_polygon_owner.get_or_null(p_occluder);
	ERR_FAIL_NULL(oc);

	Vector<Vector2> lines;

	if (p_points.size()) {
		int lc = p_points.size() * 2;

		lines.resize(lc - (p_closed ? 0 : 2));
		{
			Vector2* w = lines.ptrw();
			const Vector2* r = p_points.ptr();

			int max = lc / 2;
			if (!p_closed) {
				max--;
			}
			for (int i = 0; i < max; i++) {
				Vector2 a = r[i];
				Vector2 b = r[(i + 1) % (lc / 2)];
				w[i * 2 + 0] = a;
				w[i * 2 + 1] = b;
			}
		}
	}

	if ((tuple_get<1>(*oc) != lines.size() || lines.is_empty()) && tuple_get<3>(*oc).is_valid()) {
		RD::free_rid(tuple_get<3>(*oc));
		RD::free_rid(tuple_get<2>(*oc));
		RD::free_rid(tuple_get<5>(*oc));
		RD::free_rid(tuple_get<4>(*oc));

		tuple_get<3>(*oc) = RID();
		tuple_get<2>(*oc) = RID();
		tuple_get<5>(*oc) = RID();
		tuple_get<4>(*oc) = RID();

		tuple_get<1>(*oc) = lines.size();
	}

	if (lines.size()) {
		tuple_get<1>(*oc) = lines.size();
		Vector<uint8_t> geometry;
		Vector<uint8_t> indices;
		int lc = lines.size();

		geometry.resize(lc * 6 * sizeof(float));
		indices.resize(lc * 3 * sizeof(uint16_t));

		{
			uint8_t* vw = geometry.ptrw();
			float* vwptr = reinterpret_cast<float*>(vw);
			uint8_t* iw = indices.ptrw();
			uint16_t* iwptr = (uint16_t*)iw;

			const Vector2* lr = lines.ptr();

			const int POLY_HEIGHT = 16384;

			for (int i = 0; i < lc / 2; i++) {
				vwptr[i * 12 + 0] = lr[i * 2 + 0].x;
				vwptr[i * 12 + 1] = lr[i * 2 + 0].y;
				vwptr[i * 12 + 2] = POLY_HEIGHT;

				vwptr[i * 12 + 3] = lr[i * 2 + 1].x;
				vwptr[i * 12 + 4] = lr[i * 2 + 1].y;
				vwptr[i * 12 + 5] = POLY_HEIGHT;

				vwptr[i * 12 + 6] = lr[i * 2 + 1].x;
				vwptr[i * 12 + 7] = lr[i * 2 + 1].y;
				vwptr[i * 12 + 8] = -POLY_HEIGHT;

				vwptr[i * 12 + 9] = lr[i * 2 + 0].x;
				vwptr[i * 12 + 10] = lr[i * 2 + 0].y;
				vwptr[i * 12 + 11] = -POLY_HEIGHT;

				iwptr[i * 6 + 0] = i * 4 + 0;
				iwptr[i * 6 + 1] = i * 4 + 1;
				iwptr[i * 6 + 2] = i * 4 + 2;

				iwptr[i * 6 + 3] = i * 4 + 2;
				iwptr[i * 6 + 4] = i * 4 + 3;
				iwptr[i * 6 + 5] = i * 4 + 0;
			}
		}

		// if same buffer len is being set, just use buffer_update to avoid a pipeline flush

		if (tuple_get<3>(*oc).is_null()) {
			// create from scratch
			// vertices
			tuple_get<2>(*oc) = RD::vertex_buffer_create(lc * 6 * sizeof(float), geometry);

			Vector<RID> buffer;
			buffer.push_back(tuple_get<2>(*oc));
			tuple_get<3>(*oc) =
				RD::vertex_array_create(4 * lc / 2, shadow_render_vertex_format, buffer);
			tuple_get<5>(*oc) = RD::index_array_create(tuple_get<4>(*oc), 0, 3 * lc);
		}
	}

	// sdf

	Vector<int> sdf_indices;

	if (p_points.size()) {
		if (p_closed) {
			sdf_indices = Geometry2D::triangulate_polygon(p_points);
			tuple_get<12>(*oc) = false;
		}
		else {
			int max = p_points.size();
			sdf_indices.resize(max * 2);

			int* iw = sdf_indices.ptrw();
			for (int i = 0; i < max; i++) {
				iw[i * 2 + 0] = i;
				iw[i * 2 + 1] = (i + 1) % max;
			}
			tuple_get<12>(*oc) = true;
		}
	}

	if (((tuple_get<7>(*oc) != sdf_indices.size() && tuple_get<6>(*oc) != p_points.size()) ||
			p_points.is_empty()) &&
		tuple_get<9>(*oc).is_valid()) {
		RD::free_rid(tuple_get<9>(*oc));
		RD::free_rid(tuple_get<8>(*oc));
		RD::free_rid(tuple_get<11>(*oc));
		RD::free_rid(tuple_get<10>(*oc));

		tuple_get<9>(*oc) = RID();
		tuple_get<8>(*oc) = RID();
		tuple_get<11>(*oc) = RID();
		tuple_get<10>(*oc) = RID();

		tuple_get<7>(*oc) = sdf_indices.size();
		tuple_get<6>(*oc) = p_points.size();

		tuple_get<12>(*oc) = false;
	}

	if (sdf_indices.size()) {
		if (tuple_get<9>(*oc).is_null()) {
			// create from scratch
			// vertices
#ifdef REAL_T_IS_DOUBLE
			PackedFloat32Array float_points;
			float_points.resize(p_points.size() * 2);
			float* float_points_ptr = (float*)float_points.ptrw();
			for (int i = 0; i < p_points.size(); i++) {
				float_points_ptr[i * 2] = p_points[i].x;
				float_points_ptr[i * 2 + 1] = p_points[i].y;
			}
			tuple_get<8>(*oc) = RD::vertex_buffer_create(
				p_points.size() * 2 * sizeof(float), float_points.span().reinterpret<uint8_t>());
#else
			tuple_get<8>(*oc) = RD::vertex_buffer_create(
				p_points.size() * 2 * sizeof(float), p_points.span().reinterpret<uint8_t>());
#endif
			tuple_get<11>(*oc) =
				RD::index_array_create(tuple_get<10>(*oc), 0, sdf_indices.size());

			Vector<RID> buffer;
			buffer.push_back(tuple_get<8>(*oc));
			tuple_get<9>(*oc) =
				RD::vertex_array_create(p_points.size(), shadow_render_sdf_vertex_format, buffer);
		}
	}
}

void RendererCanvasRenderRD::occluder_polygon_set_cull_mode(
	RID p_occluder, RSE::CanvasOccluderPolygonCullMode p_mode)
{
	OccluderPolygon* oc = occluder_polygon_owner.get_or_null(p_occluder);
	ERR_FAIL_NULL(oc);
	tuple_get<0>(*oc) = p_mode;
}

RendererRD::MaterialStorage::ShaderData* RendererCanvasRenderRD::_create_shader_func()
{
	RendererRD::CanvasShaderData* shader_data = memnew(RendererRD::CanvasShaderData);
	return shader_data;
}

RendererRD::MaterialStorage::MaterialData* RendererCanvasRenderRD::_create_material_func(
	RendererRD::CanvasShaderData* p_shader)
{
	RendererRD::CanvasMaterialData* material_data = memnew(RendererRD::CanvasMaterialData);
	material_data->shader_data = p_shader;
	// update will happen later anyway so do nothing.
	return material_data;
}

void RendererCanvasRenderRD::set_time(double p_time) { RendererRD::state.time = p_time; }

void RendererCanvasRenderRD::update() {}

bool RendererCanvasRenderRD::free(RID p_rid)
{
	if (canvas_light_owner.owns(p_rid)) {
		CanvasLight* cl = canvas_light_owner.get_or_null(p_rid);
		ERR_FAIL_NULL_V(cl, false);
		light_set_use_shadow(p_rid, false);
		canvas_light_owner.free(p_rid);
	}
	else if (occluder_polygon_owner.owns(p_rid)) {
		occluder_polygon_set_shape(p_rid, Vector<Vector2>(), false);
		occluder_polygon_owner.free(p_rid);
	}
	else {
		return false;
	}

	return true;
}

void RendererCanvasRenderRD::set_shadow_texture_size(int p_size)
{
	p_size = MAX(1, Math::nearest_power_of_2_templated(p_size));
	if (p_size == RendererRD::state.shadow_texture_size) {
		return;
	}
	RendererRD::state.shadow_texture_size = p_size;
	if (RendererRD::state.shadow_fb.is_valid()) {
		RD::free_rid(RendererRD::state.shadow_texture);
		RD::free_rid(RendererRD::state.shadow_depth_texture);
		RendererRD::state.shadow_fb = RID();

		{
			// create a default shadow texture to keep uniform set happy (and that it gets erased
			// when a new one is created)
			RDC::TextureFormat tf;
			tf.texture_type = RDC::TEXTURE_TYPE_2D;
			tf.width = 4;
			tf.height = 4;
			tf.usage_bits = RDC::TEXTURE_USAGE_SAMPLING_BIT;
			tf.format = RDC::DATA_FORMAT_R32_SFLOAT;

			RendererRD::state.shadow_texture = RD::texture_create(tf, RDD::TextureView());
		}
	}
}

void RendererCanvasRenderRD::set_debug_redraw(bool p_enabled, double p_time, const Color& p_color)
{
	debug_redraw = p_enabled;
	debug_redraw_time = p_time;
	debug_redraw_color = p_color;
}

uint32_t RendererCanvasRenderRD::get_pipeline_compilations(RSE::PipelineSource p_source)
{
	MutexLock lock(RendererRD::shader_mutex);
	return RendererRD::shader_pipeline_compilations[p_source];
}

void RendererCanvasRenderRD::_render_batch_items(RenderTarget p_to_render_target, int p_item_count,
	const Transform2D& p_canvas_transform_inverse, Light* p_lights, bool& r_sdf_used,
	bool p_to_backbuffer, RenderingServerTypes::RenderInfo* r_render_info)
{
	// Record batches
	{
		RCR::Item* current_clip = nullptr;

		// First item always forms its own batch.
		bool batch_broken = false;
		RendererRD::Batch* current_batch = _new_batch(batch_broken);

		for (int i = 0; i < p_item_count; i++) {
			RCR::Item* ci = items[i];

			if (ci->final_clip_owner != current_batch->clip) {
				current_batch = _new_batch(batch_broken);
				current_batch->clip = ci->final_clip_owner;
				current_clip = ci->final_clip_owner;
			}

			RID material =
				ci->material_owner == nullptr ? ci->material : ci->material_owner->material;

			if (ci->use_canvas_group) {
				if (ci->canvas_group->first.first == RSE::CANVAS_GROUP_MODE_CLIP_AND_DRAW) {
					material = default_clip_children_material;
				}
				else {
					if (material.is_null()) {
						if (ci->canvas_group->first.first == RSE::CANVAS_GROUP_MODE_CLIP_ONLY) {
							material = default_clip_children_material;
						}
						else {
							material = default_canvas_group_material;
						}
					}
				}
			}

			if (material != current_batch->material) {
				current_batch = _new_batch(batch_broken);

				RendererRD::CanvasMaterialData* material_data = nullptr;
				if (material.is_valid()) {
					material_data = static_cast<RendererRD::CanvasMaterialData*>(
						RendererRD::MaterialStorage::material_get_data(
							material, RendererRD::MaterialStorage::SHADER_TYPE_2D));
				}

				current_batch->material = material;
				current_batch->material_data = material_data;
			}

			if (ci->repeat_source_item == nullptr || ci->repeat_size == Vector2()) {
				Transform2D base_transform = p_canvas_transform_inverse * ci->final_transform;
				_record_item_commands(ci, p_to_render_target, base_transform, current_clip,
					p_lights, batch_broken, r_sdf_used, current_batch);
			}
			else {
				Point2 start_pos = ci->repeat_size * -(ci->repeat_times / 2);
				Point2 offset;
				int repeat_times_x = ci->repeat_size.x ? ci->repeat_times : 0;
				int repeat_times_y = ci->repeat_size.y ? ci->repeat_times : 0;
				for (int ry = 0; ry <= repeat_times_y; ry++) {
					offset.y = start_pos.y + ry * ci->repeat_size.y;
					for (int rx = 0; rx <= repeat_times_x; rx++) {
						offset.x = start_pos.x + rx * ci->repeat_size.x;
						Transform2D base_transform = ci->final_transform;
						base_transform.columns[2] +=
							ci->repeat_source_item->final_transform.basis_xform(offset);
						base_transform = p_canvas_transform_inverse * base_transform;
						_record_item_commands(ci, p_to_render_target, base_transform, current_clip,
							p_lights, batch_broken, r_sdf_used, current_batch);
					}
				}
			}
		}
	}

	if (RendererRD::state.canvas_instance_batches.is_empty()) {
		return;
	}

	// Render batches
	RID framebuffer;
	RID fb_uniform_set;
	bool clear = false;
	Color clear_color;

	if (p_to_backbuffer) {
		framebuffer = RendererRD::TextureStorage::render_target_get_rd_backbuffer_framebuffer(
			p_to_render_target.first);
		fb_uniform_set = RendererRD::TextureStorage::render_target_get_backbuffer_uniform_set(
			p_to_render_target.first);
	}
	else {
		framebuffer = RendererRD::TextureStorage::render_target_get_rd_framebuffer(
			p_to_render_target.first);
		RendererRD::TextureStorage::render_target_set_msaa_needs_resolve(
			p_to_render_target.first, false);

		if (RendererRD::TextureStorage::render_target_is_clear_requested(
				p_to_render_target.first)) {
			clear = true;
			clear_color = RendererRD::TextureStorage::render_target_get_clear_request_color(
				p_to_render_target.first);
			if (RendererRD::TextureStorage::render_target_is_using_hdr(
					p_to_render_target.first)) {
				clear_color = clear_color.srgb_to_linear();
			}
			RendererRD::TextureStorage::render_target_disable_clear_request(
				p_to_render_target.first);
		}
		fb_uniform_set = RendererRD::TextureStorage::render_target_get_framebuffer_uniform_set(
			p_to_render_target.first);
	}

	if (fb_uniform_set.is_null() || !RD::uniform_set_is_valid(fb_uniform_set)) {
		fb_uniform_set = _create_base_uniform_set(p_to_render_target.first, p_to_backbuffer);
	}

	RD::FramebufferFormatID fb_format = RD::framebuffer_get_format(framebuffer);

	Vector<Color> clear_colors;
	if (clear) {
		clear_colors.push_back(clear_color);
	}
	RD::DrawListID draw_list = RD::draw_list_begin(framebuffer,
		clear ? RD::DRAW_CLEAR_COLOR_0 : RD::DRAW_DEFAULT_ALL, clear_colors, 1.0f, 0, Rect2(),
		RDC::BreadcrumbMarker::UI_PASS);

	RD::draw_list_bind_uniform_set(draw_list, fb_uniform_set, BASE_UNIFORM_SET);
	RD::draw_list_bind_uniform_set(
		draw_list, RendererRD::state.default_transforms_uniform_set, TRANSFORMS_UNIFORM_SET);

	RCR::Item* current_clip = nullptr;
	RendererRD::state.current_batch_uniform_set = RID();

	for (uint32_t i = 0; i <= RendererRD::state.current_batch_index; i++) {
		RendererRD::Batch* current_batch = &RendererRD::state.canvas_instance_batches[i];
		if (current_batch->instance_count == 0) {
			continue;
		}

		if (current_clip != current_batch->clip) {
			current_clip = current_batch->clip;
			if (current_clip) {
				RD::draw_list_enable_scissor(draw_list, current_clip->final_clip_rect);
			}
			else {
				RD::draw_list_disable_scissor(draw_list);
			}
		}

		RendererRD::CanvasShaderData* shader_data = RendererRD::shader_default_version_data;
		RendererRD::CanvasMaterialData* material_data = current_batch->material_data;
		if (material_data) {
			if (material_data->shader_data->version.is_valid() &&
				material_data->shader_data->is_valid()) {
				shader_data = material_data->shader_data;
				RID uniform_set =
					RendererRD::TextureStorage::render_target_is_using_hdr(
						p_to_render_target.first)
						? material_data->uniform_set
						: material_data->uniform_set_srgb;
				if (uniform_set.is_valid() && RD::uniform_set_is_valid(uniform_set)) {
					RD::draw_list_bind_uniform_set(draw_list, uniform_set, MATERIAL_UNIFORM_SET);
					material_data->set_as_used();
				}
			}
		}

		_render_batch(draw_list, shader_data, fb_format, p_lights, current_batch, r_render_info);
	}

	RD::draw_list_end();

	RendererRD::state.current_batch_index = 0;
	RendererRD::state.canvas_instance_batches.clear();
}

void RendererCanvasRenderRD::_record_item_commands(const RCR::Item* p_item, RenderTarget p_render_target,
	const Transform2D& p_base_transform, RCR::Item*& r_current_clip, Light* p_lights,
	bool& r_batch_broken, bool& r_sdf_used, RendererRD::Batch*& r_current_batch)
{
	const RSE::CanvasItemTextureFilter texture_filter =
		p_item->texture_filter == RSE::CANVAS_ITEM_TEXTURE_FILTER_DEFAULT ? default_filter
																		  : p_item->texture_filter;
	const RSE::CanvasItemTextureRepeat texture_repeat =
		p_item->texture_repeat == RSE::CANVAS_ITEM_TEXTURE_REPEAT_DEFAULT ? default_repeat
																		  : p_item->texture_repeat;

	Transform2D base_transform = p_base_transform;

	RendererRD::InstanceData template_instance;
	memset(&template_instance, 0, sizeof(RendererRD::InstanceData));

	Transform2D draw_transform; // Used by transform command
	_update_transform_2d_to_mat2x3(base_transform, template_instance.world);

	Color base_color = p_item->final_modulate;
	bool use_linear_colors = p_render_target.second;
	template_instance.instance_uniforms_ofs =
		static_cast<uint32_t>(p_item->instance_allocated_shader_uniforms_offset);

	bool reclip = false;

	bool skipping = false;

	uint16_t light_count = 0;
	uint16_t shadow_mask = 0;

	{
		Light* light = p_lights;

		while (light) {
			if (light->render_index_cache >= 0 && p_item->light_mask & light->item_mask &&
				p_item->z_final >= light->z_min && p_item->z_final <= light->z_max &&
				p_item->global_rect_cache.intersects(light->rect_cache)) {
				uint32_t light_index = light->render_index_cache;
				// TODO: consider making lights a per-batch property and then baking light
				// operations in the shader for better performance.
				template_instance.lights[light_count >> 2] |= light_index
															  << ((light_count & 3) * 8);

				if (p_item->light_mask & light->item_shadow_mask) {
					shadow_mask |= 1 << light_count;
				}

				light_count++;

				if (light_count == MAX_LIGHTS_PER_ITEM - 1) {
					break;
				}
			}
			light = light->next_ptr;
		}

		template_instance.flags |= light_count << INSTANCE_FLAGS_LIGHT_COUNT_SHIFT;
		template_instance.flags |= shadow_mask << INSTANCE_FLAGS_SHADOW_MASKED_SHIFT;
	}

	bool use_lighting = (light_count > 0 || using_directional_lights);

	if (use_lighting != r_current_batch->use_lighting) {
		r_current_batch = _new_batch(r_batch_broken);
		r_current_batch->use_lighting = use_lighting;
	}

	const RCR::Item::Command* c = p_item->commands;
	while (c) {
		if (skipping && c->type != RCR::Item::Command::TYPE_ANIMATION_SLICE) {
			c = c->next;
			continue;
		}

		switch (c->type) {
		case RCR::Item::Command::TYPE_RECT: {
			const RCR::Item::CommandRect* rect = reinterpret_cast<const RCR::Item::CommandRect*>(c);

			// 1: If commands are different, start a new batch.
			if (r_current_batch->command_type != RCR::Item::Command::TYPE_RECT) {
				r_current_batch = _new_batch(r_batch_broken);
				r_current_batch->command_type = RCR::Item::Command::TYPE_RECT;
				r_current_batch->command = c;
				// default variant
				r_current_batch->shader_variant = RendererRD::SHADER_VARIANT_QUAD;
				r_current_batch->render_primitive = RDC::RENDER_PRIMITIVE_TRIANGLES;
				r_current_batch->flags = 0;
			}

			RSE::CanvasItemTextureRepeat rect_repeat = texture_repeat;
			if (bool(rect->flags & CANVAS_RECT_TILE)) {
				rect_repeat = RSE::CanvasItemTextureRepeat::CANVAS_ITEM_TEXTURE_REPEAT_ENABLED;
			}

			Color modulated = rect->modulate * base_color;
			if (use_linear_colors) {
				modulated = modulated.srgb_to_linear();
			}

			bool has_blend = bool(rect->flags & CANVAS_RECT_LCD);
			// Start a new batch if the blend mode has changed,
			// or blend mode is enabled and the modulation has changed.
			if (has_blend != r_current_batch->has_blend ||
				(has_blend && modulated != r_current_batch->modulate)) {
				r_current_batch = _new_batch(r_batch_broken);
				r_current_batch->has_blend = has_blend;
				r_current_batch->modulate = modulated;
				r_current_batch->shader_variant = RendererRD::SHADER_VARIANT_QUAD;
				r_current_batch->render_primitive = RDC::RENDER_PRIMITIVE_TRIANGLES;
			}

			bool has_msdf = bool(rect->flags & CANVAS_RECT_MSDF);
			RendererRD::TextureState tex_state(
				rect->texture, texture_filter, rect_repeat, has_msdf, use_linear_colors);
			RendererRD::TextureInfo* tex_info = texture_info_map.getptr(tex_state);
			if (!tex_info) {
				tex_info = &texture_info_map.insert(tex_state, RendererRD::TextureInfo())->value;
				_prepare_batch_texture_info(rect->texture, tex_state, tex_info);
			}

			if (has_msdf != r_current_batch->use_msdf ||
				rect->px_range != r_current_batch->msdf_pix_range ||
				rect->outline != r_current_batch->msdf_outline) {
				r_current_batch = _new_batch(r_batch_broken);
				r_current_batch->use_msdf = has_msdf;
				r_current_batch->msdf_pix_range = rect->px_range;
				r_current_batch->msdf_outline = rect->outline;
			}

			bool has_lcd = bool(rect->flags & CANVAS_RECT_LCD);
			if (has_lcd != r_current_batch->use_lcd) {
				r_current_batch = _new_batch(r_batch_broken);
				r_current_batch->use_lcd = has_lcd;
			}

			if (r_current_batch->tex_info != tex_info) {
				r_current_batch = _new_batch(r_batch_broken);
				r_current_batch->tex_info = tex_info;
			}

			RendererRD::InstanceData* instance_data = new_instance_data(*r_current_batch, template_instance);
			Rect2 src_rect;
			Rect2 dst_rect;

			if (rect->texture.is_valid()) {
				src_rect = (rect->flags & CANVAS_RECT_REGION)
							   ? Rect2(rect->source.position * tuple_get<5>(*tex_info),
									 rect->source.size * tuple_get<5>(*tex_info))
							   : Rect2(0, 0, 1, 1);
				dst_rect = Rect2(rect->rect.position, rect->rect.size);

				if (dst_rect.size.width < 0) {
					dst_rect.position.x += dst_rect.size.width;
					dst_rect.size.width *= -1;
				}
				if (dst_rect.size.height < 0) {
					dst_rect.position.y += dst_rect.size.height;
					dst_rect.size.height *= -1;
				}

				if (rect->flags & CANVAS_RECT_FLIP_H) {
					src_rect.size.x *= -1;
				}

				if (rect->flags & CANVAS_RECT_FLIP_V) {
					src_rect.size.y *= -1;
				}

				if (rect->flags & CANVAS_RECT_TRANSPOSE) {
					instance_data->flags |= INSTANCE_FLAGS_TRANSPOSE_RECT;
				}

				if (rect->flags & CANVAS_RECT_CLIP_UV) {
					instance_data->flags |= INSTANCE_FLAGS_CLIP_RECT_UV;
				}

			}
			else {
				dst_rect = Rect2(rect->rect.position, rect->rect.size);

				if (dst_rect.size.width < 0) {
					dst_rect.position.x += dst_rect.size.width;
					dst_rect.size.width *= -1;
				}
				if (dst_rect.size.height < 0) {
					dst_rect.position.y += dst_rect.size.height;
					dst_rect.size.height *= -1;
				}

				src_rect = Rect2(0, 0, 1, 1);
			}

			instance_data->modulation[0] = modulated.r;
			instance_data->modulation[1] = modulated.g;
			instance_data->modulation[2] = modulated.b;
			instance_data->modulation[3] = modulated.a;

			instance_data->src_rect[0] = src_rect.position.x;
			instance_data->src_rect[1] = src_rect.position.y;
			instance_data->src_rect[2] = src_rect.size.width;
			instance_data->src_rect[3] = src_rect.size.height;

			instance_data->dst_rect[0] = dst_rect.position.x;
			instance_data->dst_rect[1] = dst_rect.position.y;
			instance_data->dst_rect[2] = dst_rect.size.width;
			instance_data->dst_rect[3] = dst_rect.size.height;

			_add_to_batch(r_batch_broken, r_current_batch);
		} break;

		case RCR::Item::Command::TYPE_NINEPATCH: {
			const RCR::Item::CommandNinePatch* np = reinterpret_cast<const RCR::Item::CommandNinePatch*>(c);

			if (r_current_batch->command_type != RCR::Item::Command::TYPE_NINEPATCH) {
				r_current_batch = _new_batch(r_batch_broken);
				r_current_batch->command_type = RCR::Item::Command::TYPE_NINEPATCH;
				r_current_batch->command = c;
				r_current_batch->has_blend = false;
				r_current_batch->shader_variant = RendererRD::SHADER_VARIANT_NINEPATCH;
				r_current_batch->render_primitive = RDC::RENDER_PRIMITIVE_TRIANGLES;
				r_current_batch->flags = 0;
				r_current_batch->use_msdf = false;
				r_current_batch->use_lcd = false;
			}

			RendererRD::TextureState tex_state(
				np->texture, texture_filter, texture_repeat, false, use_linear_colors);
			RendererRD::TextureInfo* tex_info = texture_info_map.getptr(tex_state);
			if (!tex_info) {
				tex_info = &texture_info_map.insert(tex_state, RendererRD::TextureInfo())->value;
				_prepare_batch_texture_info(np->texture, tex_state, tex_info);
			}

			if (r_current_batch->tex_info != tex_info) {
				r_current_batch = _new_batch(r_batch_broken);
				r_current_batch->tex_info = tex_info;
			}

			RendererRD::InstanceData* instance_data = new_instance_data(*r_current_batch, template_instance);

			Rect2 src_rect;
			Rect2 dst_rect(
				np->rect.position.x, np->rect.position.y, np->rect.size.x, np->rect.size.y);

			if (np->texture.is_valid() && np->source != Rect2()) {
				src_rect = Rect2(np->source.position.x * tuple_get<5>(*tex_info).width,
					np->source.position.y * tuple_get<5>(*tex_info).height,
					np->source.size.x * tuple_get<5>(*tex_info).width,
					np->source.size.y * tuple_get<5>(*tex_info).height);
				instance_data->ninepatch_pixel_size[0] = 1.0 / np->source.size.width;
				instance_data->ninepatch_pixel_size[1] = 1.0 / np->source.size.height;
			}
			else {
				src_rect = Rect2(0, 0, 1, 1);
				// Set the default ninepatch pixel size to the full texture size.
				instance_data->ninepatch_pixel_size[0] = tuple_get<5>(*tex_info).width;
				instance_data->ninepatch_pixel_size[1] = tuple_get<5>(*tex_info).height;
			}

			Color modulated = np->color * base_color;
			if (use_linear_colors) {
				modulated = modulated.srgb_to_linear();
			}

			instance_data->modulation[0] = modulated.r;
			instance_data->modulation[1] = modulated.g;
			instance_data->modulation[2] = modulated.b;
			instance_data->modulation[3] = modulated.a;

			instance_data->src_rect[0] = src_rect.position.x;
			instance_data->src_rect[1] = src_rect.position.y;
			instance_data->src_rect[2] = src_rect.size.width;
			instance_data->src_rect[3] = src_rect.size.height;

			instance_data->dst_rect[0] = dst_rect.position.x;
			instance_data->dst_rect[1] = dst_rect.position.y;
			instance_data->dst_rect[2] = dst_rect.size.width;
			instance_data->dst_rect[3] = dst_rect.size.height;

			instance_data->flags |= int(np->axis_x) << INSTANCE_FLAGS_NINEPATCH_H_MODE_SHIFT;
			instance_data->flags |= int(np->axis_y) << INSTANCE_FLAGS_NINEPATCH_V_MODE_SHIFT;

			if (np->draw_center) {
				instance_data->flags |= INSTANCE_FLAGS_NINEPACH_DRAW_CENTER;
			}

			instance_data->ninepatch_margins[0] = np->margin[SIDE_LEFT];
			instance_data->ninepatch_margins[1] = np->margin[SIDE_TOP];
			instance_data->ninepatch_margins[2] = np->margin[SIDE_RIGHT];
			instance_data->ninepatch_margins[3] = np->margin[SIDE_BOTTOM];

			_add_to_batch(r_batch_broken, r_current_batch);
		} break;

		case RCR::Item::Command::TYPE_POLYGON: {
			const RCR::Item::CommandPolygon* polygon = reinterpret_cast<const RCR::Item::CommandPolygon*>(c);

			// Polygon's can't be batched, so always create a new batch
			r_current_batch = _new_batch(r_batch_broken);

			r_current_batch->command_type = RCR::Item::Command::TYPE_POLYGON;
			r_current_batch->has_blend = false;
			r_current_batch->command = c;
			r_current_batch->flags = 0;
			r_current_batch->use_msdf = false;
			r_current_batch->use_lcd = false;

			RendererRD::TextureState tex_state(
				polygon->texture, texture_filter, texture_repeat, false, use_linear_colors);
			RendererRD::TextureInfo* tex_info = texture_info_map.getptr(tex_state);
			if (!tex_info) {
				tex_info = &texture_info_map.insert(tex_state, RendererRD::TextureInfo())->value;
				_prepare_batch_texture_info(polygon->texture, tex_state, tex_info);
			}

			if (r_current_batch->tex_info != tex_info) {
				r_current_batch = _new_batch(r_batch_broken);
				r_current_batch->tex_info = tex_info;
			}

			// pipeline variant
			{
				ERR_CONTINUE(polygon->primitive < 0 || polygon->primitive >= RSE::PRIMITIVE_MAX);
				r_current_batch->shader_variant = polygon->primitive == RSE::PRIMITIVE_POINTS
													  ? RendererRD::SHADER_VARIANT_ATTRIBUTES_POINTS
													  : RendererRD::SHADER_VARIANT_ATTRIBUTES;
				r_current_batch->render_primitive =
					_primitive_type_to_render_primitive(polygon->primitive);
			}

			RendererRD::InstanceData* instance_data =
				new_instance_data(*r_current_batch, template_instance, true);

			Color color = base_color;
			if (use_linear_colors) {
				color = color.srgb_to_linear();
			}

			instance_data->modulation[0] = color.r;
			instance_data->modulation[1] = color.g;
			instance_data->modulation[2] = color.b;
			instance_data->modulation[3] = color.a;
		} break;

		case RCR::Item::Command::TYPE_PRIMITIVE: {
			const RCR::Item::CommandPrimitive* primitive = reinterpret_cast<const RCR::Item::CommandPrimitive*>(c);

			if (primitive->point_count != r_current_batch->primitive_points ||
				r_current_batch->command_type != RCR::Item::Command::TYPE_PRIMITIVE) {
				r_current_batch = _new_batch(r_batch_broken);
				r_current_batch->command_type = RCR::Item::Command::TYPE_PRIMITIVE;
				r_current_batch->has_blend = false;
				r_current_batch->command = c;
				r_current_batch->primitive_points = primitive->point_count;
				r_current_batch->flags = 0;

				ERR_CONTINUE(primitive->point_count == 0 || primitive->point_count > 4);

				switch (primitive->point_count) {
				case 1:
					r_current_batch->shader_variant = RendererRD::SHADER_VARIANT_PRIMITIVE_POINTS;
					r_current_batch->render_primitive = RDC::RENDER_PRIMITIVE_POINTS;
					break;
				case 2:
					r_current_batch->shader_variant = RendererRD::SHADER_VARIANT_PRIMITIVE;
					r_current_batch->render_primitive = RDC::RENDER_PRIMITIVE_LINES;
					break;
				case 3:
				case 4:
					r_current_batch->shader_variant = RendererRD::SHADER_VARIANT_PRIMITIVE;
					r_current_batch->render_primitive = RDC::RENDER_PRIMITIVE_TRIANGLES;
					break;
				default:
					// Unknown point count.
					break;
				}
			}

			RendererRD::TextureState tex_state(
				primitive->texture, texture_filter, texture_repeat, false, use_linear_colors);
			RendererRD::TextureInfo* tex_info = texture_info_map.getptr(tex_state);
			if (!tex_info) {
				tex_info = &texture_info_map.insert(tex_state, RendererRD::TextureInfo())->value;
				_prepare_batch_texture_info(primitive->texture, tex_state, tex_info);
			}

			if (r_current_batch->tex_info != tex_info) {
				r_current_batch = _new_batch(r_batch_broken);
				r_current_batch->tex_info = tex_info;
			}

			RendererRD::InstanceData* instance_data = new_instance_data(*r_current_batch, template_instance);

			for (uint32_t j = 0; j < MIN(3u, primitive->point_count); j++) {
				instance_data->points[j * 2 + 0] = primitive->points[j].x;
				instance_data->points[j * 2 + 1] = primitive->points[j].y;
				instance_data->uvs[j * 2 + 0] = primitive->uvs[j].x;
				instance_data->uvs[j * 2 + 1] = primitive->uvs[j].y;
				Color col = primitive->colors[j] * base_color;
				if (use_linear_colors) {
					col = col.srgb_to_linear();
				}
				instance_data->colors[j * 2 + 0] =
					(uint32_t(Math::make_half_float(col.g)) << 16) | Math::make_half_float(col.r);
				instance_data->colors[j * 2 + 1] =
					(uint32_t(Math::make_half_float(col.a)) << 16) | Math::make_half_float(col.b);
			}

			_add_to_batch(r_batch_broken, r_current_batch);

			if (primitive->point_count == 4) {
				instance_data = new_instance_data(*r_current_batch, template_instance);

				for (uint32_t j = 0; j < 3; j++) {
					int offset = j == 0 ? 0 : 1;
					// Second triangle in the quad. Uses vertices 0, 2, 3.
					instance_data->points[j * 2 + 0] = primitive->points[j + offset].x;
					instance_data->points[j * 2 + 1] = primitive->points[j + offset].y;
					instance_data->uvs[j * 2 + 0] = primitive->uvs[j + offset].x;
					instance_data->uvs[j * 2 + 1] = primitive->uvs[j + offset].y;
					Color col = primitive->colors[j + offset] * base_color;
					if (use_linear_colors) {
						col = col.srgb_to_linear();
					}
					instance_data->colors[j * 2 + 0] =
						(uint32_t(Math::make_half_float(col.g)) << 16) |
						Math::make_half_float(col.r);
					instance_data->colors[j * 2 + 1] =
						(uint32_t(Math::make_half_float(col.a)) << 16) |
						Math::make_half_float(col.b);
				}

				_add_to_batch(r_batch_broken, r_current_batch);
			}
		} break;

		case RCR::Item::Command::TYPE_MESH:
		case RCR::Item::Command::TYPE_MULTIMESH:
		case RCR::Item::Command::TYPE_PARTICLES: {
			// Mesh's can't be batched, so always create a new batch
			r_current_batch = _new_batch(r_batch_broken);
			r_current_batch->command = c;
			r_current_batch->command_type = c->type;
			r_current_batch->has_blend = false;
			r_current_batch->flags = 0;
			r_current_batch->use_msdf = false;
			r_current_batch->use_lcd = false;

			RendererRD::InstanceData* instance_data = nullptr;

			Color modulate(1, 1, 1, 1);
			if (c->type == RCR::Item::Command::TYPE_MESH) {
				const RCR::Item::CommandMesh* m = reinterpret_cast<const RCR::Item::CommandMesh*>(c);
				RendererRD::TextureState tex_state(
					m->texture, texture_filter, texture_repeat, false, use_linear_colors);
				RendererRD::TextureInfo* tex_info = texture_info_map.getptr(tex_state);
				if (!tex_info) {
					tex_info = &texture_info_map.insert(tex_state, RendererRD::TextureInfo())->value;
					_prepare_batch_texture_info(m->texture, tex_state, tex_info);
				}
				r_current_batch->tex_info = tex_info;
				instance_data = new_instance_data(*r_current_batch, template_instance, true);

				r_current_batch->mesh_instance_count = 1;
				_update_transform_2d_to_mat2x3(
					base_transform * draw_transform * m->transform, instance_data->world);
				modulate = m->modulate;
			}
			else if (c->type == RCR::Item::Command::TYPE_MULTIMESH) {
				const RCR::Item::CommandMultiMesh* mm = reinterpret_cast<const RCR::Item::CommandMultiMesh*>(c);
				RID multimesh = mm->multimesh;

				if (RendererRD::MeshStorage::multimesh_get_transform_format(multimesh) !=
					RSE::MULTIMESH_TRANSFORM_2D) {
					break;
				}

				r_current_batch->mesh_instance_count =
					RendererRD::MeshStorage::multimesh_get_instances_to_draw(multimesh);
				if (r_current_batch->mesh_instance_count == 0) {
					break;
				}

				RendererRD::TextureState tex_state(
					mm->texture, texture_filter, texture_repeat, false, use_linear_colors);
				RendererRD::TextureInfo* tex_info = texture_info_map.getptr(tex_state);
				if (!tex_info) {
					tex_info = &texture_info_map.insert(tex_state, RendererRD::TextureInfo())->value;
					_prepare_batch_texture_info(mm->texture, tex_state, tex_info);
				}
				r_current_batch->tex_info = tex_info;
				instance_data = new_instance_data(*r_current_batch, template_instance, true);

				r_current_batch->flags |= 1; // multimesh, trails disabled

				if (RendererRD::MeshStorage::multimesh_uses_colors(mm->multimesh)) {
					r_current_batch->flags |= BATCH_FLAGS_INSTANCING_HAS_COLORS;
				}
				if (RendererRD::MeshStorage::multimesh_uses_custom_data(mm->multimesh)) {
					r_current_batch->flags |= BATCH_FLAGS_INSTANCING_HAS_CUSTOM_DATA;
				}
			}
			else if (c->type == RCR::Item::Command::TYPE_PARTICLES) {
				const RCR::Item::CommandParticles* pt = reinterpret_cast<const RCR::Item::CommandParticles*>(c);
				RendererRD::TextureState tex_state(
					pt->texture, texture_filter, texture_repeat, false, use_linear_colors);
				RendererRD::TextureInfo* tex_info = texture_info_map.getptr(tex_state);
				if (!tex_info) {
					tex_info = &texture_info_map.insert(tex_state, RendererRD::TextureInfo())->value;
					_prepare_batch_texture_info(pt->texture, tex_state, tex_info);
				}
				r_current_batch->tex_info = tex_info;
				instance_data = new_instance_data(*r_current_batch, template_instance, true);

				uint32_t divisor = 1;
				r_current_batch->mesh_instance_count =
					RendererRD::ParticlesStorage::particles_get_amount(pt->particles, divisor);
				r_current_batch->flags |= (divisor & BATCH_FLAGS_INSTANCING_MASK);
				r_current_batch->mesh_instance_count /= divisor;

				RID particles = pt->particles;

				r_current_batch->flags |= BATCH_FLAGS_INSTANCING_HAS_COLORS;
				r_current_batch->flags |= BATCH_FLAGS_INSTANCING_HAS_CUSTOM_DATA;

				if (RendererRD::ParticlesStorage::particles_has_collision(particles) &&
					RendererRD::TextureStorage::render_target_is_sdf_enabled(
						p_render_target.first)) {
					// Pass collision information.
					Transform2D xform = p_item->final_transform;

					RID sdf_texture = RendererRD::TextureStorage::render_target_get_sdf_texture(
						p_render_target.first);

					Rect2 to_screen;
					{
						Rect2 sdf_rect = RendererRD::TextureStorage::render_target_get_sdf_rect(
							p_render_target.first);

						to_screen.size =
							Vector2(1.0 / sdf_rect.size.width, 1.0 / sdf_rect.size.height);
						to_screen.position = -sdf_rect.position * to_screen.size;
					}

					RendererRD::ParticlesStorage::particles_set_canvas_sdf_collision(
						pt->particles, true, xform, to_screen, sdf_texture);
				}
				else {
					RendererRD::ParticlesStorage::particles_set_canvas_sdf_collision(
						pt->particles, false, Transform2D(), Rect2(), RID());
				}
				r_sdf_used |= RendererRD::ParticlesStorage::particles_has_collision(particles);
			}

			Color modulated = modulate * base_color;
			if (use_linear_colors) {
				modulated = modulated.srgb_to_linear();
			}

			instance_data->modulation[0] = modulated.r;
			instance_data->modulation[1] = modulated.g;
			instance_data->modulation[2] = modulated.b;
			instance_data->modulation[3] = modulated.a;
		} break;

		case RCR::Item::Command::TYPE_TRANSFORM: {
			const RCR::Item::CommandTransform* transform = reinterpret_cast<const RCR::Item::CommandTransform*>(c);
			draw_transform = transform->xform;
			_update_transform_2d_to_mat2x3(
				base_transform * transform->xform, template_instance.world);
		} break;

		case RCR::Item::Command::TYPE_CLIP_IGNORE: {
			const RCR::Item::CommandClipIgnore* ci = reinterpret_cast<const RCR::Item::CommandClipIgnore*>(c);
			if (r_current_clip) {
				if (ci->ignore != reclip) {
					r_current_batch = _new_batch(r_batch_broken);
					if (ci->ignore) {
						r_current_batch->clip = nullptr;
						reclip = true;
					}
					else {
						r_current_batch->clip = r_current_clip;
						reclip = false;
					}
				}
			}
		} break;

		case RCR::Item::Command::TYPE_ANIMATION_SLICE: {
			const RCR::Item::CommandAnimationSlice* as =
				reinterpret_cast<const RCR::Item::CommandAnimationSlice*>(c);
			double current_time = RendererCompositor::get_total_time();
			double local_time = Math::fposmod(current_time - as->offset, as->animation_length);
			skipping = !(local_time >= as->slice_begin && local_time < as->slice_end);

			Renderer::redraw_request(); // animation visible means redraw request
		} break;
		}

		c = c->next;
		r_batch_broken = false;
	}

#ifdef DEBUG_ENABLED
	if (debug_redraw && p_item->debug_redraw_time > 0.0) {
		Color dc = debug_redraw_color;
		dc.a *= p_item->debug_redraw_time / debug_redraw_time;

		// 1: If commands are different, start a new batch.
		if (r_current_batch->command_type != RCR::Item::Command::TYPE_RECT) {
			r_current_batch = _new_batch(r_batch_broken);
			r_current_batch->command_type = RCR::Item::Command::TYPE_RECT;
			// it is ok to be null for a TYPE_RECT
			r_current_batch->command = nullptr;
			// default variant
			r_current_batch->shader_variant = RendererRD::SHADER_VARIANT_QUAD;
			r_current_batch->render_primitive = RDC::RENDER_PRIMITIVE_TRIANGLES;
			r_current_batch->flags = 0;
		}

		// 2: If the current batch has lighting, start a new batch.
		if (r_current_batch->use_lighting) {
			r_current_batch = _new_batch(r_batch_broken);
			r_current_batch->use_lighting = false;
		}

		// 3: If the current batch has blend, start a new batch.
		if (r_current_batch->has_blend) {
			r_current_batch = _new_batch(r_batch_broken);
			r_current_batch->has_blend = false;
		}

		RendererRD::TextureState tex_state(
			default_canvas_texture, texture_filter, texture_repeat, false, use_linear_colors);
		RendererRD::TextureInfo* tex_info = texture_info_map.getptr(tex_state);
		if (!tex_info) {
			tex_info = &texture_info_map.insert(tex_state, RendererRD::TextureInfo())->value;
			_prepare_batch_texture_info(default_canvas_texture, tex_state, tex_info);
		}

		if (r_current_batch->tex_info != tex_info) {
			r_current_batch = _new_batch(r_batch_broken);
			r_current_batch->tex_info = tex_info;
		}

		_update_transform_2d_to_mat2x3(base_transform, template_instance.world);
		RendererRD::InstanceData* instance_data = new_instance_data(*r_current_batch, template_instance);

		Rect2 src_rect;
		Rect2 dst_rect;

		dst_rect = p_item->rect;
		if (dst_rect.size.width < 0) {
			dst_rect.position.x += dst_rect.size.width;
			dst_rect.size.width *= -1;
		}
		if (dst_rect.size.height < 0) {
			dst_rect.position.y += dst_rect.size.height;
			dst_rect.size.height *= -1;
		}

		src_rect = Rect2(0, 0, 1, 1);

		instance_data->modulation[0] = dc.r;
		instance_data->modulation[1] = dc.g;
		instance_data->modulation[2] = dc.b;
		instance_data->modulation[3] = dc.a;

		instance_data->src_rect[0] = src_rect.position.x;
		instance_data->src_rect[1] = src_rect.position.y;
		instance_data->src_rect[2] = src_rect.size.width;
		instance_data->src_rect[3] = src_rect.size.height;

		instance_data->dst_rect[0] = dst_rect.position.x;
		instance_data->dst_rect[1] = dst_rect.position.y;
		instance_data->dst_rect[2] = dst_rect.size.width;
		instance_data->dst_rect[3] = dst_rect.size.height;

		_add_to_batch(r_batch_broken, r_current_batch);

		p_item->debug_redraw_time -= RendererCompositor::get_frame_delta_time();

		Renderer::redraw_request();

		r_batch_broken = false;
	}
#endif

	if (r_current_clip && reclip) {
		// will make it re-enable clipping if needed afterwards
		r_current_clip = nullptr;
	}
}

void RendererCanvasRenderRD::_before_evict(RendererCanvasRenderRD::RIDSetKey& p_key, RID& p_rid)
{
	RD::uniform_set_set_invalidation_callback(p_rid, nullptr, nullptr);
	RD::free_rid(p_rid);
}

void RendererCanvasRenderRD::_uniform_set_invalidation_callback(void* p_userdata)
{
	const RIDSetKey* key = static_cast<RIDSetKey*>(p_userdata);
	rid_set_to_uniform_set.erase(*key);
}

void RendererCanvasRenderRD::_canvas_texture_invalidation_callback(bool p_deleted, void* p_userdata)
{
	KeyValue<RID, TightLocalVector<RID>>* kv =
		static_cast<KeyValue<RID, TightLocalVector<RID>>*>(p_userdata);
	for (RID rid : kv->value) {
		// The invalidation callback will also take care of clearing rid_set_to_uniform_set cache.
		RD::free_rid(rid);
	}
	kv->value.clear();
	if (p_deleted) {
		canvas_texture_to_uniform_set.erase(kv->key);
	}
}

void RendererCanvasRenderRD::_render_batch(RD::DrawListID p_draw_list,
	RendererRD::CanvasShaderData* p_shader_data, RenderingDevice::FramebufferFormatID p_framebuffer_format,
	Light* p_lights, const RendererRD::Batch* p_batch, RenderingServerTypes::RenderInfo* r_render_info)
{
	{
		RIDSetKey key(tuple_get<0>(*p_batch->tex_info));

		const RID* uniform_set = rid_set_to_uniform_set.getptr(key);
		if (uniform_set == nullptr) {
			RD::Uniform* uniform_ptrw = RendererRD::state.batch_texture_uniforms.ptrw();
			uniform_ptrw[0] = RD::Uniform(RDC::UNIFORM_TYPE_TEXTURE, 0, tuple_get<1>(*p_batch->tex_info));
			uniform_ptrw[1] = RD::Uniform(RDC::UNIFORM_TYPE_TEXTURE, 1, tuple_get<2>(*p_batch->tex_info));
			uniform_ptrw[2] =
				RD::Uniform(RDC::UNIFORM_TYPE_TEXTURE, 2, tuple_get<3>(*p_batch->tex_info));
			uniform_ptrw[3] = RD::Uniform(RDC::UNIFORM_TYPE_SAMPLER, 3, tuple_get<4>(*p_batch->tex_info));

			RID rid = RD::uniform_set_create(
				RendererRD::state.batch_texture_uniforms, RendererRD::shader_default_version_rd_shader, BATCH_UNIFORM_SET);
			ERR_FAIL_COND_MSG(rid.is_null(), "Failed to create uniform set for batch.");

			const RIDCache::Pair* iter = rid_set_to_uniform_set.insert(key, rid);
			uniform_set = &iter->second;
			RD::uniform_set_set_invalidation_callback(
				rid, RendererCanvasRenderRD::_uniform_set_invalidation_callback, (void*)&iter->first);

			// If this is a CanvasTexture, it must be tracked so that any changes to the diffuse,
			// normal, or specular channels invalidate all associated uniform sets.
			if (RendererRD::TextureStorage::owns_canvas_texture(tuple_get<0>(*p_batch->tex_info).texture)) {
				KeyValue<RID, TightLocalVector<RID>>* kv = nullptr;
				if (HashMap<RID, TightLocalVector<RID>>::Iterator i =
						canvas_texture_to_uniform_set.find(tuple_get<0>(*p_batch->tex_info).texture);
					i == canvas_texture_to_uniform_set.end()) {
					kv = &*canvas_texture_to_uniform_set.insert(
						tuple_get<0>(*p_batch->tex_info).texture, {*uniform_set});
				}
				else {
					i->value.push_back(rid);
					kv = &*i;
				}
				RendererRD::TextureStorage::canvas_texture_set_invalidation_callback(
					tuple_get<0>(*p_batch->tex_info).texture,
					RendererCanvasRenderRD::_canvas_texture_invalidation_callback, kv);
			}
		}

		if (RendererRD::state.current_batch_uniform_set != *uniform_set) {
			RendererRD::state.current_batch_uniform_set = *uniform_set;
			RD::draw_list_bind_uniform_set(p_draw_list, *uniform_set, BATCH_UNIFORM_SET);
		}
	}

	RID pipeline;
	RendererRD::PipelineKey pipeline_key;
	pipeline_key.framebuffer_format_id = p_framebuffer_format;
	pipeline_key.variant = p_batch->shader_variant;
	pipeline_key.render_primitive = p_batch->render_primitive;
	pipeline_key.shader_specialization = (p_batch->use_lighting ? 1u : 0u) | (p_batch->use_msdf ? 2u : 0u) | (p_batch->use_lcd ? 4u : 0u);
	pipeline_key.lcd_blend = p_batch->has_blend;

	switch (p_batch->command_type) {
	case RCR::Item::Command::TYPE_RECT:
	case RCR::Item::Command::TYPE_NINEPATCH: {
		RendererRD::PushConstant push_constant = p_batch->push_constant();

		pipeline_key.vertex_format_id = RendererRD::shader_quad_vertex_format_id;
		pipeline =
			_get_pipeline_specialization_or_ubershader(p_shader_data, pipeline_key, push_constant);
		RD::draw_list_bind_render_pipeline(p_draw_list, pipeline);
		if (p_batch->has_blend) {
			RD::draw_list_set_blend_constants(p_draw_list, p_batch->modulate);
		}

		RD::draw_list_set_push_constant(p_draw_list, &push_constant, sizeof(push_constant));
		FixedVector<RID, 1> vb = {p_batch->instance_buffer};
		FixedVector<uint64_t, 1> vo = {
			uint64_t(p_batch->start) * sizeof(RendererRD::InstanceData)};
		RD::draw_list_bind_vertex_buffers_format(
			p_draw_list, RendererRD::shader_quad_vertex_format_id, 1, vb, vo);
		RD::draw_list_bind_index_array(p_draw_list, RendererRD::shader_quad_index_array);
		RD::draw_list_draw(p_draw_list, true, p_batch->instance_count);

		if (r_render_info) {
			(*r_render_info)[RSE::VIEWPORT_RENDER_INFO_TYPE_CANVAS]
							   [RSE::VIEWPORT_RENDER_INFO_OBJECTS_IN_FRAME] +=
				p_batch->instance_count;
			(*r_render_info)[RSE::VIEWPORT_RENDER_INFO_TYPE_CANVAS]
							   [RSE::VIEWPORT_RENDER_INFO_PRIMITIVES_IN_FRAME] +=
				2 * p_batch->instance_count;
			(*r_render_info)[RSE::VIEWPORT_RENDER_INFO_TYPE_CANVAS]
							   [RSE::VIEWPORT_RENDER_INFO_DRAW_CALLS_IN_FRAME]++;
		}
	} break;

	case RCR::Item::Command::TYPE_POLYGON: {
		ERR_FAIL_NULL(p_batch->command);
		RendererRD::PushConstantAttributes push_constant = p_batch->push_constant_attributes();

		const RCR::Item::CommandPolygon* polygon =
			reinterpret_cast<const RCR::Item::CommandPolygon*>(p_batch->command);

		RendererRD::PolygonBuffers* pb = RendererRD::polygon_buffers.first.getptr(polygon->polygon_id);
		ERR_FAIL_NULL(pb);

		pipeline_key.vertex_format_id = tuple_get<0>(*pb);
		pipeline =
			_get_pipeline_specialization_or_ubershader(p_shader_data, pipeline_key, push_constant);
		RD::draw_list_bind_render_pipeline(p_draw_list, pipeline);

		RD::draw_list_set_push_constant(p_draw_list, &push_constant, sizeof(push_constant));
		RD::draw_list_bind_vertex_array(p_draw_list, tuple_get<2>(*pb));
		if (tuple_get<4>(*pb).is_valid()) {
			RD::draw_list_bind_index_array(p_draw_list, tuple_get<4>(*pb));
		}

		RD::draw_list_draw(p_draw_list, tuple_get<4>(*pb).is_valid());
		if (r_render_info) {
			(*r_render_info)[RSE::VIEWPORT_RENDER_INFO_TYPE_CANVAS]
							   [RSE::VIEWPORT_RENDER_INFO_OBJECTS_IN_FRAME]++;
			(*r_render_info)[RSE::VIEWPORT_RENDER_INFO_TYPE_CANVAS]
							   [RSE::VIEWPORT_RENDER_INFO_PRIMITIVES_IN_FRAME] +=
				_indices_to_primitives(polygon->primitive, tuple_get<5>(*pb));
			(*r_render_info)[RSE::VIEWPORT_RENDER_INFO_TYPE_CANVAS]
							   [RSE::VIEWPORT_RENDER_INFO_DRAW_CALLS_IN_FRAME]++;
		}
	} break;

	case RCR::Item::Command::TYPE_PRIMITIVE: {
		ERR_FAIL_NULL(p_batch->command);

		const RCR::Item::CommandPrimitive* primitive =
			reinterpret_cast<const RCR::Item::CommandPrimitive*>(p_batch->command);

		RendererRD::PushConstant push_constant = p_batch->push_constant();
		pipeline_key.vertex_format_id = RendererRD::shader_primitive_vertex_format_id;
		pipeline =
			_get_pipeline_specialization_or_ubershader(p_shader_data, pipeline_key, push_constant);
		RD::draw_list_bind_render_pipeline(p_draw_list, pipeline);

		RD::draw_list_set_push_constant(p_draw_list, &push_constant, sizeof(push_constant));
		FixedVector<RID, 1> vb = {p_batch->instance_buffer};
		FixedVector<uint64_t, 1> vo = {
			uint64_t(p_batch->start) * sizeof(RendererRD::InstanceData)};
		RD::draw_list_bind_vertex_buffers_format(
			p_draw_list, RendererRD::shader_primitive_vertex_format_id, 1, vb, vo);
		RD::draw_list_bind_index_array(
			p_draw_list, primitive_arrays_index_array[MIN(3u, primitive->point_count) - 1]);
		uint32_t instance_count = p_batch->instance_count;
		RD::draw_list_draw(p_draw_list, true, instance_count);

		if (r_render_info) {
			const RSE::PrimitiveType rs_primitive[5] = {RSE::PRIMITIVE_POINTS,
				RSE::PRIMITIVE_POINTS, RSE::PRIMITIVE_LINES, RSE::PRIMITIVE_TRIANGLES,
				RSE::PRIMITIVE_TRIANGLES};
			(*r_render_info)[RSE::VIEWPORT_RENDER_INFO_TYPE_CANVAS]
							   [RSE::VIEWPORT_RENDER_INFO_OBJECTS_IN_FRAME] += instance_count;
			(*r_render_info)[RSE::VIEWPORT_RENDER_INFO_TYPE_CANVAS]
							   [RSE::VIEWPORT_RENDER_INFO_PRIMITIVES_IN_FRAME] +=
				_indices_to_primitives(
					rs_primitive[p_batch->primitive_points], p_batch->primitive_points) *
				instance_count;
			(*r_render_info)[RSE::VIEWPORT_RENDER_INFO_TYPE_CANVAS]
							   [RSE::VIEWPORT_RENDER_INFO_DRAW_CALLS_IN_FRAME]++;
		}
	} break;

	case RCR::Item::Command::TYPE_MESH:
	case RCR::Item::Command::TYPE_MULTIMESH:
	case RCR::Item::Command::TYPE_PARTICLES: {
		ERR_FAIL_NULL(p_batch->command);

		RendererRD::PushConstantAttributes push_constant = p_batch->push_constant_attributes();

		RID mesh;
		RID mesh_instance;

		if (p_batch->command_type == RCR::Item::Command::TYPE_MESH) {
			const RCR::Item::CommandMesh* m = reinterpret_cast<const RCR::Item::CommandMesh*>(p_batch->command);
			mesh = m->mesh;
			mesh_instance = m->mesh_instance;
		}
		else if (p_batch->command_type == RCR::Item::Command::TYPE_MULTIMESH) {
			const RCR::Item::CommandMultiMesh* mm =
				reinterpret_cast<const RCR::Item::CommandMultiMesh*>(p_batch->command);
			RID multimesh = mm->multimesh;
			mesh = RendererRD::MeshStorage::_multimesh_get_mesh(multimesh);

			RID uniform_set = RendererRD::MeshStorage::multimesh_get_2d_uniform_set(
				multimesh, RendererRD::shader_default_version_rd_shader, TRANSFORMS_UNIFORM_SET);
			RD::draw_list_bind_uniform_set(p_draw_list, uniform_set, TRANSFORMS_UNIFORM_SET);
		}
		else if (p_batch->command_type == RCR::Item::Command::TYPE_PARTICLES) {
			const RCR::Item::CommandParticles* pt =
				reinterpret_cast<const RCR::Item::CommandParticles*>(p_batch->command);
			RID particles = pt->particles;
			mesh = RendererRD::ParticlesStorage::particles_get_draw_pass_mesh(particles, 0);

			ERR_BREAK(RendererRD::ParticlesStorage::particles_get_mode(particles) != RSE::PARTICLES_MODE_2D);
			RendererRD::ParticlesStorage::particles_request_process(particles);

			if (RendererRD::ParticlesStorage::particles_is_inactive(particles)) {
				break;
			}

			Renderer::redraw_request(); // Active particles means redraw request.

			int dpc = RendererRD::ParticlesStorage::particles_get_draw_passes(particles);
			if (dpc == 0) {
				break; // Nothing to draw.
			}

			RID uniform_set = RendererRD::ParticlesStorage::particles_get_instance_buffer_uniform_set(
				pt->particles, RendererRD::shader_default_version_rd_shader, TRANSFORMS_UNIFORM_SET);
			RD::draw_list_bind_uniform_set(p_draw_list, uniform_set, TRANSFORMS_UNIFORM_SET);
		}

		if (mesh.is_null()) {
			break;
		}

		uint32_t surf_count = RendererRD::MeshStorage::mesh_get_surface_count(mesh);

		for (uint32_t j = 0; j < surf_count; j++) {
			void* surface = RendererRD::MeshStorage::mesh_get_surface(mesh, j);

			RSE::PrimitiveType primitive =
				RendererRD::MeshStorage::mesh_surface_get_primitive(surface);
			ERR_CONTINUE(primitive < 0 || primitive >= RSE::PRIMITIVE_MAX);

			RID vertex_array;
			pipeline_key.variant = primitive == RSE::PRIMITIVE_POINTS
									   ? RendererRD::SHADER_VARIANT_ATTRIBUTES_POINTS
									   : RendererRD::SHADER_VARIANT_ATTRIBUTES;
			pipeline_key.render_primitive = _primitive_type_to_render_primitive(primitive);
			pipeline_key.vertex_format_id = RD::INVALID_FORMAT_ID;

			pipeline = _get_pipeline_specialization_or_ubershader(p_shader_data, pipeline_key,
				push_constant, mesh_instance, surface, j, &vertex_array);
			RD::draw_list_bind_render_pipeline(p_draw_list, pipeline);

			RD::draw_list_set_push_constant(p_draw_list, &push_constant, sizeof(push_constant));

			RID index_array = RendererRD::MeshStorage::mesh_surface_get_index_array(surface, 0);

			if (index_array.is_valid()) {
				RD::draw_list_bind_index_array(p_draw_list, index_array);
			}

			RD::draw_list_bind_vertex_array(p_draw_list, vertex_array);
			RD::draw_list_draw(p_draw_list, index_array.is_valid(), p_batch->mesh_instance_count);

			if (r_render_info) {
				(*r_render_info)[RSE::VIEWPORT_RENDER_INFO_TYPE_CANVAS]
								   [RSE::VIEWPORT_RENDER_INFO_OBJECTS_IN_FRAME]++;
				(*r_render_info)[RSE::VIEWPORT_RENDER_INFO_TYPE_CANVAS]
								   [RSE::VIEWPORT_RENDER_INFO_PRIMITIVES_IN_FRAME] +=
					_indices_to_primitives(primitive,
						RendererRD::MeshStorage::mesh_surface_get_vertices_drawn_count(surface)) *
					p_batch->mesh_instance_count;
				(*r_render_info)[RSE::VIEWPORT_RENDER_INFO_TYPE_CANVAS]
								   [RSE::VIEWPORT_RENDER_INFO_DRAW_CALLS_IN_FRAME]++;
			}
		}
	} break;
	case RCR::Item::Command::TYPE_TRANSFORM:
	case RCR::Item::Command::TYPE_CLIP_IGNORE:
	case RCR::Item::Command::TYPE_ANIMATION_SLICE: {
		// Can ignore these as they only impact batch creation.
	} break;
	}
}

RendererRD::InstanceData* RendererCanvasRenderRD::new_instance_data(
	RendererRD::Batch& p_current_batch, const RendererRD::InstanceData& template_instance, bool p_use_push_data)
{
	RendererRD::InstanceData* instance_data = nullptr;

	if (unlikely(p_use_push_data)) {
		instance_data = &p_current_batch.push_data;
		// instance_count must be > 0 to indicate the batch has been used when calling _new_batch,
		// so we set a flag.
		p_current_batch.instance_count = PUSH_DATA_INSTANCE_COUNT;
	}
	else {
		// Return the intermediary instance data to prevent the caller from accidentally reading
		// write-combined memory pages, which has huge performance implications.
		instance_data = &RendererRD::state.intermediary_instance_data;
	}

	memcpy(instance_data, &template_instance, sizeof(RendererRD::InstanceData));
	return instance_data;
}

RendererRD::Batch* RendererCanvasRenderRD::_new_batch(bool& r_batch_broken)
{
	if (RendererRD::state.canvas_instance_batches.is_empty()) {
		RendererRD::Batch new_batch;
		// First try to reuse previous instance buffer if possible.
		if (RendererRD::state.prev_instance_data &&
			RendererRD::state.prev_instance_data_index < RendererRD::state.max_instances_per_buffer) {
			bool must_remap = RendererRD::state.instance_buffers.prepare_for_map(true);
			// must_remap will be false if we're preparing to map the buffer for the same frame and
			// can reuse the existing UMA buffer.
			if (!must_remap) {
				RendererRD::state.instance_data = RendererRD::state.prev_instance_data;
				RendererRD::state.instance_data_index = RendererRD::state.prev_instance_data_index;
			}
			RendererRD::state.prev_instance_data = nullptr;
			RendererRD::state.prev_instance_data_index = 0;
		}
		// This will still be a valid point when multiple calls to _render_batch_items
		// are made in the same draw call.
		if (RendererRD::state.instance_data == nullptr) {
			// If there is no existing instance buffer, we must allocate a new one.
			_allocate_instance_buffer();
		}
		else {
			// Otherwise, just use the existing one from where it last left off.
			new_batch.start = RendererRD::state.instance_data_index;
		}
		new_batch.instance_buffer = RendererRD::state.instance_buffers._get(0);
		RendererRD::state.canvas_instance_batches.push_back(new_batch);
		return RendererRD::state.canvas_instance_batches.ptr();
	}

	if (r_batch_broken ||
		RendererRD::state.canvas_instance_batches[RendererRD::state.current_batch_index].instance_count == 0) {
		return &RendererRD::state.canvas_instance_batches[RendererRD::state.current_batch_index];
	}

	r_batch_broken = true;

	// Copy the properties of the current batch, we will manually update the things that changed.
	RendererRD::Batch new_batch = RendererRD::state.canvas_instance_batches[RendererRD::state.current_batch_index];
	new_batch.instance_count = 0;
	new_batch.start = RendererRD::state.instance_data_index;
	memset(&new_batch.push_data, 0, sizeof(new_batch.push_data));
	RendererRD::state.current_batch_index++;
	RendererRD::state.canvas_instance_batches.push_back(new_batch);
	return &RendererRD::state.canvas_instance_batches[RendererRD::state.current_batch_index];
}

void RendererCanvasRenderRD::_add_to_batch(bool& r_batch_broken, RendererRD::Batch*& r_current_batch)
{
	DEV_ASSERT(r_current_batch->command_type == RCR::Item::Command::TYPE_RECT ||
			   r_current_batch->command_type == RCR::Item::Command::TYPE_NINEPATCH ||
			   r_current_batch->command_type == RCR::Item::Command::TYPE_PRIMITIVE);
	r_current_batch->instance_count++;
	memcpy(&RendererRD::state.instance_data[RendererRD::state.instance_data_index], &RendererRD::state.intermediary_instance_data,
		sizeof(RendererRD::InstanceData));
	RendererRD::state.instance_data_index++;
	if (RendererRD::state.instance_data_index >= RendererRD::state.max_instances_per_buffer) {
		RD::buffer_flush(r_current_batch->instance_buffer);
		RendererRD::state.instance_data = nullptr;
		_allocate_instance_buffer();
		RendererRD::state.instance_data_index = 0;
		r_batch_broken = false; // Force a new batch to be created
		r_current_batch = _new_batch(r_batch_broken);
		r_current_batch->instance_buffer = RendererRD::state.instance_buffers._get(0);
	}
}

void RendererCanvasRenderRD::_allocate_instance_buffer()
{
	RendererRD::state.instance_buffers.prepare_for_upload();
	RendererRD::state.instance_data =
		reinterpret_cast<RendererRD::InstanceData*>(RendererRD::state.instance_buffers.map_raw_for_upload(0));
}

void RendererCanvasRenderRD::_prepare_batch_texture_info(
	RID p_texture, RendererRD::TextureState& p_state, RendererRD::TextureInfo* p_info)
{
	if (p_texture.is_null()) {
		p_texture = default_canvas_texture;
	}

	RendererRD::TextureStorage::CanvasTextureInfo info =
		RendererRD::TextureStorage::canvas_texture_get_info(p_texture, p_state.texture_filter(),
			p_state.texture_repeat(), p_state.linear_colors(), p_state.texture_is_data());
	// something odd happened
	if (tuple_get<0>(info).is_null()) {
		_prepare_batch_texture_info(default_canvas_texture, p_state, p_info);
		return;
	}

	tuple_get<0>(*p_info) = p_state;
	tuple_get<1>(*p_info) = tuple_get<0>(info);
	tuple_get<2>(*p_info) = tuple_get<1>(info);
	tuple_get<3>(*p_info) = tuple_get<2>(info);
	tuple_get<4>(*p_info) = tuple_get<3>(info);

	// cache values to be copied to instance data
	if (tuple_get<5>(info).a < 0.999) {
		tuple_get<7>(*p_info) |= BATCH_FLAGS_DEFAULT_SPECULAR_MAP_USED;
	}

	if (tuple_get<7>(info)) {
		tuple_get<7>(*p_info) |= BATCH_FLAGS_DEFAULT_NORMAL_MAP_USED;
	}

	uint8_t a = uint8_t(CLAMP(tuple_get<5>(info).a * 255.0, 0.0, 255.0));
	uint8_t b = uint8_t(CLAMP(tuple_get<5>(info).b * 255.0, 0.0, 255.0));
	uint8_t g = uint8_t(CLAMP(tuple_get<5>(info).g * 255.0, 0.0, 255.0));
	uint8_t r = uint8_t(CLAMP(tuple_get<5>(info).r * 255.0, 0.0, 255.0));
	tuple_get<6>(*p_info) =
		uint32_t(a) << 24 | uint32_t(b) << 16 | uint32_t(g) << 8 | uint32_t(r);

	tuple_get<5>(*p_info) = Vector2(1.0 / float(tuple_get<4>(info).width), 1.0 / float(tuple_get<4>(info).height));
}

void RendererCanvasRenderRD::initialize()
{
	// preallocate slots for uniform set 3
	RendererRD::state.batch_texture_uniforms.resize(4);

	{ // shader variants
		String global_defines;
		global_defines += "#define MAX_LIGHTS " + itos(MAX_LIGHTS_PER_RENDER) + "\n";
		global_defines += "\n#define SAMPLERS_BINDING_FIRST_INDEX " +
						  itos(SAMPLERS_BINDING_FIRST_INDEX) + "\n";

		RendererRD::state.light_uniforms =
			memnew_arr(RendererRD::LightUniform, MAX_LIGHTS_PER_RENDER);
		Vector<String> variants;
		const uint32_t ubershader_iterations = 1;
		for (uint32_t ubershader = 0; ubershader < ubershader_iterations; ubershader++) {
			const String base_define = ubershader ? "\n#define UBERSHADER\n" : "";
			variants.push_back(base_define + ""); // SHADER_VARIANT_QUAD
			variants.push_back(base_define + "#define USE_NINEPATCH\n"); // SHADER_VARIANT_NINEPATCH
			variants.push_back(base_define + "#define USE_PRIMITIVE\n"); // SHADER_VARIANT_PRIMITIVE
			variants.push_back(base_define +
							   "#define USE_PRIMITIVE\n#define USE_POINT_SIZE\n"); // PRIMITIVE_POINTS
			variants.push_back(
				base_define + "#define USE_ATTRIBUTES\n"); // SHADER_VARIANT_ATTRIBUTES
			variants.push_back(base_define +
							   "#define USE_ATTRIBUTES\n#define USE_POINT_SIZE\n"); // ATTRIBUTES_POINTS
		}

		RendererRD::shader_canvas_shader.initialize(variants, global_defines, {}, {});

		RendererRD::shader_default_version_data = memnew(RendererRD::CanvasShaderData);
		RendererRD::shader_default_version_data->version =
			RendererRD::shader_canvas_shader.version_create();
		RendererRD::shader_default_version_data->blend_mode =
			RendererRD::MaterialStorage::ShaderData::BLEND_MODE_MIX;
		RendererRD::shader_default_version_rd_shader =
			RendererRD::shader_default_version_data->get_shader(
				RendererRD::SHADER_VARIANT_QUAD, false);
	}

	{
		// shader compiler
		ShaderCompiler::DefaultIdentifierActions actions = ShaderCompiler::make_default_identifier_actions();

		tuple_get<0>(actions)["VERTEX"] = "vertex";
		tuple_get<0>(actions)["LIGHT_VERTEX"] = "light_vertex";
		tuple_get<0>(actions)["SHADOW_VERTEX"] = "shadow_vertex";
		tuple_get<0>(actions)["UV"] = "uv";
		tuple_get<0>(actions)["POINT_SIZE"] = "point_size";

		tuple_get<0>(actions)["MODEL_MATRIX"] = "model_matrix";
		tuple_get<0>(actions)["CANVAS_MATRIX"] = "canvas_data.canvas_transform";
		tuple_get<0>(actions)["SCREEN_MATRIX"] = "canvas_data.screen_transform";
		tuple_get<0>(actions)["TIME"] = "canvas_data.time";
		tuple_get<0>(actions)["PI"] = String::num(Math::PI);
		tuple_get<0>(actions)["TAU"] = String::num(Math::TAU);
		tuple_get<0>(actions)["E"] = String::num(Math::E);
		tuple_get<0>(actions)["AT_LIGHT_PASS"] = "false";
		tuple_get<0>(actions)["INSTANCE_CUSTOM"] = "instance_custom";

		tuple_get<0>(actions)["COLOR"] = "color";
		tuple_get<0>(actions)["NORMAL"] = "normal";
		tuple_get<0>(actions)["NORMAL_MAP"] = "normal_map";
		tuple_get<0>(actions)["NORMAL_MAP_DEPTH"] = "normal_map_depth";
		tuple_get<0>(actions)["TEXTURE"] = "color_texture";
		tuple_get<0>(actions)["TEXTURE_PIXEL_SIZE"] = "read_draw_data_color_texture_pixel_size";
		tuple_get<0>(actions)["NORMAL_TEXTURE"] = "normal_texture";
		tuple_get<0>(actions)["SPECULAR_SHININESS_TEXTURE"] = "specular_texture";
		tuple_get<0>(actions)["SPECULAR_SHININESS"] = "specular_shininess";
		tuple_get<0>(actions)["SCREEN_UV"] = "screen_uv";
		tuple_get<0>(actions)["REGION_RECT"] = "region_rect";
		tuple_get<0>(actions)["SCREEN_PIXEL_SIZE"] = "canvas_data.screen_pixel_size";
		tuple_get<0>(actions)["FRAGCOORD"] = "gl_FragCoord";
		tuple_get<0>(actions)["POINT_COORD"] = "gl_PointCoord";
		tuple_get<0>(actions)["INSTANCE_ID"] = "gl_InstanceIndex";
		tuple_get<0>(actions)["VERTEX_ID"] = "gl_VertexIndex";

		tuple_get<0>(actions)["CUSTOM0"] = "custom0";
		tuple_get<0>(actions)["CUSTOM1"] = "custom1";

		tuple_get<0>(actions)["LIGHT_POSITION"] = "light_position";
		tuple_get<0>(actions)["LIGHT_DIRECTION"] = "light_direction";
		tuple_get<0>(actions)["LIGHT_IS_DIRECTIONAL"] = "is_directional";
		tuple_get<0>(actions)["LIGHT_COLOR"] = "light_color";
		tuple_get<0>(actions)["LIGHT_ENERGY"] = "light_energy";
		tuple_get<0>(actions)["LIGHT"] = "light";
		tuple_get<0>(actions)["SHADOW_MODULATE"] = "shadow_modulate";

		tuple_get<0>(actions)["texture_sdf"] = "texture_sdf";
		tuple_get<0>(actions)["texture_sdf_normal"] = "texture_sdf_normal";
		tuple_get<0>(actions)["sdf_to_screen_uv"] = "sdf_to_screen_uv";
		tuple_get<0>(actions)["screen_uv_to_sdf"] = "screen_uv_to_sdf";

		tuple_get<2>(actions)["COLOR"] = "#define COLOR_USED\n";
		tuple_get<2>(actions)["SCREEN_UV"] = "#define SCREEN_UV_USED\n";
		tuple_get<2>(actions)["SCREEN_PIXEL_SIZE"] = "@SCREEN_UV";
		tuple_get<2>(actions)["NORMAL"] = "#define NORMAL_USED\n";
		tuple_get<2>(actions)["NORMAL_MAP"] = "#define NORMAL_MAP_USED\n";
		tuple_get<2>(actions)["SPECULAR_SHININESS"] = "#define SPECULAR_SHININESS_USED\n";
		tuple_get<2>(actions)["POINT_SIZE"] = "#define USE_POINT_SIZE\n";
		tuple_get<2>(actions)["CUSTOM0"] = "#define CUSTOM0_USED\n";
		tuple_get<2>(actions)["CUSTOM1"] = "#define CUSTOM1_USED\n";

		tuple_get<1>(actions)["skip_vertex_transform"] = "#define SKIP_TRANSFORM_USED\n";
		tuple_get<1>(actions)["unshaded"] = "#define MODE_UNSHADED\n";
		tuple_get<1>(actions)["light_only"] = "#define MODE_LIGHT_ONLY\n";
		tuple_get<1>(actions)["world_vertex_coords"] = "#define USE_WORLD_VERTEX_COORDS\n";

		tuple_get<3>(actions)["TEXTURE"] = "texture_sampler";
		tuple_get<3>(actions)["NORMAL_TEXTURE"] = "texture_sampler";
		tuple_get<3>(actions)["SPECULAR_SHININESS_TEXTURE"] = "texture_sampler";
		tuple_get<6>(actions) = 1;
		tuple_get<7>(actions) = MATERIAL_UNIFORM_SET;
		tuple_get<8>(actions) = "material.";
		tuple_get<4>(actions) = ShaderLanguage::FILTER_LINEAR;
		tuple_get<5>(actions) = ShaderLanguage::REPEAT_DISABLE;
		tuple_get<11>(actions) = 9;

		tuple_get<9>(actions) = "global_shader_uniforms.data";
		tuple_get<10>(actions) = "read_draw_data_instance_offset";

		RendererRD::shader_compiler.initialize(actions);
	}

	{ // shadow rendering
		Vector<String> versions;
		versions.push_back("\n#define MODE_SHADOW\n");
		versions.push_back("\n#define MODE_SHADOW\n#define POSITIONAL_SHADOW\n");
		versions.push_back("\n#define MODE_SDF\n");
		shadow_render_shader.initialize(versions);

		{
			Vector<RD::AttachmentFormat> attachments;

			RD::AttachmentFormat af_color;
			af_color.format = RDC::DATA_FORMAT_R32_SFLOAT;
			af_color.usage_flags =
				RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT;
			attachments.push_back(af_color);

			RD::AttachmentFormat af_depth;
			af_depth.format = RDC::DATA_FORMAT_D32_SFLOAT;
			af_depth.usage_flags = RDC::TEXTURE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
			attachments.push_back(af_depth);

			shadow_render_framebuffer_format = RD::framebuffer_format_create(attachments);
		}

		{
			Vector<RD::AttachmentFormat> attachments;

			RD::AttachmentFormat af_color;
			af_color.format = RDC::DATA_FORMAT_R8_UNORM;
			af_color.usage_flags = RDC::TEXTURE_USAGE_SAMPLING_BIT |
								   RDC::TEXTURE_USAGE_STORAGE_BIT |
								   RDC::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT;
			attachments.push_back(af_color);

			shadow_render_sdf_framebuffer_format = RD::framebuffer_format_create(attachments);
		}

		Vector<RDC::VertexAttribute> vf;
		RDC::VertexAttribute vd;
		vd.format = RDC::DATA_FORMAT_R32G32B32_SFLOAT;
		vd.stride = sizeof(float) * 3;
		vd.location = 0;
		vd.offset = 0;
		vf.push_back(vd);
		shadow_render_vertex_format = RD::vertex_format_create(vf);

		vd.format = RDC::DATA_FORMAT_R32G32_SFLOAT;
		vd.stride = sizeof(float) * 2;
		vf.write[0] = vd;
		shadow_render_sdf_vertex_format = RD::vertex_format_create(vf);

		shadow_render_shader_version = shadow_render_shader.version_create();

		for (int i = 0; i < 2; i++) {
			RDC::PipelineRasterizationState rs;
			RDC::PipelineDepthStencilState ds;
			ds.enable_depth_write = true;
			ds.enable_depth_test = true;
			ds.depth_compare_operator = RDC::COMPARE_OP_LESS;
			shadow_render_pipelines[i] = RD::render_pipeline_create(
				shadow_render_shader.version_get_shader(
					shadow_render_shader_version, ShadowRenderMode(i)),
				shadow_render_framebuffer_format, shadow_render_vertex_format,
				RDC::RENDER_PRIMITIVE_TRIANGLES, rs, RDC::PipelineMultisampleState(), ds,
				RDC::PipelineColorBlendState::create_disabled(), 0);
		}

		for (int i = 0; i < 2; i++) {
			shadow_render_sdf_pipelines[i] = RD::render_pipeline_create(
				shadow_render_shader.version_get_shader(
					shadow_render_shader_version, SHADOW_RENDER_MODE_SDF),
				shadow_render_sdf_framebuffer_format, shadow_render_sdf_vertex_format,
				i == 0 ? RDC::RENDER_PRIMITIVE_TRIANGLES : RDC::RENDER_PRIMITIVE_LINES,
				RDC::PipelineRasterizationState(), RDC::PipelineMultisampleState(),
				RDC::PipelineDepthStencilState(), RDC::PipelineColorBlendState::create_disabled(),
				0);
		}

		RD::shader_destroy_modules(shadow_render_shader.version_get_shader(
			shadow_render_shader_version, SHADOW_RENDER_MODE_DIRECTIONAL_SHADOW));
		RD::shader_destroy_modules(shadow_render_shader.version_get_shader(
			shadow_render_shader_version, SHADOW_RENDER_MODE_POSITIONAL_SHADOW));
		RD::shader_destroy_modules(shadow_render_shader.version_get_shader(
			shadow_render_shader_version, SHADOW_RENDER_MODE_SDF));
	}

	{ // bindings
		RendererRD::state.canvas_state_buffer =
			RD::uniform_buffer_create(sizeof(RendererRD::State::Buffer));
		RendererRD::state.lights_storage_buffer =
			RD::storage_buffer_create(sizeof(RendererRD::LightUniform) * MAX_LIGHTS_PER_RENDER);

		RDC::SamplerState shadow_sampler_state;
		shadow_sampler_state.mag_filter = RDC::SAMPLER_FILTER_NEAREST;
		shadow_sampler_state.min_filter = RDC::SAMPLER_FILTER_NEAREST;
		shadow_sampler_state.repeat_u = RDC::SAMPLER_REPEAT_MODE_REPEAT;
		RendererRD::state.shadow_sampler = RD::sampler_create(shadow_sampler_state);
	}

	{
		RendererRD::polygon_buffers.second = 1;
	}

	{ // default index buffer
		Vector<uint8_t> pv;
		pv.resize(6 * 2);
		{
			uint8_t* w = pv.ptrw();
			uint16_t* p16 = (uint16_t*)w;
			p16[0] = 0;
			p16[1] = 1;
			p16[2] = 2;
			p16[3] = 0;
			p16[4] = 2;
			p16[5] = 3;
		}
		RendererRD::shader_quad_index_buffer =
			RD::index_buffer_create(6, RDC::INDEX_BUFFER_FORMAT_UINT16, pv);
		RendererRD::shader_quad_index_array =
			RD::index_array_create(RendererRD::shader_quad_index_buffer, 0, 6);
	}

	{
		Vector<RDC::VertexAttribute> vf;
		uint32_t offset = 0;
		RDC::VertexAttribute vd;
		vd.format = RDC::DATA_FORMAT_R32G32B32A32_SFLOAT;
		vd.stride = sizeof(RendererRD::InstanceData);
		vd.frequency = RDC::VERTEX_FREQUENCY_INSTANCE;
		vd.location = 8;
		vd.binding = 0;
		vd.offset = offset;
		offset += sizeof(float) * 4;
		vf.push_back(vd); // attrib_A

		vd.location = 9;
		vd.offset = offset;
		offset += sizeof(float) * 4;
		vf.push_back(vd); // attrib_B

		vd.location = 10;
		vd.offset = offset;
		offset += sizeof(float) * 4;
		vf.push_back(vd); // attrib_C

		vd.location = 11;
		vd.offset = offset;
		offset += sizeof(float) * 4;
		vf.push_back(vd); // attrib_D

		vd.location = 12;
		vd.offset = offset;
		offset += sizeof(float) * 4;
		vf.push_back(vd); // attrib_E

		uint32_t attrib_F_index = vf.size();
		vd.location = 13;
		vd.offset = offset;
		offset += sizeof(float) * 4;
		vf.push_back(vd); // attrib_F (RECT, NINEPATCH)

		vd.format = RDC::DATA_FORMAT_R32G32B32A32_UINT;
		vd.location = 14;
		vd.offset = offset;
		offset += sizeof(uint32_t) * 4;
		vf.push_back(vd); // attrib_G

		vd.location = 15;
		vd.offset = offset;
		offset += sizeof(uint32_t) * 4;
		vf.push_back(vd); // attrib_H

		// RECT, NINEPATCH
		RendererRD::shader_quad_vertex_format_id = RD::vertex_format_create(vf);

		// PRIMITIVE
		vf.write[attrib_F_index].format = RDC::DATA_FORMAT_R32G32B32A32_UINT;
		RendererRD::shader_primitive_vertex_format_id = RD::vertex_format_create(vf);
	}

	{ // primitive
		primitive_arrays_index_array[0] =
			RD::index_array_create(RendererRD::shader_quad_index_buffer, 0, 1);
		primitive_arrays_index_array[1] =
			RD::index_array_create(RendererRD::shader_quad_index_buffer, 0, 2);
		primitive_arrays_index_array[2] =
			RD::index_array_create(RendererRD::shader_quad_index_buffer, 0, 3);
		primitive_arrays_index_array[3] =
			RD::index_array_create(RendererRD::shader_quad_index_buffer, 0, 6);
	}

	{
		// default shadow texture to keep uniform set happy
		RDC::TextureFormat tf;
		tf.texture_type = RDC::TEXTURE_TYPE_2D;
		tf.width = 4;
		tf.height = 4;
		tf.usage_bits = RDC::TEXTURE_USAGE_SAMPLING_BIT;
		tf.format = RDC::DATA_FORMAT_R32_SFLOAT;

		RendererRD::state.shadow_texture = RD::texture_create(tf, RDD::TextureView());
	}

	{
		Vector<RD::Uniform> uniforms;
		{
			RD::Uniform u;
			u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
			u.binding = 0;
			u.append_id(RendererRD::MeshStorage::get_default_rd_storage_buffer());
			uniforms.push_back(u);
		}

		RendererRD::state.default_transforms_uniform_set = RD::uniform_set_create(
			uniforms, RendererRD::shader_default_version_rd_shader, TRANSFORMS_UNIFORM_SET);
	}

	default_canvas_texture = RendererRD::TextureStorage::canvas_texture_allocate();
	RendererRD::TextureStorage::canvas_texture_initialize(default_canvas_texture);

	RendererRD::TextureStorage::CanvasTextureInfo info =
		RendererRD::TextureStorage::canvas_texture_get_info(
			default_canvas_texture, default_filter, default_repeat, false, false);
	tuple_get<1>(default_texture_info) = tuple_get<0>(info);
	tuple_get<2>(default_texture_info) = tuple_get<1>(info);
	tuple_get<3>(default_texture_info) = tuple_get<2>(info);
	tuple_get<4>(default_texture_info) = tuple_get<3>(info);

	RendererRD::state.shadow_texture_size = 2048;

	RendererRD::MaterialStorage::shader_set_data_request_function(
		RendererRD::MaterialStorage::SHADER_TYPE_2D, _create_shader_funcs);
	RendererRD::MaterialStorage::material_set_data_request_function(
		RendererRD::MaterialStorage::SHADER_TYPE_2D, _create_material_funcs);

	RendererRD::state.time = 0;

	{
		default_canvas_group_shader = RendererRD::MaterialStorage::shader_allocate();
		RendererRD::MaterialStorage::shader_initialize(default_canvas_group_shader);

		RendererRD::MaterialStorage::shader_set_code(default_canvas_group_shader, R"(
// Default CanvasGroup shader.

shader_type canvas_item;
render_mode unshaded;

uniform sampler2D screen_texture : hint_screen_texture, repeat_disable, filter_nearest;

void fragment() {
	vec4 c = textureLod(screen_texture, SCREEN_UV, 0.0);

	if (c.a > 0.0001) {
		c.rgb /= c.a;
	}

	COLOR *= c;
}
)");
		default_canvas_group_material = RendererRD::MaterialStorage::material_allocate();
		RendererRD::MaterialStorage::material_initialize(default_canvas_group_material);
		RendererRD::MaterialStorage::material_set_shader(
			default_canvas_group_material, default_canvas_group_shader);
	}

	{
		default_clip_children_shader = RendererRD::MaterialStorage::shader_allocate();
		RendererRD::MaterialStorage::shader_initialize(default_clip_children_shader);

		RendererRD::MaterialStorage::shader_set_code(default_clip_children_shader, R"(
// Default clip children shader.

shader_type canvas_item;
render_mode unshaded;

uniform sampler2D screen_texture : hint_screen_texture, repeat_disable, filter_nearest;

void fragment() {
	vec4 c = textureLod(screen_texture, SCREEN_UV, 0.0);
	COLOR.rgb = c.rgb;
}
)");
		default_clip_children_material = RendererRD::MaterialStorage::material_allocate();
		RendererRD::MaterialStorage::material_initialize(default_clip_children_material);
		RendererRD::MaterialStorage::material_set_shader(
			default_clip_children_material, default_clip_children_shader);
	}

	{
		uint32_t cache_size = 1024;
		rid_set_to_uniform_set.set_capacity(cache_size);
	}

	{
		RendererRD::state.max_instances_per_buffer = 16384;
		RendererRD::state.max_instance_buffer_size =
			RendererRD::state.max_instances_per_buffer * sizeof(RendererRD::InstanceData);
		RendererRD::state.canvas_instance_batches.reserve(200);
		RendererRD::state.instance_buffers.set_vertex_size(
			0, RendererRD::state.max_instance_buffer_size);
	}
}

void RendererCanvasRenderRD::finalize()
{
	if (default_canvas_group_material.is_valid()) {
		RendererRD::MaterialStorage::material_free(default_canvas_group_material);
		default_canvas_group_material = RID();
	}
	if (default_canvas_group_shader.is_valid()) {
		RendererRD::MaterialStorage::shader_free(default_canvas_group_shader);
		default_canvas_group_shader = RID();
	}

	if (default_clip_children_material.is_valid()) {
		RendererRD::MaterialStorage::material_free(default_clip_children_material);
		default_clip_children_material = RID();
	}
	if (default_clip_children_shader.is_valid()) {
		RendererRD::MaterialStorage::shader_free(default_clip_children_shader);
		default_clip_children_shader = RID();
	}

	{
		if (RendererRD::state.canvas_state_buffer.is_valid()) {
			RD::free_rid(RendererRD::state.canvas_state_buffer);
		}

		if (RendererRD::state.light_uniforms) {
			memdelete_arr(RendererRD::state.light_uniforms);
			RendererRD::state.light_uniforms = nullptr;
		}
		if (RendererRD::state.lights_storage_buffer.is_valid()) {
			RD::free_rid(RendererRD::state.lights_storage_buffer);
		}
	}

	// shadow rendering
	{
		if (shadow_render_shader_version.is_valid()) {
			shadow_render_shader.version_free(shadow_render_shader_version);
			shadow_render_shader_version = RID();
		}
		// this will also automatically clear all pipelines
		if (RendererRD::state.shadow_sampler.is_valid()) {
			RD::free_rid(RendererRD::state.shadow_sampler);
		}
	}

	// buffers
	{
		if (RendererRD::shader_quad_index_array.is_valid()) {
			RD::free_rid(RendererRD::shader_quad_index_array);
		}
		if (RendererRD::shader_quad_index_buffer.is_valid()) {
			RD::free_rid(RendererRD::shader_quad_index_buffer);
		}
		// primitives are erase by dependency
	}

	if (RendererRD::state.shadow_fb.is_valid()) {
		RD::free_rid(RendererRD::state.shadow_depth_texture);
	}
	if (RendererRD::state.shadow_texture.is_valid()) {
		RD::free_rid(RendererRD::state.shadow_texture);
	}

	if (RendererRD::state.shadow_occluder_buffer.is_valid()) {
		RD::free_rid(RendererRD::state.shadow_occluder_buffer);
	}

	RendererRD::state.instance_buffers.uninit();

	if (default_canvas_texture.is_valid()) {
		// Disable the callback, as we're tearing everything down
		RendererRD::TextureStorage::canvas_texture_set_invalidation_callback(
			default_canvas_texture, nullptr, nullptr);
		RendererRD::TextureStorage::canvas_texture_free(default_canvas_texture);
		default_canvas_texture = RID();
	}
	// pipelines don't need freeing, they are all gone after shaders are gone

	if (RendererRD::shader_default_version_data) {
		memdelete(RendererRD::shader_default_version_data);
		RendererRD::shader_default_version_data = nullptr;
	}
}

RID RendererCanvasRenderRD::_get_pipeline_specialization_or_ubershader(
	RendererRD::CanvasShaderData* p_shader_data, RendererRD::PipelineKey& r_pipeline_key,
	RendererRD::PushConstant& r_push_constant, RID p_mesh_instance, void* p_surface,
	uint32_t p_surface_index, RID* r_vertex_array)
{
	r_pipeline_key.ubershader = 0;

	const uint32_t ubershader_iterations = 1;
	while (r_pipeline_key.ubershader < ubershader_iterations) {
		if (r_vertex_array != nullptr) {
			uint64_t input_mask = p_shader_data->get_vertex_input_mask(
				r_pipeline_key.variant, r_pipeline_key.ubershader);
			if (p_mesh_instance.is_valid()) {
				RendererRD::MeshStorage::mesh_instance_surface_get_vertex_arrays_and_format(
					p_mesh_instance, p_surface_index, input_mask, false, false, *r_vertex_array,
					r_pipeline_key.vertex_format_id);
			}
			else {
				RendererRD::MeshStorage::mesh_surface_get_vertex_arrays_and_format(p_surface,
					input_mask, false, false, *r_vertex_array, r_pipeline_key.vertex_format_id);
			}
		}

		if (r_pipeline_key.ubershader) {
			r_push_constant.shader_specialization = r_pipeline_key.shader_specialization;
			r_pipeline_key.shader_specialization = {};
		}
		else {
			r_push_constant.shader_specialization = {};
		}

		bool wait_for_compilation = r_pipeline_key.ubershader || ubershader_iterations == 1;
		RSE::PipelineSource source = RSE::PIPELINE_SOURCE_CANVAS;
		RID pipeline = p_shader_data->pipeline_hash_map.get_pipeline(
			r_pipeline_key, r_pipeline_key.hash(), wait_for_compilation, source);
		if (pipeline.is_valid()) {
			return pipeline;
		}

		r_pipeline_key.ubershader++;
	}

	return RID();
}

void RendererCanvasRenderRD::light_update_shadow(RID p_light, int p_shadow_index,
	const Transform2D& p_light_xform, int p_light_mask, float p_near, float p_far,
	LightOccluderInstance* p_occluders, const Rect2& p_light_rect)
{
}

void RendererCanvasRenderRD::light_update_directional_shadow(RID p_light, int p_shadow_index,
	const Transform2D& p_light_xform, int p_light_mask, float p_cull_distance,
	const Rect2& p_clip_rect, LightOccluderInstance* p_occluders)
{
}

void RendererCanvasRenderRD::render_sdf(
	RID p_render_target, LightOccluderInstance* p_occluders)
{
}
