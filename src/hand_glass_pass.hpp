#pragma once
#include "onyx/api.h"
#include "imgui.h"
#include "imgui_impl_vulkan.h"
#include "hand_glass_spv.hpp"
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace onyx {














class HandGlassPass {
    OnyxVulkanConfig config{};
    VkFormat format{};
    VkPhysicalDeviceMemoryProperties memory{};
    VkDescriptorSetLayout descriptor_layout{};
    VkPipelineLayout layout{};
    VkPipeline pipeline{};
    VkShaderModule vertex{}, fragment{};


    VkSampler sampler{}, nearest{};


    struct Slot {
        VkImageView mask_view{}; VkDescriptorSet mask_texture{};
        VkImageView depth_view{}; VkDescriptorSet depth_texture{};
        VkImage image{}; VkDeviceMemory memory{}; VkImageView view{}; VkDescriptorSet texture{};
        uint32_t width{}, height{};
    };
    std::vector<Slot> slots;
    size_t next{};
#define DISPATCH(name) PFN_##name name{}
    DISPATCH(vkCreateDescriptorSetLayout); DISPATCH(vkDestroyDescriptorSetLayout);
    DISPATCH(vkCreatePipelineLayout); DISPATCH(vkDestroyPipelineLayout);
    DISPATCH(vkCreateShaderModule); DISPATCH(vkDestroyShaderModule);
    DISPATCH(vkCreateGraphicsPipelines); DISPATCH(vkDestroyPipeline);
    DISPATCH(vkCreateSampler); DISPATCH(vkDestroySampler);
    DISPATCH(vkCreateImage); DISPATCH(vkDestroyImage);
    DISPATCH(vkGetImageMemoryRequirements); DISPATCH(vkAllocateMemory); DISPATCH(vkFreeMemory);
    DISPATCH(vkBindImageMemory); DISPATCH(vkCreateImageView); DISPATCH(vkDestroyImageView);
    DISPATCH(vkCmdBeginRenderingKHR); DISPATCH(vkCmdEndRenderingKHR);
    DISPATCH(vkCmdBindPipeline); DISPATCH(vkCmdBindDescriptorSets);
    DISPATCH(vkCmdSetViewport); DISPATCH(vkCmdSetScissor);
    DISPATCH(vkCmdPushConstants); DISPATCH(vkCmdDraw); DISPATCH(vkCmdPipelineBarrier);
    DISPATCH(vkCmdCopyImage);
#undef DISPATCH
    static void check(VkResult result) {
        if (result != VK_SUCCESS) throw std::runtime_error("Hand glass Vulkan creation failed");
    }
public:

    struct Constants {
        float hand[4];
        float frame[4];
        float up[4];
        float sun[4];
        float zenith[4];
        float horizon[4];
        float tint[4];
    };
    static_assert(sizeof(Constants) <= 128, "The glass push block fits the 128 bytes every GPU has");
    bool ready() const { return pipeline != VK_NULL_HANDLE; }
    void init(const OnyxVulkanConfig& c, VkFormat color_format) {
        config = c;
        format = color_format;
#define LOAD(name) name = reinterpret_cast<PFN_##name>(c.get_device_proc_addr(c.device, #name)); \
        if (!name) throw std::runtime_error("Missing hand glass dispatch: " #name)
        LOAD(vkCreateDescriptorSetLayout); LOAD(vkDestroyDescriptorSetLayout);
        LOAD(vkCreatePipelineLayout); LOAD(vkDestroyPipelineLayout);
        LOAD(vkCreateShaderModule); LOAD(vkDestroyShaderModule);
        LOAD(vkCreateGraphicsPipelines); LOAD(vkDestroyPipeline);
        LOAD(vkCreateSampler); LOAD(vkDestroySampler);
        LOAD(vkCreateImage); LOAD(vkDestroyImage);
        LOAD(vkGetImageMemoryRequirements); LOAD(vkAllocateMemory); LOAD(vkFreeMemory);
        LOAD(vkBindImageMemory); LOAD(vkCreateImageView); LOAD(vkDestroyImageView);
        LOAD(vkCmdBeginRenderingKHR); LOAD(vkCmdEndRenderingKHR);
        LOAD(vkCmdBindPipeline); LOAD(vkCmdBindDescriptorSets);
        LOAD(vkCmdSetViewport); LOAD(vkCmdSetScissor);
        LOAD(vkCmdPushConstants); LOAD(vkCmdDraw); LOAD(vkCmdPipelineBarrier);
        LOAD(vkCmdCopyImage);
#undef LOAD
        auto memory_properties = reinterpret_cast<PFN_vkGetPhysicalDeviceMemoryProperties>(
            c.get_instance_proc_addr(c.instance, "vkGetPhysicalDeviceMemoryProperties"));
        if (!memory_properties) throw std::runtime_error("Missing hand glass memory properties");
        memory_properties(c.physical_device, &memory);
        VkSamplerCreateInfo sampling{};
        sampling.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
        sampling.magFilter = sampling.minFilter = VK_FILTER_LINEAR;
        sampling.addressModeU = sampling.addressModeV = sampling.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        check(vkCreateSampler(c.device, &sampling, nullptr, &sampler));
        sampling.magFilter = sampling.minFilter = VK_FILTER_NEAREST;
        check(vkCreateSampler(c.device, &sampling, nullptr, &nearest));
        VkDescriptorSetLayoutBinding binding{};
        binding.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        binding.descriptorCount = 1;
        binding.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
        VkDescriptorSetLayoutCreateInfo descriptors{};
        descriptors.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
        descriptors.bindingCount = 1;
        descriptors.pBindings = &binding;
        check(vkCreateDescriptorSetLayout(c.device, &descriptors, nullptr, &descriptor_layout));
        VkPushConstantRange constants{VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(Constants)};
        VkDescriptorSetLayout sets[4]{descriptor_layout, descriptor_layout, descriptor_layout, descriptor_layout};
        VkPipelineLayoutCreateInfo pipeline_layout{};
        pipeline_layout.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        pipeline_layout.setLayoutCount = 4;
        pipeline_layout.pSetLayouts = sets;
        pipeline_layout.pushConstantRangeCount = 1;
        pipeline_layout.pPushConstantRanges = &constants;
        check(vkCreatePipelineLayout(c.device, &pipeline_layout, nullptr, &layout));
        VkShaderModuleCreateInfo shader{};
        shader.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
        shader.codeSize = sizeof(hand_glass_vert);
        shader.pCode = hand_glass_vert;
        check(vkCreateShaderModule(c.device, &shader, nullptr, &vertex));
        shader.codeSize = sizeof(hand_glass_frag);
        shader.pCode = hand_glass_frag;
        check(vkCreateShaderModule(c.device, &shader, nullptr, &fragment));
        VkPipelineShaderStageCreateInfo stages[2]{};
        for (auto& stage : stages) {
            stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
            stage.pName = "main";
        }
        stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
        stages[0].module = vertex;
        stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
        stages[1].module = fragment;
        VkPipelineVertexInputStateCreateInfo input{};
        input.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
        VkPipelineInputAssemblyStateCreateInfo assembly{};
        assembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
        assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
        VkPipelineViewportStateCreateInfo viewport{};
        viewport.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
        viewport.viewportCount = viewport.scissorCount = 1;
        VkPipelineRasterizationStateCreateInfo raster{};
        raster.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
        raster.polygonMode = VK_POLYGON_MODE_FILL;
        raster.cullMode = VK_CULL_MODE_NONE;
        raster.lineWidth = 1;
        VkPipelineMultisampleStateCreateInfo samples{};
        samples.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
        samples.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

        VkPipelineColorBlendAttachmentState attachment{};
        attachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT;
        attachment.blendEnable = VK_TRUE;
        attachment.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
        attachment.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        attachment.colorBlendOp = VK_BLEND_OP_ADD;
        attachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
        attachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
        attachment.alphaBlendOp = VK_BLEND_OP_ADD;
        VkPipelineColorBlendStateCreateInfo blend{};
        blend.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
        blend.attachmentCount = 1;
        blend.pAttachments = &attachment;
        VkDynamicState dynamic_states[]{VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
        VkPipelineDynamicStateCreateInfo dynamic{};
        dynamic.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
        dynamic.dynamicStateCount = 2;
        dynamic.pDynamicStates = dynamic_states;
        VkPipelineRenderingCreateInfo rendering{};
        rendering.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
        rendering.colorAttachmentCount = 1;
        rendering.pColorAttachmentFormats = &format;
        VkGraphicsPipelineCreateInfo info{};
        info.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
        info.pNext = &rendering;
        info.stageCount = 2;
        info.pStages = stages;
        info.pVertexInputState = &input;
        info.pInputAssemblyState = &assembly;
        info.pViewportState = &viewport;
        info.pRasterizationState = &raster;
        info.pMultisampleState = &samples;
        info.pColorBlendState = &blend;
        info.pDynamicState = &dynamic;
        info.layout = layout;
        check(vkCreateGraphicsPipelines(c.device, VK_NULL_HANDLE, 1, &info, nullptr, &pipeline));
        slots.resize(c.image_count ? c.image_count : 2);
    }
private:
    void create_copy(Slot& slot, uint32_t width, uint32_t height) {
        Slot copy{};
        const auto& c = config;
        try {
            VkImageCreateInfo info{};
            info.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
            info.imageType = VK_IMAGE_TYPE_2D;
            info.format = format;
            info.extent = {width, height, 1};
            info.mipLevels = info.arrayLayers = 1;
            info.samples = VK_SAMPLE_COUNT_1_BIT;
            info.tiling = VK_IMAGE_TILING_OPTIMAL;
            info.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
            check(vkCreateImage(c.device, &info, nullptr, &copy.image));
            VkMemoryRequirements requirements{};
            vkGetImageMemoryRequirements(c.device, copy.image, &requirements);
            uint32_t type = 0;
            while (type < memory.memoryTypeCount && (!(requirements.memoryTypeBits & (1u << type)) ||
                !(memory.memoryTypes[type].propertyFlags & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT))) ++type;
            if (type == memory.memoryTypeCount) throw std::runtime_error("No hand glass image memory type");
            VkMemoryAllocateInfo allocation{};
            allocation.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
            allocation.allocationSize = requirements.size;
            allocation.memoryTypeIndex = type;
            check(vkAllocateMemory(c.device, &allocation, nullptr, &copy.memory));
            check(vkBindImageMemory(c.device, copy.image, copy.memory, 0));
            VkImageViewCreateInfo view{};
            view.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
            view.image = copy.image;
            view.viewType = VK_IMAGE_VIEW_TYPE_2D;
            view.format = format;
            view.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
            check(vkCreateImageView(c.device, &view, nullptr, &copy.view));
            copy.texture = ImGui_ImplVulkan_AddTexture(sampler, copy.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
            if (!copy.texture) throw std::runtime_error("Unable to allocate a hand glass descriptor");
        } catch (...) {
            destroy_copy(copy);
            throw;
        }

        destroy_copy(slot);
        slot.image = copy.image;
        slot.memory = copy.memory;
        slot.view = copy.view;
        slot.texture = copy.texture;
        slot.width = width;
        slot.height = height;
    }
    void destroy_copy(Slot& slot) {
        if (slot.texture) ImGui_ImplVulkan_RemoveTexture(slot.texture);
        if (slot.view) vkDestroyImageView(config.device, slot.view, nullptr);
        if (slot.image) vkDestroyImage(config.device, slot.image, nullptr);
        if (slot.memory) vkFreeMemory(config.device, slot.memory, nullptr);
        slot.texture = VK_NULL_HANDLE;
        slot.view = VK_NULL_HANDLE;
        slot.image = VK_NULL_HANDLE;
        slot.memory = VK_NULL_HANDLE;
        slot.width = slot.height = 0;
    }


    void bind(VkImageView view, VkImageView& held, VkDescriptorSet& texture, VkSampler with) {
        if (held == view && texture) return;
        if (texture) ImGui_ImplVulkan_RemoveTexture(texture);

        texture = ImGui_ImplVulkan_AddTexture(with, view, VK_IMAGE_LAYOUT_GENERAL);
        held = texture ? view : VK_NULL_HANDLE;
        if (!texture) throw std::runtime_error("Unable to allocate a hand glass attachment descriptor");
    }
public:
    void shutdown() {
        for (auto& slot : slots) {
            destroy_copy(slot);
            if (slot.mask_texture) ImGui_ImplVulkan_RemoveTexture(slot.mask_texture);
            if (slot.depth_texture) ImGui_ImplVulkan_RemoveTexture(slot.depth_texture);
        }
        slots.clear();
        next = 0;
        if (pipeline) vkDestroyPipeline(config.device, pipeline, nullptr);
        if (vertex) vkDestroyShaderModule(config.device, vertex, nullptr);
        if (fragment) vkDestroyShaderModule(config.device, fragment, nullptr);
        if (layout) vkDestroyPipelineLayout(config.device, layout, nullptr);
        if (descriptor_layout) vkDestroyDescriptorSetLayout(config.device, descriptor_layout, nullptr);
        if (sampler) vkDestroySampler(config.device, sampler, nullptr);
        if (nearest) vkDestroySampler(config.device, nearest, nullptr);
        pipeline = VK_NULL_HANDLE;
        vertex = fragment = VK_NULL_HANDLE;
        layout = VK_NULL_HANDLE;
        descriptor_layout = VK_NULL_HANDLE;
        sampler = nearest = VK_NULL_HANDLE;
    }




    void record(VkCommandBuffer commands, VkImageView mask_view, VkImageView depth_view, VkImage color,
                VkImageView color_view, uint32_t width, uint32_t height, VkDescriptorSet scene,
                const OnyxHandGlass& glass) {
        if (!ready() || !width || !height) return;
        auto& slot = slots[next % slots.size()];
        if (slot.width != width || slot.height != height) create_copy(slot, width, height);
        bind(mask_view, slot.mask_view, slot.mask_texture, sampler);
        bind(depth_view, slot.depth_view, slot.depth_texture, nearest);
        ++next;


        VkMemoryBarrier written{};
        written.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
        written.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT |
            VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT | VK_ACCESS_MEMORY_WRITE_BIT;
        written.dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_TRANSFER_READ_BIT;
        vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
            VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_TRANSFER_BIT,
            0, 1, &written, 0, nullptr, 0, nullptr);
        VkImageMemoryBarrier target{};
        target.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        target.srcQueueFamilyIndex = target.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        target.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        target.image = slot.image;
        target.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        target.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        target.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
            0, 0, nullptr, 0, nullptr, 1, &target);
        VkImageCopy region{};
        region.srcSubresource = region.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
        region.extent = {width, height, 1};
        vkCmdCopyImage(commands, color, VK_IMAGE_LAYOUT_GENERAL, slot.image,
            VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
        target.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        target.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        target.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        target.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
        vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
            0, 0, nullptr, 0, nullptr, 1, &target);

        VkMemoryBarrier copied{};
        copied.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
        copied.srcAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
        copied.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
        vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
            0, 1, &copied, 0, nullptr, 0, nullptr);

        Constants constants{};
        for (int i = 0; i < 4; ++i) {
            constants.hand[i] = glass.hand[i];
            constants.frame[i] = glass.frame[i];
            constants.up[i] = glass.up[i];
            constants.sun[i] = glass.sun[i];
            constants.zenith[i] = glass.zenith[i];
            constants.horizon[i] = glass.horizon[i];
            constants.tint[i] = glass.tint[i];
        }
        VkRenderingAttachmentInfo attachment{};
        attachment.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
        attachment.imageView = color_view;
        attachment.imageLayout = VK_IMAGE_LAYOUT_GENERAL;
        attachment.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
        attachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        VkRenderingInfo rendering{};
        rendering.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
        rendering.renderArea.extent = {width, height};
        rendering.layerCount = rendering.colorAttachmentCount = 1;
        rendering.pColorAttachments = &attachment;
        vkCmdBeginRenderingKHR(commands, &rendering);
        vkCmdBindPipeline(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
        VkViewport viewport{0, 0, static_cast<float>(width), static_cast<float>(height), 0, 1};
        VkRect2D scissor{{0, 0}, {width, height}};
        vkCmdSetViewport(commands, 0, 1, &viewport);
        vkCmdSetScissor(commands, 0, 1, &scissor);
        const VkDescriptorSet sets[4]{slot.mask_texture, slot.depth_texture, scene, slot.texture};
        vkCmdBindDescriptorSets(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 0, 4, sets, 0, nullptr);
        vkCmdPushConstants(commands, layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(constants), &constants);
        vkCmdDraw(commands, 3, 1, 0, 0);
        vkCmdEndRenderingKHR(commands);

        VkMemoryBarrier done{};
        done.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
        done.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
        done.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT |
            VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_TRANSFER_READ_BIT;
        vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
            VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 1, &done, 0, nullptr, 0, nullptr);
    }
};
}
