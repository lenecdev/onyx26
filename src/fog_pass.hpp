#pragma once
#include "onyx/api.h"
#include "imgui.h"
#include "imgui_impl_vulkan.h"
#include "fog_composite_spv.hpp"
#include "fog_policy.hpp"
#include "intro_backdrop.hpp"
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <vector>

namespace onyx {






class FogPass {
    OnyxVulkanConfig config{};
    VkFormat format{};
    IntroBackdrop backdrop;
    VkDescriptorSetLayout descriptor_layout{};
    VkPipelineLayout layout{};
    VkPipeline pipeline{};
    VkShaderModule vertex{}, fragment{};
    VkSampler depth_sampler{};



    struct DepthSlot { VkImageView view{}; VkDescriptorSet texture{}; };
    std::vector<DepthSlot> depth_slots;
    size_t next{};




    bool debugging{};






    bool timing{};
    VkQueryPool timers{};
    double timestamp_ms{};
    std::vector<bool> timed;
    double gathered_ms{};
    int gathered{};
    std::chrono::steady_clock::time_point reported{};
    VkBuffer probe{};
    VkDeviceMemory probe_memory{};
    float* probe_mapped{};
    int probe_frames{};
#define DISPATCH(name) PFN_##name name{}
    DISPATCH(vkCreateDescriptorSetLayout); DISPATCH(vkDestroyDescriptorSetLayout);
    DISPATCH(vkCreatePipelineLayout); DISPATCH(vkDestroyPipelineLayout);
    DISPATCH(vkCreateShaderModule); DISPATCH(vkDestroyShaderModule);
    DISPATCH(vkCreateGraphicsPipelines); DISPATCH(vkDestroyPipeline);
    DISPATCH(vkCreateSampler); DISPATCH(vkDestroySampler);
    DISPATCH(vkCmdBeginRenderingKHR); DISPATCH(vkCmdEndRenderingKHR);
    DISPATCH(vkCmdBindPipeline); DISPATCH(vkCmdBindDescriptorSets);
    DISPATCH(vkCmdSetViewport); DISPATCH(vkCmdSetScissor);
    DISPATCH(vkCmdPushConstants); DISPATCH(vkCmdDraw); DISPATCH(vkCmdPipelineBarrier);
    DISPATCH(vkCmdCopyImageToBuffer); DISPATCH(vkCreateBuffer); DISPATCH(vkDestroyBuffer);
    DISPATCH(vkGetBufferMemoryRequirements); DISPATCH(vkAllocateMemory); DISPATCH(vkFreeMemory);
    DISPATCH(vkBindBufferMemory); DISPATCH(vkMapMemory);
    DISPATCH(vkCreateQueryPool); DISPATCH(vkDestroyQueryPool);
    DISPATCH(vkCmdResetQueryPool); DISPATCH(vkCmdWriteTimestamp);
    DISPATCH(vkGetQueryPoolResults);
#undef DISPATCH
    static void check(VkResult result) {
        if (result != VK_SUCCESS) throw std::runtime_error("Fog pass Vulkan creation failed");
    }
public:
    struct Constants {
        float tint[4];
        float depth_line[2];
        float band[2];
        float visibility;
    };
    bool ready() const { return pipeline != VK_NULL_HANDLE; }
    void init(const OnyxVulkanConfig& c, VkFormat color_format) {
        config = c;
        format = color_format;
#define LOAD(name) name = reinterpret_cast<PFN_##name>(c.get_device_proc_addr(c.device, #name)); \
        if (!name) throw std::runtime_error("Missing fog pass dispatch: " #name)
        LOAD(vkCreateDescriptorSetLayout); LOAD(vkDestroyDescriptorSetLayout);
        LOAD(vkCreatePipelineLayout); LOAD(vkDestroyPipelineLayout);
        LOAD(vkCreateShaderModule); LOAD(vkDestroyShaderModule);
        LOAD(vkCreateGraphicsPipelines); LOAD(vkDestroyPipeline);
        LOAD(vkCreateSampler); LOAD(vkDestroySampler);
        LOAD(vkCmdBeginRenderingKHR); LOAD(vkCmdEndRenderingKHR);
        LOAD(vkCmdBindPipeline); LOAD(vkCmdBindDescriptorSets);
        LOAD(vkCmdSetViewport); LOAD(vkCmdSetScissor);
        LOAD(vkCmdPushConstants); LOAD(vkCmdDraw); LOAD(vkCmdPipelineBarrier);
        LOAD(vkCmdCopyImageToBuffer); LOAD(vkCreateBuffer); LOAD(vkDestroyBuffer);
        LOAD(vkGetBufferMemoryRequirements); LOAD(vkAllocateMemory); LOAD(vkFreeMemory);
        LOAD(vkBindBufferMemory); LOAD(vkMapMemory);
        LOAD(vkCreateQueryPool); LOAD(vkDestroyQueryPool);
        LOAD(vkCmdResetQueryPool); LOAD(vkCmdWriteTimestamp);
        LOAD(vkGetQueryPoolResults);
#undef LOAD
        backdrop.init(c, color_format);


        VkSamplerCreateInfo sampling{};
        sampling.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
        sampling.magFilter = sampling.minFilter = VK_FILTER_NEAREST;
        sampling.addressModeU = sampling.addressModeV = sampling.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        check(vkCreateSampler(c.device, &sampling, nullptr, &depth_sampler));
        VkDescriptorSetLayoutBinding binding{};
        binding.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        binding.descriptorCount = 1;
        binding.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
        VkDescriptorSetLayoutCreateInfo descriptors{};
        descriptors.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
        descriptors.bindingCount = 1;
        descriptors.pBindings = &binding;
        check(vkCreateDescriptorSetLayout(c.device, &descriptors, nullptr, &descriptor_layout));

        const VkDescriptorSetLayout layouts[]{descriptor_layout, descriptor_layout};
        VkPushConstantRange constants{VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(Constants)};
        VkPipelineLayoutCreateInfo pipeline_layout{};
        pipeline_layout.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        pipeline_layout.setLayoutCount = 2;
        pipeline_layout.pSetLayouts = layouts;
        pipeline_layout.pushConstantRangeCount = 1;
        pipeline_layout.pPushConstantRanges = &constants;
        check(vkCreatePipelineLayout(c.device, &pipeline_layout, nullptr, &layout));
        VkShaderModuleCreateInfo shader{};
        shader.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
        shader.codeSize = sizeof(fog_composite_vert);
        shader.pCode = fog_composite_vert;
        check(vkCreateShaderModule(c.device, &shader, nullptr, &vertex));
        shader.codeSize = sizeof(fog_composite_frag);
        shader.pCode = fog_composite_frag;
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


        attachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
            VK_COLOR_COMPONENT_B_BIT;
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
        depth_slots.resize(c.image_count);
        start_timing(c);
#if !ONYX_DIAGNOSTICS
        return;
#endif
        const char* debug = std::getenv("ONYX_FOG_DEBUG");
        debugging = debug && debug[0] == '1';
        if (!debugging) return;
        VkBufferCreateInfo probe_info{};
        probe_info.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
        probe_info.size = sizeof(float);
        probe_info.usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT;
        if (vkCreateBuffer(c.device, &probe_info, nullptr, &probe) != VK_SUCCESS) { debugging = false; return; }
        VkMemoryRequirements needs{};
        vkGetBufferMemoryRequirements(c.device, probe, &needs);
        auto properties = reinterpret_cast<PFN_vkGetPhysicalDeviceMemoryProperties>(
            c.get_instance_proc_addr(c.instance, "vkGetPhysicalDeviceMemoryProperties"));
        VkPhysicalDeviceMemoryProperties memory{};
        if (properties) properties(c.physical_device, &memory);
        uint32_t type = 0;
        const auto wanted = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
        while (type < memory.memoryTypeCount && (!(needs.memoryTypeBits & (1u << type)) ||
            (memory.memoryTypes[type].propertyFlags & wanted) != wanted)) ++type;
        if (type == memory.memoryTypeCount) { debugging = false; return; }
        VkMemoryAllocateInfo allocation{};
        allocation.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
        allocation.allocationSize = needs.size;
        allocation.memoryTypeIndex = type;
        if (vkAllocateMemory(c.device, &allocation, nullptr, &probe_memory) != VK_SUCCESS ||
            vkBindBufferMemory(c.device, probe, probe_memory, 0) != VK_SUCCESS ||
            vkMapMemory(c.device, probe_memory, 0, VK_WHOLE_SIZE, 0,
                        reinterpret_cast<void**>(&probe_mapped)) != VK_SUCCESS) debugging = false;
    }


    void start_timing(const OnyxVulkanConfig& c) {
#if !ONYX_DIAGNOSTICS
        return;
#endif
        const char* wanted = std::getenv("ONYX_FOG_TIMING");
        if (!wanted || wanted[0] != '1') return;
        auto device_properties = reinterpret_cast<PFN_vkGetPhysicalDeviceProperties>(
            c.get_instance_proc_addr(c.instance, "vkGetPhysicalDeviceProperties"));
        auto queue_properties = reinterpret_cast<PFN_vkGetPhysicalDeviceQueueFamilyProperties>(
            c.get_instance_proc_addr(c.instance, "vkGetPhysicalDeviceQueueFamilyProperties"));
        if (!device_properties || !queue_properties) return;
        VkPhysicalDeviceProperties properties{};
        device_properties(c.physical_device, &properties);
        uint32_t families = 0;
        queue_properties(c.physical_device, &families, nullptr);
        std::vector<VkQueueFamilyProperties> queues(families);
        queue_properties(c.physical_device, &families, queues.data());
        if (properties.limits.timestampPeriod <= 0 || c.queue_family >= families ||
            queues[c.queue_family].timestampValidBits == 0) {
            std::fprintf(stderr, "[onyx] Fog timing unavailable: this queue keeps no timestamps.\n");
            return;
        }
        VkQueryPoolCreateInfo pool{};
        pool.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO;
        pool.queryType = VK_QUERY_TYPE_TIMESTAMP;
        pool.queryCount = static_cast<uint32_t>(depth_slots.size()) * 2;
        if (vkCreateQueryPool(c.device, &pool, nullptr, &timers) != VK_SUCCESS) return;
        timestamp_ms = static_cast<double>(properties.limits.timestampPeriod) / 1e6;
        timed.assign(depth_slots.size(), false);
        reported = std::chrono::steady_clock::now();
        timing = true;
    }


    void collect(size_t slot, uint32_t width, uint32_t height, const FogBlurScale& scale) {
        if (timed[slot]) {
            uint64_t stamps[2]{};
            if (vkGetQueryPoolResults(config.device, timers, static_cast<uint32_t>(slot) * 2, 2,
                    sizeof(stamps), stamps, sizeof(uint64_t),
                    VK_QUERY_RESULT_64_BIT) == VK_SUCCESS && stamps[1] > stamps[0]) {
                gathered_ms += static_cast<double>(stamps[1] - stamps[0]) * timestamp_ms;
                ++gathered;
            }
        }
        const auto now = std::chrono::steady_clock::now();
        const double seconds = std::chrono::duration<double>(now - reported).count();
        if (seconds < 1 || !gathered) return;
        std::fprintf(stderr, "[onyx] Fog blur: %.3f ms a pass on the GPU, %d passes in %.2f s; "
                     "%ux%u, %d halvings, %.2f texel spacing.\n",
                     gathered_ms / gathered, gathered, seconds, width, height,
                     scale.levels, static_cast<double>(scale.spread));
        reported = now;
        gathered_ms = 0;
        gathered = 0;
    }
    void shutdown() {
        for (auto& slot : depth_slots)
            if (slot.texture) ImGui_ImplVulkan_RemoveTexture(slot.texture);
        depth_slots.clear();
        next = 0;
        if (timers) vkDestroyQueryPool(config.device, timers, nullptr);
        timers = VK_NULL_HANDLE;
        timing = false;
        timed.clear();
        gathered_ms = 0;
        gathered = 0;
        if (probe) vkDestroyBuffer(config.device, probe, nullptr);
        if (probe_memory) vkFreeMemory(config.device, probe_memory, nullptr);
        probe = VK_NULL_HANDLE;
        probe_memory = VK_NULL_HANDLE;
        probe_mapped = nullptr;
        probe_frames = 0;
        debugging = false;
        backdrop.shutdown();
        if (pipeline) vkDestroyPipeline(config.device, pipeline, nullptr);
        if (vertex) vkDestroyShaderModule(config.device, vertex, nullptr);
        if (fragment) vkDestroyShaderModule(config.device, fragment, nullptr);
        if (layout) vkDestroyPipelineLayout(config.device, layout, nullptr);
        if (descriptor_layout) vkDestroyDescriptorSetLayout(config.device, descriptor_layout, nullptr);
        if (depth_sampler) vkDestroySampler(config.device, depth_sampler, nullptr);
        pipeline = VK_NULL_HANDLE;
        vertex = fragment = VK_NULL_HANDLE;
        layout = VK_NULL_HANDLE;
        descriptor_layout = VK_NULL_HANDLE;
        depth_sampler = VK_NULL_HANDLE;
    }


    void record(VkCommandBuffer commands, VkImage color, VkImageView color_view, VkImageView depth_view,
                uint32_t width, uint32_t height, const FogBlurPass& pass, VkImage depth = VK_NULL_HANDLE) {
        if (debugging && probe_mapped) {


            if (probe_frames == 1) {
                const float sample = *probe_mapped;
                std::fprintf(stderr, "[onyx] Fog probe: depth=%.6f range=%.2f blocks; near=%.4f far=%.1f "
                    "(m22=%.8f m32=%.8f) band=%.0f..%.0f\n", sample,
                    static_cast<double>(pass.depth_scale / (sample + pass.depth_offset)),
                    static_cast<double>(pass.near_plane), static_cast<double>(pass.far_plane),
                    static_cast<double>(pass.depth_offset), static_cast<double>(pass.depth_scale),
                    static_cast<double>(pass.start), static_cast<double>(pass.full));
            }
            if (probe_frames < 2) ++probe_frames;
        }
        const size_t index = next % depth_slots.size();
        auto& slot = depth_slots[index];
        if (timing) {


            collect(index, width, height, pass.scale);
            vkCmdResetQueryPool(commands, timers, static_cast<uint32_t>(index) * 2, 2);


            vkCmdWriteTimestamp(commands, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, timers,
                                static_cast<uint32_t>(index) * 2);
            timed[index] = true;
        }
        if (slot.view != depth_view) {
            if (slot.texture) ImGui_ImplVulkan_RemoveTexture(slot.texture);

            slot.texture = ImGui_ImplVulkan_AddTexture(depth_sampler, depth_view, VK_IMAGE_LAYOUT_GENERAL);
            slot.view = slot.texture ? depth_view : VK_NULL_HANDLE;
            if (!slot.texture) throw std::runtime_error("Unable to allocate a fog depth descriptor");
        }
        ++next;






        auto blurred = reinterpret_cast<VkDescriptorSet>(
            static_cast<uintptr_t>(backdrop.record(commands, color, width, height,
                                  pass.scale.spread, 0, pass.scale.levels)));


        VkMemoryBarrier written{};
        written.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
        written.srcAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT | VK_ACCESS_MEMORY_WRITE_BIT;
        written.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
        vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
            0, 1, &written, 0, nullptr, 0, nullptr);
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
        const VkDescriptorSet sets[]{blurred, slot.texture};
        vkCmdBindDescriptorSets(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 0, 2, sets, 0, nullptr);
        const Constants constants{{pass.red, pass.green, pass.blue, pass.alpha},
                                  {pass.depth_scale, pass.depth_offset},
                                  {pass.start, pass.full},
                                  pass.visibility};
        vkCmdPushConstants(commands, layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(constants), &constants);
        vkCmdDraw(commands, 3, 1, 0, 0);
        vkCmdEndRenderingKHR(commands);
        if (debugging && probe && depth && probe_frames < 2) {
            VkMemoryBarrier ready{};
            ready.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
            ready.srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT;
            ready.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
            vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
                0, 1, &ready, 0, nullptr, 0, nullptr);
            VkBufferImageCopy texel{};
            texel.imageSubresource = {VK_IMAGE_ASPECT_DEPTH_BIT, 0, 0, 1};
            texel.imageOffset = {static_cast<int32_t>(width / 2), static_cast<int32_t>(height / 2), 0};
            texel.imageExtent = {1, 1, 1};
            vkCmdCopyImageToBuffer(commands, depth, VK_IMAGE_LAYOUT_GENERAL, probe, 1, &texel);
        }

        VkMemoryBarrier done{};
        done.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
        done.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
        done.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT |
            VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_TRANSFER_READ_BIT;
        vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
            VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 1, &done, 0, nullptr, 0, nullptr);
        if (timing)
            vkCmdWriteTimestamp(commands, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, timers,
                                static_cast<uint32_t>(index) * 2 + 1);
    }
};
}
