/**************************************************************************/
/*  rendering_device_driver_vulkan.hh                                     */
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

#include "servers/display/display_server.hh"
#include "drivers/vulkan/rendering_context_vulkan.hh"

#ifdef VULKAN_ENABLED

#include <thirdparty/misc/smolv.h>

#ifdef DEBUG_ENABLED
#ifndef _MSC_VER
#define _DEBUG
#endif
#endif
#include <drivers/vulkan/godot_vulkan.h>
#include <thirdparty/re-spirv/re-spirv.h>
#include <thirdparty/vulkan/vk_mem_alloc.h>

class FileAccess;

// Design principles:
// - Vulkan structs are zero-initialized and fields not requiring a non-zero value are omitted
// (except in cases where expresivity reasons apply).
class RenderingDeviceDriverVulkan : public RenderingDeviceDriver
{
	struct SwapChain;
	struct CommandQueue {
		LocalVector<VkSemaphore> image_semaphores;
		LocalVector<SwapChain*> image_semaphores_swap_chains;
		LocalVector<uint32_t> pending_semaphores_for_execute;
		LocalVector<uint32_t> pending_semaphores_for_fence;
		LocalVector<uint32_t> free_image_semaphores;
		LocalVector<Pair<void*, uint32_t>> image_semaphores_for_fences;
		uint32_t queue_family = 0;
		uint32_t queue_index = 0;
	};
	using RenderPassInfo = Pair<VkRenderPass, bool>;
	using Framebuffer = Pair<Pair<VkFramebuffer, uint32_t>, Pair<VkImage, Pair<VkImageSubresourceRange, bool>>>;
	using CommandBufferInfo = Pair<VkCommandBuffer, Pair<Framebuffer*, RenderPassInfo*>>;
	using Queue = Pair<Pair<VkQueue, uint32_t>, BinaryMutex>;

	uint32_t subgroup_capabilities_size = 0;
	uint32_t subgroup_capabilities_min_size = 0;
	uint32_t subgroup_capabilities_max_size = 0;
	VkShaderStageFlags subgroup_capabilities_supported_stages = 0;
	VkSubgroupFeatureFlags subgroup_capabilities_supported_operations = 0;
	VkBool32 subgroup_capabilities_quad_operations_in_all_stages = false;
	bool subgroup_capabilities_size_control_is_supported = false;
	uint32_t subgroup_capabilities_supported_stages_flags_rd() const;
	String subgroup_capabilities_supported_stages_desc() const;
	uint32_t subgroup_capabilities_supported_operations_flags_rd() const;
	String subgroup_capabilities_supported_operations_desc() const;

	bool shader_capabilities_shader_float16_is_supported = false;
	bool shader_capabilities_shader_int8_is_supported = false;

	bool storage_buffer_capabilities_storage_buffer_16_bit_access_is_supported = false;
	bool storage_buffer_capabilities_uniform_and_storage_buffer_16_bit_access_is_supported = false;
	bool storage_buffer_capabilities_storage_push_constant_16_is_supported = false;
	bool storage_buffer_capabilities_storage_input_output_16 = false;

	bool acceleration_structure_capabilities_acceleration_structure_support = false;
	uint32_t acceleration_structure_capabilities_min_acceleration_structure_scratch_offset_alignment = 0;

	bool raytracing_capabilities_raytracing_pipeline_support = false;
	uint32_t raytracing_capabilities_shader_group_handle_size = 0;
	uint32_t raytracing_capabilities_shader_group_handle_alignment = 0;
	uint32_t raytracing_capabilities_shader_group_handle_size_aligned = 0;
	uint32_t raytracing_capabilities_shader_group_base_alignment = 0;
	bool raytracing_capabilities_validation = false;

	PFN_vkCreateSwapchainKHR device_functions_CreateSwapchainKHR = nullptr;
	PFN_vkDestroySwapchainKHR device_functions_DestroySwapchainKHR = nullptr;
	PFN_vkGetSwapchainImagesKHR device_functions_GetSwapchainImagesKHR = nullptr;
	PFN_vkAcquireNextImageKHR device_functions_AcquireNextImageKHR = nullptr;
	PFN_vkQueuePresentKHR device_functions_QueuePresentKHR = nullptr;
	PFN_vkCreateRenderPass2KHR device_functions_CreateRenderPass2KHR = nullptr;
	PFN_vkCmdEndRenderPass2KHR device_functions_EndRenderPass2KHR = nullptr;
	PFN_vkCmdDebugMarkerBeginEXT device_functions_CmdDebugMarkerBeginEXT = nullptr;
	PFN_vkCmdDebugMarkerEndEXT device_functions_CmdDebugMarkerEndEXT = nullptr;
	PFN_vkCmdDebugMarkerInsertEXT device_functions_CmdDebugMarkerInsertEXT = nullptr;
	PFN_vkDebugMarkerSetObjectNameEXT device_functions_DebugMarkerSetObjectNameEXT = nullptr;
	PFN_vkGetDeviceFaultInfoEXT device_functions_GetDeviceFaultInfoEXT = nullptr;
	PFN_vkCreateAccelerationStructureKHR device_functions_CreateAccelerationStructureKHR = nullptr;
	PFN_vkDestroyAccelerationStructureKHR device_functions_DestroyAccelerationStructureKHR = nullptr;
	PFN_vkGetAccelerationStructureBuildSizesKHR device_functions_GetAccelerationStructureBuildSizesKHR = nullptr;
	PFN_vkCmdBuildAccelerationStructuresKHR device_functions_CmdBuildAccelerationStructuresKHR = nullptr;
	PFN_vkCreateRayTracingPipelinesKHR device_functions_CreateRaytracingPipelinesKHR = nullptr;
	PFN_vkGetRayTracingShaderGroupHandlesKHR device_functions_GetRayTracingShaderGroupHandlesKHR = nullptr;
	PFN_vkCmdTraceRaysKHR device_functions_CmdTraceRaysKHR = nullptr;

	// Debug marker extensions.
	VkDebugReportObjectTypeEXT _convert_to_debug_report_objectType(VkObjectType p_object_type);

	VkDevice vk_device = VK_NULL_HANDLE;
	RenderingContextDriverVulkan* context_driver = nullptr;
	RenderingContextDriver::Device context_device = {};
	uint32_t frame_count = 1;
	VkPhysicalDevice physical_device = VK_NULL_HANDLE;
	VkPhysicalDeviceProperties physical_device_properties = {};
	VkPhysicalDeviceFeatures physical_device_features = {};
	VkPhysicalDeviceFeatures requested_device_features = {};
	HashMap<CharString, bool> requested_device_extensions;
	HashSet<CharString> enabled_device_extension_names;
	TightLocalVector<TightLocalVector<Queue>> queue_families;
	TightLocalVector<VkQueueFamilyProperties> queue_family_properties;
	RDD::Capabilities device_capabilities = {DEVICE_UNKNOWN, {1, 0}};
	MultiviewCapabilities multiview_capabilities;
	FragmentShadingRateCapabilities fsr_capabilities;
	FragmentDensityMapCapabilities fdm_capabilities;
	RenderingShaderContainerFormat shader_container_format;
	bool buffer_device_address_support = false;
	bool vulkan_memory_model_support = false;
	bool vulkan_memory_model_device_scope_support = false;
	bool ray_query_support = false;
	bool pipeline_cache_control_support = false;
	bool device_fault_support = false;
	bool framebuffer_depth_resolve = false;
#if defined(VK_TRACK_DEVICE_MEMORY)
	bool device_memory_report_support = false;
#endif
#if defined(SWAPPY_FRAME_PACING_ENABLED)
	// Swappy frame pacer for Android.
	bool swappy_frame_pacer_enable = false;
	uint8_t swappy_mode =
		2; // See default value for display/window/frame_pacing/android/swappy_mode.
#endif
	LocalVector<VmaAllocation> pending_flushes_allocations;
	LocalVector<VkDeviceSize> pending_flushes_offsets;
	LocalVector<VkDeviceSize> pending_flushes_sizes;
	Ref<FileAccess> pipeline_statistics_file_access;
	Mutex pipeline_statistics_file_access_mutex;
	RDC::DriverWorkarounds driver_workarounds = {};

	void _register_requested_device_extension(const CharString& p_extension_name, bool p_required);
	Error _initialize_device_extensions();
	void _check_driver_workarounds(const VkPhysicalDeviceProperties& p_device_properties,
		const VkPhysicalDeviceDriverPropertiesKHR* p_driver_properties);
	void _get_device_properties();
	Error _check_device_features();
	Error _check_device_capabilities();
	void _choose_vrs_capabilities();
	Error _add_queue_create_info(LocalVector<VkDeviceQueueCreateInfo>& r_queue_create_info);
	Error _initialize_device(const LocalVector<VkDeviceQueueCreateInfo>& p_queue_create_info);
	Error _initialize_allocator();
	Error _initialize_pipeline_cache();
	VkResult _create_render_pass(VkDevice p_device, const VkRenderPassCreateInfo2* p_create_info,
		const VkAllocationCallbacks* p_allocator, VkRenderPass* p_render_pass);
	bool _release_image_semaphore(
		CommandQueue* p_command_queue, uint32_t p_semaphore_index, bool p_release_on_swap_chain);
	bool _recreate_image_semaphore(
		CommandQueue* p_command_queue, uint32_t p_semaphore_index, bool p_release_on_swap_chain);
	void _set_object_name(
		VkObjectType p_object_type, uint64_t p_object_handle, String p_object_name);

public:
	Error initialize(uint32_t p_device_index, uint32_t p_frame_count) override final;

private:
	VmaAllocator allocator = nullptr;
	HashMap<uint32_t, VmaPool> small_allocs_pools;

	VmaPool _find_or_create_small_allocs_pool(uint32_t p_mem_type_index);

private:
#if defined(DEBUG_ENABLED) || defined(DEV_ENABLED)
	// It's a circular buffer.
	BufferID breadcrumb_buffer;
	uint32_t breadcrumb_offset = 0u;
	uint32_t breadcrumb_id = 0u;
#endif

public:
	struct BufferInfo {
		VkBuffer vk_buffer = VK_NULL_HANDLE;
		VmaAllocation allocation_handle = nullptr;
		uint64_t allocation_size = UINT64_MAX;
		uint64_t size = 0;
		VkBufferView vk_view = VK_NULL_HANDLE;
		uint32_t dynamic_frame_index = UINT32_MAX;
		uint8_t* persistent_ptr = nullptr;
		uint64_t last_frame_mapped = 0;
	};
	static inline BufferInfo make_buffer_info()
	{
		return BufferInfo();
	}
	static inline bool buffer_is_dynamic(const BufferInfo& p_buf) { return p_buf.dynamic_frame_index != UINT32_MAX; }

	virtual BufferID buffer_create(uint64_t p_size, uint32_t p_usage,
		MemoryAllocationType p_allocation_type, uint64_t p_frames_drawn) override final;
	virtual bool buffer_set_texel_format(BufferID p_buffer, RDC::DataFormat p_format) override final;
	virtual void buffer_free(BufferID p_buffer) override final;
	virtual uint64_t buffer_get_allocation_size(BufferID p_buffer) override final;
	virtual uint8_t* buffer_map(BufferID p_buffer) override final;
	virtual void buffer_unmap(BufferID p_buffer) override final;
	virtual uint8_t* buffer_persistent_map_advance(
		BufferID p_buffer, uint64_t p_frames_drawn) override final;
	virtual uint64_t buffer_get_dynamic_offsets(Span<BufferID> p_buffers) override final;
	virtual void buffer_flush(BufferID p_buffer) override final;
	virtual uint64_t buffer_get_device_address(BufferID p_buffer) override final;

	struct TextureInfo
	{
		VkImage vk_image = VK_NULL_HANDLE;
		VkImageView vk_view = VK_NULL_HANDLE;
		RDC::DataFormat rd_format = RDC::DATA_FORMAT_MAX;
		VkImageCreateInfo vk_create_info = {};
		VkImageViewCreateInfo vk_view_create_info = {};

		VmaAllocation alloc_handle = nullptr;
		VmaAllocationInfo alloc_info = {};

		bool is_subsampled = false;
#ifdef DEBUG_ENABLED
		bool created_from_extension = false;
		bool transient = false;
#endif
	};

	VkSampleCountFlagBits _ensure_supported_sample_count(RDC::TextureSamples p_requested_sample_count);

public:
	virtual TextureID texture_create(
		const RDC::TextureFormat& p_format, const TextureView& p_view) override final;
	virtual TextureID texture_create_from_extension(uint64_t p_native_texture, RDC::TextureType p_type,
		RDC::DataFormat p_format, uint32_t p_array_layers, bool p_depth_stencil,
		uint32_t p_mipmaps) override final;
	virtual TextureID texture_create_shared(
		TextureID p_original_texture, const TextureView& p_view) override final;
	virtual TextureID texture_create_shared_from_slice(TextureID p_original_texture,
		const TextureView& p_view, RDC::TextureSliceType p_slice_type, uint32_t p_layer,
		uint32_t p_layers, uint32_t p_mipmap, uint32_t p_mipmaps) override final;
	virtual void texture_free(TextureID p_texture) override final;
	virtual uint64_t texture_get_allocation_size(TextureID p_texture) override final;
	virtual void texture_get_copyable_layout(TextureID p_texture,
		const TextureSubresource& p_subresource, TextureCopyableLayout* r_layout) override final;
	virtual Vector<uint8_t> texture_get_data(TextureID p_texture, uint32_t p_layer) override final;
	virtual uint32_t texture_get_usages_supported_by_format(
		RDC::DataFormat p_format, bool p_cpu_readable) override final;
	virtual bool texture_can_make_shared_with_format(
		TextureID p_texture, RDC::DataFormat p_format, bool& r_raw_reinterpretation) override final;

public:
	virtual SamplerID sampler_create(const RDC::SamplerState& p_state) final override;
	virtual void sampler_free(SamplerID p_sampler) final override;
	virtual bool sampler_is_format_supported_for_filter(
		RDC::DataFormat p_format, RDC::SamplerFilter p_filter) override final;

private:
	using VertexFormatInfo = Pair<Pair<TightLocalVector<VkVertexInputBindingDescription>, TightLocalVector<VkVertexInputAttributeDescription>>, VkPipelineVertexInputStateCreateInfo>;

public:
	virtual VertexFormatID vertex_format_create(Span<RDC::VertexAttribute> p_vertex_attribs,
		const RDC::VertexAttributeBindingsMap& p_vertex_bindings) override final;
	virtual void vertex_format_free(VertexFormatID p_vertex_format) override final;

	virtual void command_pipeline_barrier(CommandBufferID p_cmd_buffer,
		uint32_t p_dst_stages,
		VectorView<MemoryAccessBarrier> p_memory_barriers,
		VectorView<BufferBarrier> p_buffer_barriers, VectorView<TextureBarrier> p_texture_barriers) final;

private:
	using Fence = Pair<VkFence, CommandQueue*>;

public:
	virtual FenceID fence_create() override final;
	virtual Error fence_wait(FenceID p_fence) override final;
	virtual void fence_free(FenceID p_fence) override final;

	virtual SemaphoreID semaphore_create() override final;
	virtual void semaphore_free(SemaphoreID p_semaphore) override final;

	virtual CommandQueueFamilyID command_queue_family_get(
		uint32_t p_cmd_queue_family_bits,
		RenderingContextDriver::SurfaceID p_surface = 0) override final;
private:


public:
	virtual CommandQueueID command_queue_create(CommandQueueFamilyID p_cmd_queue_family,
		bool p_identify_as_main_queue = false) override final;
	virtual Error command_queue_execute_and_present(CommandQueueID p_cmd_queue,
		VectorView<SemaphoreID> p_wait_semaphores, VectorView<CommandBufferID> p_cmd_buffers,
		VectorView<SemaphoreID> p_cmd_semaphores, FenceID p_cmd_fence,
		VectorView<SwapChainID> p_swap_chains) override final;
	virtual void command_queue_free(CommandQueueID p_cmd_queue) override final;

private:
	using CommandPool = Pair<Pair<VkCommandPool, CommandBufferType>, LocalVector<CommandBufferInfo*>>;

public:
	virtual CommandPoolID command_pool_create(CommandQueueFamilyID p_cmd_queue_family,
		CommandBufferType p_cmd_buffer_type) override final;
	virtual bool command_pool_reset(CommandPoolID p_cmd_pool) override final;
	virtual void command_pool_free(CommandPoolID p_cmd_pool) override final;


public:
	virtual CommandBufferID command_buffer_create(CommandPoolID p_cmd_pool) override final;
	virtual bool command_buffer_begin(CommandBufferID p_cmd_buffer) override final;
	virtual bool command_buffer_begin_secondary(CommandBufferID p_cmd_buffer,
		RenderPassID p_render_pass, uint32_t p_subpass, FramebufferID p_framebuffer) override final;
	virtual void command_buffer_end(CommandBufferID p_cmd_buffer) override final;
	virtual void command_buffer_execute_secondary(CommandBufferID p_cmd_buffer,
		VectorView<CommandBufferID> p_secondary_cmd_buffers) override final;

private:
	struct SwapChain
	{
		VkSwapchainKHR vk_swapchain = VK_NULL_HANDLE;
		RenderingContextDriver::SurfaceID surface = RenderingContextDriver::SurfaceID();
		VkFormat format = VK_FORMAT_UNDEFINED;
		VkColorSpaceKHR color_space = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
		RDC::ColorSpace rdd_color_space = RDC::COLOR_SPACE_REC709_NONLINEAR_SRGB;
		TightLocalVector<VkImage> images;
		TightLocalVector<VkImageView> image_views;
		TightLocalVector<VkSemaphore> present_semaphores;
		TightLocalVector<FramebufferID> framebuffers;
		LocalVector<CommandQueue*> command_queues_acquired;
		LocalVector<uint32_t> command_queues_acquired_semaphores;
		RenderPassID render_pass;
		int pre_transform_rotation_degrees = 0;
		uint32_t image_index = 0;
#ifdef ANDROID_ENABLED
		uint64_t refresh_duration = 0;
#endif
	};

	bool _determine_swap_chain_format(RenderingContextDriver::SurfaceID p_surface,
		VkFormat& r_format, VkColorSpaceKHR& r_color_space, RDC::ColorSpace& r_rdd_color_space);
	void _swap_chain_release(SwapChain* p_swap_chain);

public:
	virtual SwapChainID swap_chain_create(
		RenderingContextDriver::SurfaceID p_surface) override final;
	virtual Error swap_chain_resize(CommandQueueID p_cmd_queue, SwapChainID p_swap_chain,
		uint32_t p_desired_framebuffer_count) override final;
	virtual FramebufferID swap_chain_acquire_framebuffer(CommandQueueID p_cmd_queue,
		SwapChainID p_swap_chain, bool& r_resize_required) override final;
	virtual RenderPassID swap_chain_get_render_pass(SwapChainID p_swap_chain) override final;
	virtual int swap_chain_get_pre_rotation_degrees(SwapChainID p_swap_chain) override final;
	virtual RDC::DataFormat swap_chain_get_format(SwapChainID p_swap_chain) override final;
	virtual RDC::ColorSpace swap_chain_get_color_space(SwapChainID p_swap_chain) override final;
	virtual bool swap_chain_get_hdr_output_supported(SwapChainID p_swap_chain) override final;
	virtual void swap_chain_set_max_fps(SwapChainID p_swap_chain, int p_max_fps) override final;
	virtual void swap_chain_free(SwapChainID p_swap_chain) override final;


public:
	virtual FramebufferID framebuffer_create(RenderPassID p_render_pass,
		VectorView<TextureID> p_attachments, uint32_t p_width, uint32_t p_height) override final;
	virtual void framebuffer_free(FramebufferID p_framebuffer) override final;

private:
	struct ShaderInfo {
		String shader_name;
		VkShaderStageFlags vk_push_constant_stages = 0;
		TightLocalVector<VkPipelineShaderStageCreateInfo> vk_stages_create_info;
		TightLocalVector<VkDescriptorSetLayout> vk_descriptor_set_layouts;
		TightLocalVector<respv::Shader> respv_shaders;
		TightLocalVector<Vector<uint8_t>> spirv_code;
		TightLocalVector<uint64_t> stages_spirv_sizes;
		VkPipelineLayout vk_pipeline_layout = VK_NULL_HANDLE;
	};

public:
	virtual ShaderID shader_create_from_container(
		const Ref<RenderingShaderContainer>& p_shader_container,
		const Vector<ImmutableSampler>& p_immutable_samplers) override final;
	virtual void shader_free(ShaderID p_shader) override final;

	virtual void shader_destroy_modules(ShaderID p_shader) override final;

	// Descriptor sets require allocation from a pool.
	// The documentation on how to use pools properly
	// is scarce, and the documentation is strange.
	//
	// Basically, you can mix and match pools as you
	// like, but you'll run into fragmentation issues.
	// Because of this, the recommended approach is to
	// create a pool for every descriptor set type, as
	// this prevents fragmentation.
	//
	// This is implemented here as a having a list of
	// pools (each can contain up to 64 sets) for each
	// set layout. The amount of sets for each type
	// is used as the key.

private:
	static const uint32_t MAX_UNIFORM_POOL_ELEMENT = 65535;

	using DescriptorSetPoolKey = FixedArray<uint16_t, RDC::UNIFORM_TYPE_MAX>;
	struct DescriptorSetPoolKeyComparator {
		_ALWAYS_INLINE_ bool operator()(const DescriptorSetPoolKey& p_a, const DescriptorSetPoolKey& p_b) const {
			for (size_t i = 0; i < RDC::UNIFORM_TYPE_MAX; ++i) {
				if (p_a[i] != p_b[i]) {
					return p_a[i] < p_b[i];
				}
			}
			return false;
		}
	};

	using DescriptorSetPools = RBMap<DescriptorSetPoolKey, HashMap<VkDescriptorPool, uint32_t>, DescriptorSetPoolKeyComparator>;
	DescriptorSetPools descriptor_set_pools;
	uint32_t max_descriptor_sets_per_pool = 64;

	HashMap<int, DescriptorSetPools> linear_descriptor_set_pools;
	bool linear_descriptor_pools_enabled = true;
	VkDescriptorPool _descriptor_set_pool_create(
		const DescriptorSetPoolKey& p_key, bool p_linear_pool);
	void _descriptor_set_pool_unreference(DescriptorSetPools::Iterator p_pool_sets_it,
		VkDescriptorPool p_vk_descriptor_pool, int p_linear_pool_index);

	// Global flag to toggle usage of immutable sampler when creating pipeline layouts.
	// It cannot change after creating the PSOs, since we need to skipping samplers when creating
	// uniform sets.
	bool immutable_samplers_enabled = true;

	using UniformSetInfo = Pair<Pair<VkDescriptorSet, Pair<VkDescriptorPool, VkDescriptorPool>>, Pair<DescriptorSetPools::Iterator, TightLocalVector<const BufferInfo*, uint32_t>>>;

	bool adreno_5xx_empty_descriptor_set_layout_workaround = false;

public:
	virtual UniformSetID uniform_set_create(VectorView<BoundUniform> p_uniforms, ShaderID p_shader,
		uint32_t p_set_index, int p_linear_pool_index) override final;
	virtual void linear_uniform_set_pools_reset(int p_linear_pool_index) override final;
	virtual void uniform_set_free(UniformSetID p_uniform_set) override final;
	virtual bool uniform_sets_have_linear_pools() const override final;
	virtual uint32_t uniform_sets_get_dynamic_offsets(VectorView<UniformSetID> p_uniform_sets,
		ShaderID p_shader, uint32_t p_first_set_index, uint32_t p_set_count) const override final;

	// ----- COMMANDS -----

	virtual void command_uniform_set_prepare_for_use(CommandBufferID p_cmd_buffer,
		UniformSetID p_uniform_set, ShaderID p_shader, uint32_t p_set_index) override final;

	/******************/
	/**** TRANSFER ****/
	/******************/

	virtual void command_clear_buffer(CommandBufferID p_cmd_buffer, BufferID p_buffer,
		uint64_t p_offset, uint64_t p_size) override final;
	virtual void command_copy_buffer(CommandBufferID p_cmd_buffer, BufferID p_src_buffer,
		BufferID p_dst_buffer, VectorView<BufferCopyRegion> p_regions) override final;

	virtual void command_copy_texture(CommandBufferID p_cmd_buffer, TextureID p_src_texture,
		TextureLayout p_src_texture_layout, TextureID p_dst_texture,
		TextureLayout p_dst_texture_layout, VectorView<TextureCopyRegion> p_regions) override final;
	virtual void command_resolve_texture(CommandBufferID p_cmd_buffer, TextureID p_src_texture,
		TextureLayout p_src_texture_layout, uint32_t p_src_layer, uint32_t p_src_mipmap,
		TextureID p_dst_texture, TextureLayout p_dst_texture_layout, uint32_t p_dst_layer,
		uint32_t p_dst_mipmap) override final;
	virtual void command_clear_color_texture(CommandBufferID p_cmd_buffer, TextureID p_texture,
		TextureLayout p_texture_layout, const Color& p_color,
		const TextureSubresourceRange& p_subresources) override final;
	virtual void command_clear_depth_stencil_texture(CommandBufferID p_cmd_buffer,
		TextureID p_texture, TextureLayout p_texture_layout, float p_depth, uint8_t p_stencil,
		const TextureSubresourceRange& p_subresources) override final;

	virtual void command_copy_buffer_to_texture(CommandBufferID p_cmd_buffer, BufferID p_src_buffer,
		TextureID p_dst_texture, TextureLayout p_dst_texture_layout,
		VectorView<BufferTextureCopyRegion> p_regions) override final;
	virtual void command_copy_texture_to_buffer(CommandBufferID p_cmd_buffer,
		TextureID p_src_texture, TextureLayout p_src_texture_layout, BufferID p_dst_buffer,
		VectorView<BufferTextureCopyRegion> p_regions) override final;

	/******************/
	/**** PIPELINE ****/
	/******************/
private:
	struct PipelineCacheHeader
	{
		uint32_t magic = 0;
		uint32_t data_size = 0;
		uint64_t data_hash = 0;
		uint32_t vendor_id = 0;
		uint32_t device_id = 0;
		uint32_t driver_version = 0;
		uint8_t uuid[VK_UUID_SIZE] = {};
		uint8_t driver_abi = 0;
	};

	static int caching_instance_count;
	String pipelines_cache_file_path;
	size_t pipelines_cache_current_size = 0;
	Vector<uint8_t> pipelines_cache_buffer;
	VkPipelineCache pipelines_cache_vk_cache = VK_NULL_HANDLE;
	String pipeline_cache_id;
	HashMap<uint64_t, bool> has_comp_alpha;

public:
	virtual void pipeline_free(PipelineID p_pipeline) override final;

	// ----- BINDING -----

	virtual void command_bind_push_constants(CommandBufferID p_cmd_buffer, ShaderID p_shader,
		uint32_t p_first_index, VectorView<uint32_t> p_data) override final;

	// ----- CACHE -----

	virtual bool pipeline_cache_create(const Vector<uint8_t>& p_data) override final;
	virtual void pipeline_cache_free() override final;
	virtual size_t pipeline_cache_query_size() override final;
	virtual Vector<uint8_t> pipeline_cache_serialize() override final;

	/*******************/
	/**** RENDERING ****/
	/*******************/

private:
	// ----- SUBPASS -----



public:
	virtual RenderPassID render_pass_create(VectorView<Attachment> p_attachments,
		VectorView<Subpass> p_subpasses, VectorView<SubpassDependency> p_subpass_dependencies,
		uint32_t p_view_count,
		AttachmentReference p_fragment_density_map_attachment) override final;
	virtual void render_pass_free(RenderPassID p_render_pass) override final;

	// ----- COMMANDS -----

	virtual void command_begin_render_pass(CommandBufferID p_cmd_buffer, RenderPassID p_render_pass,
		FramebufferID p_framebuffer, CommandBufferType p_cmd_buffer_type, const Rect2i& p_rect,
		VectorView<RenderPassClearValue> p_clear_values) override final;
	virtual void command_end_render_pass(CommandBufferID p_cmd_buffer) override final;
	virtual void command_next_render_subpass(
		CommandBufferID p_cmd_buffer, CommandBufferType p_cmd_buffer_type) override final;
	virtual void command_render_set_viewport(
		CommandBufferID p_cmd_buffer, VectorView<Rect2i> p_viewports) override final;
	virtual void command_render_set_scissor(
		CommandBufferID p_cmd_buffer, VectorView<Rect2i> p_scissors) override final;
	virtual void command_render_clear_attachments(CommandBufferID p_cmd_buffer,
		VectorView<AttachmentClear> p_attachment_clears, VectorView<Rect2i> p_rects) override final;

	// Binding.
	virtual void command_bind_render_pipeline(
		CommandBufferID p_cmd_buffer, PipelineID p_pipeline) override final;
	virtual void command_bind_render_uniform_sets(CommandBufferID p_cmd_buffer,
		VectorView<UniformSetID> p_uniform_sets, ShaderID p_shader, uint32_t p_first_set_index,
		uint32_t p_set_count, uint32_t p_dynamic_offsets) override final;

	// Drawing.
	virtual void command_render_draw(CommandBufferID p_cmd_buffer, uint32_t p_vertex_count,
		uint32_t p_instance_count, uint32_t p_base_vertex,
		uint32_t p_first_instance) override final;
	virtual void command_render_draw_indexed(CommandBufferID p_cmd_buffer, uint32_t p_index_count,
		uint32_t p_instance_count, uint32_t p_first_index, int32_t p_vertex_offset,
		uint32_t p_first_instance) override final;
	virtual void command_render_draw_indexed_indirect(CommandBufferID p_cmd_buffer,
		BufferID p_indirect_buffer, uint64_t p_offset, uint32_t p_draw_count,
		uint32_t p_stride) override final;
	virtual void command_render_draw_indexed_indirect_count(CommandBufferID p_cmd_buffer,
		BufferID p_indirect_buffer, uint64_t p_offset, BufferID p_count_buffer,
		uint64_t p_count_buffer_offset, uint32_t p_max_draw_count,
		uint32_t p_stride) override final;
	virtual void command_render_draw_indirect(CommandBufferID p_cmd_buffer,
		BufferID p_indirect_buffer, uint64_t p_offset, uint32_t p_draw_count,
		uint32_t p_stride) override final;
	virtual void command_render_draw_indirect_count(CommandBufferID p_cmd_buffer,
		BufferID p_indirect_buffer, uint64_t p_offset, BufferID p_count_buffer,
		uint64_t p_count_buffer_offset, uint32_t p_max_draw_count,
		uint32_t p_stride) override final;

	// Buffer binding.
	virtual void command_render_bind_vertex_buffers(CommandBufferID p_cmd_buffer,
		uint32_t p_binding_count, const BufferID* p_buffers, const uint64_t* p_offsets,
		uint64_t p_dynamic_offsets) override final;
	virtual void command_render_bind_index_buffer(CommandBufferID p_cmd_buffer, BufferID p_buffer,
		RDC::IndexBufferFormat p_format, uint64_t p_offset) override final;

	// Dynamic state.
	virtual void command_render_set_blend_constants(
		CommandBufferID p_cmd_buffer, const Color& p_constants) override final;
	virtual void command_render_set_line_width(
		CommandBufferID p_cmd_buffer, float p_width) override final;

	// ----- PIPELINE -----

	virtual PipelineID render_pipeline_create(ShaderID p_shader, VertexFormatID p_vertex_format,
		RDC::RenderPrimitive p_render_primitive, RDC::PipelineRasterizationState p_rasterization_state,
		RDC::PipelineMultisampleState p_multisample_state,
		RDC::PipelineDepthStencilState p_depth_stencil_state, RDC::PipelineColorBlendState p_blend_state,
		VectorView<int32_t> p_color_attachments,
		uint32_t p_dynamic_state, RenderPassID p_render_pass,
		uint32_t p_render_subpass,
		VectorView<RDC::PipelineSpecializationConstant> p_specialization_constants) override final;

	virtual void command_bind_compute_pipeline(
		CommandBufferID p_cmd_buffer, PipelineID p_pipeline) override final;
	virtual void command_bind_compute_uniform_sets(CommandBufferID p_cmd_buffer,
		VectorView<UniformSetID> p_uniform_sets, ShaderID p_shader, uint32_t p_first_set_index,
		uint32_t p_set_count, uint32_t p_dynamic_offsets) override final;
	virtual void command_compute_dispatch(CommandBufferID p_cmd_buffer, uint32_t p_x_groups,
		uint32_t p_y_groups, uint32_t p_z_groups) override final;
	virtual void command_compute_dispatch_indirect(
		CommandBufferID p_cmd_buffer, BufferID p_indirect_buffer, uint64_t p_offset) override final;
	virtual PipelineID compute_pipeline_create(ShaderID p_shader,
		VectorView<RDC::PipelineSpecializationConstant> p_specialization_constants) override final;

	/*****************/
	/**** QUERIES ****/
	/*****************/

	// ----- TIMESTAMP -----

	// Basic.
	virtual QueryPoolID timestamp_query_pool_create(uint32_t p_query_count) override final;
	virtual void timestamp_query_pool_free(QueryPoolID p_pool_id) override final;
	virtual void timestamp_query_pool_get_results(
		QueryPoolID p_pool_id, uint32_t p_query_count, uint64_t* r_results) override final;

	virtual uint64_t timestamp_query_result_to_time(uint64_t p_result) override final;

	// Commands.
	virtual void command_timestamp_query_pool_reset(
		CommandBufferID p_cmd_buffer, QueryPoolID p_pool_id, uint32_t p_query_count) override final;
	virtual void command_timestamp_write(
		CommandBufferID p_cmd_buffer, QueryPoolID p_pool_id, uint32_t p_index) override final;

	/****************/
	/**** LABELS ****/
	/****************/

	virtual void command_begin_label(CommandBufferID p_cmd_buffer, const char* p_label_name,
		const Color& p_color) override final;
	virtual void command_end_label(CommandBufferID p_cmd_buffer) override final;

	/****************/
	/**** DEBUG *****/
	/****************/
	virtual void command_insert_breadcrumb(
		CommandBufferID p_cmd_buffer, uint32_t p_data) override final;
	void print_lost_device_info();
	void on_device_lost() const;
	static String get_vulkan_result(VkResult err);

	virtual void begin_segment(uint32_t p_frame_index, uint32_t p_frames_drawn) override final;
	virtual void end_segment() override final;
	virtual void set_object_name(
		ObjectType p_type, ID p_driver_id, const String& p_name) override final;
	virtual uint64_t get_resource_native_handle(
		RDC::DriverResource p_type, ID p_driver_id) override final;
	virtual uint64_t get_total_memory_used() override final;
	virtual uint64_t get_lazily_memory_used() override final;
	virtual uint64_t limit_get(RDC::Limit p_limit) override final;
	virtual uint64_t api_trait_get(ApiTrait p_trait) override final;
	virtual bool has_feature(RDC::Features p_feature) override final;
	virtual const MultiviewCapabilities& get_multiview_capabilities() override final;
	virtual const FragmentShadingRateCapabilities&
	get_fragment_shading_rate_capabilities() override final;
	virtual const FragmentDensityMapCapabilities&
	get_fragment_density_map_capabilities() override final;
	virtual String get_api_name() const override final;
	virtual String get_api_version() const override final;
	virtual String get_pipeline_cache_uuid() const override final;
	virtual const Capabilities& get_capabilities() const override final;
	virtual const RenderingShaderContainerFormat&
	get_shader_container_format() const override final;

	virtual bool is_composite_alpha_supported(CommandQueueID p_queue) const override final;

	virtual RDC::DriverWorkarounds get_driver_workarounds() const override final;

private:
	using VersatileResource = VersatileResourceTemplate<BufferInfo, TextureInfo, VertexFormatInfo,
		ShaderInfo, UniformSetInfo, RenderPassInfo, CommandBufferInfo>;
	PagedAllocator<VersatileResource, true> resources_allocator;

public:
	RenderingDeviceDriverVulkan(RenderingContextDriverVulkan* p_context_driver);
	virtual ~RenderingDeviceDriverVulkan();
};

using VKC = RenderingContextDriverVulkan;

#if defined(SWAPPY_FRAME_PACING_ENABLED)
#include <thirdparty/swappy-frame-pacing/swappyVk.h>
#include "servers/display/display_server.hh"
#include "drivers/vulkan/rendering_context_vulkan.hh"
#endif

#define ARRAY_SIZE(a) std_size(a)

// Disable raytracing support on macOS and iOS due to MoltenVK limitations.
#if !(defined(MACOS_ENABLED) || defined(IOS_ENABLED))
#define VULKAN_RAYTRACING_ENABLED 1
#else
#define VULKAN_RAYTRACING_ENABLED 0
#endif

#define PRINT_NATIVE_COMMANDS 0

// Enable the use of re-spirv for optimizing shaders after applying specialization constants.
#define RESPV_ENABLED 1

// Only enable function inlining for re-spirv when dealing with a shader that uses specialization
// constants.
#define RESPV_ONLY_INLINE_SHADERS_WITH_SPEC_CONSTANTS 1

// Print additional information about every shader optimized with re-spirv.
#define RESPV_VERBOSE 0

// Disable dead code elimination when using re-spirv.
#define RESPV_DONT_REMOVE_DEAD_CODE 0

// Record numerous statistics about pipeline creation such as time and shader sizes. When combined
// with enabling and disabling re-spirv, this can be used to measure its effects.
#define RECORD_PIPELINE_STATISTICS 0

#if RECORD_PIPELINE_STATISTICS
#define RECORD_PIPELINE_STATISTICS_PATH "./pipelines.csv"
#endif

#if defined(DEBUG_ENABLED) || defined(DEV_ENABLED)
inline constexpr uint32_t BREADCRUMB_BUFFER_ENTRIES = 512u;
#endif

inline constexpr uint32_t MAX_DYNAMIC_BUFFERS = 8u; // Minimum guaranteed by Vulkan.

inline constexpr VkFormat RD_TO_VK_FORMAT[RDC::DATA_FORMAT_MAX] = {
	VK_FORMAT_R4G4_UNORM_PACK8,
	VK_FORMAT_R4G4B4A4_UNORM_PACK16,
	VK_FORMAT_B4G4R4A4_UNORM_PACK16,
	VK_FORMAT_R5G6B5_UNORM_PACK16,
	VK_FORMAT_B5G6R5_UNORM_PACK16,
	VK_FORMAT_R5G5B5A1_UNORM_PACK16,
	VK_FORMAT_B5G5R5A1_UNORM_PACK16,
	VK_FORMAT_A1R5G5B5_UNORM_PACK16,
	VK_FORMAT_R8_UNORM,
	VK_FORMAT_R8_SNORM,
	VK_FORMAT_R8_USCALED,
	VK_FORMAT_R8_SSCALED,
	VK_FORMAT_R8_UINT,
	VK_FORMAT_R8_SINT,
	VK_FORMAT_R8_SRGB,
	VK_FORMAT_R8G8_UNORM,
	VK_FORMAT_R8G8_SNORM,
	VK_FORMAT_R8G8_USCALED,
	VK_FORMAT_R8G8_SSCALED,
	VK_FORMAT_R8G8_UINT,
	VK_FORMAT_R8G8_SINT,
	VK_FORMAT_R8G8_SRGB,
	VK_FORMAT_R8G8B8_UNORM,
	VK_FORMAT_R8G8B8_SNORM,
	VK_FORMAT_R8G8B8_USCALED,
	VK_FORMAT_R8G8B8_SSCALED,
	VK_FORMAT_R8G8B8_UINT,
	VK_FORMAT_R8G8B8_SINT,
	VK_FORMAT_R8G8B8_SRGB,
	VK_FORMAT_B8G8R8_UNORM,
	VK_FORMAT_B8G8R8_SNORM,
	VK_FORMAT_B8G8R8_USCALED,
	VK_FORMAT_B8G8R8_SSCALED,
	VK_FORMAT_B8G8R8_UINT,
	VK_FORMAT_B8G8R8_SINT,
	VK_FORMAT_B8G8R8_SRGB,
	VK_FORMAT_R8G8B8A8_UNORM,
	VK_FORMAT_R8G8B8A8_SNORM,
	VK_FORMAT_R8G8B8A8_USCALED,
	VK_FORMAT_R8G8B8A8_SSCALED,
	VK_FORMAT_R8G8B8A8_UINT,
	VK_FORMAT_R8G8B8A8_SINT,
	VK_FORMAT_R8G8B8A8_SRGB,
	VK_FORMAT_B8G8R8A8_UNORM,
	VK_FORMAT_B8G8R8A8_SNORM,
	VK_FORMAT_B8G8R8A8_USCALED,
	VK_FORMAT_B8G8R8A8_SSCALED,
	VK_FORMAT_B8G8R8A8_UINT,
	VK_FORMAT_B8G8R8A8_SINT,
	VK_FORMAT_B8G8R8A8_SRGB,
	VK_FORMAT_A8B8G8R8_UNORM_PACK32,
	VK_FORMAT_A8B8G8R8_SNORM_PACK32,
	VK_FORMAT_A8B8G8R8_USCALED_PACK32,
	VK_FORMAT_A8B8G8R8_SSCALED_PACK32,
	VK_FORMAT_A8B8G8R8_UINT_PACK32,
	VK_FORMAT_A8B8G8R8_SINT_PACK32,
	VK_FORMAT_A8B8G8R8_SRGB_PACK32,
	VK_FORMAT_A2R10G10B10_UNORM_PACK32,
	VK_FORMAT_A2R10G10B10_SNORM_PACK32,
	VK_FORMAT_A2R10G10B10_USCALED_PACK32,
	VK_FORMAT_A2R10G10B10_SSCALED_PACK32,
	VK_FORMAT_A2R10G10B10_UINT_PACK32,
	VK_FORMAT_A2R10G10B10_SINT_PACK32,
	VK_FORMAT_A2B10G10R10_UNORM_PACK32,
	VK_FORMAT_A2B10G10R10_SNORM_PACK32,
	VK_FORMAT_A2B10G10R10_USCALED_PACK32,
	VK_FORMAT_A2B10G10R10_SSCALED_PACK32,
	VK_FORMAT_A2B10G10R10_UINT_PACK32,
	VK_FORMAT_A2B10G10R10_SINT_PACK32,
	VK_FORMAT_R16_UNORM,
	VK_FORMAT_R16_SNORM,
	VK_FORMAT_R16_USCALED,
	VK_FORMAT_R16_SSCALED,
	VK_FORMAT_R16_UINT,
	VK_FORMAT_R16_SINT,
	VK_FORMAT_R16_SFLOAT,
	VK_FORMAT_R16G16_UNORM,
	VK_FORMAT_R16G16_SNORM,
	VK_FORMAT_R16G16_USCALED,
	VK_FORMAT_R16G16_SSCALED,
	VK_FORMAT_R16G16_UINT,
	VK_FORMAT_R16G16_SINT,
	VK_FORMAT_R16G16_SFLOAT,
	VK_FORMAT_R16G16B16_UNORM,
	VK_FORMAT_R16G16B16_SNORM,
	VK_FORMAT_R16G16B16_USCALED,
	VK_FORMAT_R16G16B16_SSCALED,
	VK_FORMAT_R16G16B16_UINT,
	VK_FORMAT_R16G16B16_SINT,
	VK_FORMAT_R16G16B16_SFLOAT,
	VK_FORMAT_R16G16B16A16_UNORM,
	VK_FORMAT_R16G16B16A16_SNORM,
	VK_FORMAT_R16G16B16A16_USCALED,
	VK_FORMAT_R16G16B16A16_SSCALED,
	VK_FORMAT_R16G16B16A16_UINT,
	VK_FORMAT_R16G16B16A16_SINT,
	VK_FORMAT_R16G16B16A16_SFLOAT,
	VK_FORMAT_R32_UINT,
	VK_FORMAT_R32_SINT,
	VK_FORMAT_R32_SFLOAT,
	VK_FORMAT_R32G32_UINT,
	VK_FORMAT_R32G32_SINT,
	VK_FORMAT_R32G32_SFLOAT,
	VK_FORMAT_R32G32B32_UINT,
	VK_FORMAT_R32G32B32_SINT,
	VK_FORMAT_R32G32B32_SFLOAT,
	VK_FORMAT_R32G32B32A32_UINT,
	VK_FORMAT_R32G32B32A32_SINT,
	VK_FORMAT_R32G32B32A32_SFLOAT,
	VK_FORMAT_R64_UINT,
	VK_FORMAT_R64_SINT,
	VK_FORMAT_R64_SFLOAT,
	VK_FORMAT_R64G64_UINT,
	VK_FORMAT_R64G64_SINT,
	VK_FORMAT_R64G64_SFLOAT,
	VK_FORMAT_R64G64B64_UINT,
	VK_FORMAT_R64G64B64_SINT,
	VK_FORMAT_R64G64B64_SFLOAT,
	VK_FORMAT_R64G64B64A64_UINT,
	VK_FORMAT_R64G64B64A64_SINT,
	VK_FORMAT_R64G64B64A64_SFLOAT,
	VK_FORMAT_B10G11R11_UFLOAT_PACK32,
	VK_FORMAT_E5B9G9R9_UFLOAT_PACK32,
	VK_FORMAT_D16_UNORM,
	VK_FORMAT_X8_D24_UNORM_PACK32,
	VK_FORMAT_D32_SFLOAT,
	VK_FORMAT_S8_UINT,
	VK_FORMAT_D16_UNORM_S8_UINT,
	VK_FORMAT_D24_UNORM_S8_UINT,
	VK_FORMAT_D32_SFLOAT_S8_UINT,
	VK_FORMAT_BC1_RGB_UNORM_BLOCK,
	VK_FORMAT_BC1_RGB_SRGB_BLOCK,
	VK_FORMAT_BC1_RGBA_UNORM_BLOCK,
	VK_FORMAT_BC1_RGBA_SRGB_BLOCK,
	VK_FORMAT_BC2_UNORM_BLOCK,
	VK_FORMAT_BC2_SRGB_BLOCK,
	VK_FORMAT_BC3_UNORM_BLOCK,
	VK_FORMAT_BC3_SRGB_BLOCK,
	VK_FORMAT_BC4_UNORM_BLOCK,
	VK_FORMAT_BC4_SNORM_BLOCK,
	VK_FORMAT_BC5_UNORM_BLOCK,
	VK_FORMAT_BC5_SNORM_BLOCK,
	VK_FORMAT_BC6H_UFLOAT_BLOCK,
	VK_FORMAT_BC6H_SFLOAT_BLOCK,
	VK_FORMAT_BC7_UNORM_BLOCK,
	VK_FORMAT_BC7_SRGB_BLOCK,
	VK_FORMAT_ETC2_R8G8B8_UNORM_BLOCK,
	VK_FORMAT_ETC2_R8G8B8_SRGB_BLOCK,
	VK_FORMAT_ETC2_R8G8B8A1_UNORM_BLOCK,
	VK_FORMAT_ETC2_R8G8B8A1_SRGB_BLOCK,
	VK_FORMAT_ETC2_R8G8B8A8_UNORM_BLOCK,
	VK_FORMAT_ETC2_R8G8B8A8_SRGB_BLOCK,
	VK_FORMAT_EAC_R11_UNORM_BLOCK,
	VK_FORMAT_EAC_R11_SNORM_BLOCK,
	VK_FORMAT_EAC_R11G11_UNORM_BLOCK,
	VK_FORMAT_EAC_R11G11_SNORM_BLOCK,
	VK_FORMAT_ASTC_4x4_UNORM_BLOCK,
	VK_FORMAT_ASTC_4x4_SRGB_BLOCK,
	VK_FORMAT_ASTC_5x4_UNORM_BLOCK,
	VK_FORMAT_ASTC_5x4_SRGB_BLOCK,
	VK_FORMAT_ASTC_5x5_UNORM_BLOCK,
	VK_FORMAT_ASTC_5x5_SRGB_BLOCK,
	VK_FORMAT_ASTC_6x5_UNORM_BLOCK,
	VK_FORMAT_ASTC_6x5_SRGB_BLOCK,
	VK_FORMAT_ASTC_6x6_UNORM_BLOCK,
	VK_FORMAT_ASTC_6x6_SRGB_BLOCK,
	VK_FORMAT_ASTC_8x5_UNORM_BLOCK,
	VK_FORMAT_ASTC_8x5_SRGB_BLOCK,
	VK_FORMAT_ASTC_8x6_UNORM_BLOCK,
	VK_FORMAT_ASTC_8x6_SRGB_BLOCK,
	VK_FORMAT_ASTC_8x8_UNORM_BLOCK,
	VK_FORMAT_ASTC_8x8_SRGB_BLOCK,
	VK_FORMAT_ASTC_10x5_UNORM_BLOCK,
	VK_FORMAT_ASTC_10x5_SRGB_BLOCK,
	VK_FORMAT_ASTC_10x6_UNORM_BLOCK,
	VK_FORMAT_ASTC_10x6_SRGB_BLOCK,
	VK_FORMAT_ASTC_10x8_UNORM_BLOCK,
	VK_FORMAT_ASTC_10x8_SRGB_BLOCK,
	VK_FORMAT_ASTC_10x10_UNORM_BLOCK,
	VK_FORMAT_ASTC_10x10_SRGB_BLOCK,
	VK_FORMAT_ASTC_12x10_UNORM_BLOCK,
	VK_FORMAT_ASTC_12x10_SRGB_BLOCK,
	VK_FORMAT_ASTC_12x12_UNORM_BLOCK,
	VK_FORMAT_ASTC_12x12_SRGB_BLOCK,
	VK_FORMAT_G8B8G8R8_422_UNORM,
	VK_FORMAT_B8G8R8G8_422_UNORM,
	VK_FORMAT_G8_B8_R8_3PLANE_420_UNORM,
	VK_FORMAT_G8_B8R8_2PLANE_420_UNORM,
	VK_FORMAT_G8_B8_R8_3PLANE_422_UNORM,
	VK_FORMAT_G8_B8R8_2PLANE_422_UNORM,
	VK_FORMAT_G8_B8_R8_3PLANE_444_UNORM,
	VK_FORMAT_R10X6_UNORM_PACK16,
	VK_FORMAT_R10X6G10X6_UNORM_2PACK16,
	VK_FORMAT_R10X6G10X6B10X6A10X6_UNORM_4PACK16,
	VK_FORMAT_G10X6B10X6G10X6R10X6_422_UNORM_4PACK16,
	VK_FORMAT_B10X6G10X6R10X6G10X6_422_UNORM_4PACK16,
	VK_FORMAT_G10X6_B10X6_R10X6_3PLANE_420_UNORM_3PACK16,
	VK_FORMAT_G10X6_B10X6R10X6_2PLANE_420_UNORM_3PACK16,
	VK_FORMAT_G10X6_B10X6_R10X6_3PLANE_422_UNORM_3PACK16,
	VK_FORMAT_G10X6_B10X6R10X6_2PLANE_422_UNORM_3PACK16,
	VK_FORMAT_G10X6_B10X6_R10X6_3PLANE_444_UNORM_3PACK16,
	VK_FORMAT_R12X4_UNORM_PACK16,
	VK_FORMAT_R12X4G12X4_UNORM_2PACK16,
	VK_FORMAT_R12X4G12X4B12X4A12X4_UNORM_4PACK16,
	VK_FORMAT_G12X4B12X4G12X4R12X4_422_UNORM_4PACK16,
	VK_FORMAT_B12X4G12X4R12X4G12X4_422_UNORM_4PACK16,
	VK_FORMAT_G12X4_B12X4_R12X4_3PLANE_420_UNORM_3PACK16,
	VK_FORMAT_G12X4_B12X4R12X4_2PLANE_420_UNORM_3PACK16,
	VK_FORMAT_G12X4_B12X4_R12X4_3PLANE_422_UNORM_3PACK16,
	VK_FORMAT_G12X4_B12X4R12X4_2PLANE_422_UNORM_3PACK16,
	VK_FORMAT_G12X4_B12X4_R12X4_3PLANE_444_UNORM_3PACK16,
	VK_FORMAT_G16B16G16R16_422_UNORM,
	VK_FORMAT_B16G16R16G16_422_UNORM,
	VK_FORMAT_G16_B16_R16_3PLANE_420_UNORM,
	VK_FORMAT_G16_B16R16_2PLANE_420_UNORM,
	VK_FORMAT_G16_B16_R16_3PLANE_422_UNORM,
	VK_FORMAT_G16_B16R16_2PLANE_422_UNORM,
	VK_FORMAT_G16_B16_R16_3PLANE_444_UNORM,
	VK_FORMAT_ASTC_4x4_SFLOAT_BLOCK,
	VK_FORMAT_ASTC_5x4_SFLOAT_BLOCK,
	VK_FORMAT_ASTC_5x5_SFLOAT_BLOCK,
	VK_FORMAT_ASTC_6x5_SFLOAT_BLOCK,
	VK_FORMAT_ASTC_6x6_SFLOAT_BLOCK,
	VK_FORMAT_ASTC_8x5_SFLOAT_BLOCK,
	VK_FORMAT_ASTC_8x6_SFLOAT_BLOCK,
	VK_FORMAT_ASTC_8x8_SFLOAT_BLOCK,
	VK_FORMAT_ASTC_10x5_SFLOAT_BLOCK,
	VK_FORMAT_ASTC_10x6_SFLOAT_BLOCK,
	VK_FORMAT_ASTC_10x8_SFLOAT_BLOCK,
	VK_FORMAT_ASTC_10x10_SFLOAT_BLOCK,
	VK_FORMAT_ASTC_12x10_SFLOAT_BLOCK,
	VK_FORMAT_ASTC_12x12_SFLOAT_BLOCK,
};

inline constexpr VkImageLayout RD_TO_VK_LAYOUT[RDD::TEXTURE_LAYOUT_MAX] = {
	VK_IMAGE_LAYOUT_UNDEFINED,						  // TEXTURE_LAYOUT_UNDEFINED
	VK_IMAGE_LAYOUT_GENERAL,						  // TEXTURE_LAYOUT_GENERAL
	VK_IMAGE_LAYOUT_GENERAL,						  // TEXTURE_LAYOUT_STORAGE_OPTIMAL
	VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,		  // TEXTURE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
	VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL, // TEXTURE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL
	VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL, // TEXTURE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL
	VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,		 // TEXTURE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
	VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,			 // TEXTURE_LAYOUT_COPY_SRC_OPTIMAL
	VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,			 // TEXTURE_LAYOUT_COPY_DST_OPTIMAL
	VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,			 // TEXTURE_LAYOUT_RESOLVE_SRC_OPTIMAL
	VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,			 // TEXTURE_LAYOUT_RESOLVE_DST_OPTIMAL
	VK_IMAGE_LAYOUT_FRAGMENT_SHADING_RATE_ATTACHMENT_OPTIMAL_KHR, // TEXTURE_LAYOUT_FRAGMENT_SHADING_RATE_ATTACHMENT_OPTIMAL
	VK_IMAGE_LAYOUT_FRAGMENT_DENSITY_MAP_OPTIMAL_EXT, // TEXTURE_LAYOUT_FRAGMENT_DENSITY_MAP_ATTACHMENT_OPTIMAL
};

static inline VkPipelineStageFlags _rd_to_vk_pipeline_stages(uint32_t p_stages)
{
	VkPipelineStageFlags vk_flags = 0;
	if (Utils::has_flag(p_stages, RDD::PIPELINE_STAGE_COPY_BIT) ||
		Utils::has_flag(p_stages, RDD::PIPELINE_STAGE_RESOLVE_BIT)) {
		// Transfer has been split into copy and resolve bits. Clear them and merge them into one
		// bit.
		vk_flags = Utils::set_flag(vk_flags, VK_PIPELINE_STAGE_TRANSFER_BIT);
		p_stages = Utils::clear_flag(p_stages, RDD::PIPELINE_STAGE_COPY_BIT);
		p_stages = Utils::clear_flag(p_stages, RDD::PIPELINE_STAGE_RESOLVE_BIT);
	}

	if (Utils::has_flag(p_stages, RDD::PIPELINE_STAGE_CLEAR_STORAGE_BIT)) {
		// Vulkan should never use this as API_TRAIT_CLEAR_RESOURCES_WITH_VIEWS is not specified.
		// Therefore, storage is never cleared with an explicit command.
		p_stages = Utils::clear_flag(p_stages, RDD::PIPELINE_STAGE_CLEAR_STORAGE_BIT);
	}

	// The rest of the flags have compatible numeric values with Vulkan.
	return VkPipelineStageFlags(int64_t(p_stages)) | vk_flags;
}

static inline VkAccessFlags _rd_to_vk_access_flags(uint32_t p_access)
{
	VkAccessFlags vk_flags = 0;
	if (Utils::has_flag(p_access, RDD::BARRIER_ACCESS_COPY_READ_BIT) ||
		Utils::has_flag(p_access, RDD::BARRIER_ACCESS_RESOLVE_READ_BIT)) {
		vk_flags = Utils::set_flag(vk_flags, VK_ACCESS_TRANSFER_READ_BIT);
		p_access = Utils::clear_flag(p_access, RDD::BARRIER_ACCESS_COPY_READ_BIT);
		p_access = Utils::clear_flag(p_access, RDD::BARRIER_ACCESS_RESOLVE_READ_BIT);
	}

	if (Utils::has_flag(p_access, RDD::BARRIER_ACCESS_COPY_WRITE_BIT) ||
		Utils::has_flag(p_access, RDD::BARRIER_ACCESS_RESOLVE_WRITE_BIT)) {
		vk_flags = Utils::set_flag(vk_flags, VK_ACCESS_TRANSFER_WRITE_BIT);
		p_access = Utils::clear_flag(p_access, RDD::BARRIER_ACCESS_COPY_WRITE_BIT);
		p_access = Utils::clear_flag(p_access, RDD::BARRIER_ACCESS_RESOLVE_WRITE_BIT);
	}

	if (Utils::has_flag(p_access, RDD::BARRIER_ACCESS_STORAGE_CLEAR_BIT)) {
		// Vulkan should never use this as API_TRAIT_CLEAR_RESOURCES_WITH_VIEWS is not specified.
		// Therefore, storage is never cleared with an explicit command.
		p_access = Utils::clear_flag(p_access, RDD::BARRIER_ACCESS_STORAGE_CLEAR_BIT);
	}

	// The rest of the flags have compatible numeric values with Vulkan.
	return VkAccessFlags(int64_t(p_access)) | vk_flags;
}

// RDD::CompareOperator == VkCompareOp.
static_assert(ENUM_MEMBERS_EQUAL(RDC::COMPARE_OP_NEVER, VK_COMPARE_OP_NEVER));
static_assert(ENUM_MEMBERS_EQUAL(RDC::COMPARE_OP_LESS, VK_COMPARE_OP_LESS));
static_assert(ENUM_MEMBERS_EQUAL(RDC::COMPARE_OP_EQUAL, VK_COMPARE_OP_EQUAL));
static_assert(ENUM_MEMBERS_EQUAL(RDC::COMPARE_OP_LESS_OR_EQUAL, VK_COMPARE_OP_LESS_OR_EQUAL));
static_assert(ENUM_MEMBERS_EQUAL(RDC::COMPARE_OP_GREATER, VK_COMPARE_OP_GREATER));
static_assert(ENUM_MEMBERS_EQUAL(RDC::COMPARE_OP_NOT_EQUAL, VK_COMPARE_OP_NOT_EQUAL));
static_assert(ENUM_MEMBERS_EQUAL(RDC::COMPARE_OP_GREATER_OR_EQUAL, VK_COMPARE_OP_GREATER_OR_EQUAL));
static_assert(ENUM_MEMBERS_EQUAL(RDC::COMPARE_OP_ALWAYS, VK_COMPARE_OP_ALWAYS));

static_assert(ARRAYS_COMPATIBLE_FIELDWISE(Rect2i, VkRect2D));

#endif // VULKAN_ENABLED
