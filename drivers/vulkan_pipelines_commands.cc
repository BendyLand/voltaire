/**************************************************************************/
/*  vulkan_pipelines_commands.cc                                          */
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
// Shaders, Uniform Sets, Render Passes & Pipelines
// ---------------------------------------------------------------------------

RDD::VertexFormatID RenderingDeviceDriverVulkan::vertex_format_create(
	Span<RDC::VertexAttribute> p_vertex_attribs, const RDC::VertexAttributeBindingsMap& p_vertex_bindings)
{
	// Pre-bookkeep.
	VertexFormatInfo* vf_info = VersatileResource::allocate<VertexFormatInfo>(resources_allocator);

	vf_info->first.first.reserve(p_vertex_bindings.size());
	for (const RDC::VertexAttributeBindingsMap::KV& E : p_vertex_bindings) {
		const RDC::VertexAttributeBinding& binding = E.value;
		VkVertexInputBindingDescription vk_binding = {};
		vk_binding.binding = E.key;
		vk_binding.stride = binding.first;
		vk_binding.inputRate = binding.second == RDC::VERTEX_FREQUENCY_INSTANCE
								   ? VK_VERTEX_INPUT_RATE_INSTANCE
								   : VK_VERTEX_INPUT_RATE_VERTEX;
		vf_info->first.first.push_back(vk_binding);
	}
	vf_info->first.second.resize(p_vertex_attribs.size());
	for (uint32_t i = 0; i < p_vertex_attribs.size(); i++) {
		vf_info->first.second[i] = {};
		vf_info->first.second[i].binding = p_vertex_attribs[i].binding;
		vf_info->first.second[i].location = p_vertex_attribs[i].location;
		vf_info->first.second[i].format = RD_TO_VK_FORMAT[p_vertex_attribs[i].format];
		vf_info->first.second[i].offset = p_vertex_attribs[i].offset;
	}

	vf_info->second = {};
	vf_info->second.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
	vf_info->second.vertexBindingDescriptionCount = vf_info->first.first.size();
	vf_info->second.pVertexBindingDescriptions = vf_info->first.first.ptr();
	vf_info->second.vertexAttributeDescriptionCount = vf_info->first.second.size();
	vf_info->second.pVertexAttributeDescriptions = vf_info->first.second.ptr();

	return VertexFormatID(vf_info);
}

void RenderingDeviceDriverVulkan::vertex_format_free(VertexFormatID p_vertex_format)
{
	VertexFormatInfo* vf_info = (VertexFormatInfo*)p_vertex_format.id;
	VersatileResource::free(resources_allocator, vf_info);
}

// RDD::AttachmentLoadOp == VkAttachmentLoadOp.
static_assert(ENUM_MEMBERS_EQUAL(RDD::ATTACHMENT_LOAD_OP_LOAD, VK_ATTACHMENT_LOAD_OP_LOAD));
static_assert(ENUM_MEMBERS_EQUAL(RDD::ATTACHMENT_LOAD_OP_CLEAR, VK_ATTACHMENT_LOAD_OP_CLEAR));
static_assert(
	ENUM_MEMBERS_EQUAL(RDD::ATTACHMENT_LOAD_OP_DONT_CARE, VK_ATTACHMENT_LOAD_OP_DONT_CARE));

// RDD::AttachmentStoreOp == VkAttachmentStoreOp.
static_assert(ENUM_MEMBERS_EQUAL(RDD::ATTACHMENT_STORE_OP_STORE, VK_ATTACHMENT_STORE_OP_STORE));
static_assert(
	ENUM_MEMBERS_EQUAL(RDD::ATTACHMENT_STORE_OP_DONT_CARE, VK_ATTACHMENT_STORE_OP_DONT_CARE));

// Assuming Vulkan and RDD's are backed by uint32_t in:
// - VkSubpassDescription2::pPreserveAttachments and RDD::Subpass::preserve_attachments.
// - VkRenderPassCreateInfo2KHR::pCorrelatedViewMasks and p_view_correlation_mask.

static void _attachment_reference_to_vk(const RDD::AttachmentReference& p_attachment_reference,
	VkAttachmentReference2KHR* r_vk_attachment_reference)
{
	*r_vk_attachment_reference = {};
	r_vk_attachment_reference->sType = VK_STRUCTURE_TYPE_ATTACHMENT_REFERENCE_2_KHR;
	r_vk_attachment_reference->attachment = p_attachment_reference.attachment;
	r_vk_attachment_reference->layout = RD_TO_VK_LAYOUT[p_attachment_reference.layout];
	r_vk_attachment_reference->aspectMask = (VkImageAspectFlags)p_attachment_reference.aspect;
}

RDD::RenderPassID RenderingDeviceDriverVulkan::render_pass_create(
	VectorView<Attachment> p_attachments, VectorView<Subpass> p_subpasses,
	VectorView<SubpassDependency> p_subpass_dependencies, uint32_t p_view_count,
	AttachmentReference p_fragment_density_map_attachment)
{
	// These are only used if we use multiview but we need to define them in scope.
	const uint32_t view_mask = (1 << p_view_count) - 1;
	const uint32_t correlation_mask = (1 << p_view_count) - 1;

	VkAttachmentDescription2KHR* vk_attachments =
		ALLOCA_ARRAY(VkAttachmentDescription2KHR, p_attachments.size());
	for (uint32_t i = 0; i < p_attachments.size(); i++) {
		vk_attachments[i] = {};
		vk_attachments[i].sType = VK_STRUCTURE_TYPE_ATTACHMENT_DESCRIPTION_2_KHR;
		vk_attachments[i].format = RD_TO_VK_FORMAT[p_attachments[i].format];
		vk_attachments[i].samples = _ensure_supported_sample_count(p_attachments[i].samples);
		vk_attachments[i].loadOp = (VkAttachmentLoadOp)p_attachments[i].load_op;
		vk_attachments[i].storeOp = (VkAttachmentStoreOp)p_attachments[i].store_op;
		vk_attachments[i].stencilLoadOp = (VkAttachmentLoadOp)p_attachments[i].stencil_load_op;
		vk_attachments[i].stencilStoreOp = (VkAttachmentStoreOp)p_attachments[i].stencil_store_op;
		vk_attachments[i].initialLayout = RD_TO_VK_LAYOUT[p_attachments[i].initial_layout];
		vk_attachments[i].finalLayout = RD_TO_VK_LAYOUT[p_attachments[i].final_layout];
	}

	VkSubpassDescription2KHR* vk_subpasses =
		ALLOCA_ARRAY(VkSubpassDescription2KHR, p_subpasses.size());
	for (uint32_t i = 0; i < p_subpasses.size(); i++) {
		VkAttachmentReference2KHR* vk_subpass_input_attachments =
			ALLOCA_ARRAY(VkAttachmentReference2KHR, p_subpasses[i].input_references.size());
		for (uint32_t j = 0; j < p_subpasses[i].input_references.size(); j++) {
			_attachment_reference_to_vk(
				p_subpasses[i].input_references[j], &vk_subpass_input_attachments[j]);
		}

		VkAttachmentReference2KHR* vk_subpass_color_attachments =
			ALLOCA_ARRAY(VkAttachmentReference2KHR, p_subpasses[i].color_references.size());
		for (uint32_t j = 0; j < p_subpasses[i].color_references.size(); j++) {
			_attachment_reference_to_vk(
				p_subpasses[i].color_references[j], &vk_subpass_color_attachments[j]);
		}

		VkAttachmentReference2KHR* vk_subpass_resolve_attachments =
			ALLOCA_ARRAY(VkAttachmentReference2KHR, p_subpasses[i].resolve_references.size());
		for (uint32_t j = 0; j < p_subpasses[i].resolve_references.size(); j++) {
			_attachment_reference_to_vk(
				p_subpasses[i].resolve_references[j], &vk_subpass_resolve_attachments[j]);
		}

		VkAttachmentReference2KHR* vk_subpass_depth_stencil_attachment = nullptr;
		if (p_subpasses[i].depth_stencil_reference.attachment != AttachmentReference::UNUSED) {
			vk_subpass_depth_stencil_attachment = ALLOCA_SINGLE(VkAttachmentReference2KHR);
			_attachment_reference_to_vk(
				p_subpasses[i].depth_stencil_reference, vk_subpass_depth_stencil_attachment);
		}

		vk_subpasses[i] = {};
		vk_subpasses[i].sType = VK_STRUCTURE_TYPE_SUBPASS_DESCRIPTION_2_KHR;
		vk_subpasses[i].pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
		vk_subpasses[i].viewMask = p_view_count == 1 ? 0 : view_mask;
		vk_subpasses[i].inputAttachmentCount = p_subpasses[i].input_references.size();
		vk_subpasses[i].pInputAttachments = vk_subpass_input_attachments;
		vk_subpasses[i].colorAttachmentCount = p_subpasses[i].color_references.size();
		vk_subpasses[i].pColorAttachments = vk_subpass_color_attachments;
		vk_subpasses[i].pResolveAttachments = vk_subpass_resolve_attachments;
		vk_subpasses[i].pDepthStencilAttachment = vk_subpass_depth_stencil_attachment;
		vk_subpasses[i].preserveAttachmentCount = p_subpasses[i].preserve_attachments.size();
		vk_subpasses[i].pPreserveAttachments = p_subpasses[i].preserve_attachments.ptr();

		// Fragment shading rate.
		if (tuple_get<5>(fsr_capabilities) &&
			p_subpasses[i].fragment_shading_rate_reference.attachment !=
				AttachmentReference::UNUSED) {
			VkAttachmentReference2KHR* vk_subpass_fsr_attachment =
				ALLOCA_SINGLE(VkAttachmentReference2KHR);
			*vk_subpass_fsr_attachment = {};
			vk_subpass_fsr_attachment->sType = VK_STRUCTURE_TYPE_ATTACHMENT_REFERENCE_2_KHR;
			vk_subpass_fsr_attachment->attachment =
				p_subpasses[i].fragment_shading_rate_reference.attachment;
			vk_subpass_fsr_attachment->layout =
				VK_IMAGE_LAYOUT_FRAGMENT_SHADING_RATE_ATTACHMENT_OPTIMAL_KHR;

			VkFragmentShadingRateAttachmentInfoKHR* vk_fsr_info =
				ALLOCA_SINGLE(VkFragmentShadingRateAttachmentInfoKHR);
			*vk_fsr_info = {};
			vk_fsr_info->sType = VK_STRUCTURE_TYPE_FRAGMENT_SHADING_RATE_ATTACHMENT_INFO_KHR;
			vk_fsr_info->pNext = vk_subpasses[i].pNext;
			vk_fsr_info->pFragmentShadingRateAttachment = vk_subpass_fsr_attachment;
			vk_fsr_info->shadingRateAttachmentTexelSize.width =
				p_subpasses[i].fragment_shading_rate_texel_size.x;
			vk_fsr_info->shadingRateAttachmentTexelSize.height =
				p_subpasses[i].fragment_shading_rate_texel_size.y;

			vk_subpasses[i].pNext = vk_fsr_info;
		}

		// Depth resolve.
		if (framebuffer_depth_resolve &&
			p_subpasses[i].depth_resolve_reference.attachment != AttachmentReference::UNUSED) {
			VkAttachmentReference2KHR* vk_subpass_depth_resolve_attachment =
				ALLOCA_SINGLE(VkAttachmentReference2KHR);
			*vk_subpass_depth_resolve_attachment = {};
			vk_subpass_depth_resolve_attachment->sType =
				VK_STRUCTURE_TYPE_ATTACHMENT_REFERENCE_2_KHR;
			vk_subpass_depth_resolve_attachment->attachment =
				p_subpasses[i].depth_resolve_reference.attachment;
			vk_subpass_depth_resolve_attachment->layout =
				VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

			VkSubpassDescriptionDepthStencilResolveKHR* vk_depth_resolve_info =
				ALLOCA_SINGLE(VkSubpassDescriptionDepthStencilResolveKHR);
			*vk_depth_resolve_info = {};
			vk_depth_resolve_info->sType =
				VK_STRUCTURE_TYPE_SUBPASS_DESCRIPTION_DEPTH_STENCIL_RESOLVE;
			vk_depth_resolve_info->pNext = vk_subpasses[i].pNext;
			vk_depth_resolve_info->depthResolveMode = VK_RESOLVE_MODE_MAX_BIT_KHR;
			vk_depth_resolve_info->stencilResolveMode =
				VK_RESOLVE_MODE_NONE_KHR; // we don't resolve our stencil (for now)
			vk_depth_resolve_info->pDepthStencilResolveAttachment =
				vk_subpass_depth_resolve_attachment;

			vk_subpasses[i].pNext = vk_depth_resolve_info;
		}
	}

	VkSubpassDependency2KHR* vk_subpass_dependencies =
		ALLOCA_ARRAY(VkSubpassDependency2KHR, p_subpass_dependencies.size());
	for (uint32_t i = 0; i < p_subpass_dependencies.size(); i++) {
		vk_subpass_dependencies[i] = {};
		vk_subpass_dependencies[i].sType = VK_STRUCTURE_TYPE_SUBPASS_DEPENDENCY_2;
		vk_subpass_dependencies[i].srcSubpass = p_subpass_dependencies[i].src_subpass;
		vk_subpass_dependencies[i].dstSubpass = p_subpass_dependencies[i].dst_subpass;
		vk_subpass_dependencies[i].srcStageMask =
			_rd_to_vk_pipeline_stages(p_subpass_dependencies[i].src_stages);
		vk_subpass_dependencies[i].dstStageMask =
			_rd_to_vk_pipeline_stages(p_subpass_dependencies[i].dst_stages);
		vk_subpass_dependencies[i].srcAccessMask =
			_rd_to_vk_access_flags(p_subpass_dependencies[i].src_access);
		vk_subpass_dependencies[i].dstAccessMask =
			_rd_to_vk_access_flags(p_subpass_dependencies[i].dst_access);
	}

	VkRenderPassCreateInfo2KHR create_info = {};
	create_info.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO_2_KHR;
	create_info.attachmentCount = p_attachments.size();
	create_info.pAttachments = vk_attachments;
	create_info.subpassCount = p_subpasses.size();
	create_info.pSubpasses = vk_subpasses;
	create_info.dependencyCount = p_subpass_dependencies.size();
	create_info.pDependencies = vk_subpass_dependencies;
	create_info.correlatedViewMaskCount = p_view_count == 1 ? 0 : 1;
	create_info.pCorrelatedViewMasks = p_view_count == 1 ? nullptr : &correlation_mask;

	// Multiview.
	if (p_view_count > 1 && device_functions_CreateRenderPass2KHR == nullptr) {
		// This is only required when not using vkCreateRenderPass2.
		// We add it if vkCreateRenderPass2KHR is not supported,
		// resulting this in being passed to our vkCreateRenderPass fallback.

		uint32_t* vk_view_masks = ALLOCA_ARRAY(uint32_t, p_subpasses.size());
		for (uint32_t i = 0; i < p_subpasses.size(); i++) {
			vk_view_masks[i] = view_mask;
		}

		VkRenderPassMultiviewCreateInfo* multiview_create_info =
			ALLOCA_SINGLE(VkRenderPassMultiviewCreateInfo);
		*multiview_create_info = {};
		multiview_create_info->sType = VK_STRUCTURE_TYPE_RENDER_PASS_MULTIVIEW_CREATE_INFO;
		multiview_create_info->subpassCount = p_subpasses.size();
		multiview_create_info->pViewMasks = vk_view_masks;
		multiview_create_info->correlationMaskCount = 1;
		multiview_create_info->pCorrelationMasks = &correlation_mask;

		create_info.pNext = multiview_create_info;
	}

	// Fragment density map.
	bool uses_fragment_density_map =
		tuple_get<3>(fdm_capabilities) &&
		p_fragment_density_map_attachment.attachment != AttachmentReference::UNUSED;
	if (uses_fragment_density_map) {
		VkRenderPassFragmentDensityMapCreateInfoEXT* vk_fdm_info =
			ALLOCA_SINGLE(VkRenderPassFragmentDensityMapCreateInfoEXT);
		vk_fdm_info->sType = VK_STRUCTURE_TYPE_RENDER_PASS_FRAGMENT_DENSITY_MAP_CREATE_INFO_EXT;
		vk_fdm_info->fragmentDensityMapAttachment.attachment =
			p_fragment_density_map_attachment.attachment;
		vk_fdm_info->fragmentDensityMapAttachment.layout =
			RD_TO_VK_LAYOUT[p_fragment_density_map_attachment.layout];
		vk_fdm_info->pNext = create_info.pNext;
		create_info.pNext = vk_fdm_info;
	}

	VkRenderPass vk_render_pass = VK_NULL_HANDLE;
	VkResult res = _create_render_pass(vk_device, &create_info,
		VKC::get_allocation_callbacks(VK_OBJECT_TYPE_RENDER_PASS), &vk_render_pass);
	ERR_FAIL_COND_V_MSG(res, RenderPassID(),
		vformat("Couldn't create Vulkan render pass (VkResult error %d).", res));

	RenderPassInfo* render_pass = VersatileResource::allocate<RenderPassInfo>(resources_allocator);
	render_pass->first = vk_render_pass;
	render_pass->second = uses_fragment_density_map;
	return RenderPassID(render_pass);
}

void RenderingDeviceDriverVulkan::render_pass_free(RenderPassID p_render_pass)
{
	RenderPassInfo* render_pass = (RenderPassInfo*)(p_render_pass.id);
	vkDestroyRenderPass(vk_device, render_pass->first,
		VKC::get_allocation_callbacks(VK_OBJECT_TYPE_RENDER_PASS));
	VersatileResource::free<RenderPassInfo>(resources_allocator, render_pass);
}

static_assert(ARRAYS_COMPATIBLE_FIELDWISE(RDD::RenderPassClearValue, VkClearValue));

RDD::FramebufferID RenderingDeviceDriverVulkan::framebuffer_create(RenderPassID p_render_pass,
	VectorView<TextureID> p_attachments, uint32_t p_width, uint32_t p_height)
{
	RenderPassInfo* render_pass = (RenderPassInfo*)(p_render_pass.id);

	uint32_t fragment_density_map_offsets_layers = 0;
	VkImageView* vk_img_views = ALLOCA_ARRAY(VkImageView, p_attachments.size());
	for (uint32_t i = 0; i < p_attachments.size(); i++) {
		const TextureInfo* texture = (const TextureInfo*)p_attachments[i].id;
		vk_img_views[i] = texture->vk_view;
	}

	VkFramebufferCreateInfo framebuffer_create_info = {};
	framebuffer_create_info.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
	framebuffer_create_info.renderPass = render_pass->first;
	framebuffer_create_info.attachmentCount = p_attachments.size();
	framebuffer_create_info.pAttachments = vk_img_views;
	framebuffer_create_info.width = p_width;
	framebuffer_create_info.height = p_height;
	framebuffer_create_info.layers = 1;

	VkFramebuffer vk_framebuffer = VK_NULL_HANDLE;
	VkResult err = vkCreateFramebuffer(vk_device, &framebuffer_create_info,
		VKC::get_allocation_callbacks(VK_OBJECT_TYPE_FRAMEBUFFER), &vk_framebuffer);
	ERR_FAIL_COND_V_MSG(err, FramebufferID(),
		vformat("Couldn't create Vulkan framebuffer (VkResult error %d).", err));

#if PRINT_NATIVE_COMMANDS
	print_line(vformat("vkCreateFramebuffer 0x%uX with %d attachments", uint64_t(vk_framebuffer),
		p_attachments.size()));
	for (uint32_t i = 0; i < p_attachments.size(); i++) {
		const TextureInfo* attachment_info = (const TextureInfo*)p_attachments[i].id;
		print_line(vformat("  Attachment #%d: IMAGE 0x%uX VIEW 0x%uX", i,
			uint64_t(attachment_info->vk_view_create_info.image),
			uint64_t(attachment_info->vk_view)));
	}
#endif

	Framebuffer* framebuffer = memnew(Framebuffer);
	framebuffer->first.first = vk_framebuffer;
	framebuffer->first.second = fragment_density_map_offsets_layers;
	return FramebufferID(framebuffer);
}

void RenderingDeviceDriverVulkan::framebuffer_free(FramebufferID p_framebuffer)
{
	Framebuffer* framebuffer = (Framebuffer*)(p_framebuffer.id);
	vkDestroyFramebuffer(vk_device, framebuffer->first.first,
		VKC::get_allocation_callbacks(VK_OBJECT_TYPE_FRAMEBUFFER));
	memdelete(framebuffer);
}

static VkShaderStageFlagBits RD_STAGE_TO_VK_SHADER_STAGE_BITS[RDC::SHADER_STAGE_MAX] = {
	VK_SHADER_STAGE_VERTEX_BIT,
	VK_SHADER_STAGE_FRAGMENT_BIT,
	VK_SHADER_STAGE_TESSELLATION_CONTROL_BIT,
	VK_SHADER_STAGE_TESSELLATION_EVALUATION_BIT,
	VK_SHADER_STAGE_COMPUTE_BIT,
	VK_SHADER_STAGE_RAYGEN_BIT_KHR,
	VK_SHADER_STAGE_ANY_HIT_BIT_KHR,
	VK_SHADER_STAGE_CLOSEST_HIT_BIT_KHR,
	VK_SHADER_STAGE_MISS_BIT_KHR,
	VK_SHADER_STAGE_INTERSECTION_BIT_KHR,
};

RDD::ShaderID RenderingDeviceDriverVulkan::shader_create_from_container(
	const Ref<RenderingShaderContainer>& p_shader_container,
	const Vector<ImmutableSampler>& p_immutable_samplers)
{
	RDC::ShaderReflection shader_refl = p_shader_container->get_shader_reflection();
	ShaderInfo shader_info;
	shader_info.shader_name = p_shader_container->shader_name.get_data();

	for (uint32_t i = 0; i < RDC::SHADER_STAGE_MAX; i++) {
		if ((shader_refl.push_constant_stages & ((RDC::ShaderStage)(1 << i))) != 0) {
			shader_info.vk_push_constant_stages = Utils::set_flag(shader_info.vk_push_constant_stages, RD_STAGE_TO_VK_SHADER_STAGE_BITS[i]);
		}
	}

	// Set bindings.
	Vector<Vector<VkDescriptorSetLayoutBinding>> vk_set_bindings;
	vk_set_bindings.resize(shader_refl.uniform_sets.size());
	for (uint32_t i = 0; i < shader_refl.uniform_sets.size(); i++) {
		for (uint32_t j = 0; j < shader_refl.uniform_sets[i].size(); j++) {
			const RDC::ShaderUniform& uniform = shader_refl.uniform_sets[i][j];
			VkDescriptorSetLayoutBinding layout_binding = {};
			layout_binding.binding = uniform.binding;
			layout_binding.descriptorCount = 1;
			for (uint32_t k = 0; k < RDC::SHADER_STAGE_MAX; k++) {
				if ((uniform.stages & (RDC::ShaderStage(1U << k))) != 0) {
					layout_binding.stageFlags = Utils::set_flag(layout_binding.stageFlags, RD_STAGE_TO_VK_SHADER_STAGE_BITS[k]);
				}
			}

			switch (uniform.type) {
			case RDC::UNIFORM_TYPE_SAMPLER: {
				layout_binding.descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER;
				layout_binding.descriptorCount = uniform.length;
				// Immutable samplers: here they get set in the layoutbinding, given that they will
				// not be changed later.
				int immutable_bind_index = -1;
				if (immutable_samplers_enabled && p_immutable_samplers.size() > 0) {
					for (int k = 0; k < p_immutable_samplers.size(); k++) {
						if (p_immutable_samplers[k].first.second == layout_binding.binding) {
							immutable_bind_index = k;
							break;
						}
					}
					if (immutable_bind_index >= 0) {
						layout_binding.pImmutableSamplers =
							(VkSampler*)&p_immutable_samplers[immutable_bind_index].second[0].id;
					}
				}
			} break;
			case RDC::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE: {
				layout_binding.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
				layout_binding.descriptorCount = uniform.length;
			} break;
			case RDC::UNIFORM_TYPE_TEXTURE: {
				layout_binding.descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
				layout_binding.descriptorCount = uniform.length;
			} break;
			case RDC::UNIFORM_TYPE_IMAGE: {
				layout_binding.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
				layout_binding.descriptorCount = uniform.length;
			} break;
			case RDC::UNIFORM_TYPE_TEXTURE_BUFFER: {
				layout_binding.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER;
				layout_binding.descriptorCount = uniform.length;
			} break;
			case RDC::UNIFORM_TYPE_IMAGE_BUFFER: {
				layout_binding.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER;
			} break;
			case RDC::UNIFORM_TYPE_UNIFORM_BUFFER: {
				layout_binding.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
			} break;
			case RDC::UNIFORM_TYPE_UNIFORM_BUFFER_DYNAMIC: {
				layout_binding.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC;
			} break;
			case RDC::UNIFORM_TYPE_STORAGE_BUFFER: {
				layout_binding.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
			} break;
			case RDC::UNIFORM_TYPE_STORAGE_BUFFER_DYNAMIC: {
				layout_binding.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC;
			} break;
			case RDC::UNIFORM_TYPE_INPUT_ATTACHMENT: {
				layout_binding.descriptorType = VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT;
			} break;
			case RDC::UNIFORM_TYPE_ACCELERATION_STRUCTURE: {
				layout_binding.descriptorType = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR;
			} break;
			default: {
				DEV_ASSERT(false);
			}
			}

			vk_set_bindings.write[i].push_back(layout_binding);
		}
	}

	// Modules.
	VkResult res;
	String error_text;
	Vector<uint8_t> decompressed_code;
	VkShaderModule vk_module;
	PackedByteArray decoded_spirv;
	const bool use_respv =
		(RESPV_ENABLED == 1) && !shader_container_format.get_debug_info_enabled();
	const bool store_respv = use_respv && !shader_refl.specialization_constants.is_empty();
	const int64_t stage_count = shader_refl.stages_vector.size();
	shader_info.vk_stages_create_info.reserve(stage_count);
	shader_info.stages_spirv_sizes.reserve(stage_count);

#if RECORD_PIPELINE_STATISTICS
	shader_info.spirv_code.reserve(stage_count);
#endif

	if (store_respv) {
		shader_info.respv_shaders.reserve(stage_count);
	}

	for (int i = 0; i < stage_count; i++) {
		const RenderingShaderContainer::Shader& shader = p_shader_container->shaders[i];
		bool requires_decompression = (shader.code_decompressed_size > 0);
		if (requires_decompression) {
			decompressed_code.resize(shader.code_decompressed_size);
			bool decompressed = p_shader_container->decompress_code(
				shader.code_compressed_bytes.ptr(), shader.code_compressed_bytes.size(),
				shader.code_compression_flags, decompressed_code.ptrw(), decompressed_code.size());
			if (!decompressed) {
				error_text = vformat("Failed to decompress code on shader stage %s.",
					String(RDC::SHADER_STAGE_NAMES[shader_refl.stages_vector[i]]));
				break;
			}
		}

		const uint8_t* smolv_input =
			requires_decompression ? decompressed_code.ptr() : shader.code_compressed_bytes.ptr();
		uint32_t smolv_input_size =
			requires_decompression ? decompressed_code.size() : shader.code_compressed_bytes.size();
		if (shader.code_compression_flags &
			RenderingShaderContainer::COMPRESSION_FLAG_SMOLV) {
			decoded_spirv.resize(smolv::GetDecodedBufferSize(smolv_input, smolv_input_size));
			if (decoded_spirv.is_empty()) {
				error_text = vformat("Malformed smolv input on shader stage %s.",
					String(RDC::SHADER_STAGE_NAMES[shader_refl.stages_vector[i]]));
				break;
			}

			if (!smolv::Decode(
					smolv_input, smolv_input_size, decoded_spirv.ptrw(), decoded_spirv.size())) {
				error_text = vformat("Malformed smolv input on shader stage %s.",
					String(RDC::SHADER_STAGE_NAMES[shader_refl.stages_vector[i]]));
				break;
			}
		}
		else {
			decoded_spirv.resize(smolv_input_size);
			memcpy(decoded_spirv.ptrw(), smolv_input, decoded_spirv.size());
		}

		shader_info.stages_spirv_sizes.push_back(decoded_spirv.size());

		if (use_respv) {
			const bool inline_data =
				store_respv || (RESPV_ONLY_INLINE_SHADERS_WITH_SPEC_CONSTANTS == 0);
			respv::Shader respv_shader(decoded_spirv.ptr(), decoded_spirv.size(), inline_data);
			if (respv_shader.empty()) {
#if RESPV_VERBOSE
				print_line("re-spirv failed to parse the shader, skipping optimization.");
#endif
				if (store_respv) {
					shader_info.respv_shaders.push_back(respv::Shader());
				}
			}
			else if (store_respv) {
				shader_info.respv_shaders.push_back(respv_shader);
			}
			else {
				std::vector<uint8_t> respv_optimized_data;
				if (respv::Optimizer::run(respv_shader, nullptr, 0, respv_optimized_data)) {
#if RESPV_VERBOSE
					print_line(vformat("re-spirv transformed the shader from %d bytes to %d bytes.",
						decoded_spirv.size(), respv_optimized_data.size()));
#endif
					decoded_spirv.resize(respv_optimized_data.size());
					memcpy(decoded_spirv.ptrw(), respv_optimized_data.data(),
						respv_optimized_data.size());
				}
				else {
#if RESPV_VERBOSE
					print_line("re-spirv failed to optimize the shader.");
#endif
				}
			}
		}

#if RECORD_PIPELINE_STATISTICS
		shader_info.spirv_code.push_back(decoded_spirv);
#endif

		VkShaderModuleCreateInfo shader_module_create_info = {};
		shader_module_create_info.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
		shader_module_create_info.codeSize = decoded_spirv.size();
		shader_module_create_info.pCode = (const uint32_t*)(decoded_spirv.ptr());

		res = vkCreateShaderModule(vk_device, &shader_module_create_info,
			VKC::get_allocation_callbacks(VK_OBJECT_TYPE_SHADER_MODULE), &vk_module);
		if (res != VK_SUCCESS) {
			error_text = vformat("Error (%d) creating module for shader stage %s.", res,
				String(RDC::SHADER_STAGE_NAMES[shader_refl.stages_vector[i]]));
			break;
		}

		VkPipelineShaderStageCreateInfo create_info = {};
		create_info.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
		create_info.stage = RD_STAGE_TO_VK_SHADER_STAGE_BITS[shader_refl.stages_vector[i]];
		create_info.module = vk_module;
		create_info.pName = "main";
		shader_info.vk_stages_create_info.push_back(create_info);
	}

	// Descriptor sets.
	if (error_text.is_empty()) {
		// For Adreno 5XX driver bug.
		VkDescriptorSetLayoutBinding placeholder_binding = {};
		placeholder_binding.binding = 0;
		placeholder_binding.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
		placeholder_binding.descriptorCount = 1;
		placeholder_binding.stageFlags = VK_SHADER_STAGE_ALL;

		for (uint32_t i = 0; i < shader_refl.uniform_sets.size(); i++) {
			// Empty ones are fine if they were not used according to spec (binding count will be
			// 0).
			VkDescriptorSetLayoutCreateInfo layout_create_info = {};
			layout_create_info.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
			layout_create_info.bindingCount = vk_set_bindings[i].size();
			layout_create_info.pBindings = vk_set_bindings[i].ptr();

			// ...not so fine on Adreno 5XX.
			if (adreno_5xx_empty_descriptor_set_layout_workaround &&
				layout_create_info.bindingCount == 0) {
				layout_create_info.bindingCount = 1;
				layout_create_info.pBindings = &placeholder_binding;
			}

			VkDescriptorSetLayout layout = VK_NULL_HANDLE;
			res = vkCreateDescriptorSetLayout(vk_device, &layout_create_info,
				VKC::get_allocation_callbacks(VK_OBJECT_TYPE_DESCRIPTOR_SET_LAYOUT), &layout);
			if (res) {
				error_text =
					vformat("Error (%d) creating descriptor set layout for set %d.", res, i);
				break;
			}

			shader_info.vk_descriptor_set_layouts.push_back(layout);
		}
	}

	if (error_text.is_empty()) {
		// Pipeline layout.
		VkPipelineLayoutCreateInfo pipeline_layout_create_info = {};
		pipeline_layout_create_info.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
		pipeline_layout_create_info.setLayoutCount = shader_info.vk_descriptor_set_layouts.size();
		pipeline_layout_create_info.pSetLayouts = shader_info.vk_descriptor_set_layouts.ptr();

		if (shader_refl.push_constant_size > 0) {
			VkPushConstantRange* push_constant_range = ALLOCA_SINGLE(VkPushConstantRange);
			*push_constant_range = {};
			push_constant_range->stageFlags = shader_info.vk_push_constant_stages;
			push_constant_range->size = shader_refl.push_constant_size;
			pipeline_layout_create_info.pushConstantRangeCount = 1;
			pipeline_layout_create_info.pPushConstantRanges = push_constant_range;
		}

		res = vkCreatePipelineLayout(vk_device, &pipeline_layout_create_info,
			VKC::get_allocation_callbacks(VK_OBJECT_TYPE_PIPELINE_LAYOUT),
			&shader_info.vk_pipeline_layout);
		if (res != VK_SUCCESS) {
			error_text =
				vformat("Couldn't create Vulkan pipeline layout (VkResult error %d).", res);
		}
	}

	if (!error_text.is_empty()) {
		// Clean up if failed.
		for (uint32_t i = 0; i < shader_info.vk_stages_create_info.size(); i++) {
			vkDestroyShaderModule(vk_device, shader_info.vk_stages_create_info[i].module,
				VKC::get_allocation_callbacks(VK_OBJECT_TYPE_SHADER_MODULE));
		}
		for (uint32_t i = 0; i < shader_info.vk_descriptor_set_layouts.size(); i++) {
			vkDestroyDescriptorSetLayout(vk_device, shader_info.vk_descriptor_set_layouts[i],
				VKC::get_allocation_callbacks(VK_OBJECT_TYPE_DESCRIPTOR_SET_LAYOUT));
		}

		ERR_FAIL_V_MSG(ShaderID(), error_text);
	}

	// Bookkeep.
	ShaderInfo* shader_info_ptr = VersatileResource::allocate<ShaderInfo>(resources_allocator);
	*shader_info_ptr = shader_info;
	return ShaderID(shader_info_ptr);
}

void RenderingDeviceDriverVulkan::shader_free(ShaderID p_shader)
{
	ShaderInfo* shader_info = (ShaderInfo*)p_shader.id;

	for (uint32_t i = 0; i < shader_info->vk_descriptor_set_layouts.size(); i++) {
		vkDestroyDescriptorSetLayout(vk_device, shader_info->vk_descriptor_set_layouts[i],
			VKC::get_allocation_callbacks(VK_OBJECT_TYPE_DESCRIPTOR_SET_LAYOUT));
	}

	vkDestroyPipelineLayout(vk_device, shader_info->vk_pipeline_layout,
		VKC::get_allocation_callbacks(VK_OBJECT_TYPE_PIPELINE_LAYOUT));

	shader_destroy_modules(p_shader);

	VersatileResource::free(resources_allocator, shader_info);
}

void RenderingDeviceDriverVulkan::shader_destroy_modules(ShaderID p_shader)
{
	ShaderInfo* si = (ShaderInfo*)p_shader.id;

	for (uint32_t i = 0; i < si->vk_stages_create_info.size(); i++) {
		if (si->vk_stages_create_info[i].module) {
			vkDestroyShaderModule(vk_device, si->vk_stages_create_info[i].module,
				VKC::get_allocation_callbacks(VK_OBJECT_TYPE_SHADER_MODULE));
			si->vk_stages_create_info[i].module = VK_NULL_HANDLE;
		}
	}
	si->vk_stages_create_info.clear();
}

VkDescriptorPool RenderingDeviceDriverVulkan::_descriptor_set_pool_create(
	const DescriptorSetPoolKey& p_key, bool p_linear_pool)
{
	// Here comes more vulkan API strangeness.
	VkDescriptorPoolSize* vk_sizes = ALLOCA_ARRAY(VkDescriptorPoolSize, RDC::UNIFORM_TYPE_MAX);
	uint32_t vk_sizes_count = 0;
	{
		VkDescriptorPoolSize* curr_vk_size = vk_sizes;
		if (p_key[RDC::UNIFORM_TYPE_SAMPLER]) {
			*curr_vk_size = {};
			curr_vk_size->type = VK_DESCRIPTOR_TYPE_SAMPLER;
			curr_vk_size->descriptorCount =
				p_key[RDC::UNIFORM_TYPE_SAMPLER] * max_descriptor_sets_per_pool;
			curr_vk_size++;
			vk_sizes_count++;
		}
		if (p_key[RDC::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE]) {
			*curr_vk_size = {};
			curr_vk_size->type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
			curr_vk_size->descriptorCount = p_key[RDC::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE] *
											max_descriptor_sets_per_pool;
			curr_vk_size++;
			vk_sizes_count++;
		}
		if (p_key[RDC::UNIFORM_TYPE_TEXTURE]) {
			*curr_vk_size = {};
			curr_vk_size->type = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
			curr_vk_size->descriptorCount =
				p_key[RDC::UNIFORM_TYPE_TEXTURE] * max_descriptor_sets_per_pool;
			curr_vk_size++;
			vk_sizes_count++;
		}
		if (p_key[RDC::UNIFORM_TYPE_IMAGE]) {
			*curr_vk_size = {};
			curr_vk_size->type = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
			curr_vk_size->descriptorCount =
				p_key[RDC::UNIFORM_TYPE_IMAGE] * max_descriptor_sets_per_pool;
			curr_vk_size++;
			vk_sizes_count++;
		}
		if (p_key[RDC::UNIFORM_TYPE_TEXTURE_BUFFER] ||
			p_key[RDC::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE_BUFFER]) {
			*curr_vk_size = {};
			curr_vk_size->type = VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER;
			curr_vk_size->descriptorCount =
				(p_key[RDC::UNIFORM_TYPE_TEXTURE_BUFFER] +
					p_key[RDC::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE_BUFFER]) *
				max_descriptor_sets_per_pool;
			curr_vk_size++;
			vk_sizes_count++;
		}
		if (p_key[RDC::UNIFORM_TYPE_IMAGE_BUFFER]) {
			*curr_vk_size = {};
			curr_vk_size->type = VK_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER;
			curr_vk_size->descriptorCount =
				p_key[RDC::UNIFORM_TYPE_IMAGE_BUFFER] * max_descriptor_sets_per_pool;
			curr_vk_size++;
			vk_sizes_count++;
		}
		if (p_key[RDC::UNIFORM_TYPE_UNIFORM_BUFFER]) {
			*curr_vk_size = {};
			curr_vk_size->type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
			curr_vk_size->descriptorCount =
				p_key[RDC::UNIFORM_TYPE_UNIFORM_BUFFER] * max_descriptor_sets_per_pool;
			curr_vk_size++;
			vk_sizes_count++;
		}
		if (p_key[RDC::UNIFORM_TYPE_UNIFORM_BUFFER_DYNAMIC]) {
			*curr_vk_size = {};
			curr_vk_size->type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC;
			curr_vk_size->descriptorCount =
				p_key[RDC::UNIFORM_TYPE_UNIFORM_BUFFER_DYNAMIC] *
				max_descriptor_sets_per_pool;
			curr_vk_size++;
			vk_sizes_count++;
		}
		if (p_key[RDC::UNIFORM_TYPE_STORAGE_BUFFER]) {
			*curr_vk_size = {};
			curr_vk_size->type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
			curr_vk_size->descriptorCount =
				p_key[RDC::UNIFORM_TYPE_STORAGE_BUFFER] * max_descriptor_sets_per_pool;
			curr_vk_size++;
			vk_sizes_count++;
		}
		if (p_key[RDC::UNIFORM_TYPE_STORAGE_BUFFER_DYNAMIC]) {
			*curr_vk_size = {};
			curr_vk_size->type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC;
			curr_vk_size->descriptorCount =
				p_key[RDC::UNIFORM_TYPE_STORAGE_BUFFER_DYNAMIC] *
				max_descriptor_sets_per_pool;
			curr_vk_size++;
			vk_sizes_count++;
		}
		if (p_key[RDC::UNIFORM_TYPE_INPUT_ATTACHMENT]) {
			*curr_vk_size = {};
			curr_vk_size->type = VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT;
			curr_vk_size->descriptorCount =
				p_key[RDC::UNIFORM_TYPE_INPUT_ATTACHMENT] * max_descriptor_sets_per_pool;
			curr_vk_size++;
			vk_sizes_count++;
		}
		if (p_key[RDC::UNIFORM_TYPE_ACCELERATION_STRUCTURE]) {
			*curr_vk_size = {};
			curr_vk_size->type = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR;
			curr_vk_size->descriptorCount =
				p_key[RDC::UNIFORM_TYPE_ACCELERATION_STRUCTURE] *
				max_descriptor_sets_per_pool;
			curr_vk_size++;
			vk_sizes_count++;
		}
		DEV_ASSERT(vk_sizes_count <= UNIFORM_TYPE_MAX);
	}

	VkDescriptorPoolCreateInfo descriptor_set_pool_create_info = {};
	descriptor_set_pool_create_info.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
	if (linear_descriptor_pools_enabled && p_linear_pool) {
		descriptor_set_pool_create_info.flags = 0;
	}
	else {
		descriptor_set_pool_create_info.flags =
			VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT; // Can't think how somebody may NOT
															   // need this flag.
	}
	descriptor_set_pool_create_info.maxSets = max_descriptor_sets_per_pool;
	descriptor_set_pool_create_info.poolSizeCount = vk_sizes_count;
	descriptor_set_pool_create_info.pPoolSizes = vk_sizes;
	VkDescriptorPool vk_pool = VK_NULL_HANDLE;
	VkResult res = vkCreateDescriptorPool(vk_device, &descriptor_set_pool_create_info,
		VKC::get_allocation_callbacks(VK_OBJECT_TYPE_DESCRIPTOR_POOL), &vk_pool);
	if (res) {
		ERR_FAIL_COND_V_MSG(res, VK_NULL_HANDLE,
			vformat("Couldn't create Vulkan descriptor pool (VkResult error %d).", res));
	}

	return vk_pool;
}

void RenderingDeviceDriverVulkan::_descriptor_set_pool_unreference(
	DescriptorSetPools::Iterator p_pool_sets_it, VkDescriptorPool p_vk_descriptor_pool,
	int p_linear_pool_index)
{
	HashMap<VkDescriptorPool, uint32_t>::Iterator pool_rcs_it =
		p_pool_sets_it->value.find(p_vk_descriptor_pool);
	pool_rcs_it->value--;
	if (pool_rcs_it->value == 0) {
		vkDestroyDescriptorPool(vk_device, p_vk_descriptor_pool,
			VKC::get_allocation_callbacks(VK_OBJECT_TYPE_DESCRIPTOR_POOL));
		p_pool_sets_it->value.erase(p_vk_descriptor_pool);
		if (p_pool_sets_it->value.is_empty()) {
			if (linear_descriptor_pools_enabled && p_linear_pool_index >= 0) {
				linear_descriptor_set_pools[p_linear_pool_index].remove(p_pool_sets_it);
			}
			else {
				descriptor_set_pools.remove(p_pool_sets_it);
			}
		}
	}
}

RDD::UniformSetID RenderingDeviceDriverVulkan::uniform_set_create(
	VectorView<BoundUniform> p_uniforms, ShaderID p_shader, uint32_t p_set_index,
	int p_linear_pool_index)
{
	if (!linear_descriptor_pools_enabled) {
		p_linear_pool_index = -1;
	}
	DescriptorSetPoolKey pool_key = {};

	// We first gather dynamic arrays in a local array because TightLocalVector's
	// growth is not efficient when the number of elements is unknown.
	const BufferInfo* dynamic_buffers[MAX_DYNAMIC_BUFFERS];
	uint32_t num_dynamic_buffers = 0u;

	// Immutable samplers will be skipped so we need to track the number of vk_writes used.
	VkWriteDescriptorSet* vk_writes = ALLOCA_ARRAY(VkWriteDescriptorSet, p_uniforms.size());
	uint32_t writes_amount = 0;
	for (uint32_t i = 0; i < p_uniforms.size(); i++) {
		const BoundUniform& uniform = p_uniforms[i];

		vk_writes[writes_amount] = {};
		vk_writes[writes_amount].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;

		bool add_write = true;
		uint32_t num_descriptors = 1;

		switch (uniform.type) {
		case RDC::UNIFORM_TYPE_SAMPLER: {
			num_descriptors = uniform.ids.size();

			if (uniform.immutable_sampler && immutable_samplers_enabled) {
				add_write = false;
			}
			else {
				VkDescriptorImageInfo* vk_img_infos =
					ALLOCA_ARRAY(VkDescriptorImageInfo, num_descriptors);

				for (uint32_t j = 0; j < num_descriptors; j++) {
					vk_img_infos[j] = {};
					vk_img_infos[j].sampler = (VkSampler)uniform.ids[j].id;
					vk_img_infos[j].imageView = VK_NULL_HANDLE;
					vk_img_infos[j].imageLayout = VK_IMAGE_LAYOUT_UNDEFINED;
				}

				vk_writes[writes_amount].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER;
				vk_writes[writes_amount].pImageInfo = vk_img_infos;
			}
		} break;
		case RDC::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE: {
			num_descriptors = uniform.ids.size() / 2;
			VkDescriptorImageInfo* vk_img_infos =
				ALLOCA_ARRAY(VkDescriptorImageInfo, num_descriptors);

			for (uint32_t j = 0; j < num_descriptors; j++) {
#ifdef DEBUG_ENABLED
				if (((const TextureInfo*)uniform.ids[j * 2 + 1].id)->transient) {
					ERR_PRINT("TEXTURE_USAGE_TRANSIENT_BIT texture must not be used for sampling "
							  "in a shader.");
				}
#endif
				vk_img_infos[j] = {};
				vk_img_infos[j].sampler = (VkSampler)uniform.ids[j * 2 + 0].id;
				vk_img_infos[j].imageView =
					((const TextureInfo*)uniform.ids[j * 2 + 1].id)->vk_view;
				vk_img_infos[j].imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
			}

			vk_writes[writes_amount].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
			vk_writes[writes_amount].pImageInfo = vk_img_infos;
		} break;
		case RDC::UNIFORM_TYPE_TEXTURE: {
			num_descriptors = uniform.ids.size();
			VkDescriptorImageInfo* vk_img_infos =
				ALLOCA_ARRAY(VkDescriptorImageInfo, num_descriptors);

			for (uint32_t j = 0; j < num_descriptors; j++) {
#ifdef DEBUG_ENABLED
				if (((const TextureInfo*)uniform.ids[j].id)->transient) {
					ERR_PRINT("TEXTURE_USAGE_TRANSIENT_BIT texture must not be used for sampling "
							  "in a shader.");
				}
#endif
				vk_img_infos[j] = {};
				vk_img_infos[j].imageView = ((const TextureInfo*)uniform.ids[j].id)->vk_view;
				vk_img_infos[j].imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
			}

			vk_writes[writes_amount].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
			vk_writes[writes_amount].pImageInfo = vk_img_infos;
		} break;
		case RDC::UNIFORM_TYPE_IMAGE: {
			num_descriptors = uniform.ids.size();
			VkDescriptorImageInfo* vk_img_infos =
				ALLOCA_ARRAY(VkDescriptorImageInfo, num_descriptors);

			for (uint32_t j = 0; j < num_descriptors; j++) {
#ifdef DEBUG_ENABLED
				if (((const TextureInfo*)uniform.ids[j].id)->transient) {
					ERR_PRINT("TEXTURE_USAGE_TRANSIENT_BIT texture must not be used for sampling "
							  "in a shader.");
				}
#endif
				vk_img_infos[j] = {};
				vk_img_infos[j].imageView = ((const TextureInfo*)uniform.ids[j].id)->vk_view;
				vk_img_infos[j].imageLayout = VK_IMAGE_LAYOUT_GENERAL;
			}

			vk_writes[writes_amount].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
			vk_writes[writes_amount].pImageInfo = vk_img_infos;
		} break;
		case RDC::UNIFORM_TYPE_TEXTURE_BUFFER: {
			num_descriptors = uniform.ids.size();
			VkDescriptorBufferInfo* vk_buf_infos =
				ALLOCA_ARRAY(VkDescriptorBufferInfo, num_descriptors);
			VkBufferView* vk_buf_views = ALLOCA_ARRAY(VkBufferView, num_descriptors);

			for (uint32_t j = 0; j < num_descriptors; j++) {
				const BufferInfo* buf_info = (const BufferInfo*)uniform.ids[j].id;
				vk_buf_infos[j] = {};
				vk_buf_infos[j].buffer = buf_info->vk_buffer;
				vk_buf_infos[j].range = buf_info->size;

				vk_buf_views[j] = buf_info->vk_view;
			}

			vk_writes[writes_amount].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER;
			vk_writes[writes_amount].pBufferInfo = vk_buf_infos;
			vk_writes[writes_amount].pTexelBufferView = vk_buf_views;
		} break;
		case RDC::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE_BUFFER: {
			num_descriptors = uniform.ids.size() / 2;
			VkDescriptorImageInfo* vk_img_infos =
				ALLOCA_ARRAY(VkDescriptorImageInfo, num_descriptors);
			VkDescriptorBufferInfo* vk_buf_infos =
				ALLOCA_ARRAY(VkDescriptorBufferInfo, num_descriptors);
			VkBufferView* vk_buf_views = ALLOCA_ARRAY(VkBufferView, num_descriptors);

			for (uint32_t j = 0; j < num_descriptors; j++) {
				vk_img_infos[j] = {};
				vk_img_infos[j].sampler = (VkSampler)uniform.ids[j * 2 + 0].id;

				const BufferInfo* buf_info = (const BufferInfo*)uniform.ids[j * 2 + 1].id;
				vk_buf_infos[j] = {};
				vk_buf_infos[j].buffer = buf_info->vk_buffer;
				vk_buf_infos[j].range = buf_info->size;

				vk_buf_views[j] = buf_info->vk_view;
			}

			vk_writes[writes_amount].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER;
			vk_writes[writes_amount].pImageInfo = vk_img_infos;
			vk_writes[writes_amount].pBufferInfo = vk_buf_infos;
			vk_writes[writes_amount].pTexelBufferView = vk_buf_views;
		} break;
		case RDC::UNIFORM_TYPE_IMAGE_BUFFER: {
			CRASH_NOW_MSG("Unimplemented!"); // TODO.
		} break;
		case RDC::UNIFORM_TYPE_UNIFORM_BUFFER: {
			const BufferInfo* buf_info = (const BufferInfo*)uniform.ids[0].id;
			VkDescriptorBufferInfo* vk_buf_info = ALLOCA_SINGLE(VkDescriptorBufferInfo);
			*vk_buf_info = {};
			vk_buf_info->buffer = buf_info->vk_buffer;
			vk_buf_info->range = buf_info->size;

			ERR_FAIL_COND_V_MSG(buffer_is_dynamic(*buf_info), UniformSetID(),
				"Sent a buffer with BUFFER_USAGE_DYNAMIC_PERSISTENT_BIT but binding (" +
					itos(uniform.binding) + "), set (" + itos(p_set_index) +
					") is UNIFORM_TYPE_UNIFORM_BUFFER instead of "
					"UNIFORM_TYPE_UNIFORM_BUFFER_DYNAMIC.");

			vk_writes[writes_amount].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
			vk_writes[writes_amount].pBufferInfo = vk_buf_info;
		} break;
		case RDC::UNIFORM_TYPE_UNIFORM_BUFFER_DYNAMIC: {
			const BufferInfo* buf_info = (const BufferInfo*)uniform.ids[0].id;
			VkDescriptorBufferInfo* vk_buf_info = ALLOCA_SINGLE(VkDescriptorBufferInfo);
			*vk_buf_info = {};
			vk_buf_info->buffer = buf_info->vk_buffer;
			vk_buf_info->range = buf_info->size;

			ERR_FAIL_COND_V_MSG(!buffer_is_dynamic(*buf_info), UniformSetID(),
				"Sent a buffer without BUFFER_USAGE_DYNAMIC_PERSISTENT_BIT but binding (" +
					itos(uniform.binding) + "), set (" + itos(p_set_index) +
					") is UNIFORM_TYPE_UNIFORM_BUFFER_DYNAMIC instead of "
					"UNIFORM_TYPE_UNIFORM_BUFFER.");
			ERR_FAIL_COND_V_MSG(num_dynamic_buffers >= MAX_DYNAMIC_BUFFERS, UniformSetID(),
				"Uniform set exceeded the limit of dynamic/persistent buffers. (" +
					itos(MAX_DYNAMIC_BUFFERS) + ").");

			dynamic_buffers[num_dynamic_buffers++] = buf_info;
			vk_writes[writes_amount].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC;
			vk_writes[writes_amount].pBufferInfo = vk_buf_info;
		} break;
		case RDC::UNIFORM_TYPE_STORAGE_BUFFER: {
			const BufferInfo* buf_info = (const BufferInfo*)uniform.ids[0].id;
			VkDescriptorBufferInfo* vk_buf_info = ALLOCA_SINGLE(VkDescriptorBufferInfo);
			*vk_buf_info = {};
			vk_buf_info->buffer = buf_info->vk_buffer;
			vk_buf_info->range = buf_info->size;

			ERR_FAIL_COND_V_MSG(buffer_is_dynamic(*buf_info), UniformSetID(),
				"Sent a buffer with BUFFER_USAGE_DYNAMIC_PERSISTENT_BIT but binding (" +
					itos(uniform.binding) + "), set (" + itos(p_set_index) +
					") is UNIFORM_TYPE_STORAGE_BUFFER instead of "
					"UNIFORM_TYPE_STORAGE_BUFFER_DYNAMIC.");

			vk_writes[writes_amount].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
			vk_writes[writes_amount].pBufferInfo = vk_buf_info;
		} break;
		case RDC::UNIFORM_TYPE_STORAGE_BUFFER_DYNAMIC: {
			const BufferInfo* buf_info = (const BufferInfo*)uniform.ids[0].id;
			VkDescriptorBufferInfo* vk_buf_info = ALLOCA_SINGLE(VkDescriptorBufferInfo);
			*vk_buf_info = {};
			vk_buf_info->buffer = buf_info->vk_buffer;
			vk_buf_info->range = buf_info->size;

			ERR_FAIL_COND_V_MSG(!buffer_is_dynamic(*buf_info), UniformSetID(),
				"Sent a buffer without BUFFER_USAGE_DYNAMIC_PERSISTENT_BIT but binding (" +
					itos(uniform.binding) + "), set (" + itos(p_set_index) +
					") is UNIFORM_TYPE_STORAGE_BUFFER_DYNAMIC instead of "
					"UNIFORM_TYPE_STORAGE_BUFFER.");
			ERR_FAIL_COND_V_MSG(num_dynamic_buffers >= MAX_DYNAMIC_BUFFERS, UniformSetID(),
				"Uniform set exceeded the limit of dynamic/persistent buffers. (" +
					itos(MAX_DYNAMIC_BUFFERS) + ").");

			dynamic_buffers[num_dynamic_buffers++] = buf_info;
			vk_writes[writes_amount].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC;
			vk_writes[writes_amount].pBufferInfo = vk_buf_info;
		} break;
		case RDC::UNIFORM_TYPE_INPUT_ATTACHMENT: {
			num_descriptors = uniform.ids.size();
			VkDescriptorImageInfo* vk_img_infos =
				ALLOCA_ARRAY(VkDescriptorImageInfo, num_descriptors);

			for (uint32_t j = 0; j < uniform.ids.size(); j++) {
				vk_img_infos[j] = {};
				vk_img_infos[j].imageView = ((const TextureInfo*)uniform.ids[j].id)->vk_view;
				vk_img_infos[j].imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
			}

			vk_writes[writes_amount].descriptorType = VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT;
			vk_writes[writes_amount].pImageInfo = vk_img_infos;
		} break;
		case RDC::UNIFORM_TYPE_ACCELERATION_STRUCTURE: {
			DEV_ASSERT(false);
		} break;
		default: {
			DEV_ASSERT(false);
		}
		}

		if (add_write) {
			vk_writes[writes_amount].dstBinding = uniform.binding;
			vk_writes[writes_amount].descriptorCount = num_descriptors;
			writes_amount++;
		}

		ERR_FAIL_COND_V_MSG(pool_key[uniform.type] == MAX_UNIFORM_POOL_ELEMENT,
			UniformSetID(),
			"Uniform set reached the limit of bindings for the same type (" +
				itos(MAX_UNIFORM_POOL_ELEMENT) + ").");
		pool_key[uniform.type] += num_descriptors;
	}

	bool linear_pool = p_linear_pool_index >= 0;
	DescriptorSetPools::Iterator pool_sets_it =
		linear_pool ? linear_descriptor_set_pools[p_linear_pool_index].find(pool_key)
					: descriptor_set_pools.find(pool_key);
	if (!pool_sets_it) {
		if (linear_pool) {
			pool_sets_it = linear_descriptor_set_pools[p_linear_pool_index].insert(
				pool_key, HashMap<VkDescriptorPool, uint32_t>());
		}
		else {
			pool_sets_it =
				descriptor_set_pools.insert(pool_key, HashMap<VkDescriptorPool, uint32_t>());
		}
	}

	VkDescriptorSetAllocateInfo descriptor_set_allocate_info = {};
	descriptor_set_allocate_info.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
	descriptor_set_allocate_info.descriptorSetCount = 1;
	const ShaderInfo* shader_info = (const ShaderInfo*)p_shader.id;
	descriptor_set_allocate_info.pSetLayouts = &shader_info->vk_descriptor_set_layouts[p_set_index];

	VkDescriptorSet vk_descriptor_set = VK_NULL_HANDLE;
	for (KeyValue<VkDescriptorPool, uint32_t>& E : pool_sets_it->value) {
		if (E.value < max_descriptor_sets_per_pool) {
			descriptor_set_allocate_info.descriptorPool = E.key;
			VkResult res = vkAllocateDescriptorSets(
				vk_device, &descriptor_set_allocate_info, &vk_descriptor_set);

			// Break early on success.
			if (res == VK_SUCCESS) {
				break;
			}

			// "Fragmented pool" and "out of memory pool" errors are handled by creating more pools.
			// Any other error is unexpected.
			if (res != VK_ERROR_FRAGMENTED_POOL && res != VK_ERROR_OUT_OF_POOL_MEMORY) {
				ERR_FAIL_V_MSG(UniformSetID(),
					vformat("Couldn't allocate Vulkan descriptor sets (VkResult error %d).", res));
			}
		}
	}

	// Create a new pool when no allocations could be made from the existing pools.
	if (vk_descriptor_set == VK_NULL_HANDLE) {
		descriptor_set_allocate_info.descriptorPool =
			_descriptor_set_pool_create(pool_key, linear_pool);
		VkResult res =
			vkAllocateDescriptorSets(vk_device, &descriptor_set_allocate_info, &vk_descriptor_set);

		// All errors are unexpected at this stage.
		if (res) {
			vkDestroyDescriptorPool(vk_device, descriptor_set_allocate_info.descriptorPool,
				VKC::get_allocation_callbacks(VK_OBJECT_TYPE_DESCRIPTOR_POOL));
			ERR_FAIL_V_MSG(UniformSetID(),
				vformat("Couldn't allocate Vulkan descriptor sets (VkResult error %d).", res));
		}
	}

	DEV_ASSERT(descriptor_set_allocate_info.descriptorPool != VK_NULL_HANDLE &&
			   vk_descriptor_set != VK_NULL_HANDLE);
	pool_sets_it->value[descriptor_set_allocate_info.descriptorPool]++;

	for (uint32_t i = 0; i < writes_amount; i++) {
		vk_writes[i].dstSet = vk_descriptor_set;
	}
	vkUpdateDescriptorSets(vk_device, writes_amount, vk_writes, 0, nullptr);

	// Bookkeep.

	UniformSetInfo* usi = VersatileResource::allocate<UniformSetInfo>(resources_allocator);
	usi->first.first = vk_descriptor_set;
	if (p_linear_pool_index >= 0) {
		usi->first.second.second = descriptor_set_allocate_info.descriptorPool;
	}
	else {
		usi->first.second.first = descriptor_set_allocate_info.descriptorPool;
	}
	usi->second.first = pool_sets_it;
	usi->second.second.resize(num_dynamic_buffers);
	for (uint32_t i = 0u; i < num_dynamic_buffers; ++i) {
		usi->second.second[i] = dynamic_buffers[i];
	}

	return UniformSetID(usi);
}

void RenderingDeviceDriverVulkan::uniform_set_free(UniformSetID p_uniform_set)
{
	UniformSetInfo* usi = (UniformSetInfo*)p_uniform_set.id;

	if (usi->first.second.second) {
		// Nothing to do. All sets are freed at once using vkResetDescriptorPool.
		//
		// We can NOT decrease the reference count (i.e. call _descriptor_set_pool_unreference())
		// because the pool is linear (i.e. the freed set can't be recycled) and further calls to
		// _descriptor_set_pool_find_or_create() need usi->second.first->value to stay so that we
		// can tell if the pool has ran out of space and we need to create a new pool.
	}
	else {
		vkFreeDescriptorSets(vk_device, usi->first.second.first, 1, &usi->first.first);
		_descriptor_set_pool_unreference(usi->second.first, usi->first.second.first, -1);
	}

	VersatileResource::free(resources_allocator, usi);
}

bool RenderingDeviceDriverVulkan::uniform_sets_have_linear_pools() const { return true; }

uint32_t RenderingDeviceDriverVulkan::uniform_sets_get_dynamic_offsets(
	VectorView<UniformSetID> p_uniform_sets, ShaderID p_shader, uint32_t p_first_set_index,
	uint32_t p_set_count) const
{
	uint32_t mask = 0u;
	uint32_t shift = 0u;
#ifdef DEV_ENABLED
	uint32_t curr_dynamic_offset = 0u;
#endif

	for (uint32_t i = 0; i < p_set_count; i++) {
		const UniformSetInfo* usi = (const UniformSetInfo*)p_uniform_sets[i].id;
		// At this point this assert should already have been validated.
		DEV_ASSERT(curr_dynamic_offset + usi->second.second.size() <= MAX_DYNAMIC_BUFFERS);

		for (const BufferInfo* dynamic_buffer : usi->second.second) {
			DEV_ASSERT(dynamic_buffer->dynamic_frame_index < 16u);
			mask = Utils::set_flag(mask, (dynamic_buffer->dynamic_frame_index << shift));
			shift += 4u;
		}
#ifdef DEV_ENABLED
		curr_dynamic_offset += usi->second.second.size();
#endif
	}

	return mask;
}

void RenderingDeviceDriverVulkan::linear_uniform_set_pools_reset(int p_linear_pool_index)
{
	if (linear_descriptor_pools_enabled) {
		DescriptorSetPools& pools_to_reset = linear_descriptor_set_pools[p_linear_pool_index];
		DescriptorSetPools::Iterator curr_pool = pools_to_reset.begin();

		while (curr_pool != pools_to_reset.end()) {
			HashMap<VkDescriptorPool, uint32_t>::Iterator curr_pair = curr_pool->value.begin();
			while (curr_pair != curr_pool->value.end()) {
				vkResetDescriptorPool(vk_device, curr_pair->key, 0);
				curr_pair->value = 0;
				++curr_pair;
			}
			++curr_pool;
		}
	}
}

void RenderingDeviceDriverVulkan::pipeline_free(PipelineID p_pipeline)
{
	vkDestroyPipeline(vk_device, (VkPipeline)p_pipeline.id,
		VKC::get_allocation_callbacks(VK_OBJECT_TYPE_PIPELINE));
}

int RenderingDeviceDriverVulkan::caching_instance_count = 0;

bool RenderingDeviceDriverVulkan::pipeline_cache_create(const Vector<uint8_t>& p_data)
{
	if (caching_instance_count) {
		WARN_PRINT("There's already a RenderingDeviceDriverVulkan instance doing PSO caching. Only "
				   "one can at the same time. This one won't.");
		return false;
	}
	caching_instance_count++;

	pipelines_cache_current_size = 0;
	pipelines_cache_buffer.resize(sizeof(PipelineCacheHeader));

	// Parse.
	{
		if (p_data.is_empty()) {
			// No pre-existing cache, just create it.
		}
		else if (p_data.size() <= (int)sizeof(PipelineCacheHeader)) {
			print_verbose("Invalid/corrupt Vulkan pipelines cache. Existing shader pipeline cache "
						  "will be ignored, which may result in stuttering during gameplay.");
		}
		else {
			const PipelineCacheHeader* loaded_header =
				reinterpret_cast<const PipelineCacheHeader*>(p_data.ptr());
			if (loaded_header->magic != 868 + VK_PIPELINE_CACHE_HEADER_VERSION_ONE) {
				print_verbose(
					"Invalid Vulkan pipelines cache magic number. Existing shader pipeline cache "
					"will be ignored, which may result in stuttering during gameplay.");
			}
			else {
				const uint8_t* loaded_buffer_start = p_data.ptr() + sizeof(PipelineCacheHeader);
				uint32_t loaded_buffer_size = p_data.size() - sizeof(PipelineCacheHeader);
				const PipelineCacheHeader* current_header =
					(PipelineCacheHeader*)pipelines_cache_buffer.ptr();
				if (loaded_header->data_hash !=
						hash_murmur3_buffer(loaded_buffer_start, loaded_buffer_size) ||
					loaded_header->data_size != loaded_buffer_size ||
					loaded_header->vendor_id != current_header->vendor_id ||
					loaded_header->device_id != current_header->device_id ||
					loaded_header->driver_version != current_header->driver_version ||
					memcmp(loaded_header->uuid, current_header->uuid, VK_UUID_SIZE) != 0 ||
					loaded_header->driver_abi != current_header->driver_abi) {
					print_verbose("Invalid Vulkan pipelines cache header. This may be due to an "
								  "engine change, GPU change or graphics driver version change. "
								  "Existing shader pipeline cache will be ignored, which may "
								  "result in stuttering during gameplay.");
				}
				else {
					pipelines_cache_current_size = loaded_buffer_size;
					pipelines_cache_buffer = p_data;
				}
			}
		}
	}

	// Create.
	{
		VkPipelineCacheCreateInfo cache_info = {};
		cache_info.sType = VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO;
		cache_info.initialDataSize = pipelines_cache_buffer.size() - sizeof(PipelineCacheHeader);
		cache_info.pInitialData = pipelines_cache_buffer.ptr() + sizeof(PipelineCacheHeader);

		VkResult err = vkCreatePipelineCache(vk_device, &cache_info,
			VKC::get_allocation_callbacks(VK_OBJECT_TYPE_PIPELINE_CACHE),
			&pipelines_cache_vk_cache);
		if (err != VK_SUCCESS) {
			WARN_PRINT("vkCreatePipelinecache failed with error " + itos(err) + ".");
			return false;
		}
	}

	return true;
}

void RenderingDeviceDriverVulkan::pipeline_cache_free()
{
	DEV_ASSERT(pipelines_cache_vk_cache);

	vkDestroyPipelineCache(vk_device, pipelines_cache_vk_cache,
		VKC::get_allocation_callbacks(VK_OBJECT_TYPE_PIPELINE_CACHE));
	pipelines_cache_vk_cache = VK_NULL_HANDLE;

	DEV_ASSERT(caching_instance_count > 0);
	caching_instance_count--;
}

size_t RenderingDeviceDriverVulkan::pipeline_cache_query_size()
{
	DEV_ASSERT(pipelines_cache_vk_cache);

	// FIXME:
	// We're letting the cache grow unboundedly. We may want to set at limit and see if
	// implementations use LRU or the like. If we do, we won't be able to assume any longer that the
	// cache is dirty if, and only if, it has grown.
	VkResult err = vkGetPipelineCacheData(
		vk_device, pipelines_cache_vk_cache, &pipelines_cache_current_size, nullptr);
	ERR_FAIL_COND_V_MSG(
		err, 0, vformat("Couldn't get Vulkan pipeline cache data (VkResult error %d).", err));

	return pipelines_cache_current_size;
}

Vector<uint8_t> RenderingDeviceDriverVulkan::pipeline_cache_serialize()
{
	DEV_ASSERT(pipelines_cache_vk_cache);

	pipelines_cache_buffer.resize(pipelines_cache_current_size + sizeof(PipelineCacheHeader));

	VkResult err = vkGetPipelineCacheData(vk_device, pipelines_cache_vk_cache,
		&pipelines_cache_current_size, pipelines_cache_buffer.ptrw() + sizeof(PipelineCacheHeader));
	// Incomplete is OK because the cache may have grown since the size was queried (unless when
	// exiting).
	ERR_FAIL_COND_V_MSG(err != VK_SUCCESS && err != VK_INCOMPLETE, Vector<uint8_t>(),
		vformat("Couldn't get Vulkan pipeline cache data (VkResult error %d).", err));

	// The real buffer size may now be bigger than the updated current_size.
	// We take into account the new size but keep the buffer resized in a worst-case fashion.

	PipelineCacheHeader* header = (PipelineCacheHeader*)pipelines_cache_buffer.ptrw();
	header->data_size = pipelines_cache_current_size;
	header->data_hash = hash_murmur3_buffer(
		pipelines_cache_buffer.ptr() + sizeof(PipelineCacheHeader), pipelines_cache_current_size);

	return pipelines_cache_buffer;
}

static const VkPrimitiveTopology RD_TO_VK_PRIMITIVE[RDC::RENDER_PRIMITIVE_MAX] = {
	VK_PRIMITIVE_TOPOLOGY_POINT_LIST,
	VK_PRIMITIVE_TOPOLOGY_LINE_LIST,
	VK_PRIMITIVE_TOPOLOGY_LINE_LIST_WITH_ADJACENCY,
	VK_PRIMITIVE_TOPOLOGY_LINE_STRIP,
	VK_PRIMITIVE_TOPOLOGY_LINE_STRIP_WITH_ADJACENCY,
	VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
	VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST_WITH_ADJACENCY,
	VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP,
	VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP_WITH_ADJACENCY,
	VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP,
	VK_PRIMITIVE_TOPOLOGY_PATCH_LIST,
};

// RDD::PolygonCullMode == VkCullModeFlagBits.
static_assert(ENUM_MEMBERS_EQUAL(RDC::POLYGON_CULL_DISABLED, VK_CULL_MODE_NONE));
static_assert(ENUM_MEMBERS_EQUAL(RDC::POLYGON_CULL_FRONT, VK_CULL_MODE_FRONT_BIT));
static_assert(ENUM_MEMBERS_EQUAL(RDC::POLYGON_CULL_BACK, VK_CULL_MODE_BACK_BIT));

// RDC::StencilOperation == VkStencilOp.
static_assert(ENUM_MEMBERS_EQUAL(RDC::STENCIL_OP_KEEP, VK_STENCIL_OP_KEEP));
static_assert(ENUM_MEMBERS_EQUAL(RDC::STENCIL_OP_ZERO, VK_STENCIL_OP_ZERO));
static_assert(ENUM_MEMBERS_EQUAL(RDC::STENCIL_OP_REPLACE, VK_STENCIL_OP_REPLACE));
static_assert(
	ENUM_MEMBERS_EQUAL(RDC::STENCIL_OP_INCREMENT_AND_CLAMP, VK_STENCIL_OP_INCREMENT_AND_CLAMP));
static_assert(
	ENUM_MEMBERS_EQUAL(RDC::STENCIL_OP_DECREMENT_AND_CLAMP, VK_STENCIL_OP_DECREMENT_AND_CLAMP));
static_assert(ENUM_MEMBERS_EQUAL(RDC::STENCIL_OP_INVERT, VK_STENCIL_OP_INVERT));
static_assert(
	ENUM_MEMBERS_EQUAL(RDC::STENCIL_OP_INCREMENT_AND_WRAP, VK_STENCIL_OP_INCREMENT_AND_WRAP));
static_assert(
	ENUM_MEMBERS_EQUAL(RDC::STENCIL_OP_DECREMENT_AND_WRAP, VK_STENCIL_OP_DECREMENT_AND_WRAP));

// RDC::LogicOperation == VkLogicOp.
static_assert(ENUM_MEMBERS_EQUAL(RDC::LOGIC_OP_CLEAR, VK_LOGIC_OP_CLEAR));
static_assert(ENUM_MEMBERS_EQUAL(RDC::LOGIC_OP_AND, VK_LOGIC_OP_AND));
static_assert(ENUM_MEMBERS_EQUAL(RDC::LOGIC_OP_AND_REVERSE, VK_LOGIC_OP_AND_REVERSE));
static_assert(ENUM_MEMBERS_EQUAL(RDC::LOGIC_OP_COPY, VK_LOGIC_OP_COPY));
static_assert(ENUM_MEMBERS_EQUAL(RDC::LOGIC_OP_AND_INVERTED, VK_LOGIC_OP_AND_INVERTED));
static_assert(ENUM_MEMBERS_EQUAL(RDC::LOGIC_OP_NO_OP, VK_LOGIC_OP_NO_OP));
static_assert(ENUM_MEMBERS_EQUAL(RDC::LOGIC_OP_XOR, VK_LOGIC_OP_XOR));
static_assert(ENUM_MEMBERS_EQUAL(RDC::LOGIC_OP_OR, VK_LOGIC_OP_OR));
static_assert(ENUM_MEMBERS_EQUAL(RDC::LOGIC_OP_NOR, VK_LOGIC_OP_NOR));
static_assert(ENUM_MEMBERS_EQUAL(RDC::LOGIC_OP_EQUIVALENT, VK_LOGIC_OP_EQUIVALENT));
static_assert(ENUM_MEMBERS_EQUAL(RDC::LOGIC_OP_INVERT, VK_LOGIC_OP_INVERT));
static_assert(ENUM_MEMBERS_EQUAL(RDC::LOGIC_OP_OR_REVERSE, VK_LOGIC_OP_OR_REVERSE));
static_assert(ENUM_MEMBERS_EQUAL(RDC::LOGIC_OP_COPY_INVERTED, VK_LOGIC_OP_COPY_INVERTED));
static_assert(ENUM_MEMBERS_EQUAL(RDC::LOGIC_OP_OR_INVERTED, VK_LOGIC_OP_OR_INVERTED));
static_assert(ENUM_MEMBERS_EQUAL(RDC::LOGIC_OP_NAND, VK_LOGIC_OP_NAND));
static_assert(ENUM_MEMBERS_EQUAL(RDC::LOGIC_OP_SET, VK_LOGIC_OP_SET));

// RDC::BlendFactor == VkBlendFactor.
static_assert(ENUM_MEMBERS_EQUAL(RDC::BLEND_FACTOR_ZERO, VK_BLEND_FACTOR_ZERO));
static_assert(ENUM_MEMBERS_EQUAL(RDC::BLEND_FACTOR_ONE, VK_BLEND_FACTOR_ONE));
static_assert(ENUM_MEMBERS_EQUAL(RDC::BLEND_FACTOR_SRC_COLOR, VK_BLEND_FACTOR_SRC_COLOR));
static_assert(
	ENUM_MEMBERS_EQUAL(RDC::BLEND_FACTOR_ONE_MINUS_SRC_COLOR, VK_BLEND_FACTOR_ONE_MINUS_SRC_COLOR));
static_assert(ENUM_MEMBERS_EQUAL(RDC::BLEND_FACTOR_DST_COLOR, VK_BLEND_FACTOR_DST_COLOR));
static_assert(
	ENUM_MEMBERS_EQUAL(RDC::BLEND_FACTOR_ONE_MINUS_DST_COLOR, VK_BLEND_FACTOR_ONE_MINUS_DST_COLOR));
static_assert(ENUM_MEMBERS_EQUAL(RDC::BLEND_FACTOR_SRC_ALPHA, VK_BLEND_FACTOR_SRC_ALPHA));
static_assert(
	ENUM_MEMBERS_EQUAL(RDC::BLEND_FACTOR_ONE_MINUS_SRC_ALPHA, VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA));
static_assert(ENUM_MEMBERS_EQUAL(RDC::BLEND_FACTOR_DST_ALPHA, VK_BLEND_FACTOR_DST_ALPHA));
static_assert(
	ENUM_MEMBERS_EQUAL(RDC::BLEND_FACTOR_ONE_MINUS_DST_ALPHA, VK_BLEND_FACTOR_ONE_MINUS_DST_ALPHA));
static_assert(ENUM_MEMBERS_EQUAL(RDC::BLEND_FACTOR_CONSTANT_COLOR, VK_BLEND_FACTOR_CONSTANT_COLOR));
static_assert(ENUM_MEMBERS_EQUAL(
	RDC::BLEND_FACTOR_ONE_MINUS_CONSTANT_COLOR, VK_BLEND_FACTOR_ONE_MINUS_CONSTANT_COLOR));
static_assert(ENUM_MEMBERS_EQUAL(RDC::BLEND_FACTOR_CONSTANT_ALPHA, VK_BLEND_FACTOR_CONSTANT_ALPHA));
static_assert(ENUM_MEMBERS_EQUAL(
	RDC::BLEND_FACTOR_ONE_MINUS_CONSTANT_ALPHA, VK_BLEND_FACTOR_ONE_MINUS_CONSTANT_ALPHA));
static_assert(
	ENUM_MEMBERS_EQUAL(RDC::BLEND_FACTOR_SRC_ALPHA_SATURATE, VK_BLEND_FACTOR_SRC_ALPHA_SATURATE));
static_assert(ENUM_MEMBERS_EQUAL(RDC::BLEND_FACTOR_SRC1_COLOR, VK_BLEND_FACTOR_SRC1_COLOR));
static_assert(ENUM_MEMBERS_EQUAL(
	RDC::BLEND_FACTOR_ONE_MINUS_SRC1_COLOR, VK_BLEND_FACTOR_ONE_MINUS_SRC1_COLOR));
static_assert(ENUM_MEMBERS_EQUAL(RDC::BLEND_FACTOR_SRC1_ALPHA, VK_BLEND_FACTOR_SRC1_ALPHA));
static_assert(ENUM_MEMBERS_EQUAL(
	RDC::BLEND_FACTOR_ONE_MINUS_SRC1_ALPHA, VK_BLEND_FACTOR_ONE_MINUS_SRC1_ALPHA));

// RDC::BlendOperation == VkBlendOp.
static_assert(ENUM_MEMBERS_EQUAL(RDC::BLEND_OP_ADD, VK_BLEND_OP_ADD));
static_assert(ENUM_MEMBERS_EQUAL(RDC::BLEND_OP_SUBTRACT, VK_BLEND_OP_SUBTRACT));
static_assert(ENUM_MEMBERS_EQUAL(RDC::BLEND_OP_REVERSE_SUBTRACT, VK_BLEND_OP_REVERSE_SUBTRACT));
static_assert(ENUM_MEMBERS_EQUAL(RDC::BLEND_OP_MINIMUM, VK_BLEND_OP_MIN));
static_assert(ENUM_MEMBERS_EQUAL(RDC::BLEND_OP_MAXIMUM, VK_BLEND_OP_MAX));

RDD::PipelineID RenderingDeviceDriverVulkan::render_pipeline_create(ShaderID p_shader,
	VertexFormatID p_vertex_format, RDC::RenderPrimitive p_render_primitive,
	RDC::PipelineRasterizationState p_rasterization_state, RDC::PipelineMultisampleState p_multisample_state,
	RDC::PipelineDepthStencilState p_depth_stencil_state, RDC::PipelineColorBlendState p_blend_state,
	VectorView<int32_t> p_color_attachments, uint32_t p_dynamic_state,
	RenderPassID p_render_pass, uint32_t p_render_subpass,
	VectorView<RDC::PipelineSpecializationConstant> p_specialization_constants)
{
	// Vertex.
	const VkPipelineVertexInputStateCreateInfo* vertex_input_state_create_info = nullptr;
	if (p_vertex_format.id) {
		const VertexFormatInfo* vf_info = (const VertexFormatInfo*)p_vertex_format.id;
		vertex_input_state_create_info = &vf_info->second;
	}
	else {
		VkPipelineVertexInputStateCreateInfo* null_vertex_input_state =
			ALLOCA_SINGLE(VkPipelineVertexInputStateCreateInfo);
		*null_vertex_input_state = {};
		null_vertex_input_state->sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
		vertex_input_state_create_info = null_vertex_input_state;
	}

	// Input assembly.
	VkPipelineInputAssemblyStateCreateInfo input_assembly_create_info = {};
	input_assembly_create_info.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
	input_assembly_create_info.topology = RD_TO_VK_PRIMITIVE[p_render_primitive];
	input_assembly_create_info.primitiveRestartEnable =
		(p_render_primitive == RDC::RENDER_PRIMITIVE_TRIANGLE_STRIPS_WITH_RESTART_INDEX);

	// Tessellation.
	VkPipelineTessellationStateCreateInfo tessellation_create_info = {};
	tessellation_create_info.sType = VK_STRUCTURE_TYPE_PIPELINE_TESSELLATION_STATE_CREATE_INFO;
	ERR_FAIL_COND_V_MSG(physical_device_properties.limits.maxTessellationPatchSize > 0 &&
							(p_rasterization_state.patch_control_points < 1 ||
								p_rasterization_state.patch_control_points >
									physical_device_properties.limits.maxTessellationPatchSize),
		PipelineID(),
		vformat("Invalid Vulkan tessellation patch control point count: %d. It must be between 1 "
				"and %d.",
			p_rasterization_state.patch_control_points,
			physical_device_properties.limits.maxTessellationPatchSize));
	tessellation_create_info.patchControlPoints = p_rasterization_state.patch_control_points;

	// Viewport.
	VkPipelineViewportStateCreateInfo viewport_state_create_info = {};
	viewport_state_create_info.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
	viewport_state_create_info.viewportCount =
		1; // If VR extensions are supported at some point, this will have to be customizable in the
		   // framebuffer format.
	viewport_state_create_info.scissorCount = 1;

	// Rasterization.
	VkPipelineRasterizationStateCreateInfo rasterization_state_create_info = {};
	rasterization_state_create_info.sType =
		VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
	rasterization_state_create_info.depthClampEnable = p_rasterization_state.enable_depth_clamp;
	rasterization_state_create_info.rasterizerDiscardEnable =
		p_rasterization_state.discard_primitives;
	rasterization_state_create_info.polygonMode =
		p_rasterization_state.wireframe ? VK_POLYGON_MODE_LINE : VK_POLYGON_MODE_FILL;
	rasterization_state_create_info.cullMode = (RDC::PolygonCullMode)p_rasterization_state.cull_mode;
	rasterization_state_create_info.frontFace =
		(p_rasterization_state.front_face == RDC::POLYGON_FRONT_FACE_CLOCKWISE
				? VK_FRONT_FACE_CLOCKWISE
				: VK_FRONT_FACE_COUNTER_CLOCKWISE);
	rasterization_state_create_info.depthBiasEnable = p_rasterization_state.depth_bias_enabled;
	rasterization_state_create_info.depthBiasConstantFactor =
		p_rasterization_state.depth_bias_constant_factor;
	rasterization_state_create_info.depthBiasClamp = p_rasterization_state.depth_bias_clamp;
	rasterization_state_create_info.depthBiasSlopeFactor =
		p_rasterization_state.depth_bias_slope_factor;
	rasterization_state_create_info.lineWidth = p_rasterization_state.line_width;

	// Multisample.
	VkPipelineMultisampleStateCreateInfo multisample_state_create_info = {};
	multisample_state_create_info.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
	multisample_state_create_info.rasterizationSamples =
		_ensure_supported_sample_count(tuple_get<0>(p_multisample_state));
	multisample_state_create_info.sampleShadingEnable = tuple_get<1>(p_multisample_state);
	multisample_state_create_info.minSampleShading = tuple_get<2>(p_multisample_state);
	if (tuple_get<3>(p_multisample_state).size()) {
		static_assert(ARRAYS_COMPATIBLE(uint32_t, VkSampleMask));
		multisample_state_create_info.pSampleMask = tuple_get<3>(p_multisample_state).ptr();
	}
	else {
		multisample_state_create_info.pSampleMask = nullptr;
	}
	multisample_state_create_info.alphaToCoverageEnable =
		tuple_get<4>(p_multisample_state);
	multisample_state_create_info.alphaToOneEnable = tuple_get<5>(p_multisample_state);

	// Depth stencil.

	VkPipelineDepthStencilStateCreateInfo depth_stencil_state_create_info = {};
	depth_stencil_state_create_info.sType =
		VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
	depth_stencil_state_create_info.depthTestEnable = p_depth_stencil_state.enable_depth_test;
	depth_stencil_state_create_info.depthWriteEnable = p_depth_stencil_state.enable_depth_write;
	depth_stencil_state_create_info.depthCompareOp =
		(VkCompareOp)p_depth_stencil_state.depth_compare_operator;
	depth_stencil_state_create_info.depthBoundsTestEnable =
		p_depth_stencil_state.enable_depth_range;
	depth_stencil_state_create_info.stencilTestEnable = p_depth_stencil_state.enable_stencil;

	depth_stencil_state_create_info.front.failOp = (VkStencilOp)tuple_get<0>(p_depth_stencil_state.front_op);
	depth_stencil_state_create_info.front.passOp = (VkStencilOp)tuple_get<1>(p_depth_stencil_state.front_op);
	depth_stencil_state_create_info.front.depthFailOp =
		(VkStencilOp)tuple_get<2>(p_depth_stencil_state.front_op);
	depth_stencil_state_create_info.front.compareOp =
		(VkCompareOp)tuple_get<3>(p_depth_stencil_state.front_op);
	depth_stencil_state_create_info.front.compareMask = tuple_get<4>(p_depth_stencil_state.front_op);
	depth_stencil_state_create_info.front.writeMask = tuple_get<5>(p_depth_stencil_state.front_op);
	depth_stencil_state_create_info.front.reference = tuple_get<6>(p_depth_stencil_state.front_op);

	depth_stencil_state_create_info.back.failOp = (VkStencilOp)tuple_get<0>(p_depth_stencil_state.back_op);
	depth_stencil_state_create_info.back.passOp = (VkStencilOp)tuple_get<1>(p_depth_stencil_state.back_op);
	depth_stencil_state_create_info.back.depthFailOp =
		(VkStencilOp)tuple_get<2>(p_depth_stencil_state.back_op);
	depth_stencil_state_create_info.back.compareOp =
		(VkCompareOp)tuple_get<3>(p_depth_stencil_state.back_op);
	depth_stencil_state_create_info.back.compareMask = tuple_get<4>(p_depth_stencil_state.back_op);
	depth_stencil_state_create_info.back.writeMask = tuple_get<5>(p_depth_stencil_state.back_op);
	depth_stencil_state_create_info.back.reference = tuple_get<6>(p_depth_stencil_state.back_op);

	depth_stencil_state_create_info.minDepthBounds = p_depth_stencil_state.depth_range_min;
	depth_stencil_state_create_info.maxDepthBounds = p_depth_stencil_state.depth_range_max;

	// Blend state.

	VkPipelineColorBlendStateCreateInfo color_blend_state_create_info = {};
	color_blend_state_create_info.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
	color_blend_state_create_info.logicOpEnable = p_blend_state.enable_logic_op;
	color_blend_state_create_info.logicOp = (VkLogicOp)p_blend_state.logic_op;

	VkPipelineColorBlendAttachmentState* vk_attachment_states =
		ALLOCA_ARRAY(VkPipelineColorBlendAttachmentState, p_color_attachments.size());
	{
		for (uint32_t i = 0; i < p_color_attachments.size(); i++) {
			vk_attachment_states[i] = {};
			if (p_color_attachments[i] != RDC::ATTACHMENT_UNUSED) {
				vk_attachment_states[i].blendEnable = p_blend_state.attachments[i].enable_blend;

				vk_attachment_states[i].srcColorBlendFactor =
					(VkBlendFactor)p_blend_state.attachments[i].src_color_blend_factor;
				vk_attachment_states[i].dstColorBlendFactor =
					(VkBlendFactor)p_blend_state.attachments[i].dst_color_blend_factor;
				vk_attachment_states[i].colorBlendOp =
					(VkBlendOp)p_blend_state.attachments[i].color_blend_op;

				vk_attachment_states[i].srcAlphaBlendFactor =
					(VkBlendFactor)p_blend_state.attachments[i].src_alpha_blend_factor;
				vk_attachment_states[i].dstAlphaBlendFactor =
					(VkBlendFactor)p_blend_state.attachments[i].dst_alpha_blend_factor;
				vk_attachment_states[i].alphaBlendOp =
					(VkBlendOp)p_blend_state.attachments[i].alpha_blend_op;

				if (p_blend_state.attachments[i].write_r) {
					vk_attachment_states[i].colorWriteMask = Utils::set_flag(vk_attachment_states[i].colorWriteMask, VK_COLOR_COMPONENT_R_BIT);
				}
				if (p_blend_state.attachments[i].write_g) {
					vk_attachment_states[i].colorWriteMask = Utils::set_flag(vk_attachment_states[i].colorWriteMask, VK_COLOR_COMPONENT_G_BIT);
				}
				if (p_blend_state.attachments[i].write_b) {
					vk_attachment_states[i].colorWriteMask = Utils::set_flag(vk_attachment_states[i].colorWriteMask, VK_COLOR_COMPONENT_B_BIT);
				}
				if (p_blend_state.attachments[i].write_a) {
					vk_attachment_states[i].colorWriteMask = Utils::set_flag(vk_attachment_states[i].colorWriteMask, VK_COLOR_COMPONENT_A_BIT);
				}
			}
		}
	}
	color_blend_state_create_info.attachmentCount = p_color_attachments.size();
	color_blend_state_create_info.pAttachments = vk_attachment_states;

	color_blend_state_create_info.blendConstants[0] = p_blend_state.blend_constant.r;
	color_blend_state_create_info.blendConstants[1] = p_blend_state.blend_constant.g;
	color_blend_state_create_info.blendConstants[2] = p_blend_state.blend_constant.b;
	color_blend_state_create_info.blendConstants[3] = p_blend_state.blend_constant.a;

	// Dynamic state.

	VkPipelineDynamicStateCreateInfo dynamic_state_create_info = {};
	dynamic_state_create_info.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;

	static const uint32_t MAX_DYN_STATE_COUNT = 9;
	VkDynamicState* vk_dynamic_states = ALLOCA_ARRAY(VkDynamicState, MAX_DYN_STATE_COUNT);
	uint32_t vk_dynamic_states_count = 0;

	vk_dynamic_states[vk_dynamic_states_count] =
		VK_DYNAMIC_STATE_VIEWPORT; // Viewport and scissor are always dynamic.
	vk_dynamic_states_count++;
	vk_dynamic_states[vk_dynamic_states_count] = VK_DYNAMIC_STATE_SCISSOR;
	vk_dynamic_states_count++;
	if (Utils::has_flag(p_dynamic_state, RDC::DYNAMIC_STATE_LINE_WIDTH)) {
		vk_dynamic_states[vk_dynamic_states_count] = VK_DYNAMIC_STATE_LINE_WIDTH;
		vk_dynamic_states_count++;
	}
	if (Utils::has_flag(p_dynamic_state, RDC::DYNAMIC_STATE_DEPTH_BIAS)) {
		vk_dynamic_states[vk_dynamic_states_count] = VK_DYNAMIC_STATE_DEPTH_BIAS;
		vk_dynamic_states_count++;
	}
	if (Utils::has_flag(p_dynamic_state, RDC::DYNAMIC_STATE_BLEND_CONSTANTS)) {
		vk_dynamic_states[vk_dynamic_states_count] = VK_DYNAMIC_STATE_BLEND_CONSTANTS;
		vk_dynamic_states_count++;
	}
	if (Utils::has_flag(p_dynamic_state, RDC::DYNAMIC_STATE_DEPTH_BOUNDS)) {
		vk_dynamic_states[vk_dynamic_states_count] = VK_DYNAMIC_STATE_DEPTH_BOUNDS;
		vk_dynamic_states_count++;
	}
	if (Utils::has_flag(p_dynamic_state, RDC::DYNAMIC_STATE_STENCIL_COMPARE_MASK)) {
		vk_dynamic_states[vk_dynamic_states_count] = VK_DYNAMIC_STATE_STENCIL_COMPARE_MASK;
		vk_dynamic_states_count++;
	}
	if (Utils::has_flag(p_dynamic_state, RDC::DYNAMIC_STATE_STENCIL_WRITE_MASK)) {
		vk_dynamic_states[vk_dynamic_states_count] = VK_DYNAMIC_STATE_STENCIL_WRITE_MASK;
		vk_dynamic_states_count++;
	}
	if (Utils::has_flag(p_dynamic_state, RDC::DYNAMIC_STATE_STENCIL_REFERENCE)) {
		vk_dynamic_states[vk_dynamic_states_count] = VK_DYNAMIC_STATE_STENCIL_REFERENCE;
		vk_dynamic_states_count++;
	}
	DEV_ASSERT(vk_dynamic_states_count <= MAX_DYN_STATE_COUNT);

	dynamic_state_create_info.dynamicStateCount = vk_dynamic_states_count;
	dynamic_state_create_info.pDynamicStates = vk_dynamic_states;

	void* graphics_pipeline_nextptr = nullptr;

	if (tuple_get<5>(fsr_capabilities)) {
		// Fragment shading rate.
		// If FSR is used, this defines how the different FSR types are combined.
		// combinerOps[0] decides how we use the output of pipeline and primitive (drawcall) FSR.
		// combinerOps[1] decides how we use the output of combinerOps[0] and our attachment FSR.

		VkPipelineFragmentShadingRateStateCreateInfoKHR* fsr_create_info =
			ALLOCA_SINGLE(VkPipelineFragmentShadingRateStateCreateInfoKHR);
		*fsr_create_info = {};
		fsr_create_info->sType =
			VK_STRUCTURE_TYPE_PIPELINE_FRAGMENT_SHADING_RATE_STATE_CREATE_INFO_KHR;
		fsr_create_info->fragmentSize = {4, 4};
		fsr_create_info->combinerOps[0] =
			VK_FRAGMENT_SHADING_RATE_COMBINER_OP_KEEP_KHR; // We don't use pipeline/primitive FSR so
														   // this really doesn't matter.
		fsr_create_info->combinerOps[1] =
			VK_FRAGMENT_SHADING_RATE_COMBINER_OP_REPLACE_KHR; // Always use the outcome of
															  // attachment FSR if enabled.

		graphics_pipeline_nextptr = fsr_create_info;
	}

	// Finally, pipeline create info.

	const ShaderInfo* shader_info = (const ShaderInfo*)p_shader.id;

	VkGraphicsPipelineCreateInfo pipeline_create_info = {};

	pipeline_create_info.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
	pipeline_create_info.pNext = graphics_pipeline_nextptr;
	pipeline_create_info.stageCount = shader_info->vk_stages_create_info.size();

	ERR_FAIL_COND_V_MSG(pipeline_create_info.stageCount == 0, PipelineID(),
		"Can't create Vulkan pipeline without shader module. Make sure shader modules are "
		"destroyed only after all associated pipelines are created.");
	VkPipelineShaderStageCreateInfo* vk_pipeline_stages =
		ALLOCA_ARRAY(VkPipelineShaderStageCreateInfo, shader_info->vk_stages_create_info.size());

	thread_local std::vector<uint8_t> respv_optimized_data;
	thread_local LocalVector<respv::SpecConstant> respv_spec_constants;
	thread_local LocalVector<VkShaderModule> respv_shader_modules;
	thread_local LocalVector<VkSpecializationMapEntry> specialization_entries;

#if RECORD_PIPELINE_STATISTICS
	thread_local LocalVector<uint64_t> respv_run_time;
	thread_local LocalVector<uint64_t> respv_size;
	uint32_t stage_count = shader_info->vk_stages_create_info.size();
	respv_run_time.clear();
	respv_size.clear();
	respv_run_time.resize_initialized(stage_count);
	respv_size.resize_initialized(stage_count);
#endif

	respv_shader_modules.clear();
	specialization_entries.clear();

	for (uint32_t i = 0; i < shader_info->vk_stages_create_info.size(); i++) {
		vk_pipeline_stages[i] = shader_info->vk_stages_create_info[i];

		if (p_specialization_constants.size()) {
			bool use_pipeline_spec_constants = true;
			if ((i < shader_info->respv_shaders.size()) &&
				!shader_info->respv_shaders[i].empty()) {
#if RECORD_PIPELINE_STATISTICS
				uint64_t respv_start_time = OS::get_ticks_usec();
#endif
				// Attempt to optimize the shader using re-spirv before relying on the driver.
				respv_spec_constants.resize(p_specialization_constants.size());
				for (uint32_t j = 0; j < p_specialization_constants.size(); j++) {
					respv_spec_constants[j].specId = p_specialization_constants[j].constant_id;
					respv_spec_constants[j].values.resize(1);
					respv_spec_constants[j].values[0] = p_specialization_constants[j].int_value;
				}

				respv::Options respv_options;
#if RESPV_DONT_REMOVE_DEAD_CODE
				respv_options.removeDeadCode = false;
#endif
				if (respv::Optimizer::run(shader_info->respv_shaders[i],
						respv_spec_constants.ptr(), respv_spec_constants.size(),
						respv_optimized_data, respv_options)) {
#if RESPV_VERBOSE
					String spec_constants;
					for (uint32_t j = 0; j < p_specialization_constants.size(); j++) {
						spec_constants +=
							vformat("%d: %d", p_specialization_constants[j].constant_id,
								p_specialization_constants[j].int_value);
						if (j < p_specialization_constants.size() - 1) {
							spec_constants += ", ";
						}
					}

					print_line(vformat("re-spirv transformed the shader from %d bytes to %d bytes "
									   "with constants %s (%d).",
						shader_info->respv_shaders[i].inlinedSpirvWords.size() *
							sizeof(uint32_t),
						respv_optimized_data.size(), spec_constants, p_shader.id));
#endif

					// Create the shader module with the optimized output.
					VkShaderModule shader_module = VK_NULL_HANDLE;
					VkShaderModuleCreateInfo shader_module_create_info = {};
					shader_module_create_info.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
					shader_module_create_info.pCode =
						(const uint32_t*)(respv_optimized_data.data());
					shader_module_create_info.codeSize = respv_optimized_data.size();
					VkResult err = vkCreateShaderModule(vk_device, &shader_module_create_info,
						VKC::get_allocation_callbacks(VK_OBJECT_TYPE_SHADER_MODULE),
						&shader_module);
					if (err == VK_SUCCESS) {
						// Replace the module used in the creation info.
						vk_pipeline_stages[i].module = shader_module;
						respv_shader_modules.push_back(shader_module);
						use_pipeline_spec_constants = false;
					}

#if RECORD_PIPELINE_STATISTICS
					respv_run_time[i] = OS::get_ticks_usec() - respv_start_time;
					respv_size[i] = respv_optimized_data.size();
#endif
				}
				else {
#if RESPV_VERBOSE
					print_line("re-spirv failed to optimize the shader.");
#endif
				}
			}

			if (use_pipeline_spec_constants) {
				// Use specialization constants through the driver.
				if (specialization_entries.is_empty()) {
					specialization_entries.resize(p_specialization_constants.size());
					for (uint32_t j = 0; j < p_specialization_constants.size(); j++) {
						specialization_entries[j] = {};
						specialization_entries[j].constantID =
							p_specialization_constants[j].constant_id;
						specialization_entries[j].offset =
							(const char*)&p_specialization_constants[j].int_value -
							(const char*)p_specialization_constants.ptr();
						specialization_entries[j].size = sizeof(uint32_t);
					}
				}

				VkSpecializationInfo* specialization_info = ALLOCA_SINGLE(VkSpecializationInfo);
				*specialization_info = {};
				specialization_info->dataSize =
					p_specialization_constants.size() * sizeof(RDC::PipelineSpecializationConstant);
				specialization_info->pData = p_specialization_constants.ptr();
				specialization_info->mapEntryCount = specialization_entries.size();
				specialization_info->pMapEntries = specialization_entries.ptr();

				vk_pipeline_stages[i].pSpecializationInfo = specialization_info;
			}
		}
	}

	const RenderPassInfo* render_pass = (const RenderPassInfo*)(p_render_pass.id);
	pipeline_create_info.pStages = vk_pipeline_stages;
	pipeline_create_info.pVertexInputState = vertex_input_state_create_info;
	pipeline_create_info.pInputAssemblyState = &input_assembly_create_info;
	pipeline_create_info.pTessellationState = &tessellation_create_info;
	pipeline_create_info.pViewportState = &viewport_state_create_info;
	pipeline_create_info.pRasterizationState = &rasterization_state_create_info;
	pipeline_create_info.pMultisampleState = &multisample_state_create_info;
	pipeline_create_info.pDepthStencilState = &depth_stencil_state_create_info;
	pipeline_create_info.pColorBlendState = &color_blend_state_create_info;
	pipeline_create_info.pDynamicState = &dynamic_state_create_info;
	pipeline_create_info.layout = shader_info->vk_pipeline_layout;
	pipeline_create_info.renderPass = render_pass->first;
	pipeline_create_info.subpass = p_render_subpass;

#if RECORD_PIPELINE_STATISTICS
	uint64_t pipeline_start_time = OS::get_ticks_usec();
#endif

	VkPipeline vk_pipeline = VK_NULL_HANDLE;
	VkResult err =
		vkCreateGraphicsPipelines(vk_device, pipelines_cache_vk_cache, 1, &pipeline_create_info,
			VKC::get_allocation_callbacks(VK_OBJECT_TYPE_PIPELINE), &vk_pipeline);

	// Don't print error for VK_ERROR_UNKNOWN on Adreno 660.
	if (unlikely(err == VK_ERROR_UNKNOWN &&
				 driver_workarounds[1])) {
		return PipelineID();
	}

	ERR_FAIL_COND_V_MSG(err, PipelineID(),
		vformat("Couldn't create Vulkan graphics pipelines (VkResult error %d).", err));

#if RECORD_PIPELINE_STATISTICS
	{
		MutexLock lock(pipeline_statistics_file_access_mutex);
		uint64_t pipeline_creation_time =
			OS::get_ticks_usec() - pipeline_start_time;
		for (uint32_t i = 0; i < shader_info->vk_stages_create_info.size(); i++) {
			PackedStringArray csv_array = {shader_info->shader_name,
				String::num_uint64(hash_murmur3_buffer(shader_info->spirv_code[i].ptr(),
					shader_info->spirv_code[i].size())),
				String::num_uint64(i), String::num_uint64(respv_size[i] > 0),
				String::num_uint64(shader_info->stages_spirv_sizes[i]),
				String::num_uint64(
					respv_size[i] > 0 ? respv_size[i] : shader_info->spirv_code[i].size()),
				String::num_uint64(respv_run_time[i] + pipeline_creation_time)};

			pipeline_statistics_file_access->store_csv_line(csv_array);
		}

		pipeline_statistics_file_access->flush();
	}
#endif

	// Destroy any modules created temporarily by re-spirv.
	for (VkShaderModule vk_module : respv_shader_modules) {
		vkDestroyShaderModule(
			vk_device, vk_module, VKC::get_allocation_callbacks(VK_OBJECT_TYPE_SHADER_MODULE));
	}

	return PipelineID(vk_pipeline);
}

// RDD::AccelerationStructureFlagBits == VkBuildAccelerationStructureFlagBitsKHR.
static_assert(ENUM_MEMBERS_EQUAL(RDC::ACCELERATION_STRUCTURE_ALLOW_UPDATE_BIT,
	VK_BUILD_ACCELERATION_STRUCTURE_ALLOW_UPDATE_BIT_KHR));
static_assert(ENUM_MEMBERS_EQUAL(RDC::ACCELERATION_STRUCTURE_ALLOW_COMPACTION_BIT,
	VK_BUILD_ACCELERATION_STRUCTURE_ALLOW_COMPACTION_BIT_KHR));
static_assert(ENUM_MEMBERS_EQUAL(RDC::ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT,
	VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR));
static_assert(ENUM_MEMBERS_EQUAL(RDC::ACCELERATION_STRUCTURE_PREFER_FAST_BUILD_BIT,
	VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_BUILD_BIT_KHR));
static_assert(ENUM_MEMBERS_EQUAL(RDC::ACCELERATION_STRUCTURE_LOW_MEMORY_BIT,
	VK_BUILD_ACCELERATION_STRUCTURE_LOW_MEMORY_BIT_KHR));

// RDC::AccelerationStructureGeometryBits == VkGeometryFlagsKHR.
static_assert(ENUM_MEMBERS_EQUAL(
	RDC::ACCELERATION_STRUCTURE_GEOMETRY_OPAQUE_BIT, VK_GEOMETRY_OPAQUE_BIT_KHR));
static_assert(
	ENUM_MEMBERS_EQUAL(RDC::ACCELERATION_STRUCTURE_GEOMETRY_NO_DUPLICATE_ANY_HIT_INVOCATION_BIT,
		VK_GEOMETRY_NO_DUPLICATE_ANY_HIT_INVOCATION_BIT_KHR));

RDD::PipelineID RenderingDeviceDriverVulkan::compute_pipeline_create(
	ShaderID p_shader, VectorView<RDC::PipelineSpecializationConstant> p_specialization_constants)
{
	const ShaderInfo* shader_info = (const ShaderInfo*)p_shader.id;

	VkComputePipelineCreateInfo pipeline_create_info = {};
	pipeline_create_info.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
	pipeline_create_info.stage = shader_info->vk_stages_create_info[0];
	pipeline_create_info.layout = shader_info->vk_pipeline_layout;

	if (p_specialization_constants.size()) {
		VkSpecializationMapEntry* specialization_map_entries =
			ALLOCA_ARRAY(VkSpecializationMapEntry, p_specialization_constants.size());
		for (uint32_t i = 0; i < p_specialization_constants.size(); i++) {
			specialization_map_entries[i] = {};
			specialization_map_entries[i].constantID = p_specialization_constants[i].constant_id;
			specialization_map_entries[i].offset =
				(const char*)&p_specialization_constants[i].int_value -
				(const char*)p_specialization_constants.ptr();
			specialization_map_entries[i].size = sizeof(uint32_t);
		}

		VkSpecializationInfo* specialization_info = ALLOCA_SINGLE(VkSpecializationInfo);
		*specialization_info = {};
		specialization_info->dataSize =
			p_specialization_constants.size() * sizeof(RDC::PipelineSpecializationConstant);
		specialization_info->pData = p_specialization_constants.ptr();
		specialization_info->mapEntryCount = p_specialization_constants.size();
		specialization_info->pMapEntries = specialization_map_entries;

		pipeline_create_info.stage.pSpecializationInfo = specialization_info;
	}

	VkPipeline vk_pipeline = VK_NULL_HANDLE;
	VkResult err =
		vkCreateComputePipelines(vk_device, pipelines_cache_vk_cache, 1, &pipeline_create_info,
			VKC::get_allocation_callbacks(VK_OBJECT_TYPE_PIPELINE), &vk_pipeline);
	ERR_FAIL_COND_V_MSG(err, PipelineID(),
		vformat("Couldn't create Vulkan compute pipelines (VkResult error %d).", err));

	return PipelineID(vk_pipeline);
}

// ---------------------------------------------------------------------------
// Command Buffers, Barriers, Queries & Sync
// ---------------------------------------------------------------------------

RDD::FenceID RenderingDeviceDriverVulkan::fence_create()
{
	VkFence vk_fence = VK_NULL_HANDLE;
	VkFenceCreateInfo create_info = {};
	create_info.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
	VkResult err = vkCreateFence(
		vk_device, &create_info, VKC::get_allocation_callbacks(VK_OBJECT_TYPE_FENCE), &vk_fence);
	ERR_FAIL_COND_V_MSG(err != VK_SUCCESS, FenceID(),
		vformat("Couldn't create Vulkan fence (VkResult error %d).", err));

	Fence* fence = memnew(Fence);
	fence->first = vk_fence;
	fence->second = nullptr;
	return FenceID(fence);
}

Error RenderingDeviceDriverVulkan::fence_wait(FenceID p_fence)
{
	Fence* fence = (Fence*)(p_fence.id);
	VkResult fence_status = vkGetFenceStatus(vk_device, fence->first);
	if (fence_status == VK_NOT_READY) {
		VkResult err = vkWaitForFences(vk_device, 1, &fence->first, VK_TRUE, UINT64_MAX);
		ERR_FAIL_COND_V_MSG(err != VK_SUCCESS, FAILED,
			vformat("Couldn't wait for Vulkan fence (VkResult error %d).", err));
	}

	VkResult err = vkResetFences(vk_device, 1, &fence->first);
	ERR_FAIL_COND_V_MSG(err != VK_SUCCESS, FAILED,
		vformat("Couldn't reset Vulkan fence (VkResult error %d).", err));

	if (fence->second != nullptr) {
		// Release all semaphores that the command queue associated to the fence waited on the last
		// time it was submitted.
		LocalVector<Pair<void*, uint32_t>>& pairs =
			fence->second->image_semaphores_for_fences;
		uint32_t i = 0;
		while (i < pairs.size()) {
			if (pairs[i].first == fence) {
				_release_image_semaphore(fence->second, pairs[i].second, true);
				fence->second->free_image_semaphores.push_back(pairs[i].second);
				pairs.remove_at(i);
			}
			else {
				i++;
			}
		}

		fence->second = nullptr;
	}

	return OK;
}

void RenderingDeviceDriverVulkan::fence_free(FenceID p_fence)
{
	Fence* fence = (Fence*)(p_fence.id);
	vkDestroyFence(vk_device, fence->first, VKC::get_allocation_callbacks(VK_OBJECT_TYPE_FENCE));
	memdelete(fence);
}

RDD::SemaphoreID RenderingDeviceDriverVulkan::semaphore_create()
{
	VkSemaphore semaphore = VK_NULL_HANDLE;
	VkSemaphoreCreateInfo create_info = {};
	create_info.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
	VkResult err = vkCreateSemaphore(vk_device, &create_info,
		VKC::get_allocation_callbacks(VK_OBJECT_TYPE_SEMAPHORE), &semaphore);
	ERR_FAIL_COND_V_MSG(err != VK_SUCCESS, SemaphoreID(),
		vformat("Couldn't create Vulkan semaphore (VkResult error %d).", err));

	return SemaphoreID(semaphore);
}

void RenderingDeviceDriverVulkan::semaphore_free(SemaphoreID p_semaphore)
{
	vkDestroySemaphore(vk_device, VkSemaphore(p_semaphore.id),
		VKC::get_allocation_callbacks(VK_OBJECT_TYPE_SEMAPHORE));
}

RDD::CommandPoolID RenderingDeviceDriverVulkan::command_pool_create(
	CommandQueueFamilyID p_cmd_queue_family, CommandBufferType p_cmd_buffer_type)
{
	DEV_ASSERT(p_cmd_queue_family.id != 0);

	uint32_t family_index = p_cmd_queue_family.id - 1;
	VkCommandPoolCreateInfo cmd_pool_info = {};
	cmd_pool_info.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
	cmd_pool_info.queueFamilyIndex = family_index;

	if (!RDC::command_pool_reset_enabled) {
		cmd_pool_info.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
	}

	VkCommandPool vk_command_pool = VK_NULL_HANDLE;
	VkResult res = vkCreateCommandPool(vk_device, &cmd_pool_info,
		VKC::get_allocation_callbacks(VK_OBJECT_TYPE_COMMAND_POOL), &vk_command_pool);
	ERR_FAIL_COND_V_MSG(res, CommandPoolID(),
		vformat("Couldn't create Vulkan command pool (VkResult error %d).", res));

	CommandPool* command_pool = memnew(CommandPool);
	command_pool->first.first = vk_command_pool;
	command_pool->first.second = p_cmd_buffer_type;
	return CommandPoolID(command_pool);
}

bool RenderingDeviceDriverVulkan::command_pool_reset(CommandPoolID p_cmd_pool)
{
	DEV_ASSERT(p_cmd_pool);

	CommandPool* command_pool = (CommandPool*)(p_cmd_pool.id);
	VkResult err = vkResetCommandPool(vk_device, command_pool->first.first, 0);
	ERR_FAIL_COND_V_MSG(
		err, false, vformat("Couldn't reset Vulkan command pool (VkResult error %d).", err));

	return true;
}

void RenderingDeviceDriverVulkan::command_pool_free(CommandPoolID p_cmd_pool)
{
	DEV_ASSERT(p_cmd_pool);

	CommandPool* command_pool = (CommandPool*)(p_cmd_pool.id);
	for (CommandBufferInfo* command_buffer : command_pool->second) {
		VersatileResource::free(resources_allocator, command_buffer);
	}

	vkDestroyCommandPool(vk_device, command_pool->first.first,
		VKC::get_allocation_callbacks(VK_OBJECT_TYPE_COMMAND_POOL));
	memdelete(command_pool);
}

RDD::CommandBufferID RenderingDeviceDriverVulkan::command_buffer_create(CommandPoolID p_cmd_pool)
{
	DEV_ASSERT(p_cmd_pool);

	CommandPool* command_pool = (CommandPool*)(p_cmd_pool.id);
	VkCommandBufferAllocateInfo cmd_buf_info = {};
	cmd_buf_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
	cmd_buf_info.commandPool = command_pool->first.first;
	cmd_buf_info.commandBufferCount = 1;

	if (command_pool->first.second == COMMAND_BUFFER_TYPE_SECONDARY) {
		cmd_buf_info.level = VK_COMMAND_BUFFER_LEVEL_SECONDARY;
	}
	else {
		cmd_buf_info.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
	}

	VkCommandBuffer vk_command_buffer = VK_NULL_HANDLE;
	VkResult err = vkAllocateCommandBuffers(vk_device, &cmd_buf_info, &vk_command_buffer);
	ERR_FAIL_COND_V_MSG(err, CommandBufferID(),
		vformat("Couldn't allocate Vulkan command buffer (VkResult error %d).", err));

	CommandBufferInfo* command_buffer =
		VersatileResource::allocate<CommandBufferInfo>(resources_allocator);
	command_buffer->first = vk_command_buffer;
	command_pool->second.push_back(command_buffer);
	return CommandBufferID(command_buffer);
}

bool RenderingDeviceDriverVulkan::command_buffer_begin(CommandBufferID p_cmd_buffer)
{
	CommandBufferInfo* command_buffer = (CommandBufferInfo*)(p_cmd_buffer.id);

	VkCommandBufferBeginInfo cmd_buf_begin_info = {};
	cmd_buf_begin_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
	cmd_buf_begin_info.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;

	VkResult err = vkBeginCommandBuffer(command_buffer->first, &cmd_buf_begin_info);
	ERR_FAIL_COND_V_MSG(
		err, false, vformat("Couldn't begin Vulkan command buffer (VkResult error %d).", err));

	return true;
}

bool RenderingDeviceDriverVulkan::command_buffer_begin_secondary(CommandBufferID p_cmd_buffer,
	RenderPassID p_render_pass, uint32_t p_subpass, FramebufferID p_framebuffer)
{
	Framebuffer* framebuffer = (Framebuffer*)(p_framebuffer.id);
	RenderPassInfo* render_pass = (RenderPassInfo*)(p_render_pass.id);
	CommandBufferInfo* command_buffer = (CommandBufferInfo*)(p_cmd_buffer.id);

	VkCommandBufferInheritanceInfo inheritance_info = {};
	inheritance_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_INHERITANCE_INFO;
	inheritance_info.renderPass = render_pass->first;
	inheritance_info.subpass = p_subpass;
	inheritance_info.framebuffer = framebuffer->first.first;

	VkCommandBufferBeginInfo cmd_buf_begin_info = {};
	cmd_buf_begin_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
	cmd_buf_begin_info.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT |
							   VK_COMMAND_BUFFER_USAGE_RENDER_PASS_CONTINUE_BIT;
	cmd_buf_begin_info.pInheritanceInfo = &inheritance_info;

	VkResult err = vkBeginCommandBuffer(command_buffer->first, &cmd_buf_begin_info);
	ERR_FAIL_COND_V_MSG(
		err, false, vformat("Couldn't begin Vulkan command buffer (VkResult error %d).", err));

	return true;
}

void RenderingDeviceDriverVulkan::command_buffer_end(CommandBufferID p_cmd_buffer)
{
	CommandBufferInfo* command_buffer = (CommandBufferInfo*)(p_cmd_buffer.id);
	vkEndCommandBuffer(command_buffer->first);
}

void RenderingDeviceDriverVulkan::command_buffer_execute_secondary(
	CommandBufferID p_cmd_buffer, VectorView<CommandBufferID> p_secondary_cmd_buffers)
{
	thread_local LocalVector<VkCommandBuffer> secondary_command_buffers;
	CommandBufferInfo* command_buffer = (CommandBufferInfo*)(p_cmd_buffer.id);
	secondary_command_buffers.resize(p_secondary_cmd_buffers.size());
	for (uint32_t i = 0; i < p_secondary_cmd_buffers.size(); i++) {
		CommandBufferInfo* secondary_command_buffer =
			(CommandBufferInfo*)(p_secondary_cmd_buffers[i].id);
		secondary_command_buffers[i] = secondary_command_buffer->first;
	}

	vkCmdExecuteCommands(command_buffer->first, p_secondary_cmd_buffers.size(),
		secondary_command_buffers.ptr());
}

// RDD::PipelineStageBits == VkPipelineStageFlagBits.
static_assert(
	ENUM_MEMBERS_EQUAL(RDD::PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT));
static_assert(
	ENUM_MEMBERS_EQUAL(RDD::PIPELINE_STAGE_DRAW_INDIRECT_BIT, VK_PIPELINE_STAGE_DRAW_INDIRECT_BIT));
static_assert(
	ENUM_MEMBERS_EQUAL(RDD::PIPELINE_STAGE_VERTEX_INPUT_BIT, VK_PIPELINE_STAGE_VERTEX_INPUT_BIT));
static_assert(
	ENUM_MEMBERS_EQUAL(RDD::PIPELINE_STAGE_VERTEX_SHADER_BIT, VK_PIPELINE_STAGE_VERTEX_SHADER_BIT));
static_assert(ENUM_MEMBERS_EQUAL(RDD::PIPELINE_STAGE_TESSELLATION_CONTROL_SHADER_BIT,
	VK_PIPELINE_STAGE_TESSELLATION_CONTROL_SHADER_BIT));
static_assert(ENUM_MEMBERS_EQUAL(RDD::PIPELINE_STAGE_TESSELLATION_EVALUATION_SHADER_BIT,
	VK_PIPELINE_STAGE_TESSELLATION_EVALUATION_SHADER_BIT));
static_assert(ENUM_MEMBERS_EQUAL(
	RDD::PIPELINE_STAGE_GEOMETRY_SHADER_BIT, VK_PIPELINE_STAGE_GEOMETRY_SHADER_BIT));
static_assert(ENUM_MEMBERS_EQUAL(
	RDD::PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT));
static_assert(ENUM_MEMBERS_EQUAL(
	RDD::PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT, VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT));
static_assert(ENUM_MEMBERS_EQUAL(
	RDD::PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT, VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT));
static_assert(ENUM_MEMBERS_EQUAL(RDD::PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
	VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT));
static_assert(ENUM_MEMBERS_EQUAL(
	RDD::PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT));
static_assert(ENUM_MEMBERS_EQUAL(
	RDD::PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT));
static_assert(
	ENUM_MEMBERS_EQUAL(RDD::PIPELINE_STAGE_ALL_GRAPHICS_BIT, VK_PIPELINE_STAGE_ALL_GRAPHICS_BIT));
static_assert(
	ENUM_MEMBERS_EQUAL(RDD::PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT));
static_assert(ENUM_MEMBERS_EQUAL(RDD::PIPELINE_STAGE_FRAGMENT_SHADING_RATE_ATTACHMENT_BIT,
	VK_PIPELINE_STAGE_FRAGMENT_SHADING_RATE_ATTACHMENT_BIT_KHR));
static_assert(ENUM_MEMBERS_EQUAL(RDD::PIPELINE_STAGE_FRAGMENT_DENSITY_PROCESS_BIT,
	VK_PIPELINE_STAGE_FRAGMENT_DENSITY_PROCESS_BIT_EXT));
static_assert(ENUM_MEMBERS_EQUAL(
	RDD::PIPELINE_STAGE_RAY_TRACING_SHADER_BIT, VK_PIPELINE_STAGE_RAY_TRACING_SHADER_BIT_KHR));
static_assert(ENUM_MEMBERS_EQUAL(RDD::PIPELINE_STAGE_ACCELERATION_STRUCTURE_BUILD_BIT,
	VK_PIPELINE_STAGE_ACCELERATION_STRUCTURE_BUILD_BIT_KHR));

// RDD::BarrierAccessBits == VkAccessFlagBits.
static_assert(ENUM_MEMBERS_EQUAL(
	RDD::BARRIER_ACCESS_INDIRECT_COMMAND_READ_BIT, VK_ACCESS_INDIRECT_COMMAND_READ_BIT));
static_assert(ENUM_MEMBERS_EQUAL(RDD::BARRIER_ACCESS_INDEX_READ_BIT, VK_ACCESS_INDEX_READ_BIT));
static_assert(ENUM_MEMBERS_EQUAL(
	RDD::BARRIER_ACCESS_VERTEX_ATTRIBUTE_READ_BIT, VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT));
static_assert(ENUM_MEMBERS_EQUAL(RDD::BARRIER_ACCESS_UNIFORM_READ_BIT, VK_ACCESS_UNIFORM_READ_BIT));
static_assert(ENUM_MEMBERS_EQUAL(
	RDD::BARRIER_ACCESS_INPUT_ATTACHMENT_READ_BIT, VK_ACCESS_INPUT_ATTACHMENT_READ_BIT));
static_assert(ENUM_MEMBERS_EQUAL(RDD::BARRIER_ACCESS_SHADER_READ_BIT, VK_ACCESS_SHADER_READ_BIT));
static_assert(ENUM_MEMBERS_EQUAL(RDD::BARRIER_ACCESS_SHADER_WRITE_BIT, VK_ACCESS_SHADER_WRITE_BIT));
static_assert(ENUM_MEMBERS_EQUAL(
	RDD::BARRIER_ACCESS_COLOR_ATTACHMENT_READ_BIT, VK_ACCESS_COLOR_ATTACHMENT_READ_BIT));
static_assert(ENUM_MEMBERS_EQUAL(
	RDD::BARRIER_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT));
static_assert(ENUM_MEMBERS_EQUAL(RDD::BARRIER_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT,
	VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT));
static_assert(ENUM_MEMBERS_EQUAL(RDD::BARRIER_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
	VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT));
static_assert(ENUM_MEMBERS_EQUAL(RDD::BARRIER_ACCESS_HOST_READ_BIT, VK_ACCESS_HOST_READ_BIT));
static_assert(ENUM_MEMBERS_EQUAL(RDD::BARRIER_ACCESS_HOST_WRITE_BIT, VK_ACCESS_HOST_WRITE_BIT));
static_assert(ENUM_MEMBERS_EQUAL(RDD::BARRIER_ACCESS_MEMORY_READ_BIT, VK_ACCESS_MEMORY_READ_BIT));
static_assert(ENUM_MEMBERS_EQUAL(RDD::BARRIER_ACCESS_MEMORY_WRITE_BIT, VK_ACCESS_MEMORY_WRITE_BIT));
static_assert(ENUM_MEMBERS_EQUAL(RDD::BARRIER_ACCESS_FRAGMENT_SHADING_RATE_ATTACHMENT_READ_BIT,
	VK_ACCESS_FRAGMENT_SHADING_RATE_ATTACHMENT_READ_BIT_KHR));
static_assert(ENUM_MEMBERS_EQUAL(RDD::BARRIER_ACCESS_FRAGMENT_DENSITY_MAP_ATTACHMENT_READ_BIT,
	VK_ACCESS_FRAGMENT_DENSITY_MAP_READ_BIT_EXT));
static_assert(ENUM_MEMBERS_EQUAL(RDD::BARRIER_ACCESS_ACCELERATION_STRUCTURE_READ_BIT,
	VK_ACCESS_ACCELERATION_STRUCTURE_READ_BIT_KHR));
static_assert(ENUM_MEMBERS_EQUAL(RDD::BARRIER_ACCESS_ACCELERATION_STRUCTURE_WRITE_BIT,
	VK_ACCESS_ACCELERATION_STRUCTURE_WRITE_BIT_KHR));

static VkPipelineStageFlags _remove_pipeline_stage_shader_bits(VkPipelineStageFlags p_flags)
{
	p_flags &=
		~(VK_PIPELINE_STAGE_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_TESSELLATION_CONTROL_SHADER_BIT |
			VK_PIPELINE_STAGE_TESSELLATION_EVALUATION_SHADER_BIT |
			VK_PIPELINE_STAGE_GEOMETRY_SHADER_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT |
			VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);
	return p_flags;
}

void RenderingDeviceDriverVulkan::command_pipeline_barrier(CommandBufferID p_cmd_buffer,
	uint32_t p_dst_stages,
	VectorView<MemoryAccessBarrier> p_memory_barriers, VectorView<BufferBarrier> p_buffer_barriers,
	VectorView<TextureBarrier> p_texture_barriers)
{
	VkMemoryBarrier* vk_memory_barriers = ALLOCA_ARRAY(VkMemoryBarrier, p_memory_barriers.size());
	for (uint32_t i = 0; i < p_memory_barriers.size(); i++) {
		vk_memory_barriers[i] = {};
		vk_memory_barriers[i].sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
		vk_memory_barriers[i].srcAccessMask =
			_rd_to_vk_access_flags(p_memory_barriers[i].first) &
			~VK_ACCESS_ACCELERATION_STRUCTURE_READ_BIT_KHR;
		vk_memory_barriers[i].dstAccessMask =
			_rd_to_vk_access_flags(p_memory_barriers[i].second) &
			~VK_ACCESS_ACCELERATION_STRUCTURE_READ_BIT_KHR;
	}

	VkBufferMemoryBarrier* vk_buffer_barriers =
		ALLOCA_ARRAY(VkBufferMemoryBarrier, p_buffer_barriers.size());
	for (uint32_t i = 0; i < p_buffer_barriers.size(); i++) {
		vk_buffer_barriers[i] = {};
		vk_buffer_barriers[i].sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER;
		vk_buffer_barriers[i].srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
		vk_buffer_barriers[i].dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
		vk_buffer_barriers[i].srcAccessMask =
			_rd_to_vk_access_flags(p_buffer_barriers[i].src_access) &
			~VK_ACCESS_ACCELERATION_STRUCTURE_READ_BIT_KHR;
		vk_buffer_barriers[i].dstAccessMask =
			_rd_to_vk_access_flags(p_buffer_barriers[i].dst_access) &
			~VK_ACCESS_ACCELERATION_STRUCTURE_READ_BIT_KHR;
		vk_buffer_barriers[i].buffer =
			((const BufferInfo*)p_buffer_barriers[i].buffer.id)->vk_buffer;
		vk_buffer_barriers[i].offset = p_buffer_barriers[i].offset;
		vk_buffer_barriers[i].size = p_buffer_barriers[i].size;
	}

	VkImageMemoryBarrier* vk_image_barriers =
		ALLOCA_ARRAY(VkImageMemoryBarrier, p_texture_barriers.size());
	for (uint32_t i = 0; i < p_texture_barriers.size(); i++) {
		const TextureInfo* tex_info = (const TextureInfo*)p_texture_barriers[i].texture.id;
		vk_image_barriers[i] = {};
		vk_image_barriers[i].sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
		vk_image_barriers[i].srcAccessMask =
			_rd_to_vk_access_flags(p_texture_barriers[i].src_access);
		vk_image_barriers[i].dstAccessMask =
			_rd_to_vk_access_flags(p_texture_barriers[i].dst_access);
		vk_image_barriers[i].oldLayout = RD_TO_VK_LAYOUT[p_texture_barriers[i].prev_layout];
		vk_image_barriers[i].newLayout = RD_TO_VK_LAYOUT[p_texture_barriers[i].next_layout];
		vk_image_barriers[i].srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
		vk_image_barriers[i].dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
		vk_image_barriers[i].image = tex_info->vk_view_create_info.image;
		vk_image_barriers[i].subresourceRange.aspectMask =
			(VkImageAspectFlags)p_texture_barriers[i].subresources.aspect;
		vk_image_barriers[i].subresourceRange.baseMipLevel =
			p_texture_barriers[i].subresources.base_mipmap;
		vk_image_barriers[i].subresourceRange.levelCount =
			p_texture_barriers[i].subresources.mipmap_count;
		vk_image_barriers[i].subresourceRange.baseArrayLayer =
			p_texture_barriers[i].subresources.base_layer;
		vk_image_barriers[i].subresourceRange.layerCount =
			p_texture_barriers[i].subresources.layer_count;
	}

	VkPipelineStageFlags src_stage_flags = _rd_to_vk_pipeline_stages(p_dst_stages);
	VkPipelineStageFlags dst_stage_flags = _rd_to_vk_pipeline_stages(p_dst_stages);

#if PRINT_NATIVE_COMMANDS
	print_line(
		vformat("vkCmdPipelineBarrier MEMORY %d BUFFER %d TEXTURE %d",
			p_memory_barriers.size(), p_buffer_barriers.size(), p_texture_barriers.size()));
	for (uint32_t i = 0; i < p_memory_barriers.size(); i++) {
		print_line(vformat("  VkMemoryBarrier #%d src 0x%uX dst 0x%uX", i,
			vk_memory_barriers[i].srcAccessMask, vk_memory_barriers[i].dstAccessMask));
	}

	for (uint32_t i = 0; i < p_buffer_barriers.size(); i++) {
		print_line(vformat("  VkBufferMemoryBarrier #%d src 0x%uX dst 0x%uX buffer 0x%ux", i,
			vk_buffer_barriers[i].srcAccessMask, vk_buffer_barriers[i].dstAccessMask,
			uint64_t(vk_buffer_barriers[i].buffer)));
	}

	for (uint32_t i = 0; i < p_texture_barriers.size(); i++) {
		print_line(vformat("  VkImageMemoryBarrier #%d src 0x%uX dst 0x%uX image 0x%ux old %d new "
						   "%d (%d %d %d %d)",
			i, vk_image_barriers[i].srcAccessMask, vk_image_barriers[i].dstAccessMask,
			uint64_t(vk_image_barriers[i].image), vk_image_barriers[i].oldLayout,
			vk_image_barriers[i].newLayout, vk_image_barriers[i].subresourceRange.baseMipLevel,
			vk_image_barriers[i].subresourceRange.levelCount,
			vk_image_barriers[i].subresourceRange.baseArrayLayer,
			vk_image_barriers[i].subresourceRange.layerCount));
	}

#endif

	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	vkCmdPipelineBarrier(command_buffer->first, src_stage_flags, dst_stage_flags, 0,
		p_memory_barriers.size(), vk_memory_barriers, p_buffer_barriers.size(), vk_buffer_barriers,
		p_texture_barriers.size(), vk_image_barriers);

}

void RenderingDeviceDriverVulkan::command_uniform_set_prepare_for_use(CommandBufferID p_cmd_buffer,
	UniformSetID p_uniform_set, ShaderID p_shader, uint32_t p_set_index)
{
}

static_assert(ARRAYS_COMPATIBLE_FIELDWISE(RDD::BufferCopyRegion, VkBufferCopy));

static void _texture_subresource_range_to_vk(
	const RDD::TextureSubresourceRange& p_subresources, VkImageSubresourceRange* r_vk_subreources)
{
	*r_vk_subreources = {};
	r_vk_subreources->aspectMask = (VkImageAspectFlags)p_subresources.aspect;
	r_vk_subreources->baseMipLevel = p_subresources.base_mipmap;
	r_vk_subreources->levelCount = p_subresources.mipmap_count;
	r_vk_subreources->baseArrayLayer = p_subresources.base_layer;
	r_vk_subreources->layerCount = p_subresources.layer_count;
}

static void _texture_subresource_layers_to_vk(
	const RDD::TextureSubresourceLayers& p_subresources, VkImageSubresourceLayers* r_vk_subreources)
{
	*r_vk_subreources = {};
	r_vk_subreources->aspectMask = (VkImageAspectFlags)p_subresources[0];
	r_vk_subreources->mipLevel = p_subresources[1];
	r_vk_subreources->baseArrayLayer = p_subresources[2];
	r_vk_subreources->layerCount = p_subresources[3];
}

static void _buffer_texture_copy_region_to_vk(const RDD::BufferTextureCopyRegion& p_copy_region,
	uint32_t p_buffer_row_length, VkBufferImageCopy* r_vk_copy_region)
{
	*r_vk_copy_region = {};
	r_vk_copy_region->bufferOffset = p_copy_region.buffer_offset;
	r_vk_copy_region->bufferRowLength = p_buffer_row_length;
	r_vk_copy_region->imageSubresource.aspectMask =
		(VkImageAspectFlags)(1 << p_copy_region.texture_subresource.first);
	r_vk_copy_region->imageSubresource.mipLevel = p_copy_region.texture_subresource.second.second;
	r_vk_copy_region->imageSubresource.baseArrayLayer = p_copy_region.texture_subresource.second.first;
	r_vk_copy_region->imageSubresource.layerCount = 1;
	r_vk_copy_region->imageOffset.x = p_copy_region.texture_offset.x;
	r_vk_copy_region->imageOffset.y = p_copy_region.texture_offset.y;
	r_vk_copy_region->imageOffset.z = p_copy_region.texture_offset.z;
	r_vk_copy_region->imageExtent.width = p_copy_region.texture_region_size.x;
	r_vk_copy_region->imageExtent.height = p_copy_region.texture_region_size.y;
	r_vk_copy_region->imageExtent.depth = p_copy_region.texture_region_size.z;
}

static void _texture_copy_region_to_vk(
	const RDD::TextureCopyRegion& p_copy_region, VkImageCopy* r_vk_copy_region)
{
	*r_vk_copy_region = {};
	_texture_subresource_layers_to_vk(
		p_copy_region.src_subresources, &r_vk_copy_region->srcSubresource);
	r_vk_copy_region->srcOffset.x = p_copy_region.src_offset.x;
	r_vk_copy_region->srcOffset.y = p_copy_region.src_offset.y;
	r_vk_copy_region->srcOffset.z = p_copy_region.src_offset.z;
	_texture_subresource_layers_to_vk(
		p_copy_region.dst_subresources, &r_vk_copy_region->dstSubresource);
	r_vk_copy_region->dstOffset.x = p_copy_region.dst_offset.x;
	r_vk_copy_region->dstOffset.y = p_copy_region.dst_offset.y;
	r_vk_copy_region->dstOffset.z = p_copy_region.dst_offset.z;
	r_vk_copy_region->extent.width = p_copy_region.size.x;
	r_vk_copy_region->extent.height = p_copy_region.size.y;
	r_vk_copy_region->extent.depth = p_copy_region.size.z;
}

void RenderingDeviceDriverVulkan::command_clear_buffer(
	CommandBufferID p_cmd_buffer, BufferID p_buffer, uint64_t p_offset, uint64_t p_size)
{
	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	const BufferInfo* buf_info = (const BufferInfo*)p_buffer.id;
	vkCmdFillBuffer(command_buffer->first, buf_info->vk_buffer, p_offset, p_size, 0);
}

void RenderingDeviceDriverVulkan::command_copy_buffer(CommandBufferID p_cmd_buffer,
	BufferID p_src_buffer, BufferID p_dst_buffer, VectorView<BufferCopyRegion> p_regions)
{
	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	const BufferInfo* src_buf_info = (const BufferInfo*)p_src_buffer.id;
	const BufferInfo* dst_buf_info = (const BufferInfo*)p_dst_buffer.id;
	vkCmdCopyBuffer(command_buffer->first, src_buf_info->vk_buffer,
		dst_buf_info->vk_buffer, p_regions.size(), (const VkBufferCopy*)p_regions.ptr());
}

void RenderingDeviceDriverVulkan::command_copy_texture(CommandBufferID p_cmd_buffer,
	TextureID p_src_texture, TextureLayout p_src_texture_layout, TextureID p_dst_texture,
	TextureLayout p_dst_texture_layout, VectorView<TextureCopyRegion> p_regions)
{
	VkImageCopy* vk_copy_regions = ALLOCA_ARRAY(VkImageCopy, p_regions.size());
	for (uint32_t i = 0; i < p_regions.size(); i++) {
		_texture_copy_region_to_vk(p_regions[i], &vk_copy_regions[i]);
	}

	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	const TextureInfo* src_tex_info = (const TextureInfo*)p_src_texture.id;
	const TextureInfo* dst_tex_info = (const TextureInfo*)p_dst_texture.id;

#ifdef DEBUG_ENABLED
	if (src_tex_info->transient) {
		ERR_PRINT(
			"TEXTURE_USAGE_TRANSIENT_BIT p_src_texture must not be used in command_copy_texture.");
	}
	if (dst_tex_info->transient) {
		ERR_PRINT(
			"TEXTURE_USAGE_TRANSIENT_BIT p_dst_texture must not be used in command_copy_texture.");
	}
#endif

	vkCmdCopyImage(command_buffer->first, src_tex_info->vk_view_create_info.image,
		RD_TO_VK_LAYOUT[p_src_texture_layout], dst_tex_info->vk_view_create_info.image,
		RD_TO_VK_LAYOUT[p_dst_texture_layout], p_regions.size(), vk_copy_regions);
}

void RenderingDeviceDriverVulkan::command_resolve_texture(CommandBufferID p_cmd_buffer,
	TextureID p_src_texture, TextureLayout p_src_texture_layout, uint32_t p_src_layer,
	uint32_t p_src_mipmap, TextureID p_dst_texture, TextureLayout p_dst_texture_layout,
	uint32_t p_dst_layer, uint32_t p_dst_mipmap)
{
	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	const TextureInfo* src_tex_info = (const TextureInfo*)p_src_texture.id;
	const TextureInfo* dst_tex_info = (const TextureInfo*)p_dst_texture.id;

	VkImageResolve vk_resolve = {};
	vk_resolve.srcSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
	vk_resolve.srcSubresource.mipLevel = p_src_mipmap;
	vk_resolve.srcSubresource.baseArrayLayer = p_src_layer;
	vk_resolve.srcSubresource.layerCount = 1;
	vk_resolve.dstSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
	vk_resolve.dstSubresource.mipLevel = p_dst_mipmap;
	vk_resolve.dstSubresource.baseArrayLayer = p_dst_layer;
	vk_resolve.dstSubresource.layerCount = 1;
	vk_resolve.extent.width = MAX(1u, src_tex_info->vk_create_info.extent.width >> p_src_mipmap);
	vk_resolve.extent.height = MAX(1u, src_tex_info->vk_create_info.extent.height >> p_src_mipmap);
	vk_resolve.extent.depth = MAX(1u, src_tex_info->vk_create_info.extent.depth >> p_src_mipmap);

#ifdef DEBUG_ENABLED
	if (src_tex_info->transient) {
		ERR_PRINT("TEXTURE_USAGE_TRANSIENT_BIT p_src_texture must not be used in "
				  "command_resolve_texture. Use a resolve store action pass instead.");
	}
	if (dst_tex_info->transient) {
		ERR_PRINT("TEXTURE_USAGE_TRANSIENT_BIT p_dst_texture must not be used in "
				  "command_resolve_texture.");
	}
#endif

	vkCmdResolveImage(command_buffer->first, src_tex_info->vk_view_create_info.image,
		RD_TO_VK_LAYOUT[p_src_texture_layout], dst_tex_info->vk_view_create_info.image,
		RD_TO_VK_LAYOUT[p_dst_texture_layout], 1, &vk_resolve);
}

void RenderingDeviceDriverVulkan::command_clear_color_texture(CommandBufferID p_cmd_buffer,
	TextureID p_texture, TextureLayout p_texture_layout, const Color& p_color,
	const TextureSubresourceRange& p_subresources)
{
	VkClearColorValue vk_color = {};
	memcpy(&vk_color.float32, p_color.as_float4_buffer(), sizeof(VkClearColorValue::float32));

	VkImageSubresourceRange vk_subresources = {};
	_texture_subresource_range_to_vk(p_subresources, &vk_subresources);

	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	const TextureInfo* tex_info = (const TextureInfo*)p_texture.id;
#ifdef DEBUG_ENABLED
	if (tex_info->transient) {
		ERR_PRINT("TEXTURE_USAGE_TRANSIENT_BIT p_texture must not be used in "
				  "command_clear_color_texture. Use a clear store action pass instead.");
	}
#endif
	vkCmdClearColorImage(command_buffer->first, tex_info->vk_view_create_info.image,
		RD_TO_VK_LAYOUT[p_texture_layout], &vk_color, 1, &vk_subresources);
}

void RenderingDeviceDriverVulkan::command_clear_depth_stencil_texture(CommandBufferID p_cmd_buffer,
	TextureID p_texture, TextureLayout p_texture_layout, float p_depth, uint8_t p_stencil,
	const TextureSubresourceRange& p_subresources)
{
	VkClearDepthStencilValue vk_depth_stencil = {};
	vk_depth_stencil.depth = p_depth;
	vk_depth_stencil.stencil = p_stencil;

	VkImageSubresourceRange vk_subresources = {};
	_texture_subresource_range_to_vk(p_subresources, &vk_subresources);

	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	const TextureInfo* tex_info = (const TextureInfo*)p_texture.id;
#ifdef DEBUG_ENABLED
	if (tex_info->transient) {
		ERR_PRINT("TEXTURE_USAGE_TRANSIENT_BIT p_texture must not be used in "
				  "command_clear_depth_stencil_texture. Use a clear store action pass instead.");
	}
#endif
	vkCmdClearDepthStencilImage(command_buffer->first,
		tex_info->vk_view_create_info.image, RD_TO_VK_LAYOUT[p_texture_layout], &vk_depth_stencil,
		1, &vk_subresources);
}

void RenderingDeviceDriverVulkan::command_copy_buffer_to_texture(CommandBufferID p_cmd_buffer,
	BufferID p_src_buffer, TextureID p_dst_texture, TextureLayout p_dst_texture_layout,
	VectorView<BufferTextureCopyRegion> p_regions)
{
	const TextureInfo* tex_info = (const TextureInfo*)p_dst_texture.id;

	if (tex_info->is_subsampled) {
		// Subsampled images can't be copied into, only used as attachments to a framebuffer.
		return;
	}

	uint32_t pixel_size = RDC::get_image_format_pixel_size(tex_info->rd_format);
	uint32_t block_size = RDC::get_compressed_image_format_block_byte_size(tex_info->rd_format);
	uint32_t block_w, block_h;
	RDC::get_compressed_image_format_block_dimensions(tex_info->rd_format, block_w, block_h);

	VkBufferImageCopy* vk_copy_regions = ALLOCA_ARRAY(VkBufferImageCopy, p_regions.size());
	for (uint32_t i = 0; i < p_regions.size(); i++) {
		_buffer_texture_copy_region_to_vk(p_regions[i],
			p_regions[i].row_pitch * block_w / (pixel_size * block_size), &vk_copy_regions[i]);
	}

	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	const BufferInfo* buf_info = (const BufferInfo*)p_src_buffer.id;
#ifdef DEBUG_ENABLED
	if (tex_info->transient) {
		ERR_PRINT("TEXTURE_USAGE_TRANSIENT_BIT p_dst_texture must not be used in "
				  "command_copy_buffer_to_texture.");
	}
#endif
	vkCmdCopyBufferToImage(command_buffer->first, buf_info->vk_buffer,
		tex_info->vk_view_create_info.image, RD_TO_VK_LAYOUT[p_dst_texture_layout],
		p_regions.size(), vk_copy_regions);
}

void RenderingDeviceDriverVulkan::command_copy_texture_to_buffer(CommandBufferID p_cmd_buffer,
	TextureID p_src_texture, TextureLayout p_src_texture_layout, BufferID p_dst_buffer,
	VectorView<BufferTextureCopyRegion> p_regions)
{
	const TextureInfo* tex_info = (const TextureInfo*)p_src_texture.id;

	uint32_t pixel_size = RDC::get_image_format_pixel_size(tex_info->rd_format);
	uint32_t block_size = RDC::get_compressed_image_format_block_byte_size(tex_info->rd_format);
	uint32_t block_w, block_h;
	RDC::get_compressed_image_format_block_dimensions(tex_info->rd_format, block_w, block_h);

	VkBufferImageCopy* vk_copy_regions = ALLOCA_ARRAY(VkBufferImageCopy, p_regions.size());
	for (uint32_t i = 0; i < p_regions.size(); i++) {
		_buffer_texture_copy_region_to_vk(p_regions[i],
			p_regions[i].row_pitch * block_w / (pixel_size * block_size), &vk_copy_regions[i]);
	}

	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	const BufferInfo* buf_info = (const BufferInfo*)p_dst_buffer.id;
#ifdef DEBUG_ENABLED
	if (tex_info->transient) {
		ERR_PRINT("TEXTURE_USAGE_TRANSIENT_BIT p_src_texture must not be used in "
				  "command_copy_texture_to_buffer.");
	}
#endif
	vkCmdCopyImageToBuffer(command_buffer->first, tex_info->vk_view_create_info.image,
		RD_TO_VK_LAYOUT[p_src_texture_layout], buf_info->vk_buffer, p_regions.size(),
		vk_copy_regions);
}

void RenderingDeviceDriverVulkan::command_bind_push_constants(CommandBufferID p_cmd_buffer,
	ShaderID p_shader, uint32_t p_dst_first_index, VectorView<uint32_t> p_data)
{
	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	const ShaderInfo* shader_info = (const ShaderInfo*)p_shader.id;
	vkCmdPushConstants(command_buffer->first, shader_info->vk_pipeline_layout,
		shader_info->vk_push_constant_stages, p_dst_first_index * sizeof(uint32_t),
		p_data.size() * sizeof(uint32_t), p_data.ptr());
}

void RenderingDeviceDriverVulkan::command_begin_render_pass(CommandBufferID p_cmd_buffer,
	RenderPassID p_render_pass, FramebufferID p_framebuffer, CommandBufferType p_cmd_buffer_type,
	const Rect2i& p_rect, VectorView<RenderPassClearValue> p_clear_values)
{
	CommandBufferInfo* command_buffer = (CommandBufferInfo*)(p_cmd_buffer.id);
	RenderPassInfo* render_pass = (RenderPassInfo*)(p_render_pass.id);
	Framebuffer* framebuffer = (Framebuffer*)(p_framebuffer.id);

	ERR_FAIL_NULL(command_buffer);
	ERR_FAIL_COND(command_buffer->first == VK_NULL_HANDLE);
	ERR_FAIL_NULL(render_pass);
	ERR_FAIL_COND(render_pass->first == VK_NULL_HANDLE);
	ERR_FAIL_NULL(framebuffer);
	ERR_FAIL_COND(framebuffer->first.first == VK_NULL_HANDLE);

	if (p_rect.size.x <= 0 || p_rect.size.y <= 0) {
		return;
	}

	if (framebuffer->second.second.second) {
		if (framebuffer->second.first != VK_NULL_HANDLE) {
			VkImageMemoryBarrier image_barrier = {};
			image_barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
			image_barrier.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
			image_barrier.newLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
			image_barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
			image_barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
			image_barrier.image = framebuffer->second.first;
			image_barrier.subresourceRange = framebuffer->second.second.first;
			if (image_barrier.subresourceRange.aspectMask == 0) {
				image_barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
				image_barrier.subresourceRange.levelCount = 1;
				image_barrier.subresourceRange.layerCount = 1;
			}
			vkCmdPipelineBarrier(command_buffer->first,
				VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
				VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, 0, 0, nullptr, 0, nullptr, 1,
				&image_barrier);
		}
		framebuffer->second.second.second = false;
	}

	VkRenderPassBeginInfo render_pass_begin = {};
	render_pass_begin.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
	render_pass_begin.renderPass = render_pass->first;
	render_pass_begin.framebuffer = framebuffer->first.first;

	render_pass_begin.renderArea.offset.x = p_rect.position.x;
	render_pass_begin.renderArea.offset.y = p_rect.position.y;
	render_pass_begin.renderArea.extent.width = p_rect.size.x;
	render_pass_begin.renderArea.extent.height = p_rect.size.y;

	render_pass_begin.clearValueCount = p_clear_values.size();
	render_pass_begin.pClearValues =
		(p_clear_values.size() > 0) ? (const VkClearValue*)p_clear_values.ptr() : nullptr;

	vkCmdBeginRenderPass(command_buffer->first, &render_pass_begin,
		(p_cmd_buffer_type == COMMAND_BUFFER_TYPE_SECONDARY)
			? VK_SUBPASS_CONTENTS_SECONDARY_COMMAND_BUFFERS
			: VK_SUBPASS_CONTENTS_INLINE);
}

void RenderingDeviceDriverVulkan::command_end_render_pass(CommandBufferID p_cmd_buffer)
{
	CommandBufferInfo* command_buffer = (CommandBufferInfo*)(p_cmd_buffer.id);
	DEV_ASSERT(command_buffer->second.first != nullptr && "A framebuffer must be active.");
	DEV_ASSERT(command_buffer->second.second != nullptr && "A render pass must be active.");

	if (device_functions_EndRenderPass2KHR != nullptr && tuple_get<7>(fdm_capabilities) &&
		command_buffer->second.second->second) {
		LocalVector<VkOffset2D> fragment_density_offsets;
		if (VulkanHooks::is_bound()) {
			VulkanHooks::get_fragment_density_offsets(
				fragment_density_offsets, tuple_get<2>(fdm_capabilities));
		}
		if (fragment_density_offsets.size() > 0) {
			VkSubpassFragmentDensityMapOffsetEndInfoQCOM offset_info = {};
			offset_info.sType = VK_STRUCTURE_TYPE_SUBPASS_FRAGMENT_DENSITY_MAP_OFFSET_END_INFO_QCOM;
			offset_info.pFragmentDensityOffsets = fragment_density_offsets.ptr();
			offset_info.fragmentDensityOffsetCount = fragment_density_offsets.size();

			VkSubpassEndInfo subpass_end_info = {};
			subpass_end_info.sType = VK_STRUCTURE_TYPE_SUBPASS_END_INFO;
			subpass_end_info.pNext = &offset_info;

			device_functions_EndRenderPass2KHR(
				command_buffer->first, &subpass_end_info);
		}
		else {
			vkCmdEndRenderPass(command_buffer->first);
		}
	}
	else {
		if (command_buffer->second.second == nullptr) {
	        return;
	    }
		vkCmdEndRenderPass(command_buffer->first);
	}
	command_buffer->second.second = nullptr;
	command_buffer->second.first = nullptr;

#if PRINT_NATIVE_COMMANDS
	print_line("vkCmdEndRenderPass");
#endif
}

void RenderingDeviceDriverVulkan::command_next_render_subpass(
	CommandBufferID p_cmd_buffer, CommandBufferType p_cmd_buffer_type)
{
	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	VkSubpassContents vk_subpass_contents = p_cmd_buffer_type == COMMAND_BUFFER_TYPE_PRIMARY
												? VK_SUBPASS_CONTENTS_INLINE
												: VK_SUBPASS_CONTENTS_SECONDARY_COMMAND_BUFFERS;
	vkCmdNextSubpass(command_buffer->first, vk_subpass_contents);
}

void RenderingDeviceDriverVulkan::command_render_set_viewport(
	CommandBufferID p_cmd_buffer, VectorView<Rect2i> p_viewports)
{
	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	VkViewport* vk_viewports = ALLOCA_ARRAY(VkViewport, p_viewports.size());
	for (uint32_t i = 0; i < p_viewports.size(); i++) {
		vk_viewports[i] = {};
		vk_viewports[i].x = p_viewports[i].position.x;
		vk_viewports[i].y = p_viewports[i].position.y;
		vk_viewports[i].width = p_viewports[i].size.x;
		vk_viewports[i].height = p_viewports[i].size.y;
		vk_viewports[i].minDepth = 0.0f;
		vk_viewports[i].maxDepth = 1.0f;
	}
	vkCmdSetViewport(command_buffer->first, 0, p_viewports.size(), vk_viewports);
}

void RenderingDeviceDriverVulkan::command_render_set_scissor(
	CommandBufferID p_cmd_buffer, VectorView<Rect2i> p_scissors)
{
	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	vkCmdSetScissor(
		command_buffer->first, 0, p_scissors.size(), (VkRect2D*)p_scissors.ptr());
}

void RenderingDeviceDriverVulkan::command_render_clear_attachments(CommandBufferID p_cmd_buffer,
	VectorView<AttachmentClear> p_attachment_clears, VectorView<Rect2i> p_rects)
{
	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;

	VkClearAttachment* vk_clears = ALLOCA_ARRAY(VkClearAttachment, p_attachment_clears.size());
	for (uint32_t i = 0; i < p_attachment_clears.size(); i++) {
		vk_clears[i] = {};
		memcpy(&vk_clears[i].clearValue, &p_attachment_clears[i].value, sizeof(VkClearValue));
		vk_clears[i].colorAttachment = p_attachment_clears[i].color_attachment;
		vk_clears[i].aspectMask = p_attachment_clears[i].aspect;
	}

	VkClearRect* vk_rects = ALLOCA_ARRAY(VkClearRect, p_rects.size());
	for (uint32_t i = 0; i < p_rects.size(); i++) {
		vk_rects[i] = {};
		vk_rects[i].rect.offset.x = p_rects[i].position.x;
		vk_rects[i].rect.offset.y = p_rects[i].position.y;
		vk_rects[i].rect.extent.width = p_rects[i].size.x;
		vk_rects[i].rect.extent.height = p_rects[i].size.y;
		vk_rects[i].baseArrayLayer = 0;
		vk_rects[i].layerCount = 1;
	}

	vkCmdClearAttachments(command_buffer->first, p_attachment_clears.size(), vk_clears,
		p_rects.size(), vk_rects);
}

void RenderingDeviceDriverVulkan::command_bind_render_pipeline(
	CommandBufferID p_cmd_buffer, PipelineID p_pipeline)
{
	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	vkCmdBindPipeline(command_buffer->first, VK_PIPELINE_BIND_POINT_GRAPHICS,
		(VkPipeline)p_pipeline.id);
}

void RenderingDeviceDriverVulkan::command_bind_render_uniform_sets(CommandBufferID p_cmd_buffer,
	VectorView<UniformSetID> p_uniform_sets, ShaderID p_shader, uint32_t p_first_set_index,
	uint32_t p_set_count, uint32_t p_dynamic_offsets)
{
	if (p_set_count == 0) {
		return;
	}

	thread_local LocalVector<VkDescriptorSet> sets;
	sets.clear();
	sets.resize(p_set_count);

	uint32_t dynamic_offsets[MAX_DYNAMIC_BUFFERS];
	uint32_t shift = 0u;
	uint32_t curr_dynamic_offset = 0u;

	for (uint32_t i = 0; i < p_set_count; i++) {
		const UniformSetInfo* usi = (const UniformSetInfo*)p_uniform_sets[i].id;

		sets[i] = usi->first.first;

		// At this point this assert should already have been validated.
		DEV_ASSERT(curr_dynamic_offset + usi->second.second.size() <= MAX_DYNAMIC_BUFFERS);

		const uint32_t dynamic_offset_count = usi->second.second.size();
		for (uint32_t j = 0u; j < dynamic_offset_count; ++j) {
			const uint32_t frame_idx = (p_dynamic_offsets >> shift) & 0xFu;
			shift += 4u;
			dynamic_offsets[curr_dynamic_offset++] =
				uint32_t(frame_idx * usi->second.second[j]->size);
		}
	}

	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	const ShaderInfo* shader_info = (const ShaderInfo*)p_shader.id;
	vkCmdBindDescriptorSets(command_buffer->first, VK_PIPELINE_BIND_POINT_GRAPHICS,
		shader_info->vk_pipeline_layout, p_first_set_index, p_set_count, &sets[0],
		curr_dynamic_offset, dynamic_offsets);
}

void RenderingDeviceDriverVulkan::command_render_draw(CommandBufferID p_cmd_buffer,
	uint32_t p_vertex_count, uint32_t p_instance_count, uint32_t p_base_vertex,
	uint32_t p_first_instance)
{
	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	vkCmdDraw(command_buffer->first, p_vertex_count, p_instance_count, p_base_vertex,
		p_first_instance);
}

void RenderingDeviceDriverVulkan::command_render_draw_indexed(CommandBufferID p_cmd_buffer,
	uint32_t p_index_count, uint32_t p_instance_count, uint32_t p_first_index,
	int32_t p_vertex_offset, uint32_t p_first_instance)
{
	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	vkCmdDrawIndexed(command_buffer->first, p_index_count, p_instance_count,
		p_first_index, p_vertex_offset, p_first_instance);
}

void RenderingDeviceDriverVulkan::command_render_draw_indexed_indirect(CommandBufferID p_cmd_buffer,
	BufferID p_indirect_buffer, uint64_t p_offset, uint32_t p_draw_count, uint32_t p_stride)
{
	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	const BufferInfo* buf_info = (const BufferInfo*)p_indirect_buffer.id;
	vkCmdDrawIndexedIndirect(
		command_buffer->first, buf_info->vk_buffer, p_offset, p_draw_count, p_stride);
}

void RenderingDeviceDriverVulkan::command_render_draw_indexed_indirect_count(
	CommandBufferID p_cmd_buffer, BufferID p_indirect_buffer, uint64_t p_offset,
	BufferID p_count_buffer, uint64_t p_count_buffer_offset, uint32_t p_max_draw_count,
	uint32_t p_stride)
{
	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	const BufferInfo* indirect_buf_info = (const BufferInfo*)p_indirect_buffer.id;
	const BufferInfo* count_buf_info = (const BufferInfo*)p_count_buffer.id;
	vkCmdDrawIndexedIndirectCount(command_buffer->first, indirect_buf_info->vk_buffer,
		p_offset, count_buf_info->vk_buffer, p_count_buffer_offset, p_max_draw_count, p_stride);
}

void RenderingDeviceDriverVulkan::command_render_draw_indirect(CommandBufferID p_cmd_buffer,
	BufferID p_indirect_buffer, uint64_t p_offset, uint32_t p_draw_count, uint32_t p_stride)
{
	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	const BufferInfo* buf_info = (const BufferInfo*)p_indirect_buffer.id;
	vkCmdDrawIndirect(
		command_buffer->first, buf_info->vk_buffer, p_offset, p_draw_count, p_stride);
}

void RenderingDeviceDriverVulkan::command_render_draw_indirect_count(CommandBufferID p_cmd_buffer,
	BufferID p_indirect_buffer, uint64_t p_offset, BufferID p_count_buffer,
	uint64_t p_count_buffer_offset, uint32_t p_max_draw_count, uint32_t p_stride)
{
	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	const BufferInfo* indirect_buf_info = (const BufferInfo*)p_indirect_buffer.id;
	const BufferInfo* count_buf_info = (const BufferInfo*)p_count_buffer.id;
	vkCmdDrawIndirectCount(command_buffer->first, indirect_buf_info->vk_buffer,
		p_offset, count_buf_info->vk_buffer, p_count_buffer_offset, p_max_draw_count, p_stride);
}

void RenderingDeviceDriverVulkan::command_render_bind_vertex_buffers(CommandBufferID p_cmd_buffer,
	uint32_t p_binding_count, const BufferID* p_buffers, const uint64_t* p_offsets,
	uint64_t p_dynamic_offsets)
{
	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	VkBuffer* vk_buffers = ALLOCA_ARRAY(VkBuffer, p_binding_count);
	uint64_t* vk_offsets = ALLOCA_ARRAY(uint64_t, p_binding_count);
	for (uint32_t i = 0; i < p_binding_count; i++) {
		const BufferInfo* buf_info = (const BufferInfo*)p_buffers[i].id;
		uint64_t offset = p_offsets[i];
		if (buffer_is_dynamic(*buf_info)) {
			uint64_t frame_idx = p_dynamic_offsets & 0x3; // Assuming max 4 frames.
			p_dynamic_offsets >>= 2;
			offset += frame_idx * buf_info->size;
		}
		vk_buffers[i] = buf_info->vk_buffer;
		vk_offsets[i] = offset;
	}
	vkCmdBindVertexBuffers(
		command_buffer->first, 0, p_binding_count, vk_buffers, vk_offsets);
}

void RenderingDeviceDriverVulkan::command_render_bind_index_buffer(
	CommandBufferID p_cmd_buffer, BufferID p_buffer, RDC::IndexBufferFormat p_format, uint64_t p_offset)
{
	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	const BufferInfo* buf_info = (const BufferInfo*)p_buffer.id;
	vkCmdBindIndexBuffer(command_buffer->first, buf_info->vk_buffer, p_offset,
		p_format == RDC::INDEX_BUFFER_FORMAT_UINT16 ? VK_INDEX_TYPE_UINT16 : VK_INDEX_TYPE_UINT32);
}

void RenderingDeviceDriverVulkan::command_render_set_blend_constants(
	CommandBufferID p_cmd_buffer, const Color& p_constants)
{
	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	vkCmdSetBlendConstants(command_buffer->first, p_constants.as_float4_buffer());
}

void RenderingDeviceDriverVulkan::command_render_set_line_width(
	CommandBufferID p_cmd_buffer, float p_width)
{
	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	vkCmdSetLineWidth(command_buffer->first, p_width);
}

void RenderingDeviceDriverVulkan::command_bind_compute_pipeline(
	CommandBufferID p_cmd_buffer, PipelineID p_pipeline)
{
	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	vkCmdBindPipeline(command_buffer->first, VK_PIPELINE_BIND_POINT_COMPUTE,
		(VkPipeline)p_pipeline.id);
}

void RenderingDeviceDriverVulkan::command_bind_compute_uniform_sets(CommandBufferID p_cmd_buffer,
	VectorView<UniformSetID> p_uniform_sets, ShaderID p_shader, uint32_t p_first_set_index,
	uint32_t p_set_count, uint32_t p_dynamic_offsets)
{
	if (p_set_count == 0) {
		return;
	}

	thread_local LocalVector<VkDescriptorSet> sets;
	sets.clear();
	sets.resize(p_set_count);

	uint32_t dynamic_offsets[MAX_DYNAMIC_BUFFERS];
	uint32_t shift = 0u;
	uint32_t curr_dynamic_offset = 0u;

	for (uint32_t i = 0; i < p_set_count; i++) {
		const UniformSetInfo* usi = (const UniformSetInfo*)p_uniform_sets[i].id;

		sets[i] = usi->first.first;

		// At this point this assert should already have been validated.
		DEV_ASSERT(curr_dynamic_offset + usi->second.second.size() <= MAX_DYNAMIC_BUFFERS);

		const uint32_t dynamic_offset_count = usi->second.second.size();
		for (uint32_t j = 0u; j < dynamic_offset_count; ++j) {
			const uint32_t frame_idx = (p_dynamic_offsets >> shift) & 0xFu;
			shift += 4u;
			dynamic_offsets[curr_dynamic_offset++] =
				uint32_t(frame_idx * usi->second.second[j]->size);
		}
	}

	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	const ShaderInfo* shader_info = (const ShaderInfo*)p_shader.id;
	vkCmdBindDescriptorSets(command_buffer->first, VK_PIPELINE_BIND_POINT_COMPUTE,
		shader_info->vk_pipeline_layout, p_first_set_index, p_set_count, &sets[0],
		curr_dynamic_offset, dynamic_offsets);
}

void RenderingDeviceDriverVulkan::command_compute_dispatch(
	CommandBufferID p_cmd_buffer, uint32_t p_x_groups, uint32_t p_y_groups, uint32_t p_z_groups)
{
	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	vkCmdDispatch(command_buffer->first, p_x_groups, p_y_groups, p_z_groups);
}

void RenderingDeviceDriverVulkan::command_compute_dispatch_indirect(
	CommandBufferID p_cmd_buffer, BufferID p_indirect_buffer, uint64_t p_offset)
{
	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	const BufferInfo* buf_info = (const BufferInfo*)p_indirect_buffer.id;
	vkCmdDispatchIndirect(command_buffer->first, buf_info->vk_buffer, p_offset);
}

RDD::QueryPoolID RenderingDeviceDriverVulkan::timestamp_query_pool_create(uint32_t p_query_count)
{
	VkQueryPoolCreateInfo query_pool_create_info = {};
	query_pool_create_info.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO;
	query_pool_create_info.queryType = VK_QUERY_TYPE_TIMESTAMP;
	query_pool_create_info.queryCount = p_query_count;

	VkQueryPool vk_query_pool = VK_NULL_HANDLE;
	vkCreateQueryPool(vk_device, &query_pool_create_info,
		VKC::get_allocation_callbacks(VK_OBJECT_TYPE_QUERY_POOL), &vk_query_pool);
	return RDD::QueryPoolID(vk_query_pool);
}

void RenderingDeviceDriverVulkan::timestamp_query_pool_free(QueryPoolID p_pool_id)
{
	vkDestroyQueryPool(vk_device, (VkQueryPool)p_pool_id.id,
		VKC::get_allocation_callbacks(VK_OBJECT_TYPE_QUERY_POOL));
}

void RenderingDeviceDriverVulkan::timestamp_query_pool_get_results(
	QueryPoolID p_pool_id, uint32_t p_query_count, uint64_t* r_results)
{
	vkGetQueryPoolResults(vk_device, (VkQueryPool)p_pool_id.id, 0, p_query_count,
		sizeof(uint64_t) * p_query_count, r_results, sizeof(uint64_t), VK_QUERY_RESULT_64_BIT);
}

uint64_t RenderingDeviceDriverVulkan::timestamp_query_result_to_time(uint64_t p_result)
{
	// This sucks because timestampPeriod multiplier is a float, while the timestamp is 64 bits
	// nanosecs. So, in cases like nvidia which give you enormous numbers and 1 as multiplier,
	// multiplying is next to impossible. Need to do 128 bits fixed point multiplication to get the
	// right value.

	auto mult64to128 = [](uint64_t u, uint64_t v, uint64_t& h, uint64_t& l) {
		uint64_t u1 = (u & 0xffffffff);
		uint64_t v1 = (v & 0xffffffff);
		uint64_t t = (u1 * v1);
		uint64_t w3 = (t & 0xffffffff);
		uint64_t k = (t >> 32);

		u >>= 32;
		t = (u * v1) + k;
		k = (t & 0xffffffff);
		uint64_t w1 = (t >> 32);

		v >>= 32;
		t = (u1 * v) + k;
		k = (t >> 32);

		h = (u * v) + w1 + k;
		l = (t << 32) + w3;
	};

	uint64_t shift_bits = 16;
	uint64_t h = 0, l = 0;
	mult64to128(p_result,
		uint64_t(
			double(physical_device_properties.limits.timestampPeriod) * double(1 << shift_bits)),
		h, l);
	l >>= shift_bits;
	l = Utils::set_flag(l, (h << (64 - shift_bits)));

	return l;
}

void RenderingDeviceDriverVulkan::command_timestamp_query_pool_reset(
	CommandBufferID p_cmd_buffer, QueryPoolID p_pool_id, uint32_t p_query_count)
{
	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	vkCmdResetQueryPool(
		command_buffer->first, (VkQueryPool)p_pool_id.id, 0, p_query_count);
}

void RenderingDeviceDriverVulkan::command_timestamp_write(
	CommandBufferID p_cmd_buffer, QueryPoolID p_pool_id, uint32_t p_index)
{
	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	vkCmdWriteTimestamp(command_buffer->first, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,
		(VkQueryPool)p_pool_id.id, p_index);
}

void RenderingDeviceDriverVulkan::command_begin_label(
	CommandBufferID p_cmd_buffer, const char* p_label_name, const Color& p_color)
{
	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	const RenderingContextDriverVulkan::Functions& functions = context_driver->functions_get();
	if (!functions.CmdBeginDebugUtilsLabelEXT) {
		if (functions.CmdDebugMarkerBeginEXT) {
			// Debug marker extensions.
			VkDebugMarkerMarkerInfoEXT marker;
			marker.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_LABEL_EXT;
			marker.pNext = nullptr;
			marker.pMarkerName = p_label_name;
			marker.color[0] = p_color[0];
			marker.color[1] = p_color[1];
			marker.color[2] = p_color[2];
			marker.color[3] = p_color[3];
			functions.CmdDebugMarkerBeginEXT(command_buffer->first, &marker);
		}
		return;
	}
	VkDebugUtilsLabelEXT label;
	label.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_LABEL_EXT;
	label.pNext = nullptr;
	label.pLabelName = p_label_name;
	label.color[0] = p_color[0];
	label.color[1] = p_color[1];
	label.color[2] = p_color[2];
	label.color[3] = p_color[3];
	functions.CmdBeginDebugUtilsLabelEXT(command_buffer->first, &label);
}

void RenderingDeviceDriverVulkan::command_end_label(CommandBufferID p_cmd_buffer)
{
	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	const RenderingContextDriverVulkan::Functions& functions = context_driver->functions_get();
	if (!functions.CmdEndDebugUtilsLabelEXT) {
		if (functions.CmdDebugMarkerEndEXT) {
			// Debug marker extensions.
			functions.CmdDebugMarkerEndEXT(command_buffer->first);
		}
		return;
	}
	functions.CmdEndDebugUtilsLabelEXT(command_buffer->first);
}

void RenderingDeviceDriverVulkan::command_insert_breadcrumb(
	CommandBufferID p_cmd_buffer, uint32_t p_data)
{
#if defined(DEBUG_ENABLED) || defined(DEV_ENABLED)
	if (p_data == RDC::BreadcrumbMarker::NONE) {
		return;
	}

	const CommandBufferInfo* command_buffer = (const CommandBufferInfo*)p_cmd_buffer.id;
	if (Engine::is_accurate_breadcrumbs_enabled()) {
		// Force a full barrier so commands are not executed in parallel.
		// This will mean that the last breadcrumb to see was actually the
		// last (group of) command to be executed (hence, the one causing the crash).
		VkMemoryBarrier memoryBarrier;
		memoryBarrier.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
		memoryBarrier.pNext = nullptr;
		memoryBarrier.srcAccessMask =
			VK_ACCESS_INDIRECT_COMMAND_READ_BIT | VK_ACCESS_INDEX_READ_BIT |
			VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT | VK_ACCESS_UNIFORM_READ_BIT |
			VK_ACCESS_INPUT_ATTACHMENT_READ_BIT | VK_ACCESS_SHADER_READ_BIT |
			VK_ACCESS_SHADER_WRITE_BIT | VK_ACCESS_COLOR_ATTACHMENT_READ_BIT |
			VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT |
			VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT | VK_ACCESS_TRANSFER_READ_BIT |
			VK_ACCESS_TRANSFER_WRITE_BIT | VK_ACCESS_HOST_READ_BIT | VK_ACCESS_HOST_WRITE_BIT;
		memoryBarrier.dstAccessMask =
			VK_ACCESS_INDIRECT_COMMAND_READ_BIT | VK_ACCESS_INDEX_READ_BIT |
			VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT | VK_ACCESS_UNIFORM_READ_BIT |
			VK_ACCESS_INPUT_ATTACHMENT_READ_BIT | VK_ACCESS_SHADER_READ_BIT |
			VK_ACCESS_SHADER_WRITE_BIT | VK_ACCESS_COLOR_ATTACHMENT_READ_BIT |
			VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT |
			VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT | VK_ACCESS_TRANSFER_READ_BIT |
			VK_ACCESS_TRANSFER_WRITE_BIT | VK_ACCESS_HOST_READ_BIT | VK_ACCESS_HOST_WRITE_BIT;

		vkCmdPipelineBarrier(command_buffer->first, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
			VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 1u, &memoryBarrier, 0u, nullptr, 0u, nullptr);
	}

	// We write to a circular buffer. If you're getting barrier sync errors here,
	// increase the value of BREADCRUMB_BUFFER_ENTRIES.
	vkCmdFillBuffer(command_buffer->first,
		((BufferInfo*)breadcrumb_buffer.id)->vk_buffer, breadcrumb_offset, sizeof(uint32_t),
		breadcrumb_id++);
	vkCmdFillBuffer(command_buffer->first,
		((BufferInfo*)breadcrumb_buffer.id)->vk_buffer, breadcrumb_offset + sizeof(uint32_t),
		sizeof(uint32_t), p_data);
	breadcrumb_offset += sizeof(uint32_t) * 2u;
	if (breadcrumb_offset >= BREADCRUMB_BUFFER_ENTRIES * sizeof(uint32_t) * 2u) {
		breadcrumb_offset = 0u;
	}
#endif
}

// ---------------------------------------------------------------------------
// Swapchain
// ---------------------------------------------------------------------------

using FormatCandidate = Pair<Pair<VkFormat, VkColorSpaceKHR>, RDC::ColorSpace>;

bool RenderingDeviceDriverVulkan::_determine_swap_chain_format(
	RenderingContextDriver::SurfaceID p_surface, VkFormat& r_format, VkColorSpaceKHR& r_color_space,
	RDC::ColorSpace& r_rdd_color_space)
{
	DEV_ASSERT(p_surface != 0);

	RenderingContextDriverVulkan::Surface* surface =
		(RenderingContextDriverVulkan::Surface*)(p_surface);
	const RenderingContextDriverVulkan::Functions& functions = context_driver->functions_get();

	// Retrieve the formats supported by the surface.
	uint32_t format_count = 0;
	TightLocalVector<VkSurfaceFormatKHR> formats;
	// Loop until we get the full format list. This shouldn't have to loop more than twice on most
	// systems.
	while (true) {
		VkResult err = functions.GetPhysicalDeviceSurfaceFormatsKHR(
			physical_device, tuple_get<0>(*surface), &format_count, nullptr);
		ERR_FAIL_COND_V_MSG(err != VK_SUCCESS, false,
			vformat("Couldn't retrieve Vulkan surface formats (VkResult error %d).", err));

		formats.resize(format_count);
		err = functions.GetPhysicalDeviceSurfaceFormatsKHR(
			physical_device, tuple_get<0>(*surface), &format_count, formats.ptr());
		if (err == VK_SUCCESS) {
			break;
		}

		ERR_FAIL_COND_V_MSG(err != VK_INCOMPLETE, false,
			vformat("Couldn't retrieve Vulkan surface formats (VkResult error %d).", err));
	}
	formats.resize(format_count);

	// If the format list includes just one entry of VK_FORMAT_UNDEFINED, the surface has no
	// preferred format.
	if (format_count == 1 && formats[0].format == VK_FORMAT_UNDEFINED) {
		r_format = VK_FORMAT_B8G8R8A8_UNORM;
		r_color_space = formats[0].colorSpace;
		return true;
	}

	bool colorspace_supported = context_driver->is_colorspace_supported();
	bool hdr_output_requested = context_driver->surface_get_hdr_output_enabled(p_surface);

	// Determine which formats to prefer based on the requested capabilities.
	FixedVector<FormatCandidate, 6> preferred_formats;
	if (hdr_output_requested) {
		// Our preferred HDR format is 16-bit float + extended linear.
		if (context_driver->is_colorspace_externally_managed()) {
			// When the colorspace is managed externally to the driver we need to disable its color
			// management. The colorspace which disables color management is
			// VK_COLOR_SPACE_PASS_THROUGH_EXT.
			preferred_formats.push_back({{VK_FORMAT_R16G16B16A16_SFLOAT, VK_COLOR_SPACE_PASS_THROUGH_EXT}, RDC::COLOR_SPACE_REC709_LINEAR});

			// SRGB_NONLINEAR_KHR is required for some NVIDIA drivers that support HDR output but do
			// not support PASS_THROUGH_EXT.
			preferred_formats.push_back({{VK_FORMAT_R16G16B16A16_SFLOAT, VK_COLOR_SPACE_SRGB_NONLINEAR_KHR}, RDC::COLOR_SPACE_REC709_LINEAR});
		}
		else if (colorspace_supported) {
			preferred_formats.push_back({{VK_FORMAT_R16G16B16A16_SFLOAT, VK_COLOR_SPACE_EXTENDED_SRGB_LINEAR_EXT}, RDC::COLOR_SPACE_REC709_LINEAR});
		}
	}

	// Some drivers may use wp-color-management even when performing SDR.
	// https://github.com/godotengine/godot/pull/102987#discussion_r2913373482
	if (context_driver->is_colorspace_externally_managed()) {
		preferred_formats.push_back({{VK_FORMAT_B8G8R8A8_UNORM, VK_COLOR_SPACE_PASS_THROUGH_EXT}, RDC::COLOR_SPACE_REC709_NONLINEAR_SRGB});
		preferred_formats.push_back({{VK_FORMAT_R8G8B8A8_UNORM, VK_COLOR_SPACE_PASS_THROUGH_EXT}, RDC::COLOR_SPACE_REC709_NONLINEAR_SRGB});
	}

	// These formats are always considered for SDR.
	preferred_formats.push_back({{VK_FORMAT_B8G8R8A8_UNORM, VK_COLOR_SPACE_SRGB_NONLINEAR_KHR}, RDC::COLOR_SPACE_REC709_NONLINEAR_SRGB});
	preferred_formats.push_back({{VK_FORMAT_R8G8B8A8_UNORM, VK_COLOR_SPACE_SRGB_NONLINEAR_KHR}, RDC::COLOR_SPACE_REC709_NONLINEAR_SRGB});

	bool found = false;
	for (const FormatCandidate& candidate : preferred_formats) {
		for (uint32_t i = 0; i < format_count; i++) {
			if (formats[i].format == candidate.first.first &&
				formats[i].colorSpace == candidate.first.second) {
				r_format = formats[i].format;
				r_color_space = formats[i].colorSpace;
				r_rdd_color_space = candidate.second;
				found = true;
				break;
			}
		}

		if (found) {
			break;
		}
	}

	// Warnings for when HDR capabilities are requested but not found.
	if (hdr_output_requested) {
		if (!colorspace_supported && !context_driver->is_colorspace_externally_managed()) {
			WARN_PRINT("HDR output requested but the vulkan driver does not support "
					   "VK_EXT_swapchain_colorspace, falling back to SDR.");
		}

		if (r_rdd_color_space == RDC::COLOR_SPACE_REC709_NONLINEAR_SRGB) {
			WARN_PRINT("HDR output requested but no HDR compatible format was found, falling back "
					   "to SDR.");
		}
	}

	return found;
}

void RenderingDeviceDriverVulkan::_swap_chain_release(SwapChain* swap_chain)
{
	// Destroy views and framebuffers associated to the swapchain's images.
	for (FramebufferID framebuffer : swap_chain->framebuffers) {
		framebuffer_free(framebuffer);
	}

	for (VkImageView view : swap_chain->image_views) {
		vkDestroyImageView(
			vk_device, view, VKC::get_allocation_callbacks(VK_OBJECT_TYPE_IMAGE_VIEW));
	}

	swap_chain->image_index = UINT_MAX;
	swap_chain->images.clear();
	swap_chain->image_views.clear();
	swap_chain->framebuffers.clear();

	if (swap_chain->vk_swapchain != VK_NULL_HANDLE) {
#if defined(SWAPPY_FRAME_PACING_ENABLED)
		if (swappy_frame_pacer_enable) {
			// Swappy has a bug where the ANativeWindow will be leaked if we call
			// SwappyVk_destroySwapchain, so we must release it by hand.
			SwappyVk_setWindow(vk_device, swap_chain->vk_swapchain, nullptr);
			SwappyVk_destroySwapchain(vk_device, swap_chain->vk_swapchain);
		}
#endif
		device_functions_DestroySwapchainKHR(vk_device, swap_chain->vk_swapchain,
			VKC::get_allocation_callbacks(VK_OBJECT_TYPE_SWAPCHAIN_KHR));
		swap_chain->vk_swapchain = VK_NULL_HANDLE;
	}

	if (swap_chain->render_pass.id != 0) {
		render_pass_free(swap_chain->render_pass);
		swap_chain->render_pass = RenderPassID();
	}

	for (uint32_t i = 0; i < swap_chain->command_queues_acquired.size(); i++) {
		_recreate_image_semaphore(swap_chain->command_queues_acquired[i],
			swap_chain->command_queues_acquired_semaphores[i], false);
	}

	swap_chain->command_queues_acquired.clear();
	swap_chain->command_queues_acquired_semaphores.clear();

	for (VkSemaphore semaphore : swap_chain->present_semaphores) {
		vkDestroySemaphore(
			vk_device, semaphore, VKC::get_allocation_callbacks(VK_OBJECT_TYPE_SEMAPHORE));
	}

	swap_chain->present_semaphores.clear();
}

RenderingDeviceDriver::SwapChainID RenderingDeviceDriverVulkan::swap_chain_create(
	RenderingContextDriver::SurfaceID p_surface)
{
	DEV_ASSERT(p_surface != 0);

	// Create an empty swap chain until it is resized.
	SwapChain* swap_chain = memnew(SwapChain);
	swap_chain->surface = p_surface;
	return SwapChainID(swap_chain);
}

Error RenderingDeviceDriverVulkan::swap_chain_resize(
	CommandQueueID p_cmd_queue, SwapChainID p_swap_chain, uint32_t p_desired_framebuffer_count)
{
	DEV_ASSERT(p_cmd_queue.id != 0);
	DEV_ASSERT(p_swap_chain.id != 0);

	CommandQueue* command_queue = (CommandQueue*)(p_cmd_queue.id);
	SwapChain* swap_chain = (SwapChain*)(p_swap_chain.id);

	// Release all current contents of the swap chain.
	_swap_chain_release(swap_chain);

	// Validate if the command queue being used supports creating the swap chain for this surface.
	const RenderingContextDriverVulkan::Functions& functions = context_driver->functions_get();
	if (!context_driver->queue_family_supports_present(
			physical_device, command_queue->queue_family, swap_chain->surface)) {
		ERR_FAIL_V_MSG(ERR_CANT_CREATE, "Surface is not supported by device. Did the GPU go "
										"offline? Was the window created on another monitor? Check"
										"previous errors and try launching with --gpu-validation.");
	}

	// Retrieve the surface's capabilities.
	RenderingContextDriverVulkan::Surface* surface =
		(RenderingContextDriverVulkan::Surface*)(swap_chain->surface);
	VkSurfaceCapabilitiesKHR surface_capabilities = {};
	VkResult err = functions.GetPhysicalDeviceSurfaceCapabilitiesKHR(
		physical_device, tuple_get<0>(*surface), &surface_capabilities);
	ERR_FAIL_COND_V_MSG(err != VK_SUCCESS, ERR_CANT_CREATE,
		vformat("Couldn't get Vulkan surface capabilities (VkResult error %d).", err));

	// No swapchain yet, this is the first time we're creating it.
	if (!swap_chain->vk_swapchain) {
		if (surface_capabilities.currentExtent.width == 0xFFFFFFFF) {
			// The current extent is currently undefined, so the current surface width and height
			// will be clamped to the surface's capabilities. We make sure to overwrite
			// surface_capabilities.currentExtent.width so that the same check further below does
			// not clamp to the unswapped surface dimensions on the first run of this function.
			surface_capabilities.currentExtent.width =
				CLAMP(tuple_get<1>(*surface), surface_capabilities.minImageExtent.width,
					surface_capabilities.maxImageExtent.width);
			surface_capabilities.currentExtent.height =
				CLAMP(tuple_get<2>(*surface), surface_capabilities.minImageExtent.height,
					surface_capabilities.maxImageExtent.height);
		}

		// We must SWAP() only once otherwise we'll keep ping-ponging between
		// the right and wrong resolutions after multiple calls to swap_chain_resize().
		if (surface_capabilities.currentTransform & VK_SURFACE_TRANSFORM_ROTATE_90_BIT_KHR ||
			surface_capabilities.currentTransform & VK_SURFACE_TRANSFORM_ROTATE_270_BIT_KHR) {
			// Swap to get identity width and height.
			SWAP(surface_capabilities.currentExtent.width,
				surface_capabilities.currentExtent.height);
		}
	}

	VkExtent2D extent;
	if (surface_capabilities.currentExtent.width == 0xFFFFFFFF) {
		// The current extent is currently undefined, so the current surface width and height will
		// be clamped to the surface's capabilities. We can only be here on the second call to
		// swap_chain_resize(), by which time the surface dimensions should already be swapped if
		// needed.
		extent.width = CLAMP(tuple_get<1>(*surface), surface_capabilities.minImageExtent.width,
			surface_capabilities.maxImageExtent.width);
		extent.height = CLAMP(tuple_get<2>(*surface), surface_capabilities.minImageExtent.height,
			surface_capabilities.maxImageExtent.height);
	}
	else {
		// Grab the dimensions from the current extent.
		extent = surface_capabilities.currentExtent;
		tuple_get<1>(*surface) = extent.width;
		tuple_get<2>(*surface) = extent.height;
	}

	if (tuple_get<1>(*surface) == 0 || tuple_get<2>(*surface) == 0) {
		// The surface doesn't have valid dimensions, so we can't create a swap chain.
		return ERR_SKIP;
	}

	// Find what present modes are supported.
	TightLocalVector<VkPresentModeKHR> present_modes;
	uint32_t present_modes_count = 0;
	err = functions.GetPhysicalDeviceSurfacePresentModesKHR(
		physical_device, tuple_get<0>(*surface), &present_modes_count, nullptr);
	ERR_FAIL_COND_V_MSG(err != VK_SUCCESS, ERR_CANT_CREATE,
		vformat("Couldn't get Vulkan surface present modes (VkResult error %d).", err));

	present_modes.resize(present_modes_count);
	err = functions.GetPhysicalDeviceSurfacePresentModesKHR(
		physical_device, tuple_get<0>(*surface), &present_modes_count, present_modes.ptr());
	ERR_FAIL_COND_V_MSG(err != VK_SUCCESS, ERR_CANT_CREATE,
		vformat("Couldn't get Vulkan surface present modes (VkResult error %d).", err));

	// Choose the present mode based on the display server setting.
	VkPresentModeKHR present_mode = VkPresentModeKHR::VK_PRESENT_MODE_FIFO_KHR;
	String present_mode_name = "Enabled";
	switch (tuple_get<3>(*surface)) {
	case DisplayServerEnums::VSYNC_MAILBOX:
		present_mode = VK_PRESENT_MODE_MAILBOX_KHR;
		present_mode_name = "Mailbox";
		break;
	case DisplayServerEnums::VSYNC_ADAPTIVE:
		present_mode = VK_PRESENT_MODE_FIFO_RELAXED_KHR;
		present_mode_name = "Adaptive";
		break;
	case DisplayServerEnums::VSYNC_ENABLED:
		present_mode = VK_PRESENT_MODE_FIFO_KHR;
		present_mode_name = "Enabled";
		break;
	case DisplayServerEnums::VSYNC_DISABLED:
		present_mode = VK_PRESENT_MODE_IMMEDIATE_KHR;
		present_mode_name = "Disabled";
		break;
	}

	bool present_mode_available = present_modes.has(present_mode);
	if (!present_mode_available) {
		// Present mode is not available, fall back to FIFO which is guaranteed to be supported.
		WARN_PRINT(vformat(
			"The requested V-Sync mode %s is not available. Falling back to V-Sync mode Enabled.",
			present_mode_name));
		tuple_get<3>(*surface) = DisplayServerEnums::VSYNC_ENABLED;
		present_mode = VkPresentModeKHR::VK_PRESENT_MODE_FIFO_KHR;
	}

	// Clamp the desired image count to the surface's capabilities.
	uint32_t desired_swapchain_images =
		MAX(p_desired_framebuffer_count, surface_capabilities.minImageCount);
	if (surface_capabilities.maxImageCount > 0) {
		// Only clamp to the max image count if it's defined. A max image count of 0 means there's
		// no upper limit to the amount of images.
		desired_swapchain_images =
			MIN(desired_swapchain_images, surface_capabilities.maxImageCount);
	}

	// Refer to the comment in command_queue_present() for more details.
	VkSurfaceTransformFlagBitsKHR surface_transform_bits = surface_capabilities.currentTransform;

	VkCompositeAlphaFlagBitsKHR composite_alpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
	if (OS::is_layered_allowed() ||
		!(surface_capabilities.supportedCompositeAlpha & composite_alpha)) {
		// Find a supported composite alpha mode - one of these is guaranteed to be set.
		VkCompositeAlphaFlagBitsKHR composite_alpha_flags[4] = {
			VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR, VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR,
			VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR, VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR};

		for (uint32_t i = 0; i < ARRAY_SIZE(composite_alpha_flags); i++) {
			if (surface_capabilities.supportedCompositeAlpha & composite_alpha_flags[i]) {
				composite_alpha = composite_alpha_flags[i];
				break;
			}
		}
		has_comp_alpha[(uint64_t)p_cmd_queue.id] =
			(composite_alpha != VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR);
	}

	// Determine the format and color space for the swap chain.
	VkFormat format = VK_FORMAT_UNDEFINED;
	VkColorSpaceKHR color_space = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
	RDC::ColorSpace rdc_color_space = RDC::COLOR_SPACE_REC709_NONLINEAR_SRGB;
	if (!_determine_swap_chain_format(swap_chain->surface, format, color_space, rdc_color_space)) {
		ERR_FAIL_V_MSG(ERR_CANT_CREATE, "Vulkan surface did not return any valid formats.");
	}
	else {
		swap_chain->format = format;
		swap_chain->color_space = color_space;
		swap_chain->rdd_color_space = rdc_color_space;
	}

	VkSwapchainCreateInfoKHR swap_create_info = {};
	swap_create_info.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
	swap_create_info.surface = tuple_get<0>(*surface);
	swap_create_info.minImageCount = desired_swapchain_images;
	swap_create_info.imageFormat = swap_chain->format;
	swap_create_info.imageColorSpace = swap_chain->color_space;
	swap_create_info.imageExtent = extent;
	swap_create_info.imageArrayLayers = 1;
	swap_create_info.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
	swap_create_info.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
	swap_create_info.preTransform = surface_transform_bits;
	switch (swap_create_info.preTransform) {
	case VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR:
		swap_chain->pre_transform_rotation_degrees = 0;
		break;
	case VK_SURFACE_TRANSFORM_ROTATE_90_BIT_KHR:
		swap_chain->pre_transform_rotation_degrees = 90;
		break;
	case VK_SURFACE_TRANSFORM_ROTATE_180_BIT_KHR:
		swap_chain->pre_transform_rotation_degrees = 180;
		break;
	case VK_SURFACE_TRANSFORM_ROTATE_270_BIT_KHR:
		swap_chain->pre_transform_rotation_degrees = 270;
		break;
	default:
		WARN_PRINT("Unexpected swap_create_info.preTransform = " +
				   itos(swap_create_info.preTransform) + ".");
		swap_chain->pre_transform_rotation_degrees = 0;
		break;
	}
	swap_create_info.compositeAlpha = composite_alpha;
	swap_create_info.presentMode = present_mode;
	swap_create_info.clipped = true;
	err = device_functions_CreateSwapchainKHR(vk_device, &swap_create_info,
		VKC::get_allocation_callbacks(VK_OBJECT_TYPE_SWAPCHAIN_KHR), &swap_chain->vk_swapchain);
	ERR_FAIL_COND_V_MSG(err != VK_SUCCESS, ERR_CANT_CREATE,
		vformat("Couldn't create Vulkan swapchain (VkResult error %d).", err));

#if defined(SWAPPY_FRAME_PACING_ENABLED)
	if (swappy_frame_pacer_enable) {
		SwappyVk_initAndGetRefreshCycleDuration(get_jni_env(),
			OS_Android::get_godot_java()->get_activity(),
			physical_device, vk_device, swap_chain->vk_swapchain, &swap_chain->refresh_duration);
		SwappyVk_setWindow(vk_device, swap_chain->vk_swapchain,
			OS_Android::get_native_window());
		SwappyVk_setSwapIntervalNS(
			vk_device, swap_chain->vk_swapchain, swap_chain->refresh_duration);

		enum SwappyModes
		{
			PIPELINE_FORCED_ON,
			AUTO_FPS_PIPELINE_FORCED_ON,
			AUTO_FPS_AUTO_PIPELINE,
		};

		switch (swappy_mode) {
		case PIPELINE_FORCED_ON:
			SwappyVk_setAutoSwapInterval(true);
			SwappyVk_setAutoPipelineMode(true);
			break;
		case AUTO_FPS_PIPELINE_FORCED_ON:
			SwappyVk_setAutoSwapInterval(true);
			SwappyVk_setAutoPipelineMode(false);
			break;
		case AUTO_FPS_AUTO_PIPELINE:
			SwappyVk_setAutoSwapInterval(false);
			SwappyVk_setAutoPipelineMode(false);
			break;
		}
	}
#endif

	uint32_t image_count = 0;
	err = device_functions_GetSwapchainImagesKHR(
		vk_device, swap_chain->vk_swapchain, &image_count, nullptr);
	ERR_FAIL_COND_V_MSG(err != VK_SUCCESS, ERR_CANT_CREATE,
		vformat("Couldn't get Vulkan swapchain images (VkResult error %d).", err));

	swap_chain->images.resize(image_count);
	err = device_functions_GetSwapchainImagesKHR(
		vk_device, swap_chain->vk_swapchain, &image_count, swap_chain->images.ptr());
	ERR_FAIL_COND_V_MSG(err != VK_SUCCESS, ERR_CANT_CREATE,
		vformat("Couldn't get Vulkan swapchain images (VkResult error %d).", err));

	VkImageViewCreateInfo view_create_info = {};
	view_create_info.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
	view_create_info.viewType = VK_IMAGE_VIEW_TYPE_2D;
	view_create_info.format = swap_chain->format;
	view_create_info.components.r = VK_COMPONENT_SWIZZLE_R;
	view_create_info.components.g = VK_COMPONENT_SWIZZLE_G;
	view_create_info.components.b = VK_COMPONENT_SWIZZLE_B;
	view_create_info.components.a = VK_COMPONENT_SWIZZLE_A;
	view_create_info.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
	view_create_info.subresourceRange.levelCount = 1;
	view_create_info.subresourceRange.layerCount = 1;

	swap_chain->image_views.reserve(image_count);

	VkImageView image_view;
	for (uint32_t i = 0; i < image_count; i++) {
		view_create_info.image = swap_chain->images[i];
		err = vkCreateImageView(vk_device, &view_create_info,
			VKC::get_allocation_callbacks(VK_OBJECT_TYPE_IMAGE_VIEW), &image_view);
		ERR_FAIL_COND_V_MSG(err != VK_SUCCESS, ERR_CANT_CREATE,
			vformat(
				"Couldn't create Vulkan image view for swapchain image (VkResult error %d).", err));

		swap_chain->image_views.push_back(image_view);
	}

	swap_chain->framebuffers.reserve(image_count);

	// Create the render pass for the chosen format.
	VkAttachmentDescription2KHR attachment = {};
	attachment.sType = VK_STRUCTURE_TYPE_ATTACHMENT_DESCRIPTION_2_KHR;
	attachment.format = format;
	attachment.samples = VK_SAMPLE_COUNT_1_BIT;
	attachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
	attachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
	attachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
	attachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
	attachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
	attachment.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

	VkAttachmentReference2KHR color_reference = {};
	color_reference.sType = VK_STRUCTURE_TYPE_ATTACHMENT_REFERENCE_2_KHR;
	color_reference.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

	VkSubpassDescription2KHR subpass = {};
	subpass.sType = VK_STRUCTURE_TYPE_SUBPASS_DESCRIPTION_2_KHR;
	subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
	subpass.colorAttachmentCount = 1;
	subpass.pColorAttachments = &color_reference;

	VkRenderPassCreateInfo2KHR pass_info = {};
	pass_info.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO_2_KHR;
	pass_info.attachmentCount = 1;
	pass_info.pAttachments = &attachment;
	pass_info.subpassCount = 1;
	pass_info.pSubpasses = &subpass;

	VkRenderPass vk_render_pass = VK_NULL_HANDLE;
	err = _create_render_pass(vk_device, &pass_info,
		VKC::get_allocation_callbacks(VK_OBJECT_TYPE_RENDER_PASS), &vk_render_pass);
	ERR_FAIL_COND_V_MSG(err != VK_SUCCESS, ERR_CANT_CREATE,
		vformat("Couldn't create Vulkan render pass for swapchain (VkResult error %d).", err));

	RenderPassInfo* render_pass_info =
		VersatileResource::allocate<RenderPassInfo>(resources_allocator);
	render_pass_info->first = vk_render_pass;
	render_pass_info->second = false;

	DEV_ASSERT(swap_chain->render_pass.id == 0);
	swap_chain->render_pass = RenderPassID(render_pass_info);

	VkFramebufferCreateInfo fb_create_info = {};
	fb_create_info.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
	fb_create_info.renderPass = vk_render_pass;
	fb_create_info.attachmentCount = 1;
	fb_create_info.width = tuple_get<1>(*surface);
	fb_create_info.height = tuple_get<2>(*surface);
	fb_create_info.layers = 1;

	VkFramebuffer vk_framebuffer;
	for (uint32_t i = 0; i < image_count; i++) {
		fb_create_info.pAttachments = &swap_chain->image_views[i];
		err = vkCreateFramebuffer(vk_device, &fb_create_info,
			VKC::get_allocation_callbacks(VK_OBJECT_TYPE_FRAMEBUFFER), &vk_framebuffer);
		ERR_FAIL_COND_V_MSG(err != VK_SUCCESS, ERR_CANT_CREATE,
			vformat("Couldn't create Vulkan framebuffer for swapchain image (VkResult error %d).",
				err));

		Framebuffer* framebuffer = memnew(Framebuffer);
		framebuffer->first.first = vk_framebuffer;
		framebuffer->second.first = swap_chain->images[i];
		framebuffer->second.second.first = view_create_info.subresourceRange;
		swap_chain->framebuffers.push_back(RDD::FramebufferID(framebuffer));
	}

	VkSemaphore vk_semaphore = VK_NULL_HANDLE;
	for (uint32_t i = 0; i < image_count; i++) {
		VkSemaphoreCreateInfo create_info = {};
		create_info.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

		err = vkCreateSemaphore(vk_device, &create_info,
			VKC::get_allocation_callbacks(VK_OBJECT_TYPE_SEMAPHORE), &vk_semaphore);
		ERR_FAIL_COND_V_MSG(err != VK_SUCCESS, FAILED,
			vformat(
				"Couldn't create Vulkan semaphore for swapchain image (VkResult error %d).", err));

		swap_chain->present_semaphores.push_back(vk_semaphore);
	}

	// Once everything's been created correctly, indicate the surface no longer needs to be resized.
	context_driver->surface_set_needs_resize(swap_chain->surface, false);

	return OK;
}

RDD::FramebufferID RenderingDeviceDriverVulkan::swap_chain_acquire_framebuffer(
	CommandQueueID p_cmd_queue, SwapChainID p_swap_chain, bool& r_resize_required)
{
	DEV_ASSERT(p_cmd_queue);
	DEV_ASSERT(p_swap_chain);

	CommandQueue* command_queue = (CommandQueue*)(p_cmd_queue.id);
	SwapChain* swap_chain = (SwapChain*)(p_swap_chain.id);
	if ((swap_chain->vk_swapchain == VK_NULL_HANDLE) ||
		context_driver->surface_get_needs_resize(swap_chain->surface)) {
		// The surface does not have a valid swap chain or it indicates it requires a resize.
		r_resize_required = true;
		return FramebufferID();
	}

	VkResult err;
	VkSemaphore semaphore = VK_NULL_HANDLE;
	uint32_t semaphore_index = 0;
	if (command_queue->free_image_semaphores.is_empty()) {
		// Add a new semaphore if none are free.
		VkSemaphoreCreateInfo create_info = {};
		create_info.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
		err = vkCreateSemaphore(vk_device, &create_info,
			VKC::get_allocation_callbacks(VK_OBJECT_TYPE_SEMAPHORE), &semaphore);
		ERR_FAIL_COND_V_MSG(err != VK_SUCCESS, FramebufferID(),
			vformat("Couldn't create Vulkan semaphore for acquiring swapchain image (VkResult "
					"error %d).",
				err));

		semaphore_index = command_queue->image_semaphores.size();
		command_queue->image_semaphores.push_back(semaphore);
		command_queue->image_semaphores_swap_chains.push_back(swap_chain);
	}
	else {
		// Pick a free semaphore.
		uint32_t free_index = command_queue->free_image_semaphores.size() - 1;
		semaphore_index = command_queue->free_image_semaphores[free_index];
		command_queue->image_semaphores_swap_chains[semaphore_index] = swap_chain;
		command_queue->free_image_semaphores.remove_at(free_index);
		semaphore = command_queue->image_semaphores[semaphore_index];
	}

	// Store in the swap chain the acquired semaphore.
	swap_chain->command_queues_acquired.push_back(command_queue);
	swap_chain->command_queues_acquired_semaphores.push_back(semaphore_index);

	err = device_functions_AcquireNextImageKHR(vk_device, swap_chain->vk_swapchain, UINT64_MAX,
		semaphore, VK_NULL_HANDLE, &swap_chain->image_index);
	if (err == VK_ERROR_OUT_OF_DATE_KHR) {
		// Out of date leaves the semaphore in a signaled state that will never finish, so it's
		// necessary to recreate it.
		bool semaphore_recreated = _recreate_image_semaphore(command_queue, semaphore_index, true);
		ERR_FAIL_COND_V_MSG(!semaphore_recreated, FramebufferID(),
			"Couldn't recreate Vulkan semaphore after swapchain becoming out of date.");

		// Swap chain is out of date and must be recreated.
		r_resize_required = true;
		return FramebufferID();
	}
	else if (err != VK_SUCCESS && err != VK_SUBOPTIMAL_KHR) {
		// Swap chain failed to present but the reason is unknown.
		// Refer to the comment in command_queue_present() as to why VK_SUBOPTIMAL_KHR is handled
		// the same as VK_SUCCESS.
		return FramebufferID();
	}
#if !defined(ANDROID_ENABLED)
	if (err == VK_SUBOPTIMAL_KHR) {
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

	// Indicate the command queue should wait on these semaphores on the next submission and that it
	// should indicate they're free again on the next fence.
	command_queue->pending_semaphores_for_execute.push_back(semaphore_index);
	command_queue->pending_semaphores_for_fence.push_back(semaphore_index);

	// Return the corresponding framebuffer to the new current image.
	FramebufferID framebuffer_id = swap_chain->framebuffers[swap_chain->image_index];
	Framebuffer* framebuffer = (Framebuffer*)(framebuffer_id.id);
	framebuffer->second.second.second = true;
	return framebuffer_id;
}

RDD::RenderPassID RenderingDeviceDriverVulkan::swap_chain_get_render_pass(SwapChainID p_swap_chain)
{
	DEV_ASSERT(p_swap_chain.id != 0);

	SwapChain* swap_chain = (SwapChain*)(p_swap_chain.id);
	return swap_chain->render_pass;
}

int RenderingDeviceDriverVulkan::swap_chain_get_pre_rotation_degrees(SwapChainID p_swap_chain)
{
	DEV_ASSERT(p_swap_chain.id != 0);

	SwapChain* swap_chain = (SwapChain*)(p_swap_chain.id);
	return swap_chain->pre_transform_rotation_degrees;
}

RDC::DataFormat RenderingDeviceDriverVulkan::swap_chain_get_format(SwapChainID p_swap_chain)
{
	DEV_ASSERT(p_swap_chain.id != 0);

	SwapChain* swap_chain = (SwapChain*)(p_swap_chain.id);
	switch (swap_chain->format) {
	case VK_FORMAT_B8G8R8A8_UNORM:
		return RDC::DATA_FORMAT_B8G8R8A8_UNORM;
	case VK_FORMAT_R8G8B8A8_UNORM:
		return RDC::DATA_FORMAT_R8G8B8A8_UNORM;
	case VK_FORMAT_R16G16B16A16_SFLOAT:
		return RDC::DATA_FORMAT_R16G16B16A16_SFLOAT;
	default:
		DEV_ASSERT(false && "Unknown swap chain format.");
		return RDC::DATA_FORMAT_MAX;
	}
}

RDC::ColorSpace RenderingDeviceDriverVulkan::swap_chain_get_color_space(SwapChainID p_swap_chain)
{
	DEV_ASSERT(p_swap_chain.id != 0);

	SwapChain* swap_chain = (SwapChain*)(p_swap_chain.id);
	return swap_chain->rdd_color_space;
}

bool RenderingDeviceDriverVulkan::swap_chain_get_hdr_output_supported(SwapChainID p_swap_chain)
{
	DEV_ASSERT(p_swap_chain.id != 0);

	SwapChain* swap_chain = (SwapChain*)(p_swap_chain.id);
	RenderingContextDriverVulkan::Surface* surface =
		(RenderingContextDriverVulkan::Surface*)(swap_chain->surface);
	const RenderingContextDriverVulkan::Functions& functions = context_driver->functions_get();

	// Retrieve the formats supported by the surface.
	uint32_t format_count = 0;
	TightLocalVector<VkSurfaceFormatKHR> formats;
	while (true) {
		VkResult err = functions.GetPhysicalDeviceSurfaceFormatsKHR(
			physical_device, tuple_get<0>(*surface), &format_count, nullptr);
		ERR_FAIL_COND_V_MSG(err != VK_SUCCESS, false,
			vformat("Couldn't retrieve Vulkan surface formats (VkResult error %d).", err));

		formats.resize(format_count);
		err = functions.GetPhysicalDeviceSurfaceFormatsKHR(
			physical_device, tuple_get<0>(*surface), &format_count, formats.ptr());
		if (err == VK_SUCCESS) {
			break;
		}

		ERR_FAIL_COND_V_MSG(err != VK_INCOMPLETE, false,
			vformat("Couldn't retrieve Vulkan surface formats (VkResult error %d).", err));
	}
	formats.resize(format_count);

	// If the format list includes just one entry of VK_FORMAT_UNDEFINED, the surface has no
	// preferred format. Just to be safe, we assume this means HDR will not be supported.
	if (format_count == 1 && formats[0].format == VK_FORMAT_UNDEFINED) {
		return false;
	}

	bool colorspace_supported = context_driver->is_colorspace_supported();

	// Determine which formats to prefer based on the requested capabilities.
	// Our preferred HDR format is 16-bit float + extended linear.
	FixedVector<FormatCandidate, 2> hdr_formats;
	if (context_driver->is_colorspace_externally_managed()) {
		// When the colorspace is managed externally to the driver we need to disable its color
		// management. The colorspace which disables color management is
		// VK_COLOR_SPACE_PASS_THROUGH_EXT.
		hdr_formats.push_back({{VK_FORMAT_R16G16B16A16_SFLOAT, VK_COLOR_SPACE_PASS_THROUGH_EXT}, RDC::COLOR_SPACE_REC709_LINEAR});

		// SRGB_NONLINEAR_KHR is required for some NVIDIA drivers that support HDR output but do not
		// support PASS_THROUGH_EXT.
		hdr_formats.push_back({{VK_FORMAT_R16G16B16A16_SFLOAT, VK_COLOR_SPACE_SRGB_NONLINEAR_KHR}, RDC::COLOR_SPACE_REC709_LINEAR});
	}
	else if (colorspace_supported) {
		hdr_formats.push_back({{VK_FORMAT_R16G16B16A16_SFLOAT, VK_COLOR_SPACE_EXTENDED_SRGB_LINEAR_EXT}, RDC::COLOR_SPACE_REC709_LINEAR});
	}
	else {
		return false;
	}

	for (const FormatCandidate& candidate : hdr_formats) {
		for (uint32_t i = 0; i < format_count; i++) {
			if (formats[i].format == candidate.first.first &&
				formats[i].colorSpace == candidate.first.second) {
				return true;
			}
		}
	}

	return false;
}

void RenderingDeviceDriverVulkan::swap_chain_set_max_fps(SwapChainID p_swap_chain, int p_max_fps)
{
	DEV_ASSERT(p_swap_chain.id != 0);

#ifdef SWAPPY_FRAME_PACING_ENABLED
	if (!swappy_frame_pacer_enable) {
		return;
	}

	SwapChain* swap_chain = (SwapChain*)(p_swap_chain.id);
	if (swap_chain->vk_swapchain != VK_NULL_HANDLE) {
		const uint64_t max_time =
			p_max_fps > 0 ? uint64_t((1000.0 * 1000.0 * 1000.0) / p_max_fps) : 0;
		SwappyVk_setSwapIntervalNS(
			vk_device, swap_chain->vk_swapchain, MAX(swap_chain->refresh_duration, max_time));
	}
#endif
}

void RenderingDeviceDriverVulkan::swap_chain_free(SwapChainID p_swap_chain)
{
	DEV_ASSERT(p_swap_chain.id != 0);

	SwapChain* swap_chain = (SwapChain*)(p_swap_chain.id);
	_swap_chain_release(swap_chain);

	memdelete(swap_chain);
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
RenderingDeviceDriver* RenderingContextDriverVulkan::driver_create()
{
	return memnew(RenderingDeviceDriverVulkan(this));
}

void RenderingContextDriverVulkan::driver_free(RenderingDeviceDriver* p_driver)
{
	memdelete(p_driver);
}

#endif // VULKAN_ENABLED

