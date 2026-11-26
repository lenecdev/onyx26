#pragma once
#include "onyx/api.h"
#include "imgui.h"
#include "imgui_impl_vulkan.h"
#include "target_esp/swarm.hpp"
#include "target_swarm_spv.hpp"
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <vector>

namespace onyx {
















class TargetEspPass {
    OnyxVulkanConfig config{};
    VkFormat format{};
    VkPipelineLayout layout{};
    VkPipeline pipeline{};
    VkShaderModule vertex{}, fragment{};
    VkDescriptorSetLayout descriptor_layout{};
    VkSampler depth_sampler{};
    VkPhysicalDeviceMemoryProperties memory{};



    struct DepthCopy {
        VkImage image{};
        VkDeviceMemory memory{};
        VkImageView view{};
        VkDescriptorSet texture{};
        VkFormat format{};
        uint32_t width{}, height{};
        bool initialized{};
    };
    std::vector<DepthCopy> copies;


    DepthCopy stand_in;
    size_t next_copy{};
    int fresh = -1;
    int last = -1;
    float depth_line[2]{};




    bool timing{};
    VkQueryPool timers{};
    double timestamp_ms{};
    std::vector<bool> timed;
    size_t next{};
    double gathered_ms{};
    int gathered{};
    int gathered_blobs{};
    std::chrono::steady_clock::time_point reported{};
#define DISPATCH(name) PFN_##name name{}
    DISPATCH(vkCreatePipelineLayout); DISPATCH(vkDestroyPipelineLayout);
    DISPATCH(vkCreateShaderModule); DISPATCH(vkDestroyShaderModule);
    DISPATCH(vkCreateGraphicsPipelines); DISPATCH(vkDestroyPipeline);
    DISPATCH(vkCmdBeginRenderingKHR); DISPATCH(vkCmdEndRenderingKHR);
    DISPATCH(vkCmdBindPipeline); DISPATCH(vkCmdSetViewport); DISPATCH(vkCmdSetScissor);
    DISPATCH(vkCmdPushConstants); DISPATCH(vkCmdDraw); DISPATCH(vkCmdPipelineBarrier);
    DISPATCH(vkCreateQueryPool); DISPATCH(vkDestroyQueryPool);
    DISPATCH(vkCmdResetQueryPool); DISPATCH(vkCmdWriteTimestamp);
    DISPATCH(vkGetQueryPoolResults);
    DISPATCH(vkCreateDescriptorSetLayout); DISPATCH(vkDestroyDescriptorSetLayout);
    DISPATCH(vkCreateSampler); DISPATCH(vkDestroySampler);
    DISPATCH(vkCreateImage); DISPATCH(vkDestroyImage);
    DISPATCH(vkGetImageMemoryRequirements); DISPATCH(vkAllocateMemory); DISPATCH(vkFreeMemory);
    DISPATCH(vkBindImageMemory); DISPATCH(vkCreateImageView); DISPATCH(vkDestroyImageView);
    DISPATCH(vkCmdCopyImage); DISPATCH(vkCmdBindDescriptorSets);
#undef DISPATCH
    static void check(VkResult result) {
        if (result != VK_SUCCESS) throw std::runtime_error("Target ESP pass Vulkan creation failed");
    }
public:






    struct Constants {
        float quad[4];
        float head[4];
        float tail[4];
        float tint[4];
        float shape[2];
        float inverse_display[2];
        float depth[4];
        float depth_line[2];
        float waist[2];
    };
    static_assert(sizeof(Constants) == 112, "The push block must stay under Vulkan's 128-byte floor");
    bool ready() const { return pipeline != VK_NULL_HANDLE; }
    void init(const OnyxVulkanConfig& c, VkFormat color_format) {
        config = c;
        format = color_format;
#define LOAD(name) name = reinterpret_cast<PFN_##name>(c.get_device_proc_addr(c.device, #name)); \
        if (!name) throw std::runtime_error("Missing Target ESP dispatch: " #name)
        LOAD(vkCreatePipelineLayout); LOAD(vkDestroyPipelineLayout);
        LOAD(vkCreateShaderModule); LOAD(vkDestroyShaderModule);
        LOAD(vkCreateGraphicsPipelines); LOAD(vkDestroyPipeline);
        LOAD(vkCmdBeginRenderingKHR); LOAD(vkCmdEndRenderingKHR);
        LOAD(vkCmdBindPipeline); LOAD(vkCmdSetViewport); LOAD(vkCmdSetScissor);
        LOAD(vkCmdPushConstants); LOAD(vkCmdDraw); LOAD(vkCmdPipelineBarrier);
        LOAD(vkCreateQueryPool); LOAD(vkDestroyQueryPool);
        LOAD(vkCmdResetQueryPool); LOAD(vkCmdWriteTimestamp);
        LOAD(vkGetQueryPoolResults);
        LOAD(vkCreateDescriptorSetLayout); LOAD(vkDestroyDescriptorSetLayout);
        LOAD(vkCreateSampler); LOAD(vkDestroySampler);
        LOAD(vkCreateImage); LOAD(vkDestroyImage);
        LOAD(vkGetImageMemoryRequirements); LOAD(vkAllocateMemory); LOAD(vkFreeMemory);
        LOAD(vkBindImageMemory); LOAD(vkCreateImageView); LOAD(vkDestroyImageView);
        LOAD(vkCmdCopyImage); LOAD(vkCmdBindDescriptorSets);
#undef LOAD
        auto properties = reinterpret_cast<PFN_vkGetPhysicalDeviceMemoryProperties>(
            c.get_instance_proc_addr(c.instance, "vkGetPhysicalDeviceMemoryProperties"));
        if (!properties) throw std::runtime_error("Missing Target ESP dispatch: vkGetPhysicalDeviceMemoryProperties");
        properties(c.physical_device, &memory);
        copies.resize(c.image_count ? c.image_count : 2);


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
        VkPushConstantRange constants{VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
                                      0, sizeof(Constants)};
        VkPipelineLayoutCreateInfo pipeline_layout{};
        pipeline_layout.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        pipeline_layout.setLayoutCount = 1;
        pipeline_layout.pSetLayouts = &descriptor_layout;
        pipeline_layout.pushConstantRangeCount = 1;
        pipeline_layout.pPushConstantRanges = &constants;
        check(vkCreatePipelineLayout(c.device, &pipeline_layout, nullptr, &layout));
        VkShaderModuleCreateInfo shader{};
        shader.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
        shader.codeSize = sizeof(target_swarm_vert);
        shader.pCode = target_swarm_vert;
        check(vkCreateShaderModule(c.device, &shader, nullptr, &vertex));
        shader.codeSize = sizeof(target_swarm_frag);
        shader.pCode = target_swarm_frag;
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
        assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;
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








        attachment.srcColorBlendFactor = VK_BLEND_FACTOR_ONE;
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
        start_timing(c);
    }
private:


    void start_timing(const OnyxVulkanConfig& c) {
#if !ONYX_DIAGNOSTICS
        return;
#endif
        const char* wanted = std::getenv("ONYX_TARGET_ESP_TIMING");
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
            std::fprintf(stderr, "[onyx] Target ESP timing unavailable: this queue keeps no timestamps.\n");
            return;
        }



        const uint32_t slots = c.image_count ? c.image_count : 2;
        VkQueryPoolCreateInfo pool{};
        pool.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO;
        pool.queryType = VK_QUERY_TYPE_TIMESTAMP;
        pool.queryCount = slots * 2;
        if (vkCreateQueryPool(c.device, &pool, nullptr, &timers) != VK_SUCCESS) return;
        timestamp_ms = static_cast<double>(properties.limits.timestampPeriod) / 1e6;
        timed.assign(slots, false);
        reported = std::chrono::steady_clock::now();
        timing = true;
    }
    void collect(size_t slot, int blobs) {
        if (timed[slot]) {
            uint64_t stamps[2]{};
            if (vkGetQueryPoolResults(config.device, timers, static_cast<uint32_t>(slot) * 2, 2,
                    sizeof(stamps), stamps, sizeof(uint64_t),
                    VK_QUERY_RESULT_64_BIT) == VK_SUCCESS && stamps[1] > stamps[0]) {
                gathered_ms += static_cast<double>(stamps[1] - stamps[0]) * timestamp_ms;
                ++gathered;
                gathered_blobs += blobs;
            }
        }
        const auto now = std::chrono::steady_clock::now();
        const double seconds = std::chrono::duration<double>(now - reported).count();
        if (seconds < 1 || !gathered) return;
        std::fprintf(stderr, "[onyx] Target ESP: %.3f ms a pass on the GPU, %d passes in %.2f s, "
                     "%.1f blobs a pass.\n", gathered_ms / gathered, gathered, seconds,
                     static_cast<double>(gathered_blobs) / gathered);
        reported = now;
        gathered_ms = 0;
        gathered = 0;
        gathered_blobs = 0;
    }
public:
    void shutdown() {
        for (auto& copy : copies) destroy(copy);
        copies.clear();
        destroy(stand_in);
        next_copy = 0;
        fresh = last = -1;
        if (depth_sampler) vkDestroySampler(config.device, depth_sampler, nullptr);
        if (descriptor_layout) vkDestroyDescriptorSetLayout(config.device, descriptor_layout, nullptr);
        depth_sampler = VK_NULL_HANDLE;
        descriptor_layout = VK_NULL_HANDLE;
        if (timers) vkDestroyQueryPool(config.device, timers, nullptr);
        timers = VK_NULL_HANDLE;
        timing = false;
        timed.clear();
        next = 0;
        gathered_ms = 0;
        gathered = gathered_blobs = 0;
        if (pipeline) vkDestroyPipeline(config.device, pipeline, nullptr);
        if (vertex) vkDestroyShaderModule(config.device, vertex, nullptr);
        if (fragment) vkDestroyShaderModule(config.device, fragment, nullptr);
        if (layout) vkDestroyPipelineLayout(config.device, layout, nullptr);
        pipeline = VK_NULL_HANDLE;
        vertex = fragment = VK_NULL_HANDLE;
        layout = VK_NULL_HANDLE;
    }
private:
    void destroy(DepthCopy& copy) {
        if (copy.texture) ImGui_ImplVulkan_RemoveTexture(copy.texture);
        if (copy.view) vkDestroyImageView(config.device, copy.view, nullptr);
        if (copy.image) vkDestroyImage(config.device, copy.image, nullptr);
        if (copy.memory) vkFreeMemory(config.device, copy.memory, nullptr);
        copy = {};
    }


    void prepare(DepthCopy& copy, VkFormat depth_format, uint32_t width, uint32_t height) {
        if (copy.image && copy.format == depth_format && copy.width == width && copy.height == height)
            return;
        destroy(copy);
        try {
            VkImageCreateInfo info{};
            info.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
            info.imageType = VK_IMAGE_TYPE_2D;
            info.format = depth_format;
            info.extent = {width, height, 1};
            info.mipLevels = info.arrayLayers = 1;
            info.samples = VK_SAMPLE_COUNT_1_BIT;
            info.tiling = VK_IMAGE_TILING_OPTIMAL;
            info.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
            check(vkCreateImage(config.device, &info, nullptr, &copy.image));
            VkMemoryRequirements requirements{};
            vkGetImageMemoryRequirements(config.device, copy.image, &requirements);
            uint32_t type = 0;
            while (type < memory.memoryTypeCount && (!(requirements.memoryTypeBits & (1u << type)) ||
                !(memory.memoryTypes[type].propertyFlags & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT))) ++type;
            if (type == memory.memoryTypeCount) throw std::runtime_error("No Target ESP depth memory type");
            VkMemoryAllocateInfo allocation{};
            allocation.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
            allocation.allocationSize = requirements.size;
            allocation.memoryTypeIndex = type;
            check(vkAllocateMemory(config.device, &allocation, nullptr, &copy.memory));
            check(vkBindImageMemory(config.device, copy.image, copy.memory, 0));
            VkImageViewCreateInfo view{};
            view.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
            view.image = copy.image;
            view.viewType = VK_IMAGE_VIEW_TYPE_2D;
            view.format = depth_format;
            view.subresourceRange = {VK_IMAGE_ASPECT_DEPTH_BIT, 0, 1, 0, 1};
            check(vkCreateImageView(config.device, &view, nullptr, &copy.view));
            copy.texture = ImGui_ImplVulkan_AddTexture(depth_sampler, copy.view, VK_IMAGE_LAYOUT_GENERAL);
            if (!copy.texture) throw std::runtime_error("Unable to allocate a Target ESP depth descriptor");
        } catch (...) {
            destroy(copy);
            throw;
        }
        copy.format = depth_format;
        copy.width = width;
        copy.height = height;
    }
    static bool has_stencil(VkFormat format) {
        return format == VK_FORMAT_D16_UNORM_S8_UINT || format == VK_FORMAT_D24_UNORM_S8_UINT ||
            format == VK_FORMAT_D32_SFLOAT_S8_UINT;
    }
public:



    void snapshot(VkCommandBuffer commands, VkImage depth, VkFormat depth_format,
                  uint32_t width, uint32_t height, float m22, float m32) {
        const size_t index = next_copy % copies.size();
        auto& copy = copies[index];
        prepare(copy, depth_format, width, height);
        const VkImageAspectFlags aspect = VK_IMAGE_ASPECT_DEPTH_BIT;



        VkMemoryBarrier written{};
        written.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
        written.srcAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT | VK_ACCESS_MEMORY_WRITE_BIT;
        written.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT | VK_ACCESS_TRANSFER_WRITE_BIT;
        VkImageMemoryBarrier layout_change{};
        layout_change.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        layout_change.srcAccessMask = VK_ACCESS_SHADER_READ_BIT;
        layout_change.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        layout_change.oldLayout = copy.initialized ? VK_IMAGE_LAYOUT_GENERAL : VK_IMAGE_LAYOUT_UNDEFINED;
        layout_change.newLayout = VK_IMAGE_LAYOUT_GENERAL;
        layout_change.srcQueueFamilyIndex = layout_change.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        layout_change.image = copy.image;
        layout_change.subresourceRange = {static_cast<VkImageAspectFlags>(
            aspect | (has_stencil(depth_format) ? VK_IMAGE_ASPECT_STENCIL_BIT : 0)), 0, 1, 0, 1};
        vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
            0, 1, &written, 0, nullptr, 1, &layout_change);
        copy.initialized = true;
        VkImageCopy region{};
        region.srcSubresource = {aspect, 0, 0, 1};
        region.dstSubresource = {aspect, 0, 0, 1};
        region.extent = {width, height, 1};
        vkCmdCopyImage(commands, depth, VK_IMAGE_LAYOUT_GENERAL, copy.image, VK_IMAGE_LAYOUT_GENERAL,
                       1, &region);


        VkMemoryBarrier copied{};
        copied.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
        copied.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT | VK_ACCESS_TRANSFER_READ_BIT;
        copied.dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT |
            VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT | VK_ACCESS_TRANSFER_WRITE_BIT;
        vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
            0, 1, &copied, 0, nullptr, 0, nullptr);
        fresh = last = static_cast<int>(index);
        ++next_copy;
        depth_line[0] = m32;
        depth_line[1] = m22;
    }


    void drop_depth() { fresh = -1; }

    void record(VkCommandBuffer commands, VkImageView color_view, uint32_t width, uint32_t height,
                const target_esp::Swarm& swarm) {


        const int depth_slot = fresh;
        fresh = -1;
        if (swarm.count <= 0) return;



        const bool occlude = depth_slot >= 0 && swarm.occluder_from > 0
            && copies[static_cast<size_t>(depth_slot)].width == width
            && copies[static_cast<size_t>(depth_slot)].height == height;
        if (last < 0 && !stand_in.initialized) {
            prepare(stand_in, VK_FORMAT_D32_SFLOAT, 1, 1);
            VkImageMemoryBarrier layout_change{};
            layout_change.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
            layout_change.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
            layout_change.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
            layout_change.newLayout = VK_IMAGE_LAYOUT_GENERAL;
            layout_change.srcQueueFamilyIndex = layout_change.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            layout_change.image = stand_in.image;
            layout_change.subresourceRange = {VK_IMAGE_ASPECT_DEPTH_BIT, 0, 1, 0, 1};
            vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
                VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &layout_change);
            stand_in.initialized = true;
        }
        const VkDescriptorSet depth_set = occlude ? copies[static_cast<size_t>(depth_slot)].texture
            : last >= 0 ? copies[static_cast<size_t>(last)].texture : stand_in.texture;
        const size_t slot = timing && !timed.empty() ? next % timed.size() : 0;
        if (timing) {
            collect(slot, swarm.count);
            vkCmdResetQueryPool(commands, timers, static_cast<uint32_t>(slot) * 2, 2);
            vkCmdWriteTimestamp(commands, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, timers,
                                static_cast<uint32_t>(slot) * 2);
            timed[slot] = true;
            ++next;
        }



        VkMemoryBarrier written{};
        written.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
        written.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_MEMORY_WRITE_BIT;
        written.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
        vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
            VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, 0, 1, &written, 0, nullptr, 0, nullptr);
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
        vkCmdBindDescriptorSets(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 0, 1, &depth_set, 0, nullptr);
        VkViewport viewport{0, 0, static_cast<float>(width), static_cast<float>(height), 0, 1};
        VkRect2D scissor{{0, 0}, {width, height}};
        vkCmdSetViewport(commands, 0, 1, &viewport);
        vkCmdSetScissor(commands, 0, 1, &scissor);
        const float inverse_width = width ? 1.0f / static_cast<float>(width) : 0;
        const float inverse_height = height ? 1.0f / static_cast<float>(height) : 0;
        for (int i = 0; i < swarm.count && i < target_esp::max_blobs; ++i) {
            const auto& blob = swarm.blobs[i];
            const Constants constants{
                {blob.quad_min.x, blob.quad_min.y, blob.quad_max.x, blob.quad_max.y},
                {blob.head.x, blob.head.y, blob.head_radius, blob.reach},
                {blob.bend.x, blob.bend.y, blob.tip.x, blob.tip.y},
                {blob.rgb[0], blob.rgb[1], blob.rgb[2], blob.alpha},
                {blob.tip_radius, blob.glow},
                {inverse_width, inverse_height},
                {blob.distance, blob.tip_distance, blob.thickness, occlude ? swarm.occluder_from : -1.0f},
                {depth_line[0], depth_line[1]},
                {blob.waist_distance, 0}};
            vkCmdPushConstants(commands, layout,
                               VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
                               0, sizeof(constants), &constants);
            vkCmdDraw(commands, 4, 1, 0, 0);
        }
        vkCmdEndRenderingKHR(commands);

        VkMemoryBarrier done{};
        done.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
        done.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
        done.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT |
            VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_TRANSFER_READ_BIT;
        vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
            VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 1, &done, 0, nullptr, 0, nullptr);
        if (timing)
            vkCmdWriteTimestamp(commands, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, timers,
                                static_cast<uint32_t>(slot) * 2 + 1);
    }
};
}
