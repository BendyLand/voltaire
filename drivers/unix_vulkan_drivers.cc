/**************************************************************************/
/*  unix_vulkan_drivers.cc                                                */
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

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "core/version_generated.gen.h"
#include "core/os/os.hh"
#include "core/os/memory.hh"
#include "core/os/mutex.hh"
#include "core/io/file_access.hh"
#include "core/io/net_socket.hh"
#include "core/io/packet_peer_dtls.hh"
#include "core/io/packet_peer_udp.hh"
#include "core/io/ip.hh"
#include "servers/display/display_server.hh"
#include "drivers/vulkan/rendering_device_driver_vulkan.hh"

#ifdef VULKAN_ENABLED

// ---------------------------------------------------------------------------
// Instance, Device & Command Queues
// ---------------------------------------------------------------------------

uint32_t RenderingDeviceDriverVulkan::subgroup_capabilities_supported_stages_flags_rd() const
{
	uint32_t flags = 0;

	if (subgroup_capabilities_supported_stages & VK_SHADER_STAGE_VERTEX_BIT) {
		flags += RDC::SHADER_STAGE_VERTEX_BIT;
	}
	if (subgroup_capabilities_supported_stages & VK_SHADER_STAGE_TESSELLATION_CONTROL_BIT) {
		flags += RDC::SHADER_STAGE_TESSELATION_CONTROL_BIT;
	}
	if (subgroup_capabilities_supported_stages & VK_SHADER_STAGE_TESSELLATION_EVALUATION_BIT) {
		flags += RDC::SHADER_STAGE_TESSELATION_EVALUATION_BIT;
	}
	if (subgroup_capabilities_supported_stages & VK_SHADER_STAGE_GEOMETRY_BIT) {
		// FIXME: Add shader stage geometry bit.
	}
	if (subgroup_capabilities_supported_stages & VK_SHADER_STAGE_FRAGMENT_BIT) {
		flags += RDC::SHADER_STAGE_FRAGMENT_BIT;
	}
	if (subgroup_capabilities_supported_stages & VK_SHADER_STAGE_COMPUTE_BIT) {
		flags += RDC::SHADER_STAGE_COMPUTE_BIT;
	}
	if (subgroup_capabilities_supported_stages & VK_SHADER_STAGE_RAYGEN_BIT_KHR) {
		flags += RDC::SHADER_STAGE_RAYGEN_BIT;
	}
	if (subgroup_capabilities_supported_stages & VK_SHADER_STAGE_ANY_HIT_BIT_KHR) {
		flags += RDC::SHADER_STAGE_ANY_HIT_BIT;
	}
	if (subgroup_capabilities_supported_stages & VK_SHADER_STAGE_CLOSEST_HIT_BIT_KHR) {
		flags += RDC::SHADER_STAGE_CLOSEST_HIT_BIT;
	}
	if (subgroup_capabilities_supported_stages & VK_SHADER_STAGE_MISS_BIT_KHR) {
		flags += RDC::SHADER_STAGE_MISS_BIT;
	}
	if (subgroup_capabilities_supported_stages & VK_SHADER_STAGE_INTERSECTION_BIT_KHR) {
		flags += RDC::SHADER_STAGE_INTERSECTION_BIT;
	}

	return flags;
}

String RenderingDeviceDriverVulkan::subgroup_capabilities_supported_stages_desc() const
{
	String res;

	if (subgroup_capabilities_supported_stages & VK_SHADER_STAGE_VERTEX_BIT) {
		res += ", STAGE_VERTEX";
	}
	if (subgroup_capabilities_supported_stages & VK_SHADER_STAGE_TESSELLATION_CONTROL_BIT) {
		res += ", STAGE_TESSELLATION_CONTROL";
	}
	if (subgroup_capabilities_supported_stages & VK_SHADER_STAGE_TESSELLATION_EVALUATION_BIT) {
		res += ", STAGE_TESSELLATION_EVALUATION";
	}
	if (subgroup_capabilities_supported_stages & VK_SHADER_STAGE_GEOMETRY_BIT) {
		res += ", STAGE_GEOMETRY";
	}
	if (subgroup_capabilities_supported_stages & VK_SHADER_STAGE_FRAGMENT_BIT) {
		res += ", STAGE_FRAGMENT";
	}
	if (subgroup_capabilities_supported_stages & VK_SHADER_STAGE_COMPUTE_BIT) {
		res += ", STAGE_COMPUTE";
	}

	// These are not defined on Android GRMBL.
	if (subgroup_capabilities_supported_stages & 0x00000100 /* VK_SHADER_STAGE_RAYGEN_BIT_KHR */) {
		res += ", STAGE_RAYGEN_KHR";
	}
	if (subgroup_capabilities_supported_stages & 0x00000200 /* VK_SHADER_STAGE_ANY_HIT_BIT_KHR */) {
		res += ", STAGE_ANY_HIT_KHR";
	}
	if (subgroup_capabilities_supported_stages & 0x00000400 /* VK_SHADER_STAGE_CLOSEST_HIT_BIT_KHR */) {
		res += ", STAGE_CLOSEST_HIT_KHR";
	}
	if (subgroup_capabilities_supported_stages & 0x00000800 /* VK_SHADER_STAGE_MISS_BIT_KHR */) {
		res += ", STAGE_MISS_KHR";
	}
	if (subgroup_capabilities_supported_stages & 0x00001000 /* VK_SHADER_STAGE_INTERSECTION_BIT_KHR */) {
		res += ", STAGE_INTERSECTION_KHR";
	}
	if (subgroup_capabilities_supported_stages & 0x00002000 /* VK_SHADER_STAGE_CALLABLE_BIT_KHR */) {
		res += ", STAGE_CALLABLE_KHR";
	}
	if (subgroup_capabilities_supported_stages & 0x00000040 /* VK_SHADER_STAGE_TASK_BIT_NV */) {
		res += ", STAGE_TASK_NV";
	}
	if (subgroup_capabilities_supported_stages & 0x00000080 /* VK_SHADER_STAGE_MESH_BIT_NV */) {
		res += ", STAGE_MESH_NV";
	}

	return res.substr(2); // Remove first ", ".
}

uint32_t RenderingDeviceDriverVulkan::subgroup_capabilities_supported_operations_flags_rd() const
{
	uint32_t flags = 0;

	if (subgroup_capabilities_supported_operations & VK_SUBGROUP_FEATURE_BASIC_BIT) {
		flags += RDC::SUBGROUP_BASIC_BIT;
	}
	if (subgroup_capabilities_supported_operations & VK_SUBGROUP_FEATURE_VOTE_BIT) {
		flags += RDC::SUBGROUP_VOTE_BIT;
	}
	if (subgroup_capabilities_supported_operations & VK_SUBGROUP_FEATURE_ARITHMETIC_BIT) {
		flags += RDC::SUBGROUP_ARITHMETIC_BIT;
	}
	if (subgroup_capabilities_supported_operations & VK_SUBGROUP_FEATURE_BALLOT_BIT) {
		flags += RDC::SUBGROUP_BALLOT_BIT;
	}
	if (subgroup_capabilities_supported_operations & VK_SUBGROUP_FEATURE_SHUFFLE_BIT) {
		flags += RDC::SUBGROUP_SHUFFLE_BIT;
	}
	if (subgroup_capabilities_supported_operations & VK_SUBGROUP_FEATURE_SHUFFLE_RELATIVE_BIT) {
		flags += RDC::SUBGROUP_SHUFFLE_RELATIVE_BIT;
	}
	if (subgroup_capabilities_supported_operations & VK_SUBGROUP_FEATURE_CLUSTERED_BIT) {
		flags += RDC::SUBGROUP_CLUSTERED_BIT;
	}
	if (subgroup_capabilities_supported_operations & VK_SUBGROUP_FEATURE_QUAD_BIT) {
		flags += RDC::SUBGROUP_QUAD_BIT;
	}

	return flags;
}

String RenderingDeviceDriverVulkan::subgroup_capabilities_supported_operations_desc() const
{
	String res;

	if (subgroup_capabilities_supported_operations & VK_SUBGROUP_FEATURE_BASIC_BIT) {
		res += ", FEATURE_BASIC";
	}
	if (subgroup_capabilities_supported_operations & VK_SUBGROUP_FEATURE_VOTE_BIT) {
		res += ", FEATURE_VOTE";
	}
	if (subgroup_capabilities_supported_operations & VK_SUBGROUP_FEATURE_ARITHMETIC_BIT) {
		res += ", FEATURE_ARITHMETIC";
	}
	if (subgroup_capabilities_supported_operations & VK_SUBGROUP_FEATURE_BALLOT_BIT) {
		res += ", FEATURE_BALLOT";
	}
	if (subgroup_capabilities_supported_operations & VK_SUBGROUP_FEATURE_SHUFFLE_BIT) {
		res += ", FEATURE_SHUFFLE";
	}
	if (subgroup_capabilities_supported_operations & VK_SUBGROUP_FEATURE_SHUFFLE_RELATIVE_BIT) {
		res += ", FEATURE_SHUFFLE_RELATIVE";
	}
	if (subgroup_capabilities_supported_operations & VK_SUBGROUP_FEATURE_CLUSTERED_BIT) {
		res += ", FEATURE_CLUSTERED";
	}
	if (subgroup_capabilities_supported_operations & VK_SUBGROUP_FEATURE_QUAD_BIT) {
		res += ", FEATURE_QUAD";
	}
	if (subgroup_capabilities_supported_operations & VK_SUBGROUP_FEATURE_PARTITIONED_BIT_NV) {
		res += ", FEATURE_PARTITIONED_NV";
	}

	return res.substr(2); // Remove first ", ".
}

void RenderingDeviceDriverVulkan::_register_requested_device_extension(
	const CharString& p_extension_name, bool p_required)
{
	ERR_FAIL_COND(requested_device_extensions.has(p_extension_name));
	requested_device_extensions[p_extension_name] = p_required;
}

Error RenderingDeviceDriverVulkan::_initialize_device_extensions()
{
	enabled_device_extension_names.clear();

	_register_requested_device_extension(VK_KHR_SWAPCHAIN_EXTENSION_NAME, true);
	_register_requested_device_extension(VK_KHR_MULTIVIEW_EXTENSION_NAME, false);
	_register_requested_device_extension(VK_KHR_FRAGMENT_SHADING_RATE_EXTENSION_NAME, false);
	_register_requested_device_extension(VK_EXT_FRAGMENT_DENSITY_MAP_EXTENSION_NAME, false);
	_register_requested_device_extension(VK_EXT_FRAGMENT_DENSITY_MAP_2_EXTENSION_NAME, false);
	_register_requested_device_extension(VK_QCOM_FRAGMENT_DENSITY_MAP_OFFSET_EXTENSION_NAME, false);
	_register_requested_device_extension(VK_KHR_CREATE_RENDERPASS_2_EXTENSION_NAME, false);
	_register_requested_device_extension(VK_KHR_SHADER_FLOAT16_INT8_EXTENSION_NAME, false);
	_register_requested_device_extension(VK_KHR_STORAGE_BUFFER_STORAGE_CLASS_EXTENSION_NAME, false);
	_register_requested_device_extension(VK_KHR_16BIT_STORAGE_EXTENSION_NAME, false);
	_register_requested_device_extension(VK_KHR_IMAGE_FORMAT_LIST_EXTENSION_NAME, false);
	_register_requested_device_extension(VK_KHR_MAINTENANCE_2_EXTENSION_NAME, false);
	_register_requested_device_extension(
		VK_EXT_PIPELINE_CREATION_CACHE_CONTROL_EXTENSION_NAME, false);
	_register_requested_device_extension(VK_EXT_SUBGROUP_SIZE_CONTROL_EXTENSION_NAME, false);
	_register_requested_device_extension(VK_EXT_ASTC_DECODE_MODE_EXTENSION_NAME, false);
	_register_requested_device_extension(VK_KHR_BUFFER_DEVICE_ADDRESS_EXTENSION_NAME, false);
	_register_requested_device_extension(VK_KHR_VULKAN_MEMORY_MODEL_EXTENSION_NAME, false);
	_register_requested_device_extension(VK_EXT_TEXTURE_COMPRESSION_ASTC_HDR_EXTENSION_NAME, false);
	_register_requested_device_extension(VK_KHR_DEPTH_STENCIL_RESOLVE_EXTENSION_NAME, false);
	_register_requested_device_extension(VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME, false);
	_register_requested_device_extension(VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME, false);
	_register_requested_device_extension(VK_KHR_RAY_TRACING_PIPELINE_EXTENSION_NAME, false);
	_register_requested_device_extension(VK_NV_RAY_TRACING_VALIDATION_EXTENSION_NAME, false);
	_register_requested_device_extension(VK_KHR_SYNCHRONIZATION_2_EXTENSION_NAME, false);

	// We don't actually use this extension, but some runtime components on some platforms
	// can and will fill the validation layers with useless info otherwise if not enabled.
	_register_requested_device_extension(VK_KHR_EXTERNAL_MEMORY_FD_EXTENSION_NAME, false);

	if (Engine::is_generate_spirv_debug_info_enabled()) {
		_register_requested_device_extension(VK_KHR_SHADER_NON_SEMANTIC_INFO_EXTENSION_NAME, true);
	}

#if defined(VK_TRACK_DEVICE_MEMORY)
	if (Engine::is_extra_gpu_memory_tracking_enabled()) {
		_register_requested_device_extension(VK_EXT_DEVICE_MEMORY_REPORT_EXTENSION_NAME, false);
	}
#endif
	_register_requested_device_extension(VK_EXT_DEVICE_FAULT_EXTENSION_NAME, false);

	{
		// Debug marker extensions.
		// Should be last element in the array.
#ifdef DEV_ENABLED
		bool want_debug_markers = true;
#else
		bool want_debug_markers = OS::is_stdout_verbose();
#endif
		if (want_debug_markers) {
			_register_requested_device_extension(VK_EXT_DEBUG_MARKER_EXTENSION_NAME, false);
		}
	}

	_register_requested_device_extension(VK_KHR_DRIVER_PROPERTIES_EXTENSION_NAME, false);

	uint32_t device_extension_count = 0;
	VkResult err = vkEnumerateDeviceExtensionProperties(
		physical_device, nullptr, &device_extension_count, nullptr);
	ERR_FAIL_COND_V_MSG(err != VK_SUCCESS, ERR_CANT_CREATE,
		vformat("Couldn't get Vulkan device extension count (VkResult error %d).", err));
	ERR_FAIL_COND_V_MSG(device_extension_count == 0, ERR_CANT_CREATE,
		"Couldn't find any Vulkan device extensions. Do you have a compatible Vulkan installable "
		"client driver (ICD) installed?");

	TightLocalVector<VkExtensionProperties> device_extensions;
	device_extensions.resize(device_extension_count);
	err = vkEnumerateDeviceExtensionProperties(
		physical_device, nullptr, &device_extension_count, device_extensions.ptr());
	ERR_FAIL_COND_V_MSG(err != VK_SUCCESS, ERR_CANT_CREATE,
		vformat("Couldn't get Vulkan device extension properties (VkResult error %d).", err));

#if defined(SWAPPY_FRAME_PACING_ENABLED)
	if (swappy_frame_pacer_enable) {
		char** swappy_required_extensions;
		uint32_t swappy_required_extensions_count = 0;
		// Determine number of extensions required by Swappy frame pacer.
		SwappyVk_determineDeviceExtensions(physical_device, device_extension_count,
			device_extensions.ptr(), &swappy_required_extensions_count, nullptr);

		if (swappy_required_extensions_count < device_extension_count) {
			// Determine the actual extensions.
			swappy_required_extensions =
				(char**)malloc(swappy_required_extensions_count * sizeof(char*));
			char* pRequiredExtensionsData =
				(char*)malloc(swappy_required_extensions_count * (VK_MAX_EXTENSION_NAME_SIZE + 1));
			for (uint32_t i = 0; i < swappy_required_extensions_count; i++) {
				swappy_required_extensions[i] =
					&pRequiredExtensionsData[i * (VK_MAX_EXTENSION_NAME_SIZE + 1)];
			}
			SwappyVk_determineDeviceExtensions(physical_device, device_extension_count,
				device_extensions.ptr(), &swappy_required_extensions_count,
				swappy_required_extensions);

			// Enable extensions requested by Swappy.
			for (uint32_t i = 0; i < swappy_required_extensions_count; i++) {
				CharString extension_name(swappy_required_extensions[i]);
				if (requested_device_extensions.has(extension_name)) {
					enabled_device_extension_names.insert(extension_name);
				}
			}

			free(pRequiredExtensionsData);
			free(swappy_required_extensions);
		}
	}
#endif

#ifdef DEV_ENABLED
	for (uint32_t i = 0; i < device_extension_count; i++) {
		print_verbose(String("Vulkan: Found device extension ") +
					  String::utf8(device_extensions[i].extensionName));
	}
#endif

	// Enable all extensions that are supported and requested.
	for (uint32_t i = 0; i < device_extension_count; i++) {
		CharString extension_name(device_extensions[i].extensionName);
		if (requested_device_extensions.has(extension_name)) {
			enabled_device_extension_names.insert(extension_name);
		}
	}

	// Now check our requested extensions.
	for (KeyValue<CharString, bool>& requested_extension : requested_device_extensions) {
		if (!enabled_device_extension_names.has(requested_extension.key)) {
			if (requested_extension.value) {
				ERR_FAIL_V_MSG(ERR_BUG, String("Required Vulkan device extension ") +
											String::utf8(requested_extension.key) +
											String(" not found."));
			}
			else {
				print_verbose(String("Optional Vulkan device extension ") +
							  String::utf8(requested_extension.key) + String(" not found"));
			}
		}
	}

	return OK;
}

void RenderingDeviceDriverVulkan::_check_driver_workarounds(
	const VkPhysicalDeviceProperties& p_device_properties,
	const VkPhysicalDeviceDriverPropertiesKHR* p_driver_properties)
{
	// Workaround a driver bug on Adreno 5XX GPUs that causes a crash when
	// there are empty descriptor set layouts placed between non-empty ones.
	adreno_5xx_empty_descriptor_set_layout_workaround =
		p_device_properties.vendorID == RenderingContextDriver::Vendor::VENDOR_QUALCOMM &&
		p_device_properties.deviceID >= 0x5000000 && p_device_properties.deviceID < 0x6000000;

	// Workaround for the Adreno 6XX family of devices.
	//
	// There's a known issue with the Vulkan driver in this family of devices where it'll crash if a
	// dynamic state for drawing is used in a command buffer before a dispatch call is issued. As
	// both dynamic scissor and viewport are basic requirements for the engine to not bake this
	// state into the PSO, the only known way to fix this issue is to reset the command buffer
	// entirely.
	//
	// As the render graph has no built in limitations of whether it'll issue compute work before
	// anything needs to draw on the frame, and there's no guarantee that compute work will never be
	// dependent on rasterization in the future, this workaround will end recording on the current
	// command buffer any time a compute list is encountered after a draw list was executed. A new
	// command buffer will be created afterwards and the appropriate synchronization primitives will
	// be inserted.
	//
	// Executing this workaround has the added cost of synchronization between all the command
	// buffers that are created as well as all the individual submissions. This performance hit is
	// accepted for the sake of being able to support these devices without limiting the design of
	// the renderer.
	//
	// This bug was fixed in driver version 512.503.0, so we only enabled it on devices older than
	// this.
	//
	driver_workarounds[0] =
		p_device_properties.vendorID == RenderingContextDriver::Vendor::VENDOR_QUALCOMM &&
		p_device_properties.deviceID >= 0x6000000 && // Adreno 6xx
		p_device_properties.driverVersion < VK_MAKE_VERSION(512, 503, 0) &&
		strstr(p_device_properties.deviceName, "Turnip") == nullptr;

	// Don't print pipeline compilation errors on Adreno 660, as they are expected to happen on this
	// device with ubershaders. Unhandled error cases will still pop up elsewhere in RD. (eg. when
	// attempting to bind an invalid pipeline.)
	driver_workarounds[1] =
		p_device_properties.vendorID == RenderingContextDriver::Vendor::VENDOR_QUALCOMM &&
		p_device_properties.deviceID == 0x6060001 && // Adreno 660
		strstr(p_device_properties.deviceName, "Turnip") == nullptr;

	// Workaround a driver bug on Adreno 730 GPUs that keeps leaking memory on each call to
	// vkResetDescriptorPool. Which eventually run out of memory. In such case we should not be
	// using linear allocated pools Bug introduced in driver 512.597.0 and fixed in 512.671.0.
	// Confirmed by Qualcomm.
	if (linear_descriptor_pools_enabled) {
		const uint32_t reset_descriptor_pool_broken_driver_begin = VK_MAKE_VERSION(512u, 597u, 0u);
		const uint32_t reset_descriptor_pool_fixed_driver_begin = VK_MAKE_VERSION(512u, 671u, 0u);

		linear_descriptor_pools_enabled =
			p_device_properties.vendorID == RenderingContextDriver::Vendor::VENDOR_QUALCOMM &&
			(p_device_properties.driverVersion < reset_descriptor_pool_broken_driver_begin ||
				p_device_properties.driverVersion > reset_descriptor_pool_fixed_driver_begin);
	}

	if (p_driver_properties != nullptr) {
		// Workaround for Adreno drivers where ubershaders with a lot of constant literals crash the
		// compiler.
		driver_workarounds[2] =
			p_device_properties.vendorID == RenderingContextDriver::Vendor::VENDOR_QUALCOMM &&
			strstr(p_driver_properties->driverInfo, "Compiler Version: EV031.32.02.") != nullptr;
	}
}

void RenderingDeviceDriverVulkan::_get_device_properties()
{
	const RenderingContextDriverVulkan::Functions& functions = context_driver->functions_get();

	if (functions.GetPhysicalDeviceProperties2 != nullptr &&
		enabled_device_extension_names.has(VK_KHR_DRIVER_PROPERTIES_EXTENSION_NAME)) {
		VkPhysicalDeviceProperties2KHR device_props = {};
		device_props.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2_KHR;

		VkPhysicalDeviceDriverPropertiesKHR driver_props = {};
		driver_props.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRIVER_PROPERTIES_KHR;
		device_props.pNext = &driver_props;

		functions.GetPhysicalDeviceProperties2(physical_device, &device_props);
		physical_device_properties = device_props.properties;

		_check_driver_workarounds(physical_device_properties, &driver_props);

	}
	else {
		vkGetPhysicalDeviceProperties(physical_device, &physical_device_properties);

		_check_driver_workarounds(physical_device_properties, nullptr);
	}
}

Error RenderingDeviceDriverVulkan::_check_device_features()
{
	vkGetPhysicalDeviceFeatures(physical_device, &physical_device_features);

	// Check for required features.
	if (!physical_device_features.imageCubeArray || !physical_device_features.independentBlend) {
		String error_string = vformat("Your GPU (%s) does not support the following features which "
									  "are required to use Vulkan-based renderers in Godot:\n\n",
			context_device.name);
		if (!physical_device_features.imageCubeArray) {
			error_string += "- No support for image cube arrays.\n";
		}
		if (!physical_device_features.independentBlend) {
			error_string += "- No support for independentBlend.\n";
		}
		error_string += "\nThis is usually a hardware limitation, so updating graphics drivers "
						"won't help in most cases.";

#if defined(ANDROID_ENABLED) || defined(IOS_ENABLED)
		// Android/iOS platform ports currently don't exit themselves when this method returns
		// `ERR_CANT_CREATE`.
		OS::alert(
			error_string + "\nClick OK to exit (black screen will be visible).");
#else
		OS::alert(error_string + "\nClick OK to exit.");
#endif

		return ERR_CANT_CREATE;
	}

	// Opt-in to the features we actually need/use. These can be changed in the future.
	// We do this for multiple reasons:
	//
	//	1. Certain features (like sparse* stuff) cause unnecessary internal driver allocations.
	//	2. Others like shaderStorageImageMultisample are a huge red flag
	//	   (MSAA + Storage is rarely needed).
	//	3. Most features when turned off aren't actually off (we just promise the driver not to use
	//them) 	   and it is validation what will complain. This allows us to target a minimum baseline.
	//
	// TODO: Allow the user to override these settings (i.e. turn off more stuff) using profiles
	// so they can target a broad range of HW. For example Mali HW does not have
	// shaderClipDistance/shaderCullDistance; thus validation would complain if such feature is
	// used; allowing them to fix the problem without even owning Mali HW to test on.
	//
	// The excluded features are:
	// - robustBufferAccess (can hamper performance on some hardware)
	// - occlusionQueryPrecise
	// - pipelineStatisticsQuery
	// - shaderStorageImageMultisample (unsupported by Intel Arc, prevents from using MSAA storage
	// accidentally)
	// - shaderResourceResidency
	// - sparseBinding (we don't use sparse features and enabling them cause extra internal
	// allocations inside the Vulkan driver we don't need)
	// - sparseResidencyBuffer
	// - sparseResidencyImage2D
	// - sparseResidencyImage3D
	// - sparseResidency2Samples
	// - sparseResidency4Samples
	// - sparseResidency8Samples
	// - sparseResidency16Samples
	// - sparseResidencyAliased
	// - inheritedQueries

#define VK_DEVICEFEATURE_ENABLE_IF(x)                                                              \
	if (physical_device_features.x) {                                                              \
		requested_device_features.x = physical_device_features.x;                                  \
	} \
	else                                                                                         \
		((void)0)

	requested_device_features = {};
	VK_DEVICEFEATURE_ENABLE_IF(fullDrawIndexUint32);
	VK_DEVICEFEATURE_ENABLE_IF(imageCubeArray);
	VK_DEVICEFEATURE_ENABLE_IF(independentBlend);
	VK_DEVICEFEATURE_ENABLE_IF(geometryShader);
	VK_DEVICEFEATURE_ENABLE_IF(tessellationShader);
	VK_DEVICEFEATURE_ENABLE_IF(sampleRateShading);
	VK_DEVICEFEATURE_ENABLE_IF(dualSrcBlend);
	VK_DEVICEFEATURE_ENABLE_IF(logicOp);
	VK_DEVICEFEATURE_ENABLE_IF(multiDrawIndirect);
	VK_DEVICEFEATURE_ENABLE_IF(drawIndirectFirstInstance);
	VK_DEVICEFEATURE_ENABLE_IF(depthClamp);
	VK_DEVICEFEATURE_ENABLE_IF(depthBiasClamp);
	VK_DEVICEFEATURE_ENABLE_IF(fillModeNonSolid);
	VK_DEVICEFEATURE_ENABLE_IF(depthBounds);
	VK_DEVICEFEATURE_ENABLE_IF(wideLines);
	VK_DEVICEFEATURE_ENABLE_IF(largePoints);
	VK_DEVICEFEATURE_ENABLE_IF(alphaToOne);
	VK_DEVICEFEATURE_ENABLE_IF(multiViewport);
	VK_DEVICEFEATURE_ENABLE_IF(samplerAnisotropy);
	VK_DEVICEFEATURE_ENABLE_IF(textureCompressionETC2);
	VK_DEVICEFEATURE_ENABLE_IF(textureCompressionASTC_LDR);
	VK_DEVICEFEATURE_ENABLE_IF(textureCompressionBC);
	VK_DEVICEFEATURE_ENABLE_IF(vertexPipelineStoresAndAtomics);
	VK_DEVICEFEATURE_ENABLE_IF(fragmentStoresAndAtomics);
	VK_DEVICEFEATURE_ENABLE_IF(shaderTessellationAndGeometryPointSize);
	VK_DEVICEFEATURE_ENABLE_IF(shaderImageGatherExtended);
	VK_DEVICEFEATURE_ENABLE_IF(shaderStorageImageExtendedFormats);
	VK_DEVICEFEATURE_ENABLE_IF(shaderStorageImageReadWithoutFormat);
	VK_DEVICEFEATURE_ENABLE_IF(shaderStorageImageWriteWithoutFormat);
	VK_DEVICEFEATURE_ENABLE_IF(shaderUniformBufferArrayDynamicIndexing);
	VK_DEVICEFEATURE_ENABLE_IF(shaderSampledImageArrayDynamicIndexing);
	VK_DEVICEFEATURE_ENABLE_IF(shaderStorageBufferArrayDynamicIndexing);
	VK_DEVICEFEATURE_ENABLE_IF(shaderStorageImageArrayDynamicIndexing);
	VK_DEVICEFEATURE_ENABLE_IF(shaderClipDistance);
	VK_DEVICEFEATURE_ENABLE_IF(shaderCullDistance);
	VK_DEVICEFEATURE_ENABLE_IF(shaderFloat64);
	VK_DEVICEFEATURE_ENABLE_IF(shaderInt64);
	VK_DEVICEFEATURE_ENABLE_IF(shaderInt16);
	VK_DEVICEFEATURE_ENABLE_IF(shaderResourceMinLod);
	VK_DEVICEFEATURE_ENABLE_IF(variableMultisampleRate);

	return OK;
}

static uint32_t _align_up(uint32_t size, uint32_t alignment)
{
	return (size + (alignment - 1)) & ~(alignment - 1);
}

Error RenderingDeviceDriverVulkan::_check_device_capabilities()
{
	// Fill device family and version.
	device_capabilities.first = DEVICE_VULKAN;
	device_capabilities.second.first = VK_API_VERSION_MAJOR(physical_device_properties.apiVersion);
	device_capabilities.second.second = VK_API_VERSION_MINOR(physical_device_properties.apiVersion);

	// Cache extension availability we query often.
	framebuffer_depth_resolve =
		enabled_device_extension_names.has(VK_KHR_DEPTH_STENCIL_RESOLVE_EXTENSION_NAME);

	bool use_fdm_offsets = false;
	if (VulkanHooks::is_bound()) {
		use_fdm_offsets = VulkanHooks::use_fragment_density_offsets();
	}

	// References:
	// https://www.khronos.org/registry/vulkan/specs/1.2-extensions/man/html/VK_KHR_multiview.html
	// https://www.khronos.org/blog/vulkan-subgroup-tutorial
	const RenderingContextDriverVulkan::Functions& functions = context_driver->functions_get();
	if (functions.GetPhysicalDeviceFeatures2 != nullptr) {
		// We must check that the corresponding extension is present before assuming a feature as
		// enabled. See also: https://github.com/godotengine/godot/issues/65409

		void* next_features = nullptr;
		VkPhysicalDeviceVulkan12Features device_features_vk_1_2 = {};
		VkPhysicalDeviceShaderFloat16Int8FeaturesKHR shader_features = {};
		VkPhysicalDeviceBufferDeviceAddressFeaturesKHR buffer_device_address_features = {};
		VkPhysicalDeviceVulkanMemoryModelFeaturesKHR vulkan_memory_model_features = {};
		VkPhysicalDeviceFragmentShadingRateFeaturesKHR fsr_features = {};
		VkPhysicalDeviceFragmentDensityMapFeaturesEXT fdm_features = {};
		VkPhysicalDeviceFragmentDensityMapOffsetFeaturesQCOM fdmo_features_qcom = {};
		VkPhysicalDevice16BitStorageFeaturesKHR storage_feature = {};
		VkPhysicalDeviceMultiviewFeatures multiview_features = {};
		VkPhysicalDevicePipelineCreationCacheControlFeatures pipeline_cache_control_features = {};
		VkPhysicalDeviceVulkanMemoryModelFeatures memory_model_features = {};
		VkPhysicalDeviceAccelerationStructureFeaturesKHR acceleration_structure_features = {};
		VkPhysicalDeviceRayTracingPipelineFeaturesKHR raytracing_pipeline_features = {};
		VkPhysicalDeviceSynchronization2FeaturesKHR sync_2_features = {};
		VkPhysicalDeviceRayTracingValidationFeaturesNV raytracing_validation_features = {};

		const bool use_1_2_features = physical_device_properties.apiVersion >= VK_API_VERSION_1_2;
		if (use_1_2_features) {
			device_features_vk_1_2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;
			device_features_vk_1_2.pNext = next_features;
			next_features = &device_features_vk_1_2;
		}
		else {
			if (enabled_device_extension_names.has(VK_KHR_SHADER_FLOAT16_INT8_EXTENSION_NAME)) {
				shader_features.sType =
					VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_FLOAT16_INT8_FEATURES_KHR;
				shader_features.pNext = next_features;
				next_features = &shader_features;
			}
			if (enabled_device_extension_names.has(VK_KHR_BUFFER_DEVICE_ADDRESS_EXTENSION_NAME)) {
				buffer_device_address_features.sType =
					VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_BUFFER_DEVICE_ADDRESS_FEATURES_KHR;
				buffer_device_address_features.pNext = next_features;
				next_features = &buffer_device_address_features;
			}
			if (enabled_device_extension_names.has(VK_KHR_VULKAN_MEMORY_MODEL_EXTENSION_NAME)) {
				vulkan_memory_model_features.sType =
					VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_MEMORY_MODEL_FEATURES_KHR;
				vulkan_memory_model_features.pNext = next_features;
				next_features = &vulkan_memory_model_features;
			}
		}

		if (enabled_device_extension_names.has(VK_KHR_FRAGMENT_SHADING_RATE_EXTENSION_NAME)) {
			fsr_features.sType =
				VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_SHADING_RATE_FEATURES_KHR;
			fsr_features.pNext = next_features;
			next_features = &fsr_features;
		}

		if (enabled_device_extension_names.has(VK_EXT_FRAGMENT_DENSITY_MAP_EXTENSION_NAME)) {
			fdm_features.sType =
				VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_DENSITY_MAP_FEATURES_EXT;
			fdm_features.pNext = next_features;
			next_features = &fdm_features;
		}

		if (use_fdm_offsets && enabled_device_extension_names.has(
								   VK_QCOM_FRAGMENT_DENSITY_MAP_OFFSET_EXTENSION_NAME)) {
			fdmo_features_qcom.sType =
				VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_DENSITY_MAP_OFFSET_FEATURES_QCOM;
			fdmo_features_qcom.pNext = next_features;
			next_features = &fdmo_features_qcom;
		}

		if (enabled_device_extension_names.has(VK_KHR_16BIT_STORAGE_EXTENSION_NAME)) {
			storage_feature.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_16BIT_STORAGE_FEATURES_KHR;
			storage_feature.pNext = next_features;
			next_features = &storage_feature;
		}

		if (enabled_device_extension_names.has(VK_KHR_MULTIVIEW_EXTENSION_NAME)) {
			multiview_features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MULTIVIEW_FEATURES;
			multiview_features.pNext = next_features;
			next_features = &multiview_features;
		}

		if (enabled_device_extension_names.has(
				VK_EXT_PIPELINE_CREATION_CACHE_CONTROL_EXTENSION_NAME)) {
			pipeline_cache_control_features.sType =
				VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PIPELINE_CREATION_CACHE_CONTROL_FEATURES;
			pipeline_cache_control_features.pNext = next_features;
			next_features = &pipeline_cache_control_features;
		}

		if (enabled_device_extension_names.has(VK_KHR_BUFFER_DEVICE_ADDRESS_EXTENSION_NAME)) {
			memory_model_features.sType =
				VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_MEMORY_MODEL_FEATURES;
			memory_model_features.pNext = next_features;
			next_features = &memory_model_features;
		}

		if (enabled_device_extension_names.has(VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME)) {
			acceleration_structure_features.sType =
				VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR;
			acceleration_structure_features.pNext = next_features;
			next_features = &acceleration_structure_features;
		}

		if (enabled_device_extension_names.has(VK_KHR_RAY_TRACING_PIPELINE_EXTENSION_NAME)) {
			raytracing_pipeline_features.sType =
				VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_TRACING_PIPELINE_FEATURES_KHR;
			raytracing_pipeline_features.pNext = next_features;
			next_features = &raytracing_pipeline_features;
		}

		if (enabled_device_extension_names.has(VK_NV_RAY_TRACING_VALIDATION_EXTENSION_NAME)) {
			raytracing_validation_features.sType =
				VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_TRACING_VALIDATION_FEATURES_NV;
			raytracing_validation_features.pNext = next_features;
			next_features = &raytracing_validation_features;
		}

		if (enabled_device_extension_names.has(VK_KHR_SYNCHRONIZATION_2_EXTENSION_NAME)) {
			sync_2_features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SYNCHRONIZATION_2_FEATURES;
			sync_2_features.pNext = next_features;
			next_features = &sync_2_features;
		}

		VkPhysicalDeviceFeatures2 device_features_2 = {};
		device_features_2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
		device_features_2.pNext = next_features;
		functions.GetPhysicalDeviceFeatures2(physical_device, &device_features_2);

		if (use_1_2_features) {
#ifdef MACOS_ENABLED
			ERR_FAIL_COND_V_MSG(!device_features_vk_1_2.shaderSampledImageArrayNonUniformIndexing,
				ERR_CANT_CREATE,
				"Your GPU doesn't support shaderSampledImageArrayNonUniformIndexing which is "
				"required to use the Vulkan-based renderers in Godot.");
#endif
			if (enabled_device_extension_names.has(VK_KHR_SHADER_FLOAT16_INT8_EXTENSION_NAME)) {
				shader_capabilities_shader_float16_is_supported =
					device_features_vk_1_2.shaderFloat16;
				shader_capabilities_shader_int8_is_supported = device_features_vk_1_2.shaderInt8;
			}
			if (enabled_device_extension_names.has(VK_KHR_BUFFER_DEVICE_ADDRESS_EXTENSION_NAME)) {
				buffer_device_address_support = device_features_vk_1_2.bufferDeviceAddress;
			}
			if (enabled_device_extension_names.has(VK_KHR_VULKAN_MEMORY_MODEL_EXTENSION_NAME)) {
				vulkan_memory_model_support = device_features_vk_1_2.vulkanMemoryModel;
				vulkan_memory_model_device_scope_support =
					device_features_vk_1_2.vulkanMemoryModelDeviceScope;
			}
		}
		else {
			if (enabled_device_extension_names.has(VK_KHR_SHADER_FLOAT16_INT8_EXTENSION_NAME)) {
				shader_capabilities_shader_float16_is_supported = shader_features.shaderFloat16;
				shader_capabilities_shader_int8_is_supported = shader_features.shaderInt8;
			}
			if (enabled_device_extension_names.has(VK_KHR_BUFFER_DEVICE_ADDRESS_EXTENSION_NAME)) {
				buffer_device_address_support = buffer_device_address_features.bufferDeviceAddress;
			}
			if (enabled_device_extension_names.has(VK_KHR_VULKAN_MEMORY_MODEL_EXTENSION_NAME)) {
				vulkan_memory_model_support = vulkan_memory_model_features.vulkanMemoryModel;
				vulkan_memory_model_device_scope_support =
					vulkan_memory_model_features.vulkanMemoryModelDeviceScope;
			}
		}

		if (enabled_device_extension_names.has(VK_KHR_FRAGMENT_SHADING_RATE_EXTENSION_NAME)) {
			tuple_get<3>(fsr_capabilities) = fsr_features.pipelineFragmentShadingRate;
			tuple_get<4>(fsr_capabilities) = fsr_features.primitiveFragmentShadingRate;
			tuple_get<5>(fsr_capabilities) = fsr_features.attachmentFragmentShadingRate;
		}

		if (enabled_device_extension_names.has(VK_EXT_FRAGMENT_DENSITY_MAP_EXTENSION_NAME)) {
			tuple_get<3>(fdm_capabilities) = fdm_features.fragmentDensityMap;
			tuple_get<4>(fdm_capabilities) = fdm_features.fragmentDensityMapDynamic;
			tuple_get<5>(fdm_capabilities) =
				fdm_features.fragmentDensityMapNonSubsampledImages;
		}

		if (enabled_device_extension_names.has(
				VK_QCOM_FRAGMENT_DENSITY_MAP_OFFSET_EXTENSION_NAME)) {
			tuple_get<7>(fdm_capabilities) = fdmo_features_qcom.fragmentDensityMapOffset;
		}

		// Multiple VRS techniques can't co-exist during the existence of one device, so we must
		// choose one at creation time and only report one of them as available.
		_choose_vrs_capabilities();

		if (enabled_device_extension_names.has(VK_KHR_MULTIVIEW_EXTENSION_NAME)) {
			multiview_capabilities.first.first = multiview_features.multiview;
			multiview_capabilities.first.second.first =
				multiview_features.multiviewGeometryShader;
			multiview_capabilities.first.second.second =
				multiview_features.multiviewTessellationShader;
		}

		if (enabled_device_extension_names.has(VK_KHR_16BIT_STORAGE_EXTENSION_NAME)) {
			storage_buffer_capabilities_storage_buffer_16_bit_access_is_supported =
				storage_feature.storageBuffer16BitAccess;
			storage_buffer_capabilities_uniform_and_storage_buffer_16_bit_access_is_supported =
				storage_feature.uniformAndStorageBuffer16BitAccess;
			storage_buffer_capabilities_storage_push_constant_16_is_supported =
				storage_feature.storagePushConstant16;
			storage_buffer_capabilities_storage_input_output_16 =
				storage_feature.storageInputOutput16;
		}

		if (enabled_device_extension_names.has(
				VK_EXT_PIPELINE_CREATION_CACHE_CONTROL_EXTENSION_NAME)) {
			pipeline_cache_control_support =
				pipeline_cache_control_features.pipelineCreationCacheControl;
		}

		if (enabled_device_extension_names.has(VK_EXT_DEVICE_FAULT_EXTENSION_NAME)) {
			device_fault_support = true;
		}
#if defined(VK_TRACK_DEVICE_MEMORY)
		if (enabled_device_extension_names.has(VK_EXT_DEVICE_MEMORY_REPORT_EXTENSION_NAME)) {
			device_memory_report_support = true;
		}
#endif

		if (enabled_device_extension_names.has(VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME)) {
			acceleration_structure_capabilities_acceleration_structure_support =
				acceleration_structure_features.accelerationStructure;
		}

		if (enabled_device_extension_names.has(VK_KHR_RAY_TRACING_PIPELINE_EXTENSION_NAME)) {
			raytracing_capabilities_raytracing_pipeline_support =
				raytracing_pipeline_features.rayTracingPipeline;
			raytracing_capabilities_validation =
				raytracing_validation_features.rayTracingValidation;
		}
	}

	if (functions.GetPhysicalDeviceProperties2 != nullptr) {
		void* next_properties = nullptr;
		VkPhysicalDeviceFragmentShadingRatePropertiesKHR fsr_properties = {};
		VkPhysicalDeviceFragmentDensityMapPropertiesEXT fdm_properties = {};
		VkPhysicalDeviceFragmentDensityMapOffsetPropertiesQCOM fdmo_properties = {};
		VkPhysicalDeviceMultiviewProperties multiview_properties = {};
		VkPhysicalDeviceSubgroupProperties subgroup_properties = {};
		VkPhysicalDeviceSubgroupSizeControlProperties subgroup_size_control_properties = {};
		VkPhysicalDeviceAccelerationStructurePropertiesKHR acceleration_structure_properties = {};
		VkPhysicalDeviceRayTracingPipelinePropertiesKHR raytracing_properties = {};
		VkPhysicalDeviceProperties2 physical_device_properties_2 = {};

		const bool use_1_1_properties = physical_device_properties.apiVersion >= VK_API_VERSION_1_1;
		if (use_1_1_properties) {
			subgroup_properties.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SUBGROUP_PROPERTIES;
			subgroup_properties.pNext = next_properties;
			next_properties = &subgroup_properties;

			subgroup_capabilities_size_control_is_supported =
				enabled_device_extension_names.has(VK_EXT_SUBGROUP_SIZE_CONTROL_EXTENSION_NAME);
			if (subgroup_capabilities_size_control_is_supported) {
				subgroup_size_control_properties.sType =
					VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SUBGROUP_SIZE_CONTROL_PROPERTIES;
				subgroup_size_control_properties.pNext = next_properties;
				next_properties = &subgroup_size_control_properties;
			}
		}

		if (multiview_capabilities.first.first) {
			multiview_properties.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MULTIVIEW_PROPERTIES;
			multiview_properties.pNext = next_properties;
			next_properties = &multiview_properties;
		}

		if (tuple_get<5>(fsr_capabilities)) {
			fsr_properties.sType =
				VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_SHADING_RATE_PROPERTIES_KHR;
			fsr_properties.pNext = next_properties;
			next_properties = &fsr_properties;
		}

		if (tuple_get<3>(fdm_capabilities)) {
			fdm_properties.sType =
				VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_DENSITY_MAP_PROPERTIES_EXT;
			fdm_properties.pNext = next_properties;
			next_properties = &fdm_properties;
		}

		if (tuple_get<7>(fdm_capabilities)) {
			fdmo_properties.sType =
				VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_DENSITY_MAP_OFFSET_PROPERTIES_QCOM;
			fdmo_properties.pNext = next_properties;
			next_properties = &fdmo_properties;
		}

		if (acceleration_structure_capabilities_acceleration_structure_support) {
			acceleration_structure_properties.sType =
				VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_PROPERTIES_KHR;
			acceleration_structure_properties.pNext = next_properties;
			next_properties = &acceleration_structure_properties;
		}

		if (raytracing_capabilities_raytracing_pipeline_support) {
			raytracing_properties.sType =
				VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_TRACING_PIPELINE_PROPERTIES_KHR;
			raytracing_properties.pNext = next_properties;
			next_properties = &raytracing_properties;
		}

		physical_device_properties_2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2;
		physical_device_properties_2.pNext = next_properties;
		functions.GetPhysicalDeviceProperties2(physical_device, &physical_device_properties_2);

		subgroup_capabilities_size = subgroup_properties.subgroupSize;
		subgroup_capabilities_min_size = subgroup_properties.subgroupSize;
		subgroup_capabilities_max_size = subgroup_properties.subgroupSize;
		subgroup_capabilities_supported_stages = subgroup_properties.supportedStages;
		subgroup_capabilities_supported_operations = subgroup_properties.supportedOperations;

		// Note: quadOperationsInAllStages will be true if:
		// - supportedStages has VK_SHADER_STAGE_ALL_GRAPHICS + VK_SHADER_STAGE_COMPUTE_BIT.
		// - supportedOperations has VK_SUBGROUP_FEATURE_QUAD_BIT.
		subgroup_capabilities_quad_operations_in_all_stages =
			subgroup_properties.quadOperationsInAllStages;

		if (subgroup_capabilities_size_control_is_supported &&
			(subgroup_size_control_properties.requiredSubgroupSizeStages &
				VK_SHADER_STAGE_COMPUTE_BIT)) {
			subgroup_capabilities_min_size = subgroup_size_control_properties.minSubgroupSize;
			subgroup_capabilities_max_size = subgroup_size_control_properties.maxSubgroupSize;
		}

		if (tuple_get<3>(fsr_capabilities) || tuple_get<4>(fsr_capabilities) ||
			tuple_get<5>(fsr_capabilities)) {
			print_verbose("- Vulkan Fragment Shading Rate supported:");
			if (tuple_get<3>(fsr_capabilities)) {
				print_verbose("  Pipeline fragment shading rate");
			}
			if (tuple_get<4>(fsr_capabilities)) {
				print_verbose("  Primitive fragment shading rate");
			}
			if (tuple_get<5>(fsr_capabilities)) {
				// TODO: Expose these somehow to the end user.
				tuple_get<0>(fsr_capabilities).x =
					fsr_properties.minFragmentShadingRateAttachmentTexelSize.width;
				tuple_get<0>(fsr_capabilities).y =
					fsr_properties.minFragmentShadingRateAttachmentTexelSize.height;
				tuple_get<1>(fsr_capabilities).x =
					fsr_properties.maxFragmentShadingRateAttachmentTexelSize.width;
				tuple_get<1>(fsr_capabilities).y =
					fsr_properties.maxFragmentShadingRateAttachmentTexelSize.height;
				tuple_get<2>(fsr_capabilities).x =
					fsr_properties.maxFragmentSize.width; // either 4 or 8
				tuple_get<2>(fsr_capabilities).y =
					fsr_properties.maxFragmentSize.height; // generally the same as width

				print_verbose(
					String("  Attachment fragment shading rate") + String(", min texel size: (") +
					itos(tuple_get<0>(fsr_capabilities).x) + String(", ") +
					itos(tuple_get<0>(fsr_capabilities).y) + String(")") +
					String(", max texel size: (") + itos(tuple_get<1>(fsr_capabilities).x) +
					String(", ") + itos(tuple_get<1>(fsr_capabilities).y) + String(")") +
					String(", max fragment size: (") + itos(tuple_get<2>(fsr_capabilities).x) +
					String(", ") + itos(tuple_get<2>(fsr_capabilities).y) + String(")"));
			}

		}
		else {
			print_verbose("- Vulkan Variable Rate Shading not supported");
		}

		if (tuple_get<3>(fdm_capabilities) ||
			tuple_get<4>(fdm_capabilities) ||
			tuple_get<5>(fdm_capabilities)) {
			tuple_get<0>(fdm_capabilities).x = fdm_properties.minFragmentDensityTexelSize.width;
			tuple_get<0>(fdm_capabilities).y = fdm_properties.minFragmentDensityTexelSize.height;
			tuple_get<1>(fdm_capabilities).x = fdm_properties.maxFragmentDensityTexelSize.width;
			tuple_get<1>(fdm_capabilities).y = fdm_properties.maxFragmentDensityTexelSize.height;
			tuple_get<6>(fdm_capabilities) = fdm_properties.fragmentDensityInvocations;

			print_verbose(String("- Vulkan Fragment Density Map supported") +
						  String(", min texel size: (") + itos(tuple_get<0>(fdm_capabilities).x) +
						  String(", ") + itos(tuple_get<0>(fdm_capabilities).y) + String(")") +
						  String(", max texel size: (") + itos(tuple_get<1>(fdm_capabilities).x) +
						  String(", ") + itos(tuple_get<1>(fdm_capabilities).y) + String(")"));

			if (tuple_get<4>(fdm_capabilities)) {
				print_verbose("  - dynamic fragment density map supported");
			}

			if (tuple_get<5>(fdm_capabilities)) {
				print_verbose("  - non-subsampled images supported");
			}
		}
		else {
			print_verbose("- Vulkan Fragment Density Map not supported");
		}

		if (tuple_get<7>(fdm_capabilities)) {
			print_verbose("- Vulkan Fragment Density Map Offset supported");

			tuple_get<2>(fdm_capabilities).x =
				fdmo_properties.fragmentDensityOffsetGranularity.width;
			tuple_get<2>(fdm_capabilities).y =
				fdmo_properties.fragmentDensityOffsetGranularity.height;

			print_verbose(vformat("  Offset granularity: (%d, %d)",
				tuple_get<2>(fdm_capabilities).x, tuple_get<2>(fdm_capabilities).y));
		}
		else if (use_fdm_offsets) {
			print_verbose("- Vulkan Fragment Density Map Offset not supported");
		}

		if (multiview_capabilities.first.first) {
			multiview_capabilities.second.first = multiview_properties.maxMultiviewViewCount;
			multiview_capabilities.second.second =
				multiview_properties.maxMultiviewInstanceIndex;

			print_verbose("- Vulkan multiview supported:");
			print_verbose("  max view count: " + itos(multiview_capabilities.second.first));
			print_verbose("  max instances: " + itos(multiview_capabilities.second.second));
		}
		else {
			print_verbose("- Vulkan multiview not supported");
		}

		print_verbose("- Vulkan subgroup:");
		print_verbose("  size: " + itos(subgroup_capabilities_size));
		print_verbose("  min size: " + itos(subgroup_capabilities_min_size));
		print_verbose("  max size: " + itos(subgroup_capabilities_max_size));
		print_verbose("  stages: " + subgroup_capabilities_supported_stages_desc());
		print_verbose("  supported ops: " + subgroup_capabilities_supported_operations_desc());
		if (subgroup_capabilities_quad_operations_in_all_stages) {
			print_verbose("  quad operations in all stages");
		}

		if (acceleration_structure_capabilities_acceleration_structure_support) {
			print_verbose("- Vulkan Acceleration Structure supported");
			acceleration_structure_capabilities_min_acceleration_structure_scratch_offset_alignment =
				acceleration_structure_properties.minAccelerationStructureScratchOffsetAlignment;
			print_verbose("  min acceleration structure scratch offset alignment: " +
						  itos(acceleration_structure_capabilities_min_acceleration_structure_scratch_offset_alignment));
		}
		else {
			print_verbose("- Vulkan Acceleration Structure not supported");
		}

		if (raytracing_capabilities_raytracing_pipeline_support) {
			raytracing_capabilities_shader_group_handle_size =
				raytracing_properties.shaderGroupHandleSize;
			raytracing_capabilities_shader_group_handle_alignment =
				raytracing_properties.shaderGroupHandleAlignment;
			raytracing_capabilities_shader_group_handle_size_aligned =
				_align_up(raytracing_capabilities_shader_group_handle_size,
					raytracing_capabilities_shader_group_handle_alignment);
			raytracing_capabilities_shader_group_base_alignment =
				raytracing_properties.shaderGroupBaseAlignment;

			print_verbose("- Vulkan Raytracing supported");
			print_verbose("  shader group handle size: " +
						  itos(raytracing_capabilities_shader_group_handle_size));
			print_verbose("  shader group handle alignment: " +
						  itos(raytracing_capabilities_shader_group_handle_alignment));
			print_verbose("  shader group handle size aligned: " +
						  itos(raytracing_capabilities_shader_group_handle_size_aligned));
			print_verbose("  shader group base alignment: " +
						  itos(raytracing_capabilities_shader_group_base_alignment));
		}
		else {
			print_verbose("- Vulkan Raytracing not supported");
		}
	}

	return OK;
}

void RenderingDeviceDriverVulkan::_choose_vrs_capabilities()
{
	bool prefer_fdm_on_qualcomm =
		physical_device_properties.vendorID == RenderingContextDriver::Vendor::VENDOR_QUALCOMM;
	if (tuple_get<3>(fdm_capabilities) &&
		(!tuple_get<5>(fsr_capabilities) || prefer_fdm_on_qualcomm)) {
		// If available, we prefer using fragment density maps on Qualcomm as they adjust tile
		// distribution when using this technique. Performance as a result is higher than when using
		// fragment shading rate.
		fsr_capabilities = FragmentShadingRateCapabilities();
	}
	else if (tuple_get<5>(fsr_capabilities)) {
		// Disable any possibility of fragment density maps being used.
		fdm_capabilities = FragmentDensityMapCapabilities();
	}
	else {
		// Do not report or enable any VRS capabilities if attachment is not supported.
		fsr_capabilities = FragmentShadingRateCapabilities();
		fdm_capabilities = FragmentDensityMapCapabilities();
	}
}

Error RenderingDeviceDriverVulkan::_add_queue_create_info(
	LocalVector<VkDeviceQueueCreateInfo>& r_queue_create_info)
{
	uint32_t queue_family_count = queue_family_properties.size();
	queue_families.resize(queue_family_count);

	VkQueueFlags queue_flags_mask =
		VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT | VK_QUEUE_TRANSFER_BIT;
	const uint32_t max_queue_count_per_family = 1;
	static const float queue_priorities[max_queue_count_per_family] = {};
	for (uint32_t i = 0; i < queue_family_count; i++) {
		if ((queue_family_properties[i].queueFlags & queue_flags_mask) == 0) {
			// We ignore creating queues in families that don't support any of the operations we
			// require.
			continue;
		}

		VkDeviceQueueCreateInfo create_info = {};
		create_info.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
		create_info.queueFamilyIndex = i;
		create_info.queueCount =
			MIN(queue_family_properties[i].queueCount, max_queue_count_per_family);
		create_info.pQueuePriorities = queue_priorities;
		r_queue_create_info.push_back(create_info);

		// Prepare the vectors where the queues will be filled out.
		queue_families[i].resize(create_info.queueCount);
	}

	return OK;
}

Error RenderingDeviceDriverVulkan::_initialize_device(
	const LocalVector<VkDeviceQueueCreateInfo>& p_queue_create_info)
{
	TightLocalVector<const char*> enabled_extension_names;
	enabled_extension_names.reserve(enabled_device_extension_names.size());
	for (const CharString& extension_name : enabled_device_extension_names) {
		enabled_extension_names.push_back(extension_name.ptr());
	}

	void* create_info_next = nullptr;
	VkPhysicalDeviceShaderFloat16Int8FeaturesKHR shader_features = {};
	shader_features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_FLOAT16_INT8_FEATURES_KHR;
	shader_features.pNext = create_info_next;
	shader_features.shaderFloat16 = shader_capabilities_shader_float16_is_supported;
	shader_features.shaderInt8 = shader_capabilities_shader_int8_is_supported;
	create_info_next = &shader_features;

	VkPhysicalDeviceBufferDeviceAddressFeaturesKHR buffer_device_address_features = {};
	if (buffer_device_address_support) {
		buffer_device_address_features.sType =
			VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_BUFFER_DEVICE_ADDRESS_FEATURES_KHR;
		buffer_device_address_features.pNext = create_info_next;
		buffer_device_address_features.bufferDeviceAddress = buffer_device_address_support;
		create_info_next = &buffer_device_address_features;
	}

	VkPhysicalDeviceVulkanMemoryModelFeaturesKHR vulkan_memory_model_features = {};
	if (vulkan_memory_model_support && vulkan_memory_model_device_scope_support) {
		vulkan_memory_model_features.sType =
			VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_MEMORY_MODEL_FEATURES_KHR;
		vulkan_memory_model_features.pNext = create_info_next;
		vulkan_memory_model_features.vulkanMemoryModel = vulkan_memory_model_support;
		vulkan_memory_model_features.vulkanMemoryModelDeviceScope =
			vulkan_memory_model_device_scope_support;
		create_info_next = &vulkan_memory_model_features;
	}

	VkPhysicalDeviceFragmentShadingRateFeaturesKHR fsr_features = {};
	if (tuple_get<3>(fsr_capabilities) || tuple_get<4>(fsr_capabilities) ||
		tuple_get<5>(fsr_capabilities)) {
		fsr_features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_SHADING_RATE_FEATURES_KHR;
		fsr_features.pNext = create_info_next;
		fsr_features.pipelineFragmentShadingRate = tuple_get<3>(fsr_capabilities);
		fsr_features.primitiveFragmentShadingRate = tuple_get<4>(fsr_capabilities);
		fsr_features.attachmentFragmentShadingRate = tuple_get<5>(fsr_capabilities);
		create_info_next = &fsr_features;
	}

	VkPhysicalDeviceFragmentDensityMapFeaturesEXT fdm_features = {};
	if (tuple_get<3>(fdm_capabilities) || tuple_get<4>(fdm_capabilities) ||
		tuple_get<5>(fdm_capabilities)) {
		fdm_features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_DENSITY_MAP_FEATURES_EXT;
		fdm_features.pNext = create_info_next;
		fdm_features.fragmentDensityMap = tuple_get<3>(fdm_capabilities);
		fdm_features.fragmentDensityMapDynamic = tuple_get<4>(fdm_capabilities);
		fdm_features.fragmentDensityMapNonSubsampledImages =
			tuple_get<5>(fdm_capabilities);
		create_info_next = &fdm_features;
	}

	VkPhysicalDeviceFragmentDensityMapOffsetFeaturesQCOM fdm_offset_features = {};
	if (tuple_get<7>(fdm_capabilities)) {
		fdm_offset_features.sType =
			VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_DENSITY_MAP_OFFSET_FEATURES_QCOM;
		fdm_offset_features.pNext = create_info_next;
		fdm_offset_features.fragmentDensityMapOffset = VK_TRUE;
		create_info_next = &fdm_offset_features;
	}

	VkPhysicalDevicePipelineCreationCacheControlFeatures pipeline_cache_control_features = {};
	if (pipeline_cache_control_support) {
		pipeline_cache_control_features.sType =
			VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PIPELINE_CREATION_CACHE_CONTROL_FEATURES;
		pipeline_cache_control_features.pNext = create_info_next;
		pipeline_cache_control_features.pipelineCreationCacheControl =
			pipeline_cache_control_support;
		create_info_next = &pipeline_cache_control_features;
	}

	VkPhysicalDeviceFaultFeaturesEXT device_fault_features = {};
	if (device_fault_support) {
		device_fault_features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FAULT_FEATURES_EXT;
		device_fault_features.pNext = create_info_next;
		create_info_next = &device_fault_features;
	}

#if defined(VK_TRACK_DEVICE_MEMORY)
	VkDeviceDeviceMemoryReportCreateInfoEXT memory_report_info = {};
	if (device_memory_report_support) {
		memory_report_info.sType = VK_STRUCTURE_TYPE_DEVICE_DEVICE_MEMORY_REPORT_CREATE_INFO_EXT;
		memory_report_info.pfnUserCallback = RenderingContextDriverVulkan::memory_report_callback;
		memory_report_info.pNext = create_info_next;
		memory_report_info.flags = 0;
		memory_report_info.pUserData = this;

		create_info_next = &memory_report_info;
	}
#endif

	VkPhysicalDeviceAccelerationStructureFeaturesKHR acceleration_structure_features = {};
	if (acceleration_structure_capabilities_acceleration_structure_support) {
		acceleration_structure_features.sType =
			VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR;
		acceleration_structure_features.pNext = create_info_next;
		acceleration_structure_features.accelerationStructure =
			acceleration_structure_capabilities_acceleration_structure_support;
		create_info_next = &acceleration_structure_features;
	}

	VkPhysicalDeviceRayTracingPipelineFeaturesKHR raytracing_pipeline_features = {};
	if (raytracing_capabilities_raytracing_pipeline_support) {
		raytracing_pipeline_features.sType =
			VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_TRACING_PIPELINE_FEATURES_KHR;
		raytracing_pipeline_features.pNext = create_info_next;
		raytracing_pipeline_features.rayTracingPipeline =
			raytracing_capabilities_raytracing_pipeline_support;
		create_info_next = &raytracing_pipeline_features;
	}

	VkPhysicalDeviceRayTracingValidationFeaturesNV raytracing_validation_features = {};
	if (raytracing_capabilities_validation) {
		raytracing_validation_features.sType =
			VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_TRACING_VALIDATION_FEATURES_NV;
		raytracing_validation_features.pNext = create_info_next;
		raytracing_validation_features.rayTracingValidation = raytracing_capabilities_validation;
		create_info_next = &raytracing_validation_features;
	}

	VkPhysicalDeviceVulkan11Features vulkan_1_1_features = {};
	VkPhysicalDevice16BitStorageFeaturesKHR storage_features = {};
	VkPhysicalDeviceMultiviewFeatures multiview_features = {};
	const bool enable_1_2_features = physical_device_properties.apiVersion >= VK_API_VERSION_1_2;
	if (enable_1_2_features) {
		// In Vulkan 1.2 and newer we use a newer struct to enable various features.
		vulkan_1_1_features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES;
		vulkan_1_1_features.pNext = create_info_next;
		vulkan_1_1_features.storageBuffer16BitAccess =
			storage_buffer_capabilities_storage_buffer_16_bit_access_is_supported;
		vulkan_1_1_features.uniformAndStorageBuffer16BitAccess =
			storage_buffer_capabilities_uniform_and_storage_buffer_16_bit_access_is_supported;
		vulkan_1_1_features.storagePushConstant16 =
			storage_buffer_capabilities_storage_push_constant_16_is_supported;
		vulkan_1_1_features.storageInputOutput16 =
			storage_buffer_capabilities_storage_input_output_16;
		vulkan_1_1_features.multiview = multiview_capabilities.first.first;
		vulkan_1_1_features.multiviewGeometryShader =
			multiview_capabilities.first.second.first;
		vulkan_1_1_features.multiviewTessellationShader =
			multiview_capabilities.first.second.second;
		vulkan_1_1_features.variablePointersStorageBuffer = 0;
		vulkan_1_1_features.variablePointers = 0;
		vulkan_1_1_features.protectedMemory = 0;
		vulkan_1_1_features.samplerYcbcrConversion = 0;
		vulkan_1_1_features.shaderDrawParameters = 0;
		create_info_next = &vulkan_1_1_features;
	}
	else {
		// On Vulkan 1.0 and 1.1 we use our older structs to initialize these features.
		storage_features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_16BIT_STORAGE_FEATURES_KHR;
		storage_features.pNext = create_info_next;
		storage_features.storageBuffer16BitAccess =
			storage_buffer_capabilities_storage_buffer_16_bit_access_is_supported;
		storage_features.uniformAndStorageBuffer16BitAccess =
			storage_buffer_capabilities_uniform_and_storage_buffer_16_bit_access_is_supported;
		storage_features.storagePushConstant16 =
			storage_buffer_capabilities_storage_push_constant_16_is_supported;
		storage_features.storageInputOutput16 = storage_buffer_capabilities_storage_input_output_16;
		create_info_next = &storage_features;

		const bool enable_1_1_features =
			physical_device_properties.apiVersion >= VK_API_VERSION_1_1;
		if (enable_1_1_features) {
			multiview_features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MULTIVIEW_FEATURES;
			multiview_features.pNext = create_info_next;
			multiview_features.multiview = multiview_capabilities.first.first;
			multiview_features.multiviewGeometryShader =
				multiview_capabilities.first.second.first;
			multiview_features.multiviewTessellationShader =
				multiview_capabilities.first.second.second;
			create_info_next = &multiview_features;
		}
	}

	VkDeviceCreateInfo create_info = {};
	create_info.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
	create_info.pNext = create_info_next;
	create_info.queueCreateInfoCount = p_queue_create_info.size();
	create_info.pQueueCreateInfos = p_queue_create_info.ptr();
	create_info.enabledExtensionCount = enabled_extension_names.size();
	create_info.ppEnabledExtensionNames = enabled_extension_names.ptr();
	create_info.pEnabledFeatures = &requested_device_features;

	if (VulkanHooks::is_bound()) {
		bool device_created = VulkanHooks::create_vulkan_device(&create_info, &vk_device);
		ERR_FAIL_COND_V_MSG(!device_created, ERR_CANT_CREATE,
			"Couldn't create a Vulkan device through VulkanHooks.");
	}
	else {
		VkResult err = vkCreateDevice(physical_device, &create_info,
			VKC::get_allocation_callbacks(VK_OBJECT_TYPE_DEVICE), &vk_device);
		ERR_FAIL_COND_V_MSG(err != VK_SUCCESS, ERR_CANT_CREATE,
			vformat("Couldn't create Vulkan device (VkResult error %d).", err));
	}

	for (uint32_t i = 0; i < queue_families.size(); i++) {
		for (uint32_t j = 0; j < queue_families[i].size(); j++) {
			vkGetDeviceQueue(vk_device, i, j, &queue_families[i][j].first.first);
		}
	}

	const RenderingContextDriverVulkan::Functions& functions = context_driver->functions_get();
	if (functions.GetDeviceProcAddr != nullptr) {
		device_functions_CreateSwapchainKHR = PFN_vkCreateSwapchainKHR(
			functions.GetDeviceProcAddr(vk_device, "vkCreateSwapchainKHR"));
		device_functions_DestroySwapchainKHR = PFN_vkDestroySwapchainKHR(
			functions.GetDeviceProcAddr(vk_device, "vkDestroySwapchainKHR"));
		device_functions_GetSwapchainImagesKHR = PFN_vkGetSwapchainImagesKHR(
			functions.GetDeviceProcAddr(vk_device, "vkGetSwapchainImagesKHR"));
		device_functions_AcquireNextImageKHR = PFN_vkAcquireNextImageKHR(
			functions.GetDeviceProcAddr(vk_device, "vkAcquireNextImageKHR"));
		device_functions_QueuePresentKHR =
			PFN_vkQueuePresentKHR(functions.GetDeviceProcAddr(vk_device, "vkQueuePresentKHR"));

		if (enabled_device_extension_names.has(VK_KHR_CREATE_RENDERPASS_2_EXTENSION_NAME)) {
			device_functions_CreateRenderPass2KHR = PFN_vkCreateRenderPass2KHR(
				functions.GetDeviceProcAddr(vk_device, "vkCreateRenderPass2KHR"));
			device_functions_EndRenderPass2KHR = PFN_vkCmdEndRenderPass2KHR(
				functions.GetDeviceProcAddr(vk_device, "vkCmdEndRenderPass2KHR"));
		}

		// Debug marker extensions.
		if (enabled_device_extension_names.has(VK_EXT_DEBUG_MARKER_EXTENSION_NAME)) {
			device_functions_CmdDebugMarkerBeginEXT =
				(PFN_vkCmdDebugMarkerBeginEXT)functions.GetDeviceProcAddr(
					vk_device, "vkCmdDebugMarkerBeginEXT");
			device_functions_CmdDebugMarkerEndEXT =
				(PFN_vkCmdDebugMarkerEndEXT)functions.GetDeviceProcAddr(
					vk_device, "vkCmdDebugMarkerEndEXT");
			device_functions_CmdDebugMarkerInsertEXT =
				(PFN_vkCmdDebugMarkerInsertEXT)functions.GetDeviceProcAddr(
					vk_device, "vkCmdDebugMarkerInsertEXT");
			device_functions_DebugMarkerSetObjectNameEXT =
				(PFN_vkDebugMarkerSetObjectNameEXT)functions.GetDeviceProcAddr(
					vk_device, "vkDebugMarkerSetObjectNameEXT");
		}

		// Debug device fault extension.
		if (device_fault_support) {
			device_functions_GetDeviceFaultInfoEXT =
				(PFN_vkGetDeviceFaultInfoEXT)functions.GetDeviceProcAddr(
					vk_device, "vkGetDeviceFaultInfoEXT");
		}

		// Device raytracing extensions.
		if (enabled_device_extension_names.has(VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME)) {
			device_functions_CreateAccelerationStructureKHR = PFN_vkCreateAccelerationStructureKHR(
				functions.GetDeviceProcAddr(vk_device, "vkCreateAccelerationStructureKHR"));
			device_functions_DestroyAccelerationStructureKHR =
				PFN_vkDestroyAccelerationStructureKHR(
					functions.GetDeviceProcAddr(vk_device, "vkDestroyAccelerationStructureKHR"));
			device_functions_GetAccelerationStructureBuildSizesKHR =
				PFN_vkGetAccelerationStructureBuildSizesKHR(functions.GetDeviceProcAddr(
					vk_device, "vkGetAccelerationStructureBuildSizesKHR"));
			device_functions_CmdBuildAccelerationStructuresKHR =
				PFN_vkCmdBuildAccelerationStructuresKHR(
					functions.GetDeviceProcAddr(vk_device, "vkCmdBuildAccelerationStructuresKHR"));
		}

		if (enabled_device_extension_names.has(VK_KHR_RAY_TRACING_PIPELINE_EXTENSION_NAME)) {
			device_functions_CreateRaytracingPipelinesKHR = PFN_vkCreateRayTracingPipelinesKHR(
				functions.GetDeviceProcAddr(vk_device, "vkCreateRayTracingPipelinesKHR"));
			device_functions_GetRayTracingShaderGroupHandlesKHR =
				PFN_vkGetRayTracingShaderGroupHandlesKHR(
					functions.GetDeviceProcAddr(vk_device, "vkGetRayTracingShaderGroupHandlesKHR"));
			device_functions_CmdTraceRaysKHR =
				PFN_vkCmdTraceRaysKHR(functions.GetDeviceProcAddr(vk_device, "vkCmdTraceRaysKHR"));
		}
	}

	return OK;
}

Error RenderingDeviceDriverVulkan::_initialize_allocator()
{
	VmaAllocatorCreateInfo allocator_info = {};
	allocator_info.physicalDevice = physical_device;
	allocator_info.device = vk_device;
	allocator_info.instance = context_driver->instance_get();
	const bool use_1_3_features = physical_device_properties.apiVersion >= VK_API_VERSION_1_3;
	if (use_1_3_features) {
		allocator_info.flags = Utils::set_flag(allocator_info.flags, VMA_ALLOCATOR_CREATE_KHR_MAINTENANCE5_BIT);
	}
	if (buffer_device_address_support) {
		allocator_info.flags = Utils::set_flag(allocator_info.flags, VMA_ALLOCATOR_CREATE_BUFFER_DEVICE_ADDRESS_BIT);
	}
	VkResult err = vmaCreateAllocator(&allocator_info, &allocator);
	ERR_FAIL_COND_V_MSG(err, ERR_CANT_CREATE,
		vformat("Couldn't create Vulkan memory allocator (VkResult error %d).", err));

	return OK;
}

Error RenderingDeviceDriverVulkan::_initialize_pipeline_cache()
{
	pipelines_cache_buffer.resize(sizeof(PipelineCacheHeader));
	PipelineCacheHeader* header = (PipelineCacheHeader*)(pipelines_cache_buffer.ptrw());
	*header = {};
	header->magic = 868 + VK_PIPELINE_CACHE_HEADER_VERSION_ONE;
	header->device_id = physical_device_properties.deviceID;
	header->vendor_id = physical_device_properties.vendorID;
	header->driver_version = physical_device_properties.driverVersion;
	memcpy(header->uuid, physical_device_properties.pipelineCacheUUID, VK_UUID_SIZE);
	header->driver_abi = sizeof(void*);

	pipeline_cache_id =
		String::hex_encode_buffer(physical_device_properties.pipelineCacheUUID, VK_UUID_SIZE);
	pipeline_cache_id += "-driver-" + itos(physical_device_properties.driverVersion);

	return OK;
}

static void _convert_subpass_attachments(const VkAttachmentReference2* p_attachment_references_2,
	uint32_t p_attachment_references_count,
	TightLocalVector<VkAttachmentReference>& r_attachment_references)
{
	r_attachment_references.resize(p_attachment_references_count);
	for (uint32_t i = 0; i < p_attachment_references_count; i++) {
		// Ignore sType, pNext and aspectMask (which is currently unused).
		r_attachment_references[i].attachment = p_attachment_references_2[i].attachment;
		r_attachment_references[i].layout = p_attachment_references_2[i].layout;
	}
}

VkResult RenderingDeviceDriverVulkan::_create_render_pass(VkDevice p_device,
	const VkRenderPassCreateInfo2* p_create_info, const VkAllocationCallbacks* p_allocator,
	VkRenderPass* p_render_pass)
{
	if (device_functions_CreateRenderPass2KHR != nullptr) {
		return device_functions_CreateRenderPass2KHR(
			p_device, p_create_info, p_allocator, p_render_pass);
	}
	else {
		// Compatibility fallback with regular create render pass but by converting the inputs from
		// the newer version to the older one.
		TightLocalVector<VkAttachmentDescription> attachments;
		attachments.resize(p_create_info->attachmentCount);
		for (uint32_t i = 0; i < p_create_info->attachmentCount; i++) {
			// Ignores sType and pNext from the attachment.
			const VkAttachmentDescription2& src = p_create_info->pAttachments[i];
			VkAttachmentDescription& dst = attachments[i];
			dst.flags = src.flags;
			dst.format = src.format;
			dst.samples = src.samples;
			dst.loadOp = src.loadOp;
			dst.storeOp = src.storeOp;
			dst.stencilLoadOp = src.stencilLoadOp;
			dst.stencilStoreOp = src.stencilStoreOp;
			dst.initialLayout = src.initialLayout;
			dst.finalLayout = src.finalLayout;
		}

		const uint32_t attachment_vectors_per_subpass = 4;
		TightLocalVector<TightLocalVector<VkAttachmentReference>> subpasses_attachments;
		TightLocalVector<VkSubpassDescription> subpasses;
		subpasses_attachments.resize(p_create_info->subpassCount * attachment_vectors_per_subpass);
		subpasses.resize(p_create_info->subpassCount);

		for (uint32_t i = 0; i < p_create_info->subpassCount; i++) {
			const uint32_t vector_base_index = i * attachment_vectors_per_subpass;
			const uint32_t input_attachments_index = vector_base_index + 0;
			const uint32_t color_attachments_index = vector_base_index + 1;
			const uint32_t resolve_attachments_index = vector_base_index + 2;
			const uint32_t depth_attachment_index = vector_base_index + 3;
			_convert_subpass_attachments(p_create_info->pSubpasses[i].pInputAttachments,
				p_create_info->pSubpasses[i].inputAttachmentCount,
				subpasses_attachments[input_attachments_index]);
			_convert_subpass_attachments(p_create_info->pSubpasses[i].pColorAttachments,
				p_create_info->pSubpasses[i].colorAttachmentCount,
				subpasses_attachments[color_attachments_index]);
			_convert_subpass_attachments(p_create_info->pSubpasses[i].pResolveAttachments,
				(p_create_info->pSubpasses[i].pResolveAttachments != nullptr)
					? p_create_info->pSubpasses[i].colorAttachmentCount
					: 0,
				subpasses_attachments[resolve_attachments_index]);
			_convert_subpass_attachments(p_create_info->pSubpasses[i].pDepthStencilAttachment,
				(p_create_info->pSubpasses[i].pDepthStencilAttachment != nullptr) ? 1 : 0,
				subpasses_attachments[depth_attachment_index]);

			// Ignores sType and pNext from the subpass.
			const VkSubpassDescription2& src_subpass = p_create_info->pSubpasses[i];
			VkSubpassDescription& dst_subpass = subpasses[i];
			dst_subpass.flags = src_subpass.flags;
			dst_subpass.pipelineBindPoint = src_subpass.pipelineBindPoint;
			dst_subpass.inputAttachmentCount = src_subpass.inputAttachmentCount;
			dst_subpass.pInputAttachments = subpasses_attachments[input_attachments_index].ptr();
			dst_subpass.colorAttachmentCount = src_subpass.colorAttachmentCount;
			dst_subpass.pColorAttachments = subpasses_attachments[color_attachments_index].ptr();
			dst_subpass.pResolveAttachments =
				subpasses_attachments[resolve_attachments_index].ptr();
			dst_subpass.pDepthStencilAttachment =
				subpasses_attachments[depth_attachment_index].ptr();
			dst_subpass.preserveAttachmentCount = src_subpass.preserveAttachmentCount;
			dst_subpass.pPreserveAttachments = src_subpass.pPreserveAttachments;
		}

		TightLocalVector<VkSubpassDependency> dependencies;
		dependencies.resize(p_create_info->dependencyCount);

		for (uint32_t i = 0; i < p_create_info->dependencyCount; i++) {
			// Ignores sType and pNext from the dependency, and viewMask which is currently unused.
			const VkSubpassDependency2& src_dependency = p_create_info->pDependencies[i];
			VkSubpassDependency& dst_dependency = dependencies[i];
			dst_dependency.srcSubpass = src_dependency.srcSubpass;
			dst_dependency.dstSubpass = src_dependency.dstSubpass;
			dst_dependency.srcStageMask = src_dependency.srcStageMask;
			dst_dependency.dstStageMask = src_dependency.dstStageMask;
			dst_dependency.srcAccessMask = src_dependency.srcAccessMask;
			dst_dependency.dstAccessMask = src_dependency.dstAccessMask;
			dst_dependency.dependencyFlags = src_dependency.dependencyFlags;
		}

		VkRenderPassCreateInfo create_info = {};
		create_info.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
		create_info.pNext = p_create_info->pNext;
		create_info.flags = p_create_info->flags;
		create_info.attachmentCount = attachments.size();
		create_info.pAttachments = attachments.ptr();
		create_info.subpassCount = subpasses.size();
		create_info.pSubpasses = subpasses.ptr();
		create_info.dependencyCount = dependencies.size();
		create_info.pDependencies = dependencies.ptr();
		return vkCreateRenderPass(vk_device, &create_info, p_allocator, p_render_pass);
	}
}

bool RenderingDeviceDriverVulkan::_release_image_semaphore(
	CommandQueue* p_command_queue, uint32_t p_semaphore_index, bool p_release_on_swap_chain)
{
	SwapChain* swap_chain = p_command_queue->image_semaphores_swap_chains[p_semaphore_index];
	if (swap_chain != nullptr) {
		// Clear the swap chain from the command queue's vector.
		p_command_queue->image_semaphores_swap_chains[p_semaphore_index] = nullptr;

		if (p_release_on_swap_chain) {
			// Remove the acquired semaphore from the swap chain's vectors.
			for (uint32_t i = 0; i < swap_chain->command_queues_acquired.size(); i++) {
				if (swap_chain->command_queues_acquired[i] == p_command_queue &&
					swap_chain->command_queues_acquired_semaphores[i] == p_semaphore_index) {
					swap_chain->command_queues_acquired.remove_at(i);
					swap_chain->command_queues_acquired_semaphores.remove_at(i);
					break;
				}
			}
		}

		return true;
	}

	return false;
}

bool RenderingDeviceDriverVulkan::_recreate_image_semaphore(
	CommandQueue* p_command_queue, uint32_t p_semaphore_index, bool p_release_on_swap_chain)
{
	_release_image_semaphore(p_command_queue, p_semaphore_index, p_release_on_swap_chain);

	VkSemaphore semaphore;
	VkSemaphoreCreateInfo create_info = {};
	create_info.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
	VkResult err = vkCreateSemaphore(vk_device, &create_info,
		VKC::get_allocation_callbacks(VK_OBJECT_TYPE_SEMAPHORE), &semaphore);
	ERR_FAIL_COND_V_MSG(err != VK_SUCCESS, false,
		vformat("Couldn't create Vulkan semaphore (VkResult error %d).", err));

	// Indicate the semaphore is free again and destroy the previous one before storing the new one.
	vkDestroySemaphore(vk_device, p_command_queue->image_semaphores[p_semaphore_index],
		VKC::get_allocation_callbacks(VK_OBJECT_TYPE_SEMAPHORE));

	p_command_queue->image_semaphores[p_semaphore_index] = semaphore;
	p_command_queue->free_image_semaphores.push_back(p_semaphore_index);

	return true;
}

// Debug marker extensions.
VkDebugReportObjectTypeEXT RenderingDeviceDriverVulkan::_convert_to_debug_report_objectType(
	VkObjectType p_object_type)
{
	switch (p_object_type) {
	case VK_OBJECT_TYPE_UNKNOWN:
		return VK_DEBUG_REPORT_OBJECT_TYPE_UNKNOWN_EXT;
	case VK_OBJECT_TYPE_INSTANCE:
		return VK_DEBUG_REPORT_OBJECT_TYPE_INSTANCE_EXT;
	case VK_OBJECT_TYPE_PHYSICAL_DEVICE:
		return VK_DEBUG_REPORT_OBJECT_TYPE_PHYSICAL_DEVICE_EXT;
	case VK_OBJECT_TYPE_DEVICE:
		return VK_DEBUG_REPORT_OBJECT_TYPE_DEVICE_EXT;
	case VK_OBJECT_TYPE_QUEUE:
		return VK_DEBUG_REPORT_OBJECT_TYPE_QUEUE_EXT;
	case VK_OBJECT_TYPE_SEMAPHORE:
		return VK_DEBUG_REPORT_OBJECT_TYPE_SEMAPHORE_EXT;
	case VK_OBJECT_TYPE_COMMAND_BUFFER:
		return VK_DEBUG_REPORT_OBJECT_TYPE_COMMAND_BUFFER_EXT;
	case VK_OBJECT_TYPE_FENCE:
		return VK_DEBUG_REPORT_OBJECT_TYPE_FENCE_EXT;
	case VK_OBJECT_TYPE_DEVICE_MEMORY:
		return VK_DEBUG_REPORT_OBJECT_TYPE_DEVICE_MEMORY_EXT;
	case VK_OBJECT_TYPE_BUFFER:
		return VK_DEBUG_REPORT_OBJECT_TYPE_BUFFER_EXT;
	case VK_OBJECT_TYPE_IMAGE:
		return VK_DEBUG_REPORT_OBJECT_TYPE_IMAGE_EXT;
	case VK_OBJECT_TYPE_EVENT:
		return VK_DEBUG_REPORT_OBJECT_TYPE_EVENT_EXT;
	case VK_OBJECT_TYPE_QUERY_POOL:
		return VK_DEBUG_REPORT_OBJECT_TYPE_QUERY_POOL_EXT;
	case VK_OBJECT_TYPE_BUFFER_VIEW:
		return VK_DEBUG_REPORT_OBJECT_TYPE_BUFFER_VIEW_EXT;
	case VK_OBJECT_TYPE_IMAGE_VIEW:
		return VK_DEBUG_REPORT_OBJECT_TYPE_IMAGE_VIEW_EXT;
	case VK_OBJECT_TYPE_SHADER_MODULE:
		return VK_DEBUG_REPORT_OBJECT_TYPE_SHADER_MODULE_EXT;
	case VK_OBJECT_TYPE_PIPELINE_CACHE:
		return VK_DEBUG_REPORT_OBJECT_TYPE_PIPELINE_CACHE_EXT;
	case VK_OBJECT_TYPE_PIPELINE_LAYOUT:
		return VK_DEBUG_REPORT_OBJECT_TYPE_PIPELINE_LAYOUT_EXT;
	case VK_OBJECT_TYPE_RENDER_PASS:
		return VK_DEBUG_REPORT_OBJECT_TYPE_RENDER_PASS_EXT;
	case VK_OBJECT_TYPE_PIPELINE:
		return VK_DEBUG_REPORT_OBJECT_TYPE_PIPELINE_EXT;
	case VK_OBJECT_TYPE_DESCRIPTOR_SET_LAYOUT:
		return VK_DEBUG_REPORT_OBJECT_TYPE_DESCRIPTOR_SET_LAYOUT_EXT;
	case VK_OBJECT_TYPE_SAMPLER:
		return VK_DEBUG_REPORT_OBJECT_TYPE_SAMPLER_EXT;
	case VK_OBJECT_TYPE_DESCRIPTOR_POOL:
		return VK_DEBUG_REPORT_OBJECT_TYPE_DESCRIPTOR_POOL_EXT;
	case VK_OBJECT_TYPE_DESCRIPTOR_SET:
		return VK_DEBUG_REPORT_OBJECT_TYPE_DESCRIPTOR_SET_EXT;
	case VK_OBJECT_TYPE_FRAMEBUFFER:
		return VK_DEBUG_REPORT_OBJECT_TYPE_FRAMEBUFFER_EXT;
	case VK_OBJECT_TYPE_COMMAND_POOL:
		return VK_DEBUG_REPORT_OBJECT_TYPE_COMMAND_POOL_EXT;
	case VK_OBJECT_TYPE_SAMPLER_YCBCR_CONVERSION:
		return VK_DEBUG_REPORT_OBJECT_TYPE_SAMPLER_YCBCR_CONVERSION_EXT;
	case VK_OBJECT_TYPE_DESCRIPTOR_UPDATE_TEMPLATE:
		return VK_DEBUG_REPORT_OBJECT_TYPE_DESCRIPTOR_UPDATE_TEMPLATE_EXT;
	case VK_OBJECT_TYPE_SURFACE_KHR:
		return VK_DEBUG_REPORT_OBJECT_TYPE_SURFACE_KHR_EXT;
	case VK_OBJECT_TYPE_SWAPCHAIN_KHR:
		return VK_DEBUG_REPORT_OBJECT_TYPE_SWAPCHAIN_KHR_EXT;
	case VK_OBJECT_TYPE_DISPLAY_KHR:
		return VK_DEBUG_REPORT_OBJECT_TYPE_DISPLAY_KHR_EXT;
	case VK_OBJECT_TYPE_DISPLAY_MODE_KHR:
		return VK_DEBUG_REPORT_OBJECT_TYPE_DISPLAY_MODE_KHR_EXT;
	case VK_OBJECT_TYPE_DEBUG_REPORT_CALLBACK_EXT:
		return VK_DEBUG_REPORT_OBJECT_TYPE_DEBUG_REPORT_CALLBACK_EXT_EXT;
	case VK_OBJECT_TYPE_CU_MODULE_NVX:
		return VK_DEBUG_REPORT_OBJECT_TYPE_CU_MODULE_NVX_EXT;
	case VK_OBJECT_TYPE_CU_FUNCTION_NVX:
		return VK_DEBUG_REPORT_OBJECT_TYPE_CU_FUNCTION_NVX_EXT;
	case VK_OBJECT_TYPE_ACCELERATION_STRUCTURE_KHR:
		return VK_DEBUG_REPORT_OBJECT_TYPE_ACCELERATION_STRUCTURE_KHR_EXT;
	case VK_OBJECT_TYPE_VALIDATION_CACHE_EXT:
		return VK_DEBUG_REPORT_OBJECT_TYPE_VALIDATION_CACHE_EXT_EXT;
	case VK_OBJECT_TYPE_ACCELERATION_STRUCTURE_NV:
		return VK_DEBUG_REPORT_OBJECT_TYPE_ACCELERATION_STRUCTURE_NV_EXT;
	default:
		break;
	}

	return VK_DEBUG_REPORT_OBJECT_TYPE_UNKNOWN_EXT;
}

void RenderingDeviceDriverVulkan::_set_object_name(
	VkObjectType p_object_type, uint64_t p_object_handle, String p_object_name)
{
	const RenderingContextDriverVulkan::Functions& functions = context_driver->functions_get();
	if (functions.SetDebugUtilsObjectNameEXT != nullptr) {
		CharString obj_data = p_object_name.utf8();
		VkDebugUtilsObjectNameInfoEXT name_info;
		name_info.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_OBJECT_NAME_INFO_EXT;
		name_info.pNext = nullptr;
		name_info.objectType = p_object_type;
		name_info.objectHandle = p_object_handle;
		name_info.pObjectName = obj_data.get_data();
		functions.SetDebugUtilsObjectNameEXT(vk_device, &name_info);
	}
	else if (functions.DebugMarkerSetObjectNameEXT != nullptr) {
		// Debug marker extensions.
		CharString obj_data = p_object_name.utf8();
		VkDebugMarkerObjectNameInfoEXT name_info;
		name_info.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_OBJECT_NAME_INFO_EXT;
		name_info.pNext = nullptr;
		name_info.objectType = _convert_to_debug_report_objectType(p_object_type);
		name_info.object = p_object_handle;
		name_info.pObjectName = obj_data.get_data();
		functions.DebugMarkerSetObjectNameEXT(vk_device, &name_info);
	}
}

Error RenderingDeviceDriverVulkan::initialize(uint32_t p_device_index, uint32_t p_frame_count)
{
	context_device = context_driver->device_get(p_device_index);
	physical_device = context_driver->physical_device_get(p_device_index);
	frame_count = p_frame_count;

	// Copy the queue family properties the context already retrieved.
	uint32_t queue_family_count = context_driver->queue_family_get_count(p_device_index);
	queue_family_properties.resize(queue_family_count);
	for (uint32_t i = 0; i < queue_family_count; i++) {
		queue_family_properties[i] = context_driver->queue_family_get(p_device_index, i);
	}

	Error err = _initialize_device_extensions();
	ERR_FAIL_COND_V_MSG(err != OK, err,
		"Couldn't initialize Vulkan device extensions. This may be caused by an incompatible or "
		"outdated graphics driver.");

	_get_device_properties();

	err = _check_device_features();
	ERR_FAIL_COND_V_MSG(err != OK, err,
		"Couldn't initialize Vulkan device features. This may be caused by an incompatible or "
		"outdated graphics driver.");

	err = _check_device_capabilities();
	ERR_FAIL_COND_V_MSG(err != OK, err,
		"Couldn't initialize Vulkan device capabilities. This may be caused by an incompatible or "
		"outdated graphics driver.");

	LocalVector<VkDeviceQueueCreateInfo> queue_create_info;
	err = _add_queue_create_info(queue_create_info);
	ERR_FAIL_COND_V_MSG(err != OK, err,
		"Couldn't initialize Vulkan device queue. This may be caused by an incompatible or "
		"outdated graphics driver.");

	err = _initialize_device(queue_create_info);
	ERR_FAIL_COND_V_MSG(err != OK, err,
		"Couldn't initialize Vulkan device. This may be caused by an incompatible or outdated "
		"graphics driver.");

	err = _initialize_allocator();
	ERR_FAIL_COND_V_MSG(err != OK, err,
		"Couldn't initialize Vulkan memory allocator. This may be caused by an incompatible or "
		"outdated graphics driver.");

	err = _initialize_pipeline_cache();
	ERR_FAIL_COND_V_MSG(err != OK, err,
		"Couldn't initialize Vulkan pipeline cache. This may be caused by an incompatible or "
		"outdated graphics driver.");

#if defined(DEBUG_ENABLED) || defined(DEV_ENABLED)
	breadcrumb_buffer = buffer_create(2u * sizeof(uint32_t) * BREADCRUMB_BUFFER_ENTRIES,
		BufferUsageBits::BUFFER_USAGE_TRANSFER_TO_BIT,
		MemoryAllocationType::MEMORY_ALLOCATION_TYPE_CPU, UINT64_MAX);
#endif

#if defined(SWAPPY_FRAME_PACING_ENABLED)
	swappy_frame_pacer_enable =
		GLOBAL_GET("display/window/frame_pacing/android/enable_frame_pacing");
	swappy_mode = GLOBAL_GET("display/window/frame_pacing/android/swappy_mode");

	if (VulkanHooks::is_bound()) {
		// Hooks control device creation & possibly presentation
		// (e.g. OpenXR) thus it's too risky to use Swappy.
		swappy_frame_pacer_enable = false;
		OS::print(
			"VulkanHooks detected (e.g. OpenXR): Force-disabling Swappy Frame Pacing.\n");
	}
#endif

	shader_container_format.set_debug_info_enabled(
		Engine::is_generate_spirv_debug_info_enabled());

#if RECORD_PIPELINE_STATISTICS
	pipeline_statistics_file_access =
		FileAccess::open(RECORD_PIPELINE_STATISTICS_PATH, FileAccess::WRITE);
	ERR_FAIL_NULL_V_MSG(pipeline_statistics_file_access, ERR_CANT_CREATE,
		"Couldn't write Vulkan pipeline statistics file.");

	pipeline_statistics_file_access->store_csv_line(
		{"name", "hash", "stage", "spec", "glslang", "re-spirv", "time"});
	pipeline_statistics_file_access->flush();
#endif

	return OK;
}

RDD::CommandQueueFamilyID RenderingDeviceDriverVulkan::command_queue_family_get(
		uint32_t p_cmd_queue_family_bits,
		RenderingContextDriver::SurfaceID p_surface)
{
	VkQueueFlags required_flags = 0;
	if (p_cmd_queue_family_bits & RDD::COMMAND_QUEUE_FAMILY_GRAPHICS_BIT) {
		required_flags = Utils::set_flag(required_flags, VK_QUEUE_GRAPHICS_BIT);
	}
	if (p_cmd_queue_family_bits & RDD::COMMAND_QUEUE_FAMILY_COMPUTE_BIT) {
		required_flags = Utils::set_flag(required_flags, VK_QUEUE_COMPUTE_BIT);
	}
	if (p_cmd_queue_family_bits & RDD::COMMAND_QUEUE_FAMILY_TRANSFER_BIT) {
		required_flags = Utils::set_flag(required_flags, VK_QUEUE_TRANSFER_BIT);
	}

	uint32_t picked_family_index = UINT_MAX;
	uint32_t picked_queue_flags_count = UINT_MAX;

	for (uint32_t i = 0; i < queue_family_properties.size(); i++) {
		if (queue_families[i].is_empty()) {
			// Ignore empty queue families.
			continue;
		}

		// Ensure the queue family supports every required functional capability.
		if ((queue_family_properties[i].queueFlags & required_flags) != required_flags) {
			continue;
		}

		// Present is not an explicit bitflag in VkQueueFlags; it must be queried against the surface.
		if (p_surface != 0 &&
				!context_driver->queue_family_supports_present(physical_device, i, p_surface)) {
			continue;
		}

		// Count the set bits to prefer dedicated queues with the least extraneous functionality.
		uint32_t queue_flags_count = 0;
		for (uint32_t j = 0; j < 32; j++) {
			if (queue_family_properties[i].queueFlags & (1u << j)) {
				queue_flags_count++;
			}
		}

		if (queue_flags_count < picked_queue_flags_count) {
			picked_family_index = i;
			picked_queue_flags_count = queue_flags_count;
		}
	}

	if (picked_family_index >= queue_family_properties.size()) {
		return CommandQueueFamilyID();
	}

	// 0 represents an invalid ID; offset by 1.
	return CommandQueueFamilyID(picked_family_index + 1);
}

RDD::CommandQueueID RenderingDeviceDriverVulkan::command_queue_create(
	CommandQueueFamilyID p_cmd_queue_family, bool p_identify_as_main_queue)
{
	DEV_ASSERT(p_cmd_queue_family.id != 0);

	// Make a virtual queue on top of a real queue. Use the queue from the family with the least
	// amount of virtual queues created.
	uint32_t family_index = p_cmd_queue_family.id - 1;
	TightLocalVector<Queue>& queue_family = queue_families[family_index];
	uint32_t picked_queue_index = UINT_MAX;
	uint32_t picked_virtual_count = UINT_MAX;
	for (uint32_t i = 0; i < queue_family.size(); i++) {
		if (queue_family[i].first.second < picked_virtual_count) {
			picked_queue_index = i;
			picked_virtual_count = queue_family[i].first.second;
		}
	}

	ERR_FAIL_COND_V_MSG(picked_queue_index >= queue_family.size(), CommandQueueID(),
		"Couldn't find a Vulkan command queue in the picked family.");

#if defined(SWAPPY_FRAME_PACING_ENABLED)
	if (swappy_frame_pacer_enable) {
		VkQueue selected_queue;
		vkGetDeviceQueue(vk_device, family_index, picked_queue_index, &selected_queue);
		SwappyVk_setQueueFamilyIndex(vk_device, selected_queue, family_index);
	}
#endif

	// Create the virtual queue.
	CommandQueue* command_queue = memnew(CommandQueue);
	command_queue->queue_family = family_index;
	command_queue->queue_index = picked_queue_index;
	queue_family[picked_queue_index].first.second++;

	// If is was identified as the main queue and a hook is active, indicate it as such to the hook.
	if (p_identify_as_main_queue && VulkanHooks::is_bound()) {
		VulkanHooks::set_direct_queue_family_and_index(family_index, picked_queue_index);
	}

	return CommandQueueID(command_queue);
}

Error RenderingDeviceDriverVulkan::command_queue_execute_and_present(CommandQueueID p_cmd_queue,
	VectorView<SemaphoreID> p_wait_semaphores, VectorView<CommandBufferID> p_cmd_buffers,
	VectorView<SemaphoreID> p_cmd_semaphores, FenceID p_cmd_fence,
	VectorView<SwapChainID> p_swap_chains)
{
	DEV_ASSERT(p_cmd_queue.id != 0);

	VkResult err;
	CommandQueue* command_queue = (CommandQueue*)(p_cmd_queue.id);
	Queue& device_queue = queue_families[command_queue->queue_family][command_queue->queue_index];
	Fence* fence = (Fence*)(p_cmd_fence.id);
	VkFence vk_fence = (fence != nullptr) ? fence->first : VK_NULL_HANDLE;

	thread_local LocalVector<VkSemaphore> wait_semaphores;
	thread_local LocalVector<VkPipelineStageFlags> wait_semaphores_stages;
	wait_semaphores.clear();
	wait_semaphores_stages.clear();

	if (!command_queue->pending_semaphores_for_execute.is_empty()) {
		for (uint32_t i = 0; i < command_queue->pending_semaphores_for_execute.size(); i++) {
			VkSemaphore wait_semaphore =
				command_queue->image_semaphores[command_queue->pending_semaphores_for_execute[i]];
			wait_semaphores.push_back(wait_semaphore);
			wait_semaphores_stages.push_back(VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT);
		}

		command_queue->pending_semaphores_for_execute.clear();
	}

	for (uint32_t i = 0; i < p_wait_semaphores.size(); i++) {
		// FIXME: Allow specifying the stage mask in more detail.
		wait_semaphores.push_back(VkSemaphore(p_wait_semaphores[i].id));
		wait_semaphores_stages.push_back(VK_PIPELINE_STAGE_ALL_COMMANDS_BIT);
	}

	if (!pending_flushes_allocations.is_empty()) {
		// We must do this now, even if p_cmd_buffers is empty; because afterwards
		// pending_flushes_allocations could become dangling. We cannot delay this call for the next
		// frame(s).
		err = vmaFlushAllocations(allocator, pending_flushes_allocations.size(),
			pending_flushes_allocations.ptr(), pending_flushes_offsets.ptr(),
			pending_flushes_sizes.ptr());
		pending_flushes_allocations.clear();
		pending_flushes_offsets.clear();
		pending_flushes_sizes.clear();
		ERR_FAIL_COND_V_MSG(err != VK_SUCCESS, FAILED,
			vformat("Couldn't flush Vulkan memory allocations (VkResult error %d).", err));
	}

	if (p_cmd_buffers.size() > 0) {
		thread_local LocalVector<VkCommandBuffer> command_buffers;
		thread_local LocalVector<VkSemaphore> present_semaphores;
		thread_local LocalVector<VkSemaphore> signal_semaphores;
		command_buffers.clear();
		present_semaphores.clear();
		signal_semaphores.clear();

		for (uint32_t i = 0; i < p_cmd_buffers.size(); i++) {
			const CommandBufferInfo* command_buffer =
				(const CommandBufferInfo*)(p_cmd_buffers[i].id);
			command_buffers.push_back(command_buffer->first);
		}

		for (uint32_t i = 0; i < p_cmd_semaphores.size(); i++) {
			signal_semaphores.push_back(VkSemaphore(p_cmd_semaphores[i].id));
		}

		for (uint32_t i = 0; i < p_swap_chains.size(); i++) {
			const SwapChain* swap_chain = (const SwapChain*)(p_swap_chains[i].id);
			VkSemaphore semaphore = swap_chain->present_semaphores[swap_chain->image_index];
			present_semaphores.push_back(semaphore);
			signal_semaphores.push_back(semaphore);
		}

		VkSubmitInfo submit_info = {};
		submit_info.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
		submit_info.waitSemaphoreCount = wait_semaphores.size();
		submit_info.pWaitSemaphores = wait_semaphores.ptr();
		submit_info.pWaitDstStageMask = wait_semaphores_stages.ptr();
		submit_info.commandBufferCount = command_buffers.size();
		submit_info.pCommandBuffers = command_buffers.ptr();
		submit_info.signalSemaphoreCount = signal_semaphores.size();
		submit_info.pSignalSemaphores = signal_semaphores.ptr();

		device_queue.second.lock();
		err = vkQueueSubmit(device_queue.first.first, 1, &submit_info, vk_fence);
		device_queue.second.unlock();

		if (err == VK_ERROR_DEVICE_LOST) {
			print_lost_device_info();
			CRASH_NOW_MSG(
				"Vulkan device was lost. This could be due to a driver issue, a hardware issue, or "
				"the driver resetting itself because it was unresponsive for too long (TDR).");
		}
		ERR_FAIL_COND_V_MSG(err != VK_SUCCESS, FAILED,
			vformat("Couldn't submit to Vulkan queue (VkResult error %d).", err));

		if (fence != nullptr && !command_queue->pending_semaphores_for_fence.is_empty()) {
			fence->second = command_queue;

			// Indicate to the fence that it should release the semaphores that were waited on this
			// submission the next time the fence is waited on.
			for (uint32_t i = 0; i < command_queue->pending_semaphores_for_fence.size(); i++) {
				command_queue->image_semaphores_for_fences.push_back(
					{fence, command_queue->pending_semaphores_for_fence[i]});
			}

			command_queue->pending_semaphores_for_fence.clear();
		}

		if (!present_semaphores.is_empty()) {
			// If command buffers were executed, swap chains must wait on the present semaphore used
			// by the command queue.
			wait_semaphores = present_semaphores;
		}
	}

	if (p_swap_chains.size() > 0) {
		thread_local LocalVector<VkSwapchainKHR> swapchains;
		thread_local LocalVector<uint32_t> image_indices;
		thread_local LocalVector<VkResult> results;
		swapchains.clear();
		image_indices.clear();

		for (uint32_t i = 0; i < p_swap_chains.size(); i++) {
			SwapChain* swap_chain = (SwapChain*)(p_swap_chains[i].id);
			swapchains.push_back(swap_chain->vk_swapchain);
			DEV_ASSERT(swap_chain->image_index < swap_chain->images.size());
			image_indices.push_back(swap_chain->image_index);
		}

		results.resize(swapchains.size());

		VkPresentInfoKHR present_info = {};
        present_info.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
        present_info.waitSemaphoreCount = wait_semaphores.size();
        present_info.pWaitSemaphores = wait_semaphores.ptr();
		present_info.swapchainCount = swapchains.size();
		present_info.pSwapchains = swapchains.ptr();
		present_info.pImageIndices = image_indices.ptr();
		present_info.pResults = results.ptr();

		device_queue.second.lock();
#if defined(SWAPPY_FRAME_PACING_ENABLED)
		if (swappy_frame_pacer_enable) {
			err = SwappyVk_queuePresent(device_queue.first.first, &present_info);
		}
		else {
			printf("[VK] QueuePresentKHR called for window %d\n", (int)p_window);
			err = device_functions_QueuePresentKHR(device_queue.first.first, &present_info);
			printf("[VK] QueuePresentKHR result = %d\n", (int)err);
		}
#else
		err = device_functions_QueuePresentKHR(device_queue.first.first, &present_info);
#endif

		device_queue.second.unlock();

		// Set the index to an invalid value. If any of the swap chains returned out of date,
		// indicate it should be resized the next time it's acquired.
		bool any_result_is_out_of_date = false;
		for (uint32_t i = 0; i < p_swap_chains.size(); i++) {
			SwapChain* swap_chain = (SwapChain*)(p_swap_chains[i].id);
			swap_chain->image_index = UINT_MAX;
			if (results[i] == VK_ERROR_OUT_OF_DATE_KHR) {
				context_driver->surface_set_needs_resize(swap_chain->surface, true);
				any_result_is_out_of_date = true;
			}
#if !defined(ANDROID_ENABLED)
			else if (results[i] == VK_SUBOPTIMAL_KHR) {
				RenderingContextDriverVulkan::Surface* surface =
					(RenderingContextDriverVulkan::Surface*)(swap_chain->surface);
				VkSurfaceCapabilitiesKHR caps = {};
				if (surface &&
					context_driver->functions_get().GetPhysicalDeviceSurfaceCapabilitiesKHR(
						physical_device, tuple_get<0>(*surface), &caps) == VK_SUCCESS &&
					caps.currentExtent.width != 0xFFFFFFFF &&
					caps.currentExtent.width > 0 && caps.currentExtent.height > 0 &&
					(caps.currentExtent.width != tuple_get<1>(*surface) ||
						caps.currentExtent.height != tuple_get<2>(*surface))) {
					context_driver->surface_set_needs_resize(swap_chain->surface, true);
				}
			}
#endif
		}

		if (any_result_is_out_of_date || err == VK_ERROR_OUT_OF_DATE_KHR) {
			// It is possible for presentation to fail with out of date while acquire might've
			// succeeded previously. This case will be considered a silent failure as it can be
			// triggered easily by resizing a window in the OS natively.
			return FAILED;
		}

		// Handling VK_SUBOPTIMAL_KHR the same as VK_SUCCESS is completely intentional.
		//
		// Godot does not currently support native rotation in Android when creating the swap chain.
		// It intentionally uses VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR instead of the current
		// transform bits available in the surface capabilities. Choosing the transform that leads
		// to optimal presentation leads to distortion that makes the application unusable, as the
		// rotation of all the content is not handled at the moment.
		//
		// VK_SUBOPTIMAL_KHR is accepted as a successful case even if it's not the most efficient
		// solution to work around this problem. This behavior should not be changed unless the swap
		// chain recreation uses the current transform bits, as it'll lead to very low performance
		// in Android by entering an endless loop where it'll always resize the swap chain every
		// frame.

		ERR_FAIL_COND_V_MSG(err != VK_SUCCESS && err != VK_SUBOPTIMAL_KHR, FAILED,
			"Couldn't present to Vulkan queue (VkResult error " + get_vulkan_result(err) + ").");
	}

	return OK;
}

void RenderingDeviceDriverVulkan::command_queue_free(CommandQueueID p_cmd_queue)
{
	DEV_ASSERT(p_cmd_queue);

	CommandQueue* command_queue = (CommandQueue*)(p_cmd_queue.id);

	// Erase all the semaphores used for image acquisition.
	for (VkSemaphore semaphore : command_queue->image_semaphores) {
		vkDestroySemaphore(
			vk_device, semaphore, VKC::get_allocation_callbacks(VK_OBJECT_TYPE_SEMAPHORE));
	}

	// Retrieve the queue family corresponding to the virtual queue.
	DEV_ASSERT(command_queue->queue_family < queue_families.size());
	TightLocalVector<Queue>& queue_family = queue_families[command_queue->queue_family];

	// Decrease the virtual queue count.
	DEV_ASSERT(command_queue->queue_index < queue_family.size());
	DEV_ASSERT(queue_family[command_queue->queue_index].first.second > 0);
	queue_family[command_queue->queue_index].first.second--;

	// Destroy the virtual queue structure.
	memdelete(command_queue);
}

void RenderingDeviceDriverVulkan::on_device_lost() const
{
	if (device_functions_GetDeviceFaultInfoEXT == nullptr) {
		_err_print_error(FUNCTION_STR, __FILE__, __LINE__, "VK_EXT_device_fault not available.");
		return;
	}

	VkDeviceFaultCountsEXT fault_counts = {};
	fault_counts.sType = VK_STRUCTURE_TYPE_DEVICE_FAULT_COUNTS_EXT;
	VkResult vkres = device_functions_GetDeviceFaultInfoEXT(vk_device, &fault_counts, nullptr);

	if (vkres != VK_SUCCESS) {
		_err_print_error(FUNCTION_STR, __FILE__, __LINE__,
			"vkGetDeviceFaultInfoEXT returned " + itos(vkres) +
				" when getting fault count, skipping VK_EXT_device_fault report...");
		return;
	}

	String err_msg;
	VkDeviceFaultInfoEXT fault_info = {};
	fault_info.sType = VK_STRUCTURE_TYPE_DEVICE_FAULT_INFO_EXT;
	fault_info.pVendorInfos =
		fault_counts.vendorInfoCount
			? (VkDeviceFaultVendorInfoEXT*)memalloc(
				  fault_counts.vendorInfoCount * sizeof(VkDeviceFaultVendorInfoEXT))
			: nullptr;
	fault_info.pAddressInfos =
		fault_counts.addressInfoCount
			? (VkDeviceFaultAddressInfoEXT*)memalloc(
				  fault_counts.addressInfoCount * sizeof(VkDeviceFaultAddressInfoEXT))
			: nullptr;
	fault_counts.vendorBinarySize = 0;
	vkres = device_functions_GetDeviceFaultInfoEXT(vk_device, &fault_counts, &fault_info);
	if (vkres != VK_SUCCESS) {
		_err_print_error(FUNCTION_STR, __FILE__, __LINE__,
			"vkGetDeviceFaultInfoEXT returned " + itos(vkres) +
				" when getting fault info, skipping VK_EXT_device_fault report...");
	}
	else {
		err_msg += "** Report from VK_EXT_device_fault **";
		err_msg += "\nDescription: " + String(fault_info.description);
		err_msg += "\nVendor infos:";
		for (uint32_t vd = 0; vd < fault_counts.vendorInfoCount; ++vd) {
			const VkDeviceFaultVendorInfoEXT* vendor_info = &fault_info.pVendorInfos[vd];
			err_msg += "\nInfo " + itos(vd);
			err_msg += "\n   Description: " + String(vendor_info->description);
			err_msg += "\n   Fault code : " + itos(vendor_info->vendorFaultCode);
			err_msg += "\n   Fault data : " + itos(vendor_info->vendorFaultData);
		}

		static constexpr const char* addressTypeNames[] = {
			"NONE",
			"READ_INVALID",
			"WRITE_INVALID",
			"EXECUTE_INVALID",
			"INSTRUCTION_POINTER_UNKNOWN",
			"INSTRUCTION_POINTER_INVALID",
			"INSTRUCTION_POINTER_FAULT",
		};
		err_msg += "\nAddresses info:";
		for (uint32_t ad = 0; ad < fault_counts.addressInfoCount; ++ad) {
			const VkDeviceFaultAddressInfoEXT* addr_info = &fault_info.pAddressInfos[ad];
			// From
			// https://registry.khronos.org/vulkan/specs/1.3-extensions/man/html/VkDeviceFaultAddressInfoEXT.html
			const VkDeviceAddress lower =
				(addr_info->reportedAddress & ~(addr_info->addressPrecision - 1));
			const VkDeviceAddress upper =
				(addr_info->reportedAddress | (addr_info->addressPrecision - 1));
			err_msg += "\nInfo " + itos(ad);
			err_msg += "\n   Type            : " + String(addressTypeNames[addr_info->addressType]);
			err_msg += "\n   Reported address: " + itos(addr_info->reportedAddress);
			err_msg += "\n   Lower address   : " + itos(lower);
			err_msg += "\n   Upper address   : " + itos(upper);
			err_msg += "\n   Precision       : " + itos(addr_info->addressPrecision);
		}
	}

	_err_print_error(FUNCTION_STR, __FILE__, __LINE__, err_msg);

	if (fault_info.pVendorInfos) {
		memfree(fault_info.pVendorInfos);
	}
	if (fault_info.pAddressInfos) {
		memfree(fault_info.pAddressInfos);
	}

	_err_print_error(
		FUNCTION_STR, __FILE__, __LINE__, context_driver->get_driver_and_device_memory_report());
}

void RenderingDeviceDriverVulkan::print_lost_device_info()
{
#if defined(DEBUG_ENABLED) || defined(DEV_ENABLED)
	{
		String error_msg =
			"Printing last known breadcrumbs in reverse order (last executed first).";
		if (!Engine::is_accurate_breadcrumbs_enabled()) {
			error_msg += "\nSome of them might be inaccurate. Try running with "
						 "--accurate-breadcrumbs for precise information.";
		}
		_err_print_error(FUNCTION_STR, __FILE__, __LINE__, error_msg);
	}

	uint8_t* breadcrumb_ptr = nullptr;
	VkResult map_result = VK_SUCCESS;

	vmaFlushAllocation(allocator, ((BufferInfo*)breadcrumb_buffer.id)->allocation_handle, 0,
		BREADCRUMB_BUFFER_ENTRIES * sizeof(uint32_t) * 2u);
	vmaInvalidateAllocation(allocator, ((BufferInfo*)breadcrumb_buffer.id)->allocation_handle, 0,
		BREADCRUMB_BUFFER_ENTRIES * sizeof(uint32_t) * 2u);
	{
		void* ptr = nullptr;
		map_result =
			vmaMapMemory(allocator, ((BufferInfo*)breadcrumb_buffer.id)->allocation_handle, &ptr);
		breadcrumb_ptr = reinterpret_cast<uint8_t*>(ptr);
	}

	if (breadcrumb_ptr && map_result == VK_SUCCESS) {
		uint32_t last_breadcrumb_offset = 0;
		{
			_err_print_error_asap(
				"Searching last breadcrumb. We've sent up to ID: " + itos(breadcrumb_id - 1u));

			// Scan the whole buffer to find the offset with the highest ID.
			// That means that was the last one to be written.
			//
			// We use "breadcrumb_id - id" to account for wraparound.
			// e.g. breadcrumb_id = 2 and id = 4294967294; then 2 - 4294967294 = 4.
			// The one with the smallest difference is the closest to breadcrumb_id, which means
			// it's the last written command.
			uint32_t biggest_id = 0u;
			uint32_t smallest_id_diff = UINT32_MAX;
			const uint32_t* breadcrumb_ptr32 = reinterpret_cast<const uint32_t*>(breadcrumb_ptr);
			for (size_t i = 0u; i < BREADCRUMB_BUFFER_ENTRIES; ++i) {
				const uint32_t id = breadcrumb_ptr32[i * 2u];
				const uint32_t id_diff = breadcrumb_id - id;
				if (id_diff < smallest_id_diff) {
					biggest_id = i;
					smallest_id_diff = id_diff;
				}
			}

			_err_print_error_asap(
				"Last breadcrumb ID found: " + itos(breadcrumb_ptr32[biggest_id * 2u]));

			last_breadcrumb_offset = biggest_id * sizeof(uint32_t) * 2u;
		}

		const size_t entries_to_print = 8u; // Note: The value is arbitrary.
		for (size_t i = 0u; i < entries_to_print; ++i) {
			const uint32_t last_breadcrumb = *reinterpret_cast<uint32_t*>(
				breadcrumb_ptr + last_breadcrumb_offset + sizeof(uint32_t));
			const uint32_t phase = last_breadcrumb & uint32_t(~((1 << 16) - 1));
			const uint32_t user_data = last_breadcrumb & ((1 << 16) - 1);
			String error_msg = "Last known breadcrumb: ";

			switch (phase) {
			case RDC::BreadcrumbMarker::ALPHA_PASS:
				error_msg += "ALPHA_PASS";
				break;
			case RDC::BreadcrumbMarker::BLIT_PASS:
				error_msg += "BLIT_PASS";
				break;
			case RDC::BreadcrumbMarker::DEBUG_PASS:
				error_msg += "DEBUG_PASS";
				break;
			case RDC::BreadcrumbMarker::LIGHTMAPPER_PASS:
				error_msg += "LIGHTMAPPER_PASS";
				break;
			case RDC::BreadcrumbMarker::OPAQUE_PASS:
				error_msg += "OPAQUE_PASS";
				break;
			case RDC::BreadcrumbMarker::POST_PROCESSING_PASS:
				error_msg += "POST_PROCESSING_PASS";
				break;
			case RDC::BreadcrumbMarker::REFLECTION_PROBES:
				error_msg += "REFLECTION_PROBES";
				break;
			case RDC::BreadcrumbMarker::SHADOW_PASS_CUBE:
				error_msg += "SHADOW_PASS_CUBE";
				break;
			case RDC::BreadcrumbMarker::SHADOW_PASS_DIRECTIONAL:
				error_msg += "SHADOW_PASS_DIRECTIONAL";
				break;
			case RDC::BreadcrumbMarker::SKY_PASS:
				error_msg += "SKY_PASS";
				break;
			case RDC::BreadcrumbMarker::TRANSPARENT_PASS:
				error_msg += "TRANSPARENT_PASS";
				break;
			case RDC::BreadcrumbMarker::UI_PASS:
				error_msg += "UI_PASS";
				break;
			default:
				error_msg += "UNKNOWN_BREADCRUMB(" + itos((uint32_t)phase) + ')';
				break;
			}

			if (user_data != 0) {
				error_msg += " | User data: " + itos(user_data);
			}

			_err_print_error_asap(error_msg);

			if (last_breadcrumb_offset == 0u) {
				// Decrement last_breadcrumb_idx, wrapping underflow.
				last_breadcrumb_offset = BREADCRUMB_BUFFER_ENTRIES * sizeof(uint32_t) * 2u;
			}
			last_breadcrumb_offset -= sizeof(uint32_t) * 2u;
		}

		vmaUnmapMemory(allocator, ((BufferInfo*)breadcrumb_buffer.id)->allocation_handle);
		breadcrumb_ptr = nullptr;
	}
	else {
		_err_print_error(FUNCTION_STR, __FILE__, __LINE__,
			"Couldn't map breadcrumb buffer. VkResult = " + itos(map_result));
	}
#endif
	on_device_lost();
}

inline String RenderingDeviceDriverVulkan::get_vulkan_result(VkResult err)
{
#if defined(DEBUG_ENABLED) || defined(DEV_ENABLED)
	if (err == VK_ERROR_OUT_OF_HOST_MEMORY) {
		return "VK_ERROR_OUT_OF_HOST_MEMORY";
	}
	else if (err == VK_ERROR_OUT_OF_DEVICE_MEMORY) {
		return "VK_ERROR_OUT_OF_DEVICE_MEMORY";
	}
	else if (err == VK_ERROR_DEVICE_LOST) {
		return "VK_ERROR_DEVICE_LOST";
	}
	else if (err == VK_ERROR_SURFACE_LOST_KHR) {
		return "VK_ERROR_SURFACE_LOST_KHR";
	}
	else if (err == VK_ERROR_FULL_SCREEN_EXCLUSIVE_MODE_LOST_EXT) {
		return "VK_ERROR_FULL_SCREEN_EXCLUSIVE_MODE_LOST_EXT";
	}
#endif
	return itos(err);
}

void RenderingDeviceDriverVulkan::begin_segment(uint32_t p_frame_index, uint32_t p_frames_drawn)
{
	// Per-frame segments are not required in Vulkan.
}

void RenderingDeviceDriverVulkan::end_segment()
{
	// Per-frame segments are not required in Vulkan.
}

void RenderingDeviceDriverVulkan::set_object_name(
	ObjectType p_type, ID p_driver_id, const String& p_name)
{
	switch (p_type) {
	case OBJECT_TYPE_TEXTURE: {
		const TextureInfo* tex_info = (const TextureInfo*)p_driver_id.id;
		if (tex_info->alloc_handle) {
			_set_object_name(
				VK_OBJECT_TYPE_IMAGE, (uint64_t)tex_info->vk_view_create_info.image, p_name);
		}
		_set_object_name(VK_OBJECT_TYPE_IMAGE_VIEW, (uint64_t)tex_info->vk_view, p_name + " View");
	} break;
	case OBJECT_TYPE_SAMPLER: {
		_set_object_name(VK_OBJECT_TYPE_SAMPLER, p_driver_id.id, p_name);
	} break;
	case OBJECT_TYPE_BUFFER: {
		const BufferInfo* buf_info = (const BufferInfo*)p_driver_id.id;
		_set_object_name(VK_OBJECT_TYPE_BUFFER, (uint64_t)buf_info->vk_buffer, p_name);
		if (buf_info->vk_view) {
			_set_object_name(
				VK_OBJECT_TYPE_BUFFER_VIEW, (uint64_t)buf_info->vk_view, p_name + " View");
		}
	} break;
	case OBJECT_TYPE_SHADER: {
		const ShaderInfo* shader_info = (const ShaderInfo*)p_driver_id.id;
		for (uint32_t i = 0; i < shader_info->vk_descriptor_set_layouts.size(); i++) {
			_set_object_name(VK_OBJECT_TYPE_DESCRIPTOR_SET_LAYOUT,
				(uint64_t)shader_info->vk_descriptor_set_layouts[i], p_name);
		}
		_set_object_name(VK_OBJECT_TYPE_PIPELINE_LAYOUT, (uint64_t)shader_info->vk_pipeline_layout,
			p_name + " Pipeline Layout");
	} break;
	case OBJECT_TYPE_UNIFORM_SET: {
		const UniformSetInfo* usi = (const UniformSetInfo*)p_driver_id.id;
		_set_object_name(VK_OBJECT_TYPE_DESCRIPTOR_SET, (uint64_t)usi->first.first, p_name);
	} break;
	case OBJECT_TYPE_PIPELINE: {
		_set_object_name(VK_OBJECT_TYPE_PIPELINE, (uint64_t)p_driver_id.id, p_name);
	} break;
	case OBJECT_TYPE_ACCELERATION_STRUCTURE: {
		DEV_ASSERT(false);
	} break;
	case OBJECT_TYPE_RAYTRACING_PIPELINE: {
		_set_object_name(VK_OBJECT_TYPE_PIPELINE, (uint64_t)p_driver_id.id, p_name);
	} break;
	default: {
		DEV_ASSERT(false);
	}
	}
}

uint64_t RenderingDeviceDriverVulkan::get_resource_native_handle(
	RDC::DriverResource p_type, ID p_driver_id)
{
	switch (p_type) {
	case RDC::DRIVER_RESOURCE_LOGICAL_DEVICE: {
		return (uint64_t)vk_device;
	}
	case RDC::DRIVER_RESOURCE_PHYSICAL_DEVICE: {
		return (uint64_t)physical_device;
	}
	case RDC::DRIVER_RESOURCE_TOPMOST_OBJECT: {
		return (uint64_t)context_driver->instance_get();
	}
	case RDC::DRIVER_RESOURCE_COMMAND_QUEUE: {
		const CommandQueue* queue_info = (const CommandQueue*)p_driver_id.id;
		return (uint64_t)queue_families[queue_info->queue_family][queue_info->queue_index].first.first;
	}
	case RDC::DRIVER_RESOURCE_QUEUE_FAMILY: {
		return uint32_t(p_driver_id.id) - 1;
	}
	case RDC::DRIVER_RESOURCE_TEXTURE: {
		const TextureInfo* tex_info = (const TextureInfo*)p_driver_id.id;
		return (uint64_t)tex_info->vk_view_create_info.image;
	}
	case RDC::DRIVER_RESOURCE_TEXTURE_VIEW: {
		const TextureInfo* tex_info = (const TextureInfo*)p_driver_id.id;
		return (uint64_t)tex_info->vk_view;
	}
	case RDC::DRIVER_RESOURCE_TEXTURE_DATA_FORMAT: {
		const TextureInfo* tex_info = (const TextureInfo*)p_driver_id.id;
		return (uint64_t)tex_info->vk_view_create_info.format;
	}
	case RDC::DRIVER_RESOURCE_SAMPLER:
	case RDC::DRIVER_RESOURCE_UNIFORM_SET:
	case RDC::DRIVER_RESOURCE_BUFFER:
	case RDC::DRIVER_RESOURCE_COMPUTE_PIPELINE:
	case RDC::DRIVER_RESOURCE_RENDER_PIPELINE: {
		return p_driver_id.id;
	}
	default: {
		return 0;
	}
	}
}

uint64_t RenderingDeviceDriverVulkan::get_total_memory_used()
{
	const VkPhysicalDeviceMemoryProperties* memory_properties = nullptr;
	vmaGetMemoryProperties(allocator, &memory_properties);

	VmaBudget* budgets = ALLOCA_ARRAY(VmaBudget, memory_properties->memoryHeapCount);
	vmaGetHeapBudgets(allocator, budgets);

	uint64_t total_memory_used = 0;
	for (uint32_t i = 0; i < memory_properties->memoryHeapCount; i++) {
		total_memory_used += budgets[i].statistics.allocationBytes;
	}

	return total_memory_used;
}

uint64_t RenderingDeviceDriverVulkan::get_lazily_memory_used()
{
	return vmaCalculateLazilyAllocatedBytes(allocator);
}

uint64_t RenderingDeviceDriverVulkan::limit_get(RDC::Limit p_limit)
{
	const VkPhysicalDeviceLimits& limits = physical_device_properties.limits;
	uint64_t safe_unbounded = ((uint64_t)1 << 30);
	switch (p_limit) {
	case RDC::LIMIT_MAX_BOUND_UNIFORM_SETS:
		return limits.maxBoundDescriptorSets;
	case RDC::LIMIT_MAX_FRAMEBUFFER_COLOR_ATTACHMENTS:
		return limits.maxColorAttachments;
	case RDC::LIMIT_MAX_TEXTURES_PER_UNIFORM_SET:
		return limits.maxDescriptorSetSampledImages;
	case RDC::LIMIT_MAX_SAMPLERS_PER_UNIFORM_SET:
		return limits.maxDescriptorSetSamplers;
	case RDC::LIMIT_MAX_STORAGE_BUFFERS_PER_UNIFORM_SET:
		return limits.maxDescriptorSetStorageBuffers;
	case RDC::LIMIT_MAX_STORAGE_IMAGES_PER_UNIFORM_SET:
		return limits.maxDescriptorSetStorageImages;
	case RDC::LIMIT_MAX_UNIFORM_BUFFERS_PER_UNIFORM_SET:
		return limits.maxDescriptorSetUniformBuffers;
	case RDC::LIMIT_MAX_DRAW_INDEXED_INDEX:
		return limits.maxDrawIndexedIndexValue;
	case RDC::LIMIT_MAX_FRAMEBUFFER_HEIGHT:
		return limits.maxFramebufferHeight;
	case RDC::LIMIT_MAX_FRAMEBUFFER_WIDTH:
		return limits.maxFramebufferWidth;
	case RDC::LIMIT_MAX_TEXTURE_ARRAY_LAYERS:
		return limits.maxImageArrayLayers;
	case RDC::LIMIT_MAX_TEXTURE_SIZE_1D:
		return limits.maxImageDimension1D;
	case RDC::LIMIT_MAX_TEXTURE_SIZE_2D:
		return limits.maxImageDimension2D;
	case RDC::LIMIT_MAX_TEXTURE_SIZE_3D:
		return limits.maxImageDimension3D;
	case RDC::LIMIT_MAX_TEXTURE_SIZE_CUBE:
		return limits.maxImageDimensionCube;
	case RDC::LIMIT_MAX_TEXTURES_PER_SHADER_STAGE:
		return limits.maxPerStageDescriptorSampledImages;
	case RDC::LIMIT_MAX_SAMPLERS_PER_SHADER_STAGE:
		return limits.maxPerStageDescriptorSamplers;
	case RDC::LIMIT_MAX_STORAGE_BUFFERS_PER_SHADER_STAGE:
		return limits.maxPerStageDescriptorStorageBuffers;
	case RDC::LIMIT_MAX_STORAGE_IMAGES_PER_SHADER_STAGE:
		return limits.maxPerStageDescriptorStorageImages;
	case RDC::LIMIT_MAX_UNIFORM_BUFFERS_PER_SHADER_STAGE:
		return limits.maxPerStageDescriptorUniformBuffers;
	case RDC::LIMIT_MAX_PUSH_CONSTANT_SIZE:
		return limits.maxPushConstantsSize;
	case RDC::LIMIT_MAX_UNIFORM_BUFFER_SIZE:
		return limits.maxUniformBufferRange;
	case RDC::LIMIT_MAX_VERTEX_INPUT_ATTRIBUTE_OFFSET:
		return limits.maxVertexInputAttributeOffset;
	case RDC::LIMIT_MAX_VERTEX_INPUT_ATTRIBUTES:
		return limits.maxVertexInputAttributes;
	case RDC::LIMIT_MAX_VERTEX_INPUT_BINDINGS:
		return limits.maxVertexInputBindings;
	case RDC::LIMIT_MAX_VERTEX_INPUT_BINDING_STRIDE:
		return limits.maxVertexInputBindingStride;
	case RDC::LIMIT_MIN_UNIFORM_BUFFER_OFFSET_ALIGNMENT:
		return limits.minUniformBufferOffsetAlignment;
	case RDC::LIMIT_MAX_COMPUTE_WORKGROUP_COUNT_X:
		return limits.maxComputeWorkGroupCount[0];
	case RDC::LIMIT_MAX_COMPUTE_WORKGROUP_COUNT_Y:
		return limits.maxComputeWorkGroupCount[1];
	case RDC::LIMIT_MAX_COMPUTE_WORKGROUP_COUNT_Z:
		return limits.maxComputeWorkGroupCount[2];
	case RDC::LIMIT_MAX_COMPUTE_WORKGROUP_INVOCATIONS:
		return limits.maxComputeWorkGroupInvocations;
	case RDC::LIMIT_MAX_COMPUTE_WORKGROUP_SIZE_X:
		return limits.maxComputeWorkGroupSize[0];
	case RDC::LIMIT_MAX_COMPUTE_WORKGROUP_SIZE_Y:
		return limits.maxComputeWorkGroupSize[1];
	case RDC::LIMIT_MAX_COMPUTE_WORKGROUP_SIZE_Z:
		return limits.maxComputeWorkGroupSize[2];
	case RDC::LIMIT_MAX_COMPUTE_SHARED_MEMORY_SIZE:
		return limits.maxComputeSharedMemorySize;
	case RDC::LIMIT_MAX_VIEWPORT_DIMENSIONS_X:
		return limits.maxViewportDimensions[0];
	case RDC::LIMIT_MAX_VIEWPORT_DIMENSIONS_Y:
		return limits.maxViewportDimensions[1];
	case RDC::LIMIT_SUBGROUP_SIZE:
		return subgroup_capabilities_size;
	case RDC::LIMIT_SUBGROUP_MIN_SIZE:
		return subgroup_capabilities_min_size;
	case RDC::LIMIT_SUBGROUP_MAX_SIZE:
		return subgroup_capabilities_max_size;
	case RDC::LIMIT_SUBGROUP_IN_SHADERS:
		return subgroup_capabilities_supported_stages_flags_rd();
	case RDC::LIMIT_SUBGROUP_OPERATIONS:
		return subgroup_capabilities_supported_operations_flags_rd();
	case RDC::LIMIT_MAX_SHADER_VARYINGS:
		// The Vulkan spec states that built in varyings like gl_FragCoord should count against
		// this, but in practice, that doesn't seem to be the case. The validation layers don't even
		// complain.
		return MIN(limits.maxVertexOutputComponents / 4, limits.maxFragmentInputComponents / 4);
	default: {
#ifdef DEV_ENABLED
		WARN_PRINT("Returning maximum value for unknown limit " + itos(p_limit) + ".");
#endif
		return safe_unbounded;
	}
	}
}

uint64_t RenderingDeviceDriverVulkan::api_trait_get(ApiTrait p_trait)
{
	switch (p_trait) {
	case API_TRAIT_TEXTURE_TRANSFER_ALIGNMENT:
		return (uint64_t)MAX(
			(uint64_t)16, physical_device_properties.limits.optimalBufferCopyOffsetAlignment);
	case API_TRAIT_SHADER_CHANGE_INVALIDATION:
		return (uint64_t)SHADER_CHANGE_INVALIDATION_INCOMPATIBLE_SETS_PLUS_CASCADE;
	case API_TRAIT_ACCELERATION_STRUCTURE_INSTANCE_SIZE:
		return sizeof(VkAccelerationStructureInstanceKHR);
	case API_TRAIT_SHADER_GROUP_HANDLE_SIZE:
		return raytracing_capabilities_shader_group_handle_size;
	case API_TRAIT_SHADER_GROUP_HANDLE_ALIGNMENT:
		return raytracing_capabilities_shader_group_handle_alignment;
	case API_TRAIT_SHADER_GROUP_BASE_ALIGNMENT:
		return raytracing_capabilities_shader_group_base_alignment;
	default:
		return RenderingDeviceDriver::api_trait_get(p_trait);
	}
}

bool RenderingDeviceDriverVulkan::has_feature(RDC::Features p_feature)
{
	switch (p_feature) {
	case RDC::SUPPORTS_HALF_FLOAT:
		return shader_capabilities_shader_float16_is_supported &&
			   physical_device_features.shaderInt16 &&
			   storage_buffer_capabilities_storage_buffer_16_bit_access_is_supported;
	case RDC::SUPPORTS_FRAGMENT_SHADER_WITH_ONLY_SIDE_EFFECTS:
		return true;
	case RDC::SUPPORTS_BUFFER_DEVICE_ADDRESS:
		return buffer_device_address_support;
	case RDC::SUPPORTS_IMAGE_ATOMIC_32_BIT:
#if (defined(MACOS_ENABLED) || defined(APPLE_EMBEDDED_ENABLED))
		// MoltenVK has previously had issues with 32-bit atomics on images.
		return false;
#else
		return true;
#endif
	case RDC::SUPPORTS_VULKAN_MEMORY_MODEL:
		return vulkan_memory_model_support && vulkan_memory_model_device_scope_support;
	case RDC::SUPPORTS_FRAMEBUFFER_DEPTH_RESOLVE:
		return framebuffer_depth_resolve;
	case RDC::SUPPORTS_POINT_SIZE:
		return true;
	case RDC::SUPPORTS_RAY_QUERY:
		return acceleration_structure_capabilities_acceleration_structure_support &&
			   ray_query_support;
	case RDC::SUPPORTS_RAYTRACING_PIPELINE:
		return acceleration_structure_capabilities_acceleration_structure_support &&
			   raytracing_capabilities_raytracing_pipeline_support;
	case RDC::SUPPORTS_HDR_OUTPUT:
#if defined(WINDOWS_ENABLED)
		// When using a Vulkan swapchain on Windows, some configurations
		// involving integrated GPU hardware do not function correctly
		// with HDR output.
		return false;
#elif defined(APPLE_EMBEDDED_ENABLED)
		// HDR output with Vulkan currently does not function correctly on iOS. (Tested on iPhone 13
		// Pro, iOS 26.3.1(a))
		return false;
#else
		return context_driver->is_colorspace_supported();
#endif // defined(WINDOWS_ENABLED)
	default:
		return false;
	}
}

const RDD::MultiviewCapabilities& RenderingDeviceDriverVulkan::get_multiview_capabilities()
{
	return multiview_capabilities;
}

const RDD::FragmentShadingRateCapabilities&
RenderingDeviceDriverVulkan::get_fragment_shading_rate_capabilities()
{
	return fsr_capabilities;
}

const RDD::FragmentDensityMapCapabilities&
RenderingDeviceDriverVulkan::get_fragment_density_map_capabilities()
{
	return fdm_capabilities;
}

String RenderingDeviceDriverVulkan::get_api_name() const { return "Vulkan"; }

String RenderingDeviceDriverVulkan::get_api_version() const
{
	uint32_t api_version = physical_device_properties.apiVersion;
	return vformat("%d.%d.%d", VK_API_VERSION_MAJOR(api_version), VK_API_VERSION_MINOR(api_version),
		VK_API_VERSION_PATCH(api_version));
}

String RenderingDeviceDriverVulkan::get_pipeline_cache_uuid() const { return pipeline_cache_id; }

const RDD::Capabilities& RenderingDeviceDriverVulkan::get_capabilities() const
{
	return device_capabilities;
}

const RenderingShaderContainerFormat&
RenderingDeviceDriverVulkan::get_shader_container_format() const
{
	return shader_container_format;
}

bool RenderingDeviceDriverVulkan::is_composite_alpha_supported(CommandQueueID p_queue) const
{
	if (has_comp_alpha.has((uint64_t)p_queue.id)) {
		return has_comp_alpha[(uint64_t)p_queue.id];
	}
	return false;
}

RDC::DriverWorkarounds RenderingDeviceDriverVulkan::get_driver_workarounds() const
{
	return driver_workarounds;
}

RenderingDeviceDriverVulkan::RenderingDeviceDriverVulkan(
	RenderingContextDriverVulkan* p_context_driver)
{
	DEV_ASSERT(p_context_driver != nullptr);
	context_driver = p_context_driver;
}

RenderingDeviceDriverVulkan::~RenderingDeviceDriverVulkan()
{
#if defined(DEBUG_ENABLED) || defined(DEV_ENABLED)
	if (breadcrumb_buffer != BufferID()) {
		buffer_free(breadcrumb_buffer);
	}
#endif

	while (small_allocs_pools.size()) {
		HashMap<uint32_t, VmaPool>::Iterator E = small_allocs_pools.begin();
		vmaDestroyPool(allocator, E->value);
		small_allocs_pools.remove(E);
	}
	vmaDestroyAllocator(allocator);

	// Destroy linearly allocated descriptor pools.
	for (KeyValue<int, DescriptorSetPools>& pool_map : linear_descriptor_set_pools) {
		for (KeyValue<DescriptorSetPoolKey, HashMap<VkDescriptorPool, uint32_t>> pools :
			pool_map.value) {
			for (KeyValue<VkDescriptorPool, uint32_t> descriptor_pool : pools.value) {
				vkDestroyDescriptorPool(vk_device, descriptor_pool.key,
					VKC::get_allocation_callbacks(VK_OBJECT_TYPE_DESCRIPTOR_POOL));
			}
		}
	}

	if (vk_device != VK_NULL_HANDLE) {
		vkDestroyDevice(vk_device, VKC::get_allocation_callbacks(VK_OBJECT_TYPE_DEVICE));
	}
}

// ---------------------------------------------------------------------------
// Memory & Buffers
// ---------------------------------------------------------------------------

static const uint32_t SMALL_ALLOCATION_MAX_SIZE = 4096;

VmaPool RenderingDeviceDriverVulkan::_find_or_create_small_allocs_pool(uint32_t p_mem_type_index)
{
	if (small_allocs_pools.has(p_mem_type_index)) {
		return small_allocs_pools[p_mem_type_index];
	}

	print_verbose(
		"Creating VMA small objects pool for memory type index " + itos(p_mem_type_index));

	VmaPoolCreateInfo pci = {};
	pci.memoryTypeIndex = p_mem_type_index;
	pci.flags = 0;
	pci.blockSize = 0;
	pci.minBlockCount = 0;
	pci.maxBlockCount = SIZE_MAX;
	pci.priority = 0.5f;
	pci.minAllocationAlignment = 0;
	pci.pMemoryAllocateNext = nullptr;
	VmaPool pool = VK_NULL_HANDLE;
	VkResult res = vmaCreatePool(allocator, &pci, &pool);
	small_allocs_pools[p_mem_type_index] =
		pool; // Don't try to create it again if failed the first time.
	ERR_FAIL_COND_V_MSG(res, pool,
		vformat("Couldn't create Vulkan memory allocator pool (VkResult error %d)", res));

	return pool;
}

// RDD::BufferUsageBits == VkBufferUsageFlagBits.
static_assert(
	ENUM_MEMBERS_EQUAL(RDD::BUFFER_USAGE_TRANSFER_FROM_BIT, VK_BUFFER_USAGE_TRANSFER_SRC_BIT));
static_assert(
	ENUM_MEMBERS_EQUAL(RDD::BUFFER_USAGE_TRANSFER_TO_BIT, VK_BUFFER_USAGE_TRANSFER_DST_BIT));
static_assert(
	ENUM_MEMBERS_EQUAL(RDD::BUFFER_USAGE_TEXEL_BIT, VK_BUFFER_USAGE_UNIFORM_TEXEL_BUFFER_BIT));
static_assert(
	ENUM_MEMBERS_EQUAL(RDD::BUFFER_USAGE_UNIFORM_BIT, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT));
static_assert(
	ENUM_MEMBERS_EQUAL(RDD::BUFFER_USAGE_STORAGE_BIT, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT));
static_assert(ENUM_MEMBERS_EQUAL(RDD::BUFFER_USAGE_INDEX_BIT, VK_BUFFER_USAGE_INDEX_BUFFER_BIT));
static_assert(ENUM_MEMBERS_EQUAL(RDD::BUFFER_USAGE_VERTEX_BIT, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT));
static_assert(
	ENUM_MEMBERS_EQUAL(RDD::BUFFER_USAGE_INDIRECT_BIT, VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT));
static_assert(ENUM_MEMBERS_EQUAL(
	RDD::BUFFER_USAGE_SHADER_BINDING_TABLE_BIT, VK_BUFFER_USAGE_SHADER_BINDING_TABLE_BIT_KHR));
static_assert(ENUM_MEMBERS_EQUAL(
	RDD::BUFFER_USAGE_DEVICE_ADDRESS_BIT, VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT));
static_assert(ENUM_MEMBERS_EQUAL(RDD::BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT,
	VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR));
static_assert(ENUM_MEMBERS_EQUAL(RDD::BUFFER_USAGE_ACCELERATION_STRUCTURE_STORAGE_BIT,
	VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_STORAGE_BIT_KHR));

RDD::BufferID RenderingDeviceDriverVulkan::buffer_create(uint64_t p_size,
	uint32_t p_usage, MemoryAllocationType p_allocation_type,
	uint64_t p_frames_drawn)
{
	uint32_t alignment = 16u; // 16 bytes is reasonable.
	if (Utils::has_flag(p_usage, BUFFER_USAGE_UNIFORM_BIT)) {
		// Some GPUs (e.g. NVIDIA) have absurdly high alignments, like 256 bytes.
		alignment =
			MAX(alignment, physical_device_properties.limits.minUniformBufferOffsetAlignment);
	}
	if (Utils::has_flag(p_usage, BUFFER_USAGE_STORAGE_BIT)) {
		// This shouldn't be a problem since it's often <= 16 bytes. But do it just in case.
		alignment =
			MAX(alignment, physical_device_properties.limits.minStorageBufferOffsetAlignment);
	}
	// Align the size. This is specially important for BUFFER_USAGE_DYNAMIC_PERSISTENT_BIT buffers.
	// For the rest, it should work thanks to VMA taking care of the details. But still align just
	// in case.
	p_size = STEPIFY(p_size, alignment);

	const size_t original_size = p_size;
	if (Utils::has_flag(p_usage, BUFFER_USAGE_DYNAMIC_PERSISTENT_BIT)) {
		p_size = p_size * frame_count;
	}
	VkBufferCreateInfo create_info = {};
	create_info.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
	create_info.size = p_size;
	uint32_t usage = p_usage;
	usage &= ~(BUFFER_USAGE_DYNAMIC_PERSISTENT_BIT);
	create_info.usage = VkBufferUsageFlags(usage);
	create_info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

	VmaMemoryUsage vma_usage = VMA_MEMORY_USAGE_UNKNOWN;
	uint32_t vma_flags_to_remove = 0;

	VmaAllocationCreateInfo alloc_create_info = {};
	switch (p_allocation_type) {
	case MEMORY_ALLOCATION_TYPE_CPU: {
		bool is_src = Utils::has_flag(p_usage, BUFFER_USAGE_TRANSFER_FROM_BIT);
		bool is_dst = Utils::has_flag(p_usage, BUFFER_USAGE_TRANSFER_TO_BIT);
		if (is_src && !is_dst) {
			// Looks like a staging buffer: CPU maps, writes sequentially, then GPU copies to VRAM.
			alloc_create_info.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT;
			alloc_create_info.preferredFlags = Utils::set_flag(alloc_create_info.preferredFlags, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
			vma_flags_to_remove = Utils::set_flag(vma_flags_to_remove, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
		}
		if (is_dst && !is_src) {
			// Looks like a readback buffer: GPU copies from VRAM, then CPU maps and reads.
			alloc_create_info.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT;
			alloc_create_info.preferredFlags = Utils::set_flag(alloc_create_info.preferredFlags, VK_MEMORY_PROPERTY_HOST_CACHED_BIT);
			vma_flags_to_remove = Utils::set_flag(vma_flags_to_remove, VK_MEMORY_PROPERTY_HOST_CACHED_BIT);
		}
		vma_usage = VMA_MEMORY_USAGE_AUTO_PREFER_HOST;
		alloc_create_info.requiredFlags =
			(VK_MEMORY_PROPERTY_HOST_COHERENT_BIT | VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT);
	} break;
	case MEMORY_ALLOCATION_TYPE_GPU: {
		vma_usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE;
		if (!Engine::is_extra_gpu_memory_tracking_enabled()) {
			// We must set it right now or else vmaFindMemoryTypeIndexForBufferInfo will use wrong
			// parameters.
			alloc_create_info.usage = vma_usage;
		}
		if (Utils::has_flag(p_usage, BUFFER_USAGE_DYNAMIC_PERSISTENT_BIT)) {
			alloc_create_info.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT;
		}
		alloc_create_info.preferredFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
		if (p_size <= SMALL_ALLOCATION_MAX_SIZE) {
			uint32_t mem_type_index = 0;
			vmaFindMemoryTypeIndexForBufferInfo(
				allocator, &create_info, &alloc_create_info, &mem_type_index);
			alloc_create_info.pool = _find_or_create_small_allocs_pool(mem_type_index);
		}
	} break;
	}

	VkBuffer vk_buffer = VK_NULL_HANDLE;
	VmaAllocation allocation = nullptr;
	VmaAllocationInfo alloc_info = {};

	if (!Engine::is_extra_gpu_memory_tracking_enabled()) {
		alloc_create_info.preferredFlags &= ~vma_flags_to_remove;
		alloc_create_info.usage = vma_usage;
		VkResult err = vmaCreateBuffer(
			allocator, &create_info, &alloc_create_info, &vk_buffer, &allocation, &alloc_info);
		ERR_FAIL_COND_V_MSG(err, BufferID(),
			vformat("Can't create buffer of size: %d (VkResult error %d).", p_size, err));
	}
	else {
		VkResult err = vkCreateBuffer(vk_device, &create_info,
			VKC::get_allocation_callbacks(VK_OBJECT_TYPE_BUFFER), &vk_buffer);
		ERR_FAIL_COND_V_MSG(err, BufferID(),
			vformat("Can't create buffer of size: %d (VkResult error %d).", p_size, err));
		err = vmaAllocateMemoryForBuffer(
			allocator, vk_buffer, &alloc_create_info, &allocation, &alloc_info);
		ERR_FAIL_COND_V_MSG(err, BufferID(),
			vformat(
				"Can't allocate memory for buffer of size: %d (VkResult error %d).", p_size, err));
		err = vmaBindBufferMemory2(allocator, allocation, 0, vk_buffer, nullptr);
		ERR_FAIL_COND_V_MSG(err, BufferID(),
			vformat("Can't bind memory to buffer of size: %d (VkResult error %d).", p_size, err));
	}

	// Bookkeep.
	BufferInfo* buf_info;
	if (Utils::has_flag(p_usage, BUFFER_USAGE_DYNAMIC_PERSISTENT_BIT)) {
		void* persistent_ptr = nullptr;
		VkResult err = vmaMapMemory(allocator, allocation, &persistent_ptr);
		ERR_FAIL_COND_V_MSG(err, BufferID(),
			vformat("Couldn't map Vulkan buffer memory (VkResult error %d).", err));

		BufferInfo* dyn_buffer =
			VersatileResource::allocate<BufferInfo>(resources_allocator);
		*dyn_buffer = make_buffer_info();
		buf_info = dyn_buffer;
#ifdef DEBUG_ENABLED
		dyn_buffer->last_frame_mapped = p_frames_drawn - 1ul;
#endif
		dyn_buffer->dynamic_frame_index = 0u;
		dyn_buffer->persistent_ptr = (uint8_t*)persistent_ptr;
	}
	else {
		buf_info = VersatileResource::allocate<BufferInfo>(resources_allocator);
		*buf_info = make_buffer_info();
	}
	buf_info->vk_buffer = vk_buffer;
	buf_info->allocation_handle = allocation;
	buf_info->allocation_size = alloc_info.size;
	buf_info->size = original_size;

	return BufferID(buf_info);
}

bool RenderingDeviceDriverVulkan::buffer_set_texel_format(BufferID p_buffer, RDC::DataFormat p_format)
{
	BufferInfo* buf_info = (BufferInfo*)p_buffer.id;

	DEV_ASSERT(!buf_info->vk_view);

	VkBufferViewCreateInfo view_create_info = {};
	view_create_info.sType = VK_STRUCTURE_TYPE_BUFFER_VIEW_CREATE_INFO;
	view_create_info.buffer = buf_info->vk_buffer;
	view_create_info.format = RD_TO_VK_FORMAT[p_format];
	view_create_info.range = buf_info->allocation_size;

	VkResult res = vkCreateBufferView(vk_device, &view_create_info,
		VKC::get_allocation_callbacks(VK_OBJECT_TYPE_BUFFER_VIEW), &buf_info->vk_view);
	ERR_FAIL_COND_V_MSG(
		res, false, vformat("Couldn't create Vulkan buffer view (VkResult error %d).", res));

	return true;
}

void RenderingDeviceDriverVulkan::buffer_free(BufferID p_buffer)
{
	BufferInfo* buf_info = (BufferInfo*)p_buffer.id;
	if (buf_info->vk_view) {
		vkDestroyBufferView(vk_device, buf_info->vk_view,
			VKC::get_allocation_callbacks(VK_OBJECT_TYPE_BUFFER_VIEW));
	}

	if (buffer_is_dynamic(*buf_info)) {
		vmaUnmapMemory(allocator, buf_info->allocation_handle);
	}

	if (!Engine::is_extra_gpu_memory_tracking_enabled()) {
		vmaDestroyBuffer(allocator, buf_info->vk_buffer, buf_info->allocation_handle);
	}
	else {
		vkDestroyBuffer(
			vk_device, buf_info->vk_buffer, VKC::get_allocation_callbacks(VK_OBJECT_TYPE_BUFFER));
		vmaFreeMemory(allocator, buf_info->allocation_handle);
	}

	if (buffer_is_dynamic(*buf_info)) {
		VersatileResource::free(resources_allocator, (BufferInfo*)buf_info);
	}
	else {
		VersatileResource::free(resources_allocator, buf_info);
	}
}

uint64_t RenderingDeviceDriverVulkan::buffer_get_allocation_size(BufferID p_buffer)
{
	const BufferInfo* buf_info = (const BufferInfo*)p_buffer.id;
	return buf_info->allocation_size;
}

uint8_t* RenderingDeviceDriverVulkan::buffer_map(BufferID p_buffer)
{
	const BufferInfo* buf_info = (const BufferInfo*)p_buffer.id;
	ERR_FAIL_COND_V_MSG(buffer_is_dynamic(*buf_info), nullptr,
		"Buffer must NOT have BUFFER_USAGE_DYNAMIC_PERSISTENT_BIT. Use "
		"buffer_persistent_map_advance() instead.");
	void* data_ptr = nullptr;
	VkResult err = vmaMapMemory(allocator, buf_info->allocation_handle, &data_ptr);
	ERR_FAIL_COND_V_MSG(
		err, nullptr, vformat("Couldn't map buffer memory (VkResult error %d).", err));
	return (uint8_t*)data_ptr;
}

void RenderingDeviceDriverVulkan::buffer_unmap(BufferID p_buffer)
{
	const BufferInfo* buf_info = (const BufferInfo*)p_buffer.id;
	vmaUnmapMemory(allocator, buf_info->allocation_handle);
}

uint8_t* RenderingDeviceDriverVulkan::buffer_persistent_map_advance(
	BufferID p_buffer, uint64_t p_frames_drawn)
{
	BufferInfo* buf_info = (BufferInfo*)p_buffer.id;
	ERR_FAIL_COND_V_MSG(!buffer_is_dynamic(*buf_info), nullptr,
		"Buffer must have BUFFER_USAGE_DYNAMIC_PERSISTENT_BIT. Use buffer_map() instead.");
#ifdef DEBUG_ENABLED
	ERR_FAIL_COND_V_MSG(buf_info->last_frame_mapped == p_frames_drawn, nullptr,
		"Buffers with BUFFER_USAGE_DYNAMIC_PERSISTENT_BIT must only be mapped once per frame. "
		"Otherwise there could be race conditions with the GPU. Amalgamate all data uploading into "
		"one map(), use an extra buffer, or remove the bit.");
	buf_info->last_frame_mapped = p_frames_drawn;
#endif
	buf_info->dynamic_frame_index = (buf_info->dynamic_frame_index + 1u) % frame_count;
	return buf_info->persistent_ptr + buf_info->dynamic_frame_index * buf_info->size;
}

uint64_t RenderingDeviceDriverVulkan::buffer_get_dynamic_offsets(Span<BufferID> p_buffers)
{
	uint64_t mask = 0u;
	uint64_t shift = 0u;

	for (const BufferID& buf : p_buffers) {
		const BufferInfo* buf_info = (const BufferInfo*)buf.id;
		if (!buffer_is_dynamic(*buf_info)) {
			continue;
		}
		mask = Utils::set_flag(mask, (buf_info->dynamic_frame_index << shift));
		// We can encode the frame index in 2 bits since frame_count won't be > 4.
		shift += 2UL;
	}

	return mask;
}

void RenderingDeviceDriverVulkan::buffer_flush(BufferID p_buffer)
{
	BufferInfo* buf_info = (BufferInfo*)p_buffer.id;

	VkMemoryPropertyFlags mem_props_flags;
	vmaGetAllocationMemoryProperties(allocator, buf_info->allocation_handle, &mem_props_flags);

	const bool needs_flushing = !(mem_props_flags & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);

	if (needs_flushing) {
		if (buffer_is_dynamic(*buf_info)) {
			pending_flushes_allocations.push_back(buf_info->allocation_handle);
			pending_flushes_offsets.push_back(buf_info->dynamic_frame_index * buf_info->size);
			pending_flushes_sizes.push_back(buf_info->size);
		}
		else {
			pending_flushes_allocations.push_back(buf_info->allocation_handle);
			pending_flushes_offsets.push_back(0u);
			pending_flushes_sizes.push_back(VK_WHOLE_SIZE);
		}
	}
}

uint64_t RenderingDeviceDriverVulkan::buffer_get_device_address(BufferID p_buffer)
{
	const BufferInfo* buf_info = (const BufferInfo*)p_buffer.id;
	VkBufferDeviceAddressInfo address_info = {};
	address_info.sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO;
	address_info.pNext = nullptr;
	address_info.buffer = buf_info->vk_buffer;
	return vkGetBufferDeviceAddress(vk_device, &address_info);
}

// ---------------------------------------------------------------------------
// Textures & Samplers
// ---------------------------------------------------------------------------

static const VkImageType RD_TEX_TYPE_TO_VK_IMG_TYPE[RDC::TEXTURE_TYPE_MAX] = {
	VK_IMAGE_TYPE_1D,
	VK_IMAGE_TYPE_2D,
	VK_IMAGE_TYPE_3D,
	VK_IMAGE_TYPE_2D,
	VK_IMAGE_TYPE_1D,
	VK_IMAGE_TYPE_2D,
	VK_IMAGE_TYPE_2D,
};

static const VkSampleCountFlagBits RD_TO_VK_SAMPLE_COUNT[RDC::TEXTURE_SAMPLES_MAX] = {
	VK_SAMPLE_COUNT_1_BIT,
	VK_SAMPLE_COUNT_2_BIT,
	VK_SAMPLE_COUNT_4_BIT,
	VK_SAMPLE_COUNT_8_BIT,
	VK_SAMPLE_COUNT_16_BIT,
	VK_SAMPLE_COUNT_32_BIT,
	VK_SAMPLE_COUNT_64_BIT,
};

// RDD::TextureType == VkImageViewType.
static_assert(ENUM_MEMBERS_EQUAL(RDC::TEXTURE_TYPE_1D, VK_IMAGE_VIEW_TYPE_1D));
static_assert(ENUM_MEMBERS_EQUAL(RDC::TEXTURE_TYPE_2D, VK_IMAGE_VIEW_TYPE_2D));
static_assert(ENUM_MEMBERS_EQUAL(RDC::TEXTURE_TYPE_3D, VK_IMAGE_VIEW_TYPE_3D));
static_assert(ENUM_MEMBERS_EQUAL(RDC::TEXTURE_TYPE_CUBE, VK_IMAGE_VIEW_TYPE_CUBE));
static_assert(ENUM_MEMBERS_EQUAL(RDC::TEXTURE_TYPE_1D_ARRAY, VK_IMAGE_VIEW_TYPE_1D_ARRAY));
static_assert(ENUM_MEMBERS_EQUAL(RDC::TEXTURE_TYPE_2D_ARRAY, VK_IMAGE_VIEW_TYPE_2D_ARRAY));
static_assert(ENUM_MEMBERS_EQUAL(RDC::TEXTURE_TYPE_CUBE_ARRAY, VK_IMAGE_VIEW_TYPE_CUBE_ARRAY));

// RDC::TextureSwizzle == VkComponentSwizzle.
static_assert(ENUM_MEMBERS_EQUAL(RDC::TEXTURE_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY));
static_assert(ENUM_MEMBERS_EQUAL(RDC::TEXTURE_SWIZZLE_ZERO, VK_COMPONENT_SWIZZLE_ZERO));
static_assert(ENUM_MEMBERS_EQUAL(RDC::TEXTURE_SWIZZLE_ONE, VK_COMPONENT_SWIZZLE_ONE));
static_assert(ENUM_MEMBERS_EQUAL(RDC::TEXTURE_SWIZZLE_R, VK_COMPONENT_SWIZZLE_R));
static_assert(ENUM_MEMBERS_EQUAL(RDC::TEXTURE_SWIZZLE_G, VK_COMPONENT_SWIZZLE_G));
static_assert(ENUM_MEMBERS_EQUAL(RDC::TEXTURE_SWIZZLE_B, VK_COMPONENT_SWIZZLE_B));
static_assert(ENUM_MEMBERS_EQUAL(RDC::TEXTURE_SWIZZLE_A, VK_COMPONENT_SWIZZLE_A));

// RDC::TextureAspectBits == VkImageAspectFlagBits.
static_assert(ENUM_MEMBERS_EQUAL(RDD::TEXTURE_ASPECT_COLOR_BIT, VK_IMAGE_ASPECT_COLOR_BIT));
static_assert(ENUM_MEMBERS_EQUAL(RDD::TEXTURE_ASPECT_DEPTH_BIT, VK_IMAGE_ASPECT_DEPTH_BIT));
static_assert(ENUM_MEMBERS_EQUAL(RDD::TEXTURE_ASPECT_STENCIL_BIT, VK_IMAGE_ASPECT_STENCIL_BIT));

VkSampleCountFlagBits RenderingDeviceDriverVulkan::_ensure_supported_sample_count(
	RDC::TextureSamples p_requested_sample_count)
{
	VkSampleCountFlags sample_count_flags =
		(physical_device_properties.limits.framebufferColorSampleCounts &
			physical_device_properties.limits.framebufferDepthSampleCounts);

	if ((sample_count_flags & RD_TO_VK_SAMPLE_COUNT[p_requested_sample_count])) {
		// The requested sample count is supported.
		return RD_TO_VK_SAMPLE_COUNT[p_requested_sample_count];
	}
	else {
		// Find the closest lower supported sample count.
		VkSampleCountFlagBits sample_count = RD_TO_VK_SAMPLE_COUNT[p_requested_sample_count];
		while (sample_count > VK_SAMPLE_COUNT_1_BIT) {
			if (sample_count_flags & sample_count) {
				return sample_count;
			}
			sample_count = (VkSampleCountFlagBits)(sample_count >> 1);
		}
	}
	return VK_SAMPLE_COUNT_1_BIT;
}

RDD::TextureID RenderingDeviceDriverVulkan::texture_create(
	const RDC::TextureFormat& p_format, const TextureView& p_view)
{
	VkImageCreateInfo create_info = {};
	create_info.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;

	if (p_format.shareable_formats.size()) {
		create_info.flags = Utils::set_flag(create_info.flags, VK_IMAGE_CREATE_MUTABLE_FORMAT_BIT);

		if (enabled_device_extension_names.has(VK_KHR_IMAGE_FORMAT_LIST_EXTENSION_NAME)) {
			VkFormat* vk_allowed_formats =
				ALLOCA_ARRAY(VkFormat, p_format.shareable_formats.size());
			for (int i = 0; i < p_format.shareable_formats.size(); i++) {
				vk_allowed_formats[i] = RD_TO_VK_FORMAT[p_format.shareable_formats[i]];
			}

			VkImageFormatListCreateInfoKHR* format_list_create_info =
				ALLOCA_SINGLE(VkImageFormatListCreateInfoKHR);
			*format_list_create_info = {};
			format_list_create_info->sType = VK_STRUCTURE_TYPE_IMAGE_FORMAT_LIST_CREATE_INFO_KHR;
			format_list_create_info->viewFormatCount = p_format.shareable_formats.size();
			format_list_create_info->pViewFormats = vk_allowed_formats;

			create_info.pNext = format_list_create_info;
		}
	}

	if (p_format.texture_type == RDC::TEXTURE_TYPE_CUBE ||
		p_format.texture_type == RDC::TEXTURE_TYPE_CUBE_ARRAY) {
		create_info.flags = Utils::set_flag(create_info.flags, VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT);
	}

	bool use_subsampled_images =
		VulkanHooks::is_bound() && VulkanHooks::use_subsampled_images();
	if (tuple_get<3>(fdm_capabilities) && use_subsampled_images && p_format.is_subsampled &&
		(p_format.usage_bits &
			(RDC::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT | RDC::TEXTURE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT |
				RDC::TEXTURE_USAGE_INPUT_ATTACHMENT_BIT | RDC::TEXTURE_USAGE_DEPTH_RESOLVE_ATTACHMENT_BIT))) {
		create_info.flags = Utils::set_flag(create_info.flags, VK_IMAGE_CREATE_SUBSAMPLED_BIT_EXT);
	}

	if (tuple_get<7>(fdm_capabilities) &&
		(p_format.usage_bits &
			(RDC::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT | RDC::TEXTURE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT |
				RDC::TEXTURE_USAGE_INPUT_ATTACHMENT_BIT | RDC::TEXTURE_USAGE_DEPTH_RESOLVE_ATTACHMENT_BIT |
				RDC::TEXTURE_USAGE_VRS_ATTACHMENT_BIT))) {
		create_info.flags = Utils::set_flag(create_info.flags, VK_IMAGE_CREATE_FRAGMENT_DENSITY_MAP_OFFSET_BIT_QCOM);
	}

	create_info.imageType = RD_TEX_TYPE_TO_VK_IMG_TYPE[p_format.texture_type];

	create_info.format = RD_TO_VK_FORMAT[p_format.format];

	create_info.extent.width = p_format.width;
	create_info.extent.height = p_format.height;
	create_info.extent.depth = p_format.depth;

	create_info.mipLevels = p_format.mipmaps;
	create_info.arrayLayers = p_format.array_layers;

	create_info.samples = _ensure_supported_sample_count(p_format.samples);
	create_info.tiling = (p_format.usage_bits & RDC::TEXTURE_USAGE_CPU_READ_BIT)
							 ? VK_IMAGE_TILING_LINEAR
							 : VK_IMAGE_TILING_OPTIMAL;

	// Usage.
	if ((p_format.usage_bits & RDC::TEXTURE_USAGE_SAMPLING_BIT)) {
		create_info.usage = Utils::set_flag(create_info.usage, VK_IMAGE_USAGE_SAMPLED_BIT);
	}
	if ((p_format.usage_bits & RDC::TEXTURE_USAGE_STORAGE_BIT)) {
		create_info.usage = Utils::set_flag(create_info.usage, VK_IMAGE_USAGE_STORAGE_BIT);
	}
	if ((p_format.usage_bits & RDC::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT)) {
		create_info.usage = Utils::set_flag(create_info.usage, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT);
	}
	if ((p_format.usage_bits & (RDC::TEXTURE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT |
								   RDC::TEXTURE_USAGE_DEPTH_RESOLVE_ATTACHMENT_BIT))) {
		create_info.usage = Utils::set_flag(create_info.usage, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT);
	}
	if ((p_format.usage_bits & RDC::TEXTURE_USAGE_INPUT_ATTACHMENT_BIT)) {
		create_info.usage = Utils::set_flag(create_info.usage, VK_IMAGE_USAGE_INPUT_ATTACHMENT_BIT);
	}
	if ((p_format.usage_bits & RDC::TEXTURE_USAGE_VRS_ATTACHMENT_BIT) &&
		(p_format.usage_bits & TEXTURE_USAGE_VRS_FRAGMENT_SHADING_RATE_BIT)) {
		create_info.usage = Utils::set_flag(create_info.usage, VK_IMAGE_USAGE_FRAGMENT_SHADING_RATE_ATTACHMENT_BIT_KHR);
	}
	if ((p_format.usage_bits & RDC::TEXTURE_USAGE_VRS_ATTACHMENT_BIT) &&
		(p_format.usage_bits & TEXTURE_USAGE_VRS_FRAGMENT_DENSITY_MAP_BIT)) {
		create_info.usage = Utils::set_flag(create_info.usage, VK_IMAGE_USAGE_FRAGMENT_DENSITY_MAP_BIT_EXT);
	}
	if ((p_format.usage_bits & RDC::TEXTURE_USAGE_CAN_UPDATE_BIT)) {
		create_info.usage = Utils::set_flag(create_info.usage, VK_IMAGE_USAGE_TRANSFER_DST_BIT);
	}
	if ((p_format.usage_bits & RDC::TEXTURE_USAGE_CAN_COPY_FROM_BIT)) {
		create_info.usage = Utils::set_flag(create_info.usage, VK_IMAGE_USAGE_TRANSFER_SRC_BIT);
	}
	if ((p_format.usage_bits & RDC::TEXTURE_USAGE_CAN_COPY_TO_BIT)) {
		create_info.usage = Utils::set_flag(create_info.usage, VK_IMAGE_USAGE_TRANSFER_DST_BIT);
	}

	create_info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
	create_info.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

	// Allocate memory.

	uint32_t width = 0, height = 0;
	uint32_t image_size = RDC::get_image_format_required_size(p_format.format, p_format.width,
		p_format.height, p_format.depth, p_format.mipmaps, &width, &height);

	VmaAllocationCreateInfo alloc_create_info = {};
	alloc_create_info.flags = (p_format.usage_bits & RDC::TEXTURE_USAGE_CPU_READ_BIT)
								  ? VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT
								  : 0;

	if (p_format.usage_bits & RDC::TEXTURE_USAGE_TRANSIENT_BIT) {
		uint32_t memory_type_index = 0;
		VmaAllocationCreateInfo lazy_memory_requirements = alloc_create_info;
		lazy_memory_requirements.usage = VMA_MEMORY_USAGE_GPU_LAZILY_ALLOCATED;
		VkResult result = vmaFindMemoryTypeIndex(
			allocator, UINT32_MAX, &lazy_memory_requirements, &memory_type_index);
		if (VK_SUCCESS == result) {
			alloc_create_info = lazy_memory_requirements;
			create_info.usage = Utils::set_flag(create_info.usage, VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT);
			// VUID-VkImageCreateInfo-usage-00963 :
			// If usage includes VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT,
			// then bits other than VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,
			// VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, and VK_IMAGE_USAGE_INPUT_ATTACHMENT_BIT
			// must not be set.
			create_info.usage &=
				(VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT |
					VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT |
					VK_IMAGE_USAGE_INPUT_ATTACHMENT_BIT);
		}
		else {
			alloc_create_info.preferredFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
		}
	}
	else if (p_format.usage_bits & RDC::TEXTURE_USAGE_CPU_READ_BIT) {
		alloc_create_info.preferredFlags = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT;
	}
	else {
		alloc_create_info.preferredFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
	}

	if (image_size <= SMALL_ALLOCATION_MAX_SIZE) {
		uint32_t mem_type_index = 0;
		vmaFindMemoryTypeIndexForImageInfo(
			allocator, &create_info, &alloc_create_info, &mem_type_index);
		alloc_create_info.pool = _find_or_create_small_allocs_pool(mem_type_index);
	}

	// Create.

	VkImage vk_image = VK_NULL_HANDLE;
	VmaAllocation allocation = nullptr;
	VmaAllocationInfo alloc_info = {};

	if (!Engine::is_extra_gpu_memory_tracking_enabled()) {
		alloc_create_info.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE;
		VkResult err = vmaCreateImage(
			allocator, &create_info, &alloc_create_info, &vk_image, &allocation, &alloc_info);
		ERR_FAIL_COND_V_MSG(err, TextureID(),
			vformat("Couldn't create Vulkan image in memory for use with extra GPU memory tracking "
					"(VkResult error %d).",
				err));
	}
	else {
		VkResult err = vkCreateImage(vk_device, &create_info,
			VKC::get_allocation_callbacks(VK_OBJECT_TYPE_IMAGE), &vk_image);
		ERR_FAIL_COND_V_MSG(
			err, TextureID(), vformat("Couldn't create Vulkan image (VkResult error %d).", err));
		err = vmaAllocateMemoryForImage(
			allocator, vk_image, &alloc_create_info, &allocation, &alloc_info);
		ERR_FAIL_COND_V_MSG(err, TextureID(),
			vformat("Couldn't allocate memory for Vulkan image (VkResult error %d).", err));
		err = vmaBindImageMemory2(allocator, allocation, 0, vk_image, nullptr);
		ERR_FAIL_COND_V_MSG(err, TextureID(),
			vformat("Couldn't bind memory to Vulkan image (VkResult error %d).", err));
	}

	// Create view.

	VkImageViewCreateInfo image_view_create_info = {};
	image_view_create_info.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
	image_view_create_info.image = vk_image;
	image_view_create_info.viewType = (VkImageViewType)p_format.texture_type;
	image_view_create_info.format = RD_TO_VK_FORMAT[p_view.format];
	image_view_create_info.components.r = (VkComponentSwizzle)p_view.swizzle_r;
	image_view_create_info.components.g = (VkComponentSwizzle)p_view.swizzle_g;
	image_view_create_info.components.b = (VkComponentSwizzle)p_view.swizzle_b;
	image_view_create_info.components.a = (VkComponentSwizzle)p_view.swizzle_a;
	image_view_create_info.subresourceRange.levelCount = create_info.mipLevels;
	image_view_create_info.subresourceRange.layerCount = create_info.arrayLayers;
	if ((p_format.usage_bits & (RDC::TEXTURE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT |
								   RDC::TEXTURE_USAGE_DEPTH_RESOLVE_ATTACHMENT_BIT))) {
		image_view_create_info.subresourceRange.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
	}
	else {
		image_view_create_info.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
	}

	VkImageViewASTCDecodeModeEXT decode_mode;
	if (enabled_device_extension_names.has(VK_EXT_ASTC_DECODE_MODE_EXTENSION_NAME)) {
		if (image_view_create_info.format >= VK_FORMAT_ASTC_4x4_UNORM_BLOCK &&
			image_view_create_info.format <= VK_FORMAT_ASTC_12x12_SRGB_BLOCK) {
			decode_mode.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_ASTC_DECODE_MODE_EXT;
			decode_mode.pNext = nullptr;
			decode_mode.decodeMode = VK_FORMAT_R8G8B8A8_UNORM;
			image_view_create_info.pNext = &decode_mode;
		}
	}

	VkImageView vk_image_view = VK_NULL_HANDLE;
	VkResult err = vkCreateImageView(vk_device, &image_view_create_info,
		VKC::get_allocation_callbacks(VK_OBJECT_TYPE_IMAGE_VIEW), &vk_image_view);
	if (err) {
		if (!Engine::is_extra_gpu_memory_tracking_enabled()) {
			vmaDestroyImage(allocator, vk_image, allocation);
		}
		else {
			vkDestroyImage(
				vk_device, vk_image, VKC::get_allocation_callbacks(VK_OBJECT_TYPE_IMAGE));
			vmaFreeMemory(allocator, allocation);
		}

		ERR_FAIL_COND_V_MSG(err, TextureID(),
			vformat("Couldn't create Vulkan image view (VkResult error %d).", err));
	}

	// Bookkeep.

	TextureInfo* tex_info = VersatileResource::allocate<TextureInfo>(resources_allocator);
	tex_info->vk_image = vk_image;
	tex_info->vk_view = vk_image_view;
	tex_info->rd_format = p_format.format;
	tex_info->vk_create_info = create_info;
	tex_info->vk_view_create_info = image_view_create_info;
	tex_info->alloc_handle = allocation;
	tex_info->is_subsampled = Utils::has_flag(create_info.flags, VK_IMAGE_CREATE_SUBSAMPLED_BIT_EXT);
#ifdef DEBUG_ENABLED
	tex_info->transient = Utils::has_flag(p_format.usage_bits, RDC::TEXTURE_USAGE_TRANSIENT_BIT);
#endif
	vmaGetAllocationInfo(allocator, tex_info->alloc_handle, &tex_info->alloc_info);

#if PRINT_NATIVE_COMMANDS
	print_line(
		vformat("vkCreateImageView: 0x%uX for 0x%uX", uint64_t(vk_image_view), uint64_t(vk_image)));
#endif

	return TextureID(tex_info);
}

RDD::TextureID RenderingDeviceDriverVulkan::texture_create_from_extension(uint64_t p_native_texture,
	RDC::TextureType p_type, RDC::DataFormat p_format, uint32_t p_array_layers, bool p_depth_stencil,
	uint32_t p_mipmaps)
{
	VkImage vk_image = (VkImage)p_native_texture;

	// We only need to create a view into the already existing natively-provided texture.

	VkImageViewCreateInfo image_view_create_info = {};
	image_view_create_info.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
	image_view_create_info.image = vk_image;
	image_view_create_info.viewType = (VkImageViewType)p_type;
	image_view_create_info.format = RD_TO_VK_FORMAT[p_format];
	image_view_create_info.components.r = VK_COMPONENT_SWIZZLE_R;
	image_view_create_info.components.g = VK_COMPONENT_SWIZZLE_G;
	image_view_create_info.components.b = VK_COMPONENT_SWIZZLE_B;
	image_view_create_info.components.a = VK_COMPONENT_SWIZZLE_A;
	image_view_create_info.subresourceRange.baseMipLevel = 0;
	image_view_create_info.subresourceRange.levelCount = p_mipmaps;
	image_view_create_info.subresourceRange.layerCount = p_array_layers;
	image_view_create_info.subresourceRange.aspectMask =
		p_depth_stencil ? VK_IMAGE_ASPECT_DEPTH_BIT : VK_IMAGE_ASPECT_COLOR_BIT;

	VkImageView vk_image_view = VK_NULL_HANDLE;
	VkResult err = vkCreateImageView(vk_device, &image_view_create_info,
		VKC::get_allocation_callbacks(VK_OBJECT_TYPE_IMAGE_VIEW), &vk_image_view);
	if (err) {
		ERR_FAIL_COND_V_MSG(err, TextureID(),
			vformat("Couldn't create Vulkan image view for extension texture (VkResult error %d).",
				err));
	}

	// Bookkeep.

	TextureInfo* tex_info = VersatileResource::allocate<TextureInfo>(resources_allocator);
	tex_info->vk_view = vk_image_view;
	tex_info->rd_format = p_format;
	tex_info->vk_view_create_info = image_view_create_info;
#ifdef DEBUG_ENABLED
	tex_info->created_from_extension = true;
#endif
	return TextureID(tex_info);
}

RDD::TextureID RenderingDeviceDriverVulkan::texture_create_shared(
	TextureID p_original_texture, const TextureView& p_view)
{
	const TextureInfo* owner_tex_info = (const TextureInfo*)p_original_texture.id;
#ifdef DEBUG_ENABLED
	ERR_FAIL_COND_V(
		!owner_tex_info->alloc_handle && !owner_tex_info->created_from_extension, TextureID());
#endif
	VkImageViewCreateInfo image_view_create_info = owner_tex_info->vk_view_create_info;
	image_view_create_info.format = RD_TO_VK_FORMAT[p_view.format];
	image_view_create_info.components.r = (VkComponentSwizzle)p_view.swizzle_r;
	image_view_create_info.components.g = (VkComponentSwizzle)p_view.swizzle_g;
	image_view_create_info.components.b = (VkComponentSwizzle)p_view.swizzle_b;
	image_view_create_info.components.a = (VkComponentSwizzle)p_view.swizzle_a;

	if (enabled_device_extension_names.has(VK_KHR_MAINTENANCE_2_EXTENSION_NAME)) {
		// May need to make VK_KHR_maintenance2 mandatory and thus has Vulkan 1.1 be our minimum
		// supported version if we require setting this information. Vulkan 1.0 may simply not care.
		if (image_view_create_info.format != owner_tex_info->vk_view_create_info.format) {
			VkImageViewUsageCreateInfo* usage_info = ALLOCA_SINGLE(VkImageViewUsageCreateInfo);
			*usage_info = {};
			usage_info->sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_USAGE_CREATE_INFO;
			usage_info->usage = owner_tex_info->vk_create_info.usage;

			// Certain features may not be available for the format of the view.
			{
				VkFormatProperties properties = {};
				vkGetPhysicalDeviceFormatProperties(
					physical_device, RD_TO_VK_FORMAT[p_view.format], &properties);
				const VkFormatFeatureFlags& supported_flags =
					owner_tex_info->vk_create_info.tiling == VK_IMAGE_TILING_LINEAR
						? properties.linearTilingFeatures
						: properties.optimalTilingFeatures;
				if ((usage_info->usage & VK_IMAGE_USAGE_STORAGE_BIT) &&
					!(supported_flags & VK_FORMAT_FEATURE_STORAGE_IMAGE_BIT)) {
					usage_info->usage = Utils::clear_flag(usage_info->usage, VK_IMAGE_USAGE_STORAGE_BIT);
				}
				if ((usage_info->usage & VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT) &&
					!(supported_flags & VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT)) {
					usage_info->usage = Utils::clear_flag(usage_info->usage, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT);
				}
			}

			image_view_create_info.pNext = usage_info;
		}
	}

	VkImageView new_vk_image_view = VK_NULL_HANDLE;
	VkResult err = vkCreateImageView(vk_device, &image_view_create_info,
		VKC::get_allocation_callbacks(VK_OBJECT_TYPE_IMAGE_VIEW), &new_vk_image_view);
	ERR_FAIL_COND_V_MSG(err, TextureID(),
		vformat("Couldn't create Vulkan image view for shared texture (VkResult error %d).", err));

	// Bookkeep.

	TextureInfo* tex_info = VersatileResource::allocate<TextureInfo>(resources_allocator);
	*tex_info = *owner_tex_info;
	tex_info->vk_view = new_vk_image_view;
	tex_info->vk_view_create_info = image_view_create_info;
	tex_info->alloc_handle = nullptr;
	tex_info->alloc_info = {};

#if PRINT_NATIVE_COMMANDS
	print_line(vformat("vkCreateImageView: 0x%uX for 0x%uX", uint64_t(new_vk_image_view),
		uint64_t(owner_tex_info->vk_view_create_info.image)));
#endif

	return TextureID(tex_info);
}

RDD::TextureID RenderingDeviceDriverVulkan::texture_create_shared_from_slice(
	TextureID p_original_texture, const TextureView& p_view, RDC::TextureSliceType p_slice_type,
	uint32_t p_layer, uint32_t p_layers, uint32_t p_mipmap, uint32_t p_mipmaps)
{
	const TextureInfo* owner_tex_info = (const TextureInfo*)p_original_texture.id;
#ifdef DEBUG_ENABLED
	ERR_FAIL_COND_V(
		!owner_tex_info->alloc_handle && !owner_tex_info->created_from_extension, TextureID());
#endif

	VkImageViewCreateInfo image_view_create_info = owner_tex_info->vk_view_create_info;
	switch (p_slice_type) {
	case RDC::TEXTURE_SLICE_2D: {
		image_view_create_info.viewType = VK_IMAGE_VIEW_TYPE_2D;
	} break;
	case RDC::TEXTURE_SLICE_3D: {
		image_view_create_info.viewType = VK_IMAGE_VIEW_TYPE_3D;
	} break;
	case RDC::TEXTURE_SLICE_CUBEMAP: {
		image_view_create_info.viewType = VK_IMAGE_VIEW_TYPE_CUBE;
	} break;
	case RDC::TEXTURE_SLICE_2D_ARRAY: {
		image_view_create_info.viewType = VK_IMAGE_VIEW_TYPE_2D_ARRAY;
	} break;
	default: {
		return TextureID(nullptr);
	}
	}
	image_view_create_info.format = RD_TO_VK_FORMAT[p_view.format];
	image_view_create_info.components.r = (VkComponentSwizzle)p_view.swizzle_r;
	image_view_create_info.components.g = (VkComponentSwizzle)p_view.swizzle_g;
	image_view_create_info.components.b = (VkComponentSwizzle)p_view.swizzle_b;
	image_view_create_info.components.a = (VkComponentSwizzle)p_view.swizzle_a;
	image_view_create_info.subresourceRange.baseMipLevel = p_mipmap;
	image_view_create_info.subresourceRange.levelCount = p_mipmaps;
	image_view_create_info.subresourceRange.baseArrayLayer = p_layer;
	image_view_create_info.subresourceRange.layerCount = p_layers;

	VkImageView new_vk_image_view = VK_NULL_HANDLE;
	VkResult err = vkCreateImageView(vk_device, &image_view_create_info,
		VKC::get_allocation_callbacks(VK_OBJECT_TYPE_IMAGE_VIEW), &new_vk_image_view);
	ERR_FAIL_COND_V_MSG(err, TextureID(),
		vformat(
			"Couldn't create Vulkan image view for shared texture from slice (VkResult error %d).",
			err));

	// Bookkeep.

	TextureInfo* tex_info = VersatileResource::allocate<TextureInfo>(resources_allocator);
	*tex_info = *owner_tex_info;
	tex_info->vk_view = new_vk_image_view;
	tex_info->vk_view_create_info = image_view_create_info;
	tex_info->alloc_handle = nullptr;
	tex_info->alloc_info = {};

#if PRINT_NATIVE_COMMANDS
	print_line(vformat("vkCreateImageView: 0x%uX for 0x%uX (%d %d %d %d)",
		uint64_t(new_vk_image_view), uint64_t(owner_tex_info->vk_view_create_info.image), p_mipmap,
		p_mipmaps, p_layer, p_layers));
#endif

	return TextureID(tex_info);
}

void RenderingDeviceDriverVulkan::texture_free(TextureID p_texture)
{
	TextureInfo* tex_info = (TextureInfo*)p_texture.id;
	vkDestroyImageView(
		vk_device, tex_info->vk_view, VKC::get_allocation_callbacks(VK_OBJECT_TYPE_IMAGE_VIEW));
	if (tex_info->alloc_handle) {
		if (!Engine::is_extra_gpu_memory_tracking_enabled()) {
			vmaDestroyImage(
				allocator, tex_info->vk_view_create_info.image, tex_info->alloc_handle);
		}
		else {
			vkDestroyImage(vk_device, tex_info->vk_image,
				VKC::get_allocation_callbacks(VK_OBJECT_TYPE_BUFFER));
			vmaFreeMemory(allocator, tex_info->alloc_handle);
		}
	}
	VersatileResource::free(resources_allocator, tex_info);
}

uint64_t RenderingDeviceDriverVulkan::texture_get_allocation_size(TextureID p_texture)
{
	const TextureInfo* tex_info = (const TextureInfo*)p_texture.id;
	return tex_info->alloc_info.size;
}

void RenderingDeviceDriverVulkan::texture_get_copyable_layout(
	TextureID p_texture, const TextureSubresource& p_subresource, TextureCopyableLayout* r_layout)
{
	const TextureInfo* tex_info = (const TextureInfo*)p_texture.id;

	uint32_t w = MAX(1u, tex_info->vk_create_info.extent.width >> p_subresource.second.second);
	uint32_t h = MAX(1u, tex_info->vk_create_info.extent.height >> p_subresource.second.second);
	uint32_t d = MAX(1u, tex_info->vk_create_info.extent.depth >> p_subresource.second.second);

	uint32_t bw = 0, bh = 0;
	RDC::get_compressed_image_format_block_dimensions(tex_info->rd_format, bw, bh);

	uint32_t sbw = 0, sbh = 0;
	*r_layout = {};
	r_layout->first = RDC::get_image_format_required_size(tex_info->rd_format, w, h, d, 1, &sbw, &sbh);
	r_layout->second = r_layout->first / ((sbh / bh) * d);
}

Vector<uint8_t> RenderingDeviceDriverVulkan::texture_get_data(TextureID p_texture, uint32_t p_layer)
{
	const TextureInfo* tex = (const TextureInfo*)p_texture.id;

	RDC::DataFormat tex_format = tex->rd_format;
	uint32_t tex_width = tex->vk_create_info.extent.width;
	uint32_t tex_height = tex->vk_create_info.extent.height;
	uint32_t tex_depth = tex->vk_create_info.extent.depth;
	uint32_t tex_mipmaps = tex->vk_create_info.mipLevels;

	uint32_t width, height, depth;
	uint32_t tight_mip_size = RDC::get_image_format_required_size(
		tex_format, tex_width, tex_height, tex_depth, tex_mipmaps, &width, &height, &depth);

	Vector<uint8_t> image_data;
	image_data.resize(tight_mip_size);

	uint32_t blockw, blockh;
	RDC::get_compressed_image_format_block_dimensions(tex_format, blockw, blockh);
	uint32_t block_size = RDC::get_compressed_image_format_block_byte_size(tex_format);
	uint32_t pixel_size = RDC::get_image_format_pixel_size(tex_format);

	void* data_ptr = nullptr;
	VkResult err = vmaMapMemory(allocator, tex->alloc_handle, &data_ptr);
	ERR_FAIL_COND_V_MSG(err, Vector<uint8_t>(),
		vformat("Couldn't map Vulkan memory for texture (VkResult error %d).", err));

	{
		uint8_t* w = image_data.ptrw();

		uint32_t mipmap_offset = 0;
		for (uint32_t mm_i = 0; mm_i < tex_mipmaps; mm_i++) {
			uint32_t image_total = RDC::get_image_format_required_size(
				tex_format, tex_width, tex_height, tex_depth, mm_i + 1, &width, &height, &depth);

			uint8_t* write_ptr_mipmap = w + mipmap_offset;
			tight_mip_size = image_total - mipmap_offset;

			VkImageSubresource vk_subres = {};
			vk_subres.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
			vk_subres.arrayLayer = p_layer;
			vk_subres.mipLevel = mm_i;

			VkSubresourceLayout vk_layout = {};
			vkGetImageSubresourceLayout(
				vk_device, tex->vk_view_create_info.image, &vk_subres, &vk_layout);

			for (uint32_t z = 0; z < depth; z++) {
				uint8_t* write_ptr = write_ptr_mipmap + z * tight_mip_size / depth;
				const uint8_t* slice_read_ptr =
					(uint8_t*)data_ptr + vk_layout.offset + z * vk_layout.depthPitch;

				if (block_size > 1) {
					// Compressed.
					uint32_t line_width = (block_size * (width / blockw));
					for (uint32_t y = 0; y < height / blockh; y++) {
						const uint8_t* rptr = slice_read_ptr + y * vk_layout.rowPitch;
						uint8_t* wptr = write_ptr + y * line_width;

						memcpy(wptr, rptr, line_width);
					}
				}
				else {
					// Uncompressed.
					for (uint32_t y = 0; y < height; y++) {
						const uint8_t* rptr = slice_read_ptr + y * vk_layout.rowPitch;
						uint8_t* wptr = write_ptr + y * pixel_size * width;
						memcpy(wptr, rptr, (uint64_t)pixel_size * width);
					}
				}
			}

			mipmap_offset = image_total;
		}
	}

	vmaUnmapMemory(allocator, tex->alloc_handle);

	return image_data;
}

uint32_t RenderingDeviceDriverVulkan::texture_get_usages_supported_by_format(
	RDC::DataFormat p_format, bool p_cpu_readable)
{
	if (p_format >= RDC::DATA_FORMAT_ASTC_4x4_SFLOAT_BLOCK &&
		p_format <= RDC::DATA_FORMAT_ASTC_12x12_SFLOAT_BLOCK &&
		!enabled_device_extension_names.has(VK_EXT_TEXTURE_COMPRESSION_ASTC_HDR_EXTENSION_NAME)) {
		// Formats that were introduced later with extensions must not reach
		// vkGetPhysicalDeviceFormatProperties if the extension isn't available. This means it's not
		// supported.
		return 0;
	}
	VkFormatProperties properties = {};
	vkGetPhysicalDeviceFormatProperties(physical_device, RD_TO_VK_FORMAT[p_format], &properties);

	const VkFormatFeatureFlags& flags =
		p_cpu_readable ? properties.linearTilingFeatures : properties.optimalTilingFeatures;

	// Everything supported by default makes an all-or-nothing check easier for the caller.
	uint32_t supported = INT64_MAX;

	if (!(flags & VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT)) {
		supported = Utils::clear_flag(supported, RDC::TEXTURE_USAGE_SAMPLING_BIT);
	}
	if (!(flags & VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT)) {
		supported = Utils::clear_flag(supported, RDC::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT);
	}
	if (!(flags & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT)) {
		supported = Utils::clear_flag(supported, RDC::TEXTURE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT);
		supported = Utils::clear_flag(supported, RDC::TEXTURE_USAGE_DEPTH_RESOLVE_ATTACHMENT_BIT);
	}
	if (!(flags & VK_FORMAT_FEATURE_STORAGE_IMAGE_BIT)) {
		supported = Utils::clear_flag(supported, RDC::TEXTURE_USAGE_STORAGE_BIT);
	}
	if (!(flags & VK_FORMAT_FEATURE_STORAGE_IMAGE_ATOMIC_BIT)) {
		supported = Utils::clear_flag(supported, RDC::TEXTURE_USAGE_STORAGE_ATOMIC_BIT);
	}
	if (p_format != RDC::DATA_FORMAT_R8_UINT && p_format != RDC::DATA_FORMAT_R8G8_UNORM) {
		supported = Utils::clear_flag(supported, RDC::TEXTURE_USAGE_VRS_ATTACHMENT_BIT);
	}

	return supported;
}

bool RenderingDeviceDriverVulkan::texture_can_make_shared_with_format(
	TextureID p_texture, RDC::DataFormat p_format, bool& r_raw_reinterpretation)
{
	r_raw_reinterpretation = false;
	return true;
}

// RDD::SamplerRepeatMode == VkSamplerAddressMode.
static_assert(ENUM_MEMBERS_EQUAL(RDC::SAMPLER_REPEAT_MODE_REPEAT, VK_SAMPLER_ADDRESS_MODE_REPEAT));
static_assert(ENUM_MEMBERS_EQUAL(
	RDC::SAMPLER_REPEAT_MODE_MIRRORED_REPEAT, VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT));
static_assert(ENUM_MEMBERS_EQUAL(
	RDC::SAMPLER_REPEAT_MODE_CLAMP_TO_EDGE, VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE));
static_assert(ENUM_MEMBERS_EQUAL(
	RDC::SAMPLER_REPEAT_MODE_CLAMP_TO_BORDER, VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER));
static_assert(ENUM_MEMBERS_EQUAL(
	RDC::SAMPLER_REPEAT_MODE_MIRROR_CLAMP_TO_EDGE, VK_SAMPLER_ADDRESS_MODE_MIRROR_CLAMP_TO_EDGE));

// RDC::SamplerBorderColor == VkBorderColor.
static_assert(ENUM_MEMBERS_EQUAL(
	RDC::SAMPLER_BORDER_COLOR_FLOAT_TRANSPARENT_BLACK, VK_BORDER_COLOR_FLOAT_TRANSPARENT_BLACK));
static_assert(ENUM_MEMBERS_EQUAL(
	RDC::SAMPLER_BORDER_COLOR_INT_TRANSPARENT_BLACK, VK_BORDER_COLOR_INT_TRANSPARENT_BLACK));
static_assert(ENUM_MEMBERS_EQUAL(
	RDC::SAMPLER_BORDER_COLOR_FLOAT_OPAQUE_BLACK, VK_BORDER_COLOR_FLOAT_OPAQUE_BLACK));
static_assert(ENUM_MEMBERS_EQUAL(
	RDC::SAMPLER_BORDER_COLOR_INT_OPAQUE_BLACK, VK_BORDER_COLOR_INT_OPAQUE_BLACK));
static_assert(ENUM_MEMBERS_EQUAL(
	RDC::SAMPLER_BORDER_COLOR_FLOAT_OPAQUE_WHITE, VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE));
static_assert(ENUM_MEMBERS_EQUAL(
	RDC::SAMPLER_BORDER_COLOR_INT_OPAQUE_WHITE, VK_BORDER_COLOR_INT_OPAQUE_WHITE));

RDD::SamplerID RenderingDeviceDriverVulkan::sampler_create(const RDC::SamplerState& p_state)
{
	VkSamplerCreateInfo sampler_create_info = {};
	sampler_create_info.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
	sampler_create_info.pNext = nullptr;
	sampler_create_info.flags = 0;
	sampler_create_info.magFilter =
		p_state.mag_filter == RDC::SAMPLER_FILTER_LINEAR ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
	sampler_create_info.minFilter =
		p_state.min_filter == RDC::SAMPLER_FILTER_LINEAR ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
	sampler_create_info.mipmapMode = p_state.mip_filter == RDC::SAMPLER_FILTER_LINEAR
										 ? VK_SAMPLER_MIPMAP_MODE_LINEAR
										 : VK_SAMPLER_MIPMAP_MODE_NEAREST;
	sampler_create_info.addressModeU = (VkSamplerAddressMode)p_state.repeat_u;
	sampler_create_info.addressModeV = (VkSamplerAddressMode)p_state.repeat_v;
	sampler_create_info.addressModeW = (VkSamplerAddressMode)p_state.repeat_w;
	sampler_create_info.mipLodBias = p_state.lod_bias;
	sampler_create_info.anisotropyEnable =
		p_state.use_anisotropy && (physical_device_features.samplerAnisotropy == VK_TRUE);
	sampler_create_info.maxAnisotropy = p_state.anisotropy_max;
	sampler_create_info.compareEnable = p_state.enable_compare;
	sampler_create_info.compareOp = (VkCompareOp)p_state.compare_op;
	sampler_create_info.minLod = p_state.min_lod;
	sampler_create_info.maxLod = p_state.max_lod;
	sampler_create_info.borderColor = (VkBorderColor)p_state.border_color;
	sampler_create_info.unnormalizedCoordinates = p_state.unnormalized_uvw;

	VkSampler vk_sampler = VK_NULL_HANDLE;
	VkResult res = vkCreateSampler(vk_device, &sampler_create_info,
		VKC::get_allocation_callbacks(VK_OBJECT_TYPE_SAMPLER), &vk_sampler);
	ERR_FAIL_COND_V_MSG(
		res, SamplerID(), vformat("Couldn't create Vulkan sampler (VkResult error %d).", res));

	return SamplerID(vk_sampler);
}

void RenderingDeviceDriverVulkan::sampler_free(SamplerID p_sampler)
{
	vkDestroySampler(
		vk_device, (VkSampler)p_sampler.id, VKC::get_allocation_callbacks(VK_OBJECT_TYPE_SAMPLER));
}

bool RenderingDeviceDriverVulkan::sampler_is_format_supported_for_filter(
	RDC::DataFormat p_format, RDC::SamplerFilter p_filter)
{
	switch (p_filter) {
	case RDC::SAMPLER_FILTER_NEAREST: {
		return true;
	}
	case RDC::SAMPLER_FILTER_LINEAR: {
		VkFormatProperties properties = {};
		vkGetPhysicalDeviceFormatProperties(
			physical_device, RD_TO_VK_FORMAT[p_format], &properties);
		return (
			properties.optimalTilingFeatures & VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT);
	}
	}
	return false;
}

#ifdef ARRAY_SIZE
#undef ARRAY_SIZE
#endif
#ifdef VULKAN_RAYTRACING_ENABLED
#undef VULKAN_RAYTRACING_ENABLED
#endif
#ifdef PRINT_NATIVE_COMMANDS
#undef PRINT_NATIVE_COMMANDS
#endif
#ifdef RESPV_ENABLED
#undef RESPV_ENABLED
#endif
#ifdef RESPV_ONLY_INLINE_SHADERS_WITH_SPEC_CONSTANTS
#undef RESPV_ONLY_INLINE_SHADERS_WITH_SPEC_CONSTANTS
#endif
#ifdef RESPV_VERBOSE
#undef RESPV_VERBOSE
#endif
#ifdef RESPV_DONT_REMOVE_DEAD_CODE
#undef RESPV_DONT_REMOVE_DEAD_CODE
#endif
#ifdef RECORD_PIPELINE_STATISTICS
#undef RECORD_PIPELINE_STATISTICS
#endif
#ifdef RECORD_PIPELINE_STATISTICS_PATH
#undef RECORD_PIPELINE_STATISTICS_PATH
#endif
#ifdef VK_DEVICEFEATURE_ENABLE_IF
#undef VK_DEVICEFEATURE_ENABLE_IF
#endif
#ifdef None
#undef None
#endif
#ifdef Status
#undef Status
#endif
#ifdef Bool
#undef Bool
#endif
#ifdef True
#undef True
#endif
#ifdef False
#undef False
#endif
#ifdef CursorShape
#undef CursorShape
#endif
#ifdef KeyPress
#undef KeyPress
#endif
#ifdef KeyRelease
#undef KeyRelease
#endif
#ifdef FocusIn
#undef FocusIn
#endif
#ifdef FocusOut
#undef FocusOut
#endif
#ifdef Expose
#undef Expose
#endif
#ifdef FontChange
#undef FontChange
#endif
#ifdef Unsorted
#undef Unsorted
#endif
#ifdef Always
#undef Always
#endif
#ifdef Above
#undef Above
#endif
#ifdef Below
#undef Below
#endif
#endif // VULKAN_ENABLED

