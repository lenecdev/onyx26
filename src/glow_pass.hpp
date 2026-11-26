#pragma once
#include "onyx/api.h"
#include "imgui.h"
#include "imgui_impl_vulkan.h"
#include "glow_blur_spv.hpp"
#include "glow_composite_spv.hpp"
#include "glow_fill_spv.hpp"
#include "hand_aura_spv.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <vector>

namespace onyx {















class GlowPass {


    struct Image {
        VkImage image{}; VkDeviceMemory memory{}; VkImageView view{}; VkDescriptorSet texture{};
    };




    struct Slot {
        VkImageView mask_view{}; VkDescriptorSet mask_texture{};
        Image blurx, halo;
        uint32_t width{}, height{};


        Image farx, far;
        uint32_t far_width{}, far_height{};
    };


    static constexpr VkFormat halo_format = VK_FORMAT_R8G8B8A8_UNORM;
    OnyxVulkanConfig config{};
    VkFormat format{};
    VkPhysicalDeviceMemoryProperties memory{};
    VkDescriptorSetLayout descriptor_layout{};




    VkPipelineLayout layout{};
    VkPipeline blur_pipeline{}, composite_pipeline{}, fill_pipeline{}, flare_pipeline{};
    VkShaderModule blur_vertex{}, blur_fragment{};
    VkShaderModule composite_vertex{}, composite_fragment{};
    VkShaderModule fill_vertex{}, fill_fragment{};
    VkShaderModule flare_vertex{}, flare_fragment{};
    VkSampler sampler{};
    std::vector<Slot> slots;
    size_t next{};



    bool timing{};
    VkQueryPool timers{};
    double timestamp_ms{};
    std::vector<bool> timed;
    double gathered_ms{};
    int gathered{};
    std::chrono::steady_clock::time_point reported{};
#define DISPATCH(name) PFN_##name name{}
    DISPATCH(vkCreateDescriptorSetLayout); DISPATCH(vkDestroyDescriptorSetLayout);
    DISPATCH(vkCreatePipelineLayout); DISPATCH(vkDestroyPipelineLayout);
    DISPATCH(vkCreateShaderModule); DISPATCH(vkDestroyShaderModule);
    DISPATCH(vkCreateGraphicsPipelines); DISPATCH(vkDestroyPipeline);
    DISPATCH(vkCreateSampler); DISPATCH(vkDestroySampler);
    DISPATCH(vkCreateImage); DISPATCH(vkDestroyImage);
    DISPATCH(vkGetImageMemoryRequirements); DISPATCH(vkAllocateMemory);
    DISPATCH(vkFreeMemory); DISPATCH(vkBindImageMemory);
    DISPATCH(vkCreateImageView); DISPATCH(vkDestroyImageView);
    DISPATCH(vkCmdBeginRenderingKHR); DISPATCH(vkCmdEndRenderingKHR);
    DISPATCH(vkCmdBindPipeline); DISPATCH(vkCmdBindDescriptorSets);
    DISPATCH(vkCmdSetViewport); DISPATCH(vkCmdSetScissor);
    DISPATCH(vkCmdPushConstants); DISPATCH(vkCmdDraw); DISPATCH(vkCmdPipelineBarrier);
    DISPATCH(vkCreateQueryPool); DISPATCH(vkDestroyQueryPool);
    DISPATCH(vkCmdResetQueryPool); DISPATCH(vkCmdWriteTimestamp);
    DISPATCH(vkGetQueryPoolResults);
#undef DISPATCH
    static void check(VkResult result) {
        if (result != VK_SUCCESS) throw std::runtime_error("Glow pass Vulkan creation failed");
    }
public:


    struct Constants {
        float direction[2];
        float in_size[2];
        float radius;
        float intensity;
        float time;
        float edge;
        float centre[4];
    };
    static constexpr int outline_mode = 0, fill_mode = 1, flare_mode = 2;
    static constexpr int no_blend = 0, alpha_blend = 1, screen_blend = 2;
    bool ready() const { return composite_pipeline != VK_NULL_HANDLE; }
private:
    VkPipeline create_pipeline(const uint32_t* vertex_code, size_t vertex_size,
                               const uint32_t* fragment_code, size_t fragment_size,
                               VkShaderModule& vertex, VkShaderModule& fragment,
                               VkFormat target, int blend_mode) {
        VkShaderModuleCreateInfo shader{};
        shader.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
        shader.codeSize = vertex_size;
        shader.pCode = vertex_code;
        check(vkCreateShaderModule(config.device, &shader, nullptr, &vertex));
        shader.codeSize = fragment_size;
        shader.pCode = fragment_code;
        check(vkCreateShaderModule(config.device, &shader, nullptr, &fragment));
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
        if (blend_mode == screen_blend) {



            attachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                VK_COLOR_COMPONENT_B_BIT;
            attachment.blendEnable = VK_TRUE;
            attachment.srcColorBlendFactor = VK_BLEND_FACTOR_ONE;
            attachment.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_COLOR;
            attachment.colorBlendOp = VK_BLEND_OP_ADD;
            attachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
            attachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
            attachment.alphaBlendOp = VK_BLEND_OP_ADD;
        } else if (blend_mode == alpha_blend) {



            attachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                VK_COLOR_COMPONENT_B_BIT;
            attachment.blendEnable = VK_TRUE;
            attachment.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
            attachment.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
            attachment.colorBlendOp = VK_BLEND_OP_ADD;
            attachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
            attachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
            attachment.alphaBlendOp = VK_BLEND_OP_ADD;
        } else {


            attachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
        }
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
        rendering.pColorAttachmentFormats = &target;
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
        VkPipeline created{};
        check(vkCreateGraphicsPipelines(config.device, VK_NULL_HANDLE, 1, &info, nullptr, &created));
        return created;
    }
    Image create_image(uint32_t width, uint32_t height) {
        Image target{};
        try {
            VkImageCreateInfo info{};
            info.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
            info.imageType = VK_IMAGE_TYPE_2D;
            info.format = halo_format;
            info.extent = {width, height, 1};
            info.mipLevels = info.arrayLayers = 1;
            info.samples = VK_SAMPLE_COUNT_1_BIT;
            info.tiling = VK_IMAGE_TILING_OPTIMAL;
            info.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
            check(vkCreateImage(config.device, &info, nullptr, &target.image));
            VkMemoryRequirements requirements{};
            vkGetImageMemoryRequirements(config.device, target.image, &requirements);
            uint32_t type = 0;
            while (type < memory.memoryTypeCount && (!(requirements.memoryTypeBits & (1u << type)) ||
                !(memory.memoryTypes[type].propertyFlags & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT))) ++type;
            if (type == memory.memoryTypeCount) throw std::runtime_error("No glow image memory type");
            VkMemoryAllocateInfo allocation{};
            allocation.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
            allocation.allocationSize = requirements.size;
            allocation.memoryTypeIndex = type;
            check(vkAllocateMemory(config.device, &allocation, nullptr, &target.memory));
            check(vkBindImageMemory(config.device, target.image, target.memory, 0));
            VkImageViewCreateInfo view{};
            view.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
            view.image = target.image;
            view.viewType = VK_IMAGE_VIEW_TYPE_2D;
            view.format = halo_format;
            view.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
            check(vkCreateImageView(config.device, &view, nullptr, &target.view));
            target.texture = ImGui_ImplVulkan_AddTexture(sampler, target.view,
                                                        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
            if (!target.texture) throw std::runtime_error("Unable to allocate a glow descriptor");
        } catch (...) {

            destroy_image(target);
            throw;
        }
        return target;
    }
    void destroy_image(Image& target) {
        if (target.texture) ImGui_ImplVulkan_RemoveTexture(target.texture);
        if (target.view) vkDestroyImageView(config.device, target.view, nullptr);
        if (target.image) vkDestroyImage(config.device, target.image, nullptr);
        if (target.memory) vkFreeMemory(config.device, target.memory, nullptr);
        target = {};
    }
    void destroy_slot(Slot& slot) {
        if (slot.mask_texture) ImGui_ImplVulkan_RemoveTexture(slot.mask_texture);
        slot.mask_texture = VK_NULL_HANDLE;
        slot.mask_view = VK_NULL_HANDLE;
        destroy_image(slot.blurx);
        destroy_image(slot.halo);
        destroy_image(slot.farx);
        destroy_image(slot.far);
        slot.width = slot.height = 0;
        slot.far_width = slot.far_height = 0;
    }
public:
    void init(const OnyxVulkanConfig& c, VkFormat color_format) {
        config = c;
        format = color_format;
#define LOAD(name) name = reinterpret_cast<PFN_##name>(c.get_device_proc_addr(c.device, #name)); \
        if (!name) throw std::runtime_error("Missing glow pass dispatch: " #name)
        LOAD(vkCreateDescriptorSetLayout); LOAD(vkDestroyDescriptorSetLayout);
        LOAD(vkCreatePipelineLayout); LOAD(vkDestroyPipelineLayout);
        LOAD(vkCreateShaderModule); LOAD(vkDestroyShaderModule);
        LOAD(vkCreateGraphicsPipelines); LOAD(vkDestroyPipeline);
        LOAD(vkCreateSampler); LOAD(vkDestroySampler);
        LOAD(vkCreateImage); LOAD(vkDestroyImage); LOAD(vkGetImageMemoryRequirements);
        LOAD(vkAllocateMemory); LOAD(vkFreeMemory); LOAD(vkBindImageMemory);
        LOAD(vkCreateImageView); LOAD(vkDestroyImageView);
        LOAD(vkCmdBeginRenderingKHR); LOAD(vkCmdEndRenderingKHR);
        LOAD(vkCmdBindPipeline); LOAD(vkCmdBindDescriptorSets);
        LOAD(vkCmdSetViewport); LOAD(vkCmdSetScissor);
        LOAD(vkCmdPushConstants); LOAD(vkCmdDraw); LOAD(vkCmdPipelineBarrier);
        LOAD(vkCreateQueryPool); LOAD(vkDestroyQueryPool);
        LOAD(vkCmdResetQueryPool); LOAD(vkCmdWriteTimestamp);
        LOAD(vkGetQueryPoolResults);
#undef LOAD
        auto memory_properties = reinterpret_cast<PFN_vkGetPhysicalDeviceMemoryProperties>(
            c.get_instance_proc_addr(c.instance, "vkGetPhysicalDeviceMemoryProperties"));
        if (!memory_properties) throw std::runtime_error("Missing glow pass memory properties");
        memory_properties(c.physical_device, &memory);




        VkSamplerCreateInfo sampling{};
        sampling.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
        sampling.magFilter = sampling.minFilter = VK_FILTER_LINEAR;
        sampling.addressModeU = sampling.addressModeV = sampling.addressModeW =
            VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        check(vkCreateSampler(c.device, &sampling, nullptr, &sampler));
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


        VkDescriptorSetLayout sets[3]{descriptor_layout, descriptor_layout, descriptor_layout};
        VkPipelineLayoutCreateInfo pipeline_layout{};
        pipeline_layout.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        pipeline_layout.setLayoutCount = 3;
        pipeline_layout.pSetLayouts = sets;
        pipeline_layout.pushConstantRangeCount = 1;
        pipeline_layout.pPushConstantRanges = &constants;
        check(vkCreatePipelineLayout(c.device, &pipeline_layout, nullptr, &layout));
        blur_pipeline = create_pipeline(glow_blur_vert, sizeof(glow_blur_vert),
                                        glow_blur_frag, sizeof(glow_blur_frag),
                                        blur_vertex, blur_fragment, halo_format, no_blend);
        composite_pipeline = create_pipeline(glow_composite_vert, sizeof(glow_composite_vert),
                                             glow_composite_frag, sizeof(glow_composite_frag),
                                             composite_vertex, composite_fragment, format, alpha_blend);
        fill_pipeline = create_pipeline(glow_fill_vert, sizeof(glow_fill_vert),
                                        glow_fill_frag, sizeof(glow_fill_frag),
                                        fill_vertex, fill_fragment, format, alpha_blend);
        flare_pipeline = create_pipeline(hand_aura_vert, sizeof(hand_aura_vert),
                                         hand_aura_frag, sizeof(hand_aura_frag),
                                         flare_vertex, flare_fragment, format, screen_blend);
        slots.resize(c.image_count);
        start_timing(c);
    }
    void start_timing(const OnyxVulkanConfig& c) {
#if !ONYX_DIAGNOSTICS
        return;
#endif
        const char* wanted = std::getenv("ONYX_GLOW_TIMING");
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
            std::fprintf(stderr, "[onyx] Glow timing unavailable: this queue keeps no timestamps.\n");
            return;
        }
        VkQueryPoolCreateInfo pool{};
        pool.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO;
        pool.queryType = VK_QUERY_TYPE_TIMESTAMP;
        pool.queryCount = static_cast<uint32_t>(slots.size()) * 2;
        if (vkCreateQueryPool(c.device, &pool, nullptr, &timers) != VK_SUCCESS) return;
        timestamp_ms = static_cast<double>(properties.limits.timestampPeriod) / 1e6;
        timed.assign(slots.size(), false);
        reported = std::chrono::steady_clock::now();
        timing = true;
    }


    void collect(size_t slot, uint32_t width, uint32_t height, int mode, float radius) {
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
        std::fprintf(stderr, "[onyx] Glow: %.3f ms a frame on the GPU, %d frames in %.2f s; "
                     "%ux%u, %s at radius %.0f.\n", gathered_ms / gathered, gathered, seconds,
                     width, height, mode == fill_mode ? "fill" : mode == flare_mode ? "flare" : "outline",
                     static_cast<double>(radius));
        reported = now;
        gathered_ms = 0;
        gathered = 0;
    }
    void shutdown() {
        for (auto& slot : slots) destroy_slot(slot);
        slots.clear();
        next = 0;
        if (timers) vkDestroyQueryPool(config.device, timers, nullptr);
        timers = VK_NULL_HANDLE;
        timing = false;
        timed.clear();
        gathered_ms = 0;
        gathered = 0;
        for (auto* pipeline : {&blur_pipeline, &composite_pipeline, &fill_pipeline, &flare_pipeline}) {
            if (*pipeline) vkDestroyPipeline(config.device, *pipeline, nullptr);
            *pipeline = VK_NULL_HANDLE;
        }
        for (auto* module : {&blur_vertex, &blur_fragment, &composite_vertex, &composite_fragment,
                             &fill_vertex, &fill_fragment, &flare_vertex, &flare_fragment}) {
            if (*module) vkDestroyShaderModule(config.device, *module, nullptr);
            *module = VK_NULL_HANDLE;
        }
        if (layout) vkDestroyPipelineLayout(config.device, layout, nullptr);
        if (descriptor_layout) vkDestroyDescriptorSetLayout(config.device, descriptor_layout, nullptr);
        if (sampler) vkDestroySampler(config.device, sampler, nullptr);
        layout = VK_NULL_HANDLE;
        descriptor_layout = VK_NULL_HANDLE;
        sampler = VK_NULL_HANDLE;
    }
    void record(VkCommandBuffer commands, VkImageView mask_view, VkImageView color_view,
                uint32_t width, uint32_t height, const OnyxGlow& glow, float edge = 1) {
        const bool fill = glow.mode == fill_mode;
        const uint32_t half_width = std::max(1u, width / 2);
        const uint32_t half_height = std::max(1u, height / 2);
        const bool flare = glow.mode == flare_mode;
        const uint32_t far_width = std::max(1u, width / 4);
        const uint32_t far_height = std::max(1u, height / 4);
        const size_t index = next % slots.size();
        auto& slot = slots[index];
        if (timing) {


            collect(index, width, height, glow.mode, glow.radius);
            vkCmdResetQueryPool(commands, timers, static_cast<uint32_t>(index) * 2, 2);


            vkCmdWriteTimestamp(commands, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, timers,
                                static_cast<uint32_t>(index) * 2);
            timed[index] = true;
        }
        if (slot.mask_view != mask_view) {
            if (slot.mask_texture) ImGui_ImplVulkan_RemoveTexture(slot.mask_texture);

            slot.mask_texture = ImGui_ImplVulkan_AddTexture(sampler, mask_view, VK_IMAGE_LAYOUT_GENERAL);
            slot.mask_view = slot.mask_texture ? mask_view : VK_NULL_HANDLE;
            if (!slot.mask_texture) throw std::runtime_error("Unable to allocate a glow mask descriptor");
        }


        if (!fill && (slot.width != half_width || slot.height != half_height)) {
            auto blurx = create_image(half_width, half_height);
            Image halo{};
            try {
                halo = create_image(half_width, half_height);
            } catch (...) {
                destroy_image(blurx);
                throw;
            }


            destroy_image(slot.blurx);
            destroy_image(slot.halo);
            slot.blurx = blurx;
            slot.halo = halo;
            slot.width = half_width;
            slot.height = half_height;
        }
        if (flare && (slot.far_width != far_width || slot.far_height != far_height)) {
            auto farx = create_image(far_width, far_height);
            Image far{};
            try {
                far = create_image(far_width, far_height);
            } catch (...) {
                destroy_image(farx);
                throw;
            }
            destroy_image(slot.farx);
            destroy_image(slot.far);
            slot.farx = farx;
            slot.far = far;
            slot.far_width = far_width;
            slot.far_height = far_height;
        }
        ++next;


        VkMemoryBarrier written{};
        written.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
        written.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_MEMORY_WRITE_BIT;
        written.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
        vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
            VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 1, &written, 0, nullptr, 0, nullptr);

        Constants constants{};
        constants.intensity = glow.intensity;
        constants.time = glow.time;
        constants.edge = std::clamp(edge, 0.0f, 1.0f);
        for (int i = 0; i < 4; ++i) constants.centre[i] = glow.centre[i];
        constants.in_size[0] = static_cast<float>(width);
        constants.in_size[1] = static_cast<float>(height);

        VkRenderingAttachmentInfo attachment{};
        attachment.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
        attachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        VkRenderingInfo rendering{};
        rendering.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
        rendering.layerCount = rendering.colorAttachmentCount = 1;
        rendering.pColorAttachments = &attachment;
        VkImageMemoryBarrier transition{};
        transition.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        transition.srcQueueFamilyIndex = transition.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        transition.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};




        const auto blur = [&](const Image& target, uint32_t out_width, uint32_t out_height,
                              VkDescriptorSet source, float x, float y, float in_width,
                              float in_height, float radius) {
            transition.image = target.image;
            transition.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
            transition.newLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            transition.srcAccessMask = 0;
            transition.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
            vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, 0, 0, nullptr, 0, nullptr, 1, &transition);
            attachment.imageView = target.view;
            attachment.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            attachment.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
            rendering.renderArea.extent = {out_width, out_height};
            vkCmdBeginRenderingKHR(commands, &rendering);
            vkCmdBindPipeline(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, blur_pipeline);
            VkViewport viewport{0, 0, static_cast<float>(out_width), static_cast<float>(out_height), 0, 1};
            VkRect2D scissor{{0, 0}, {out_width, out_height}};
            vkCmdSetViewport(commands, 0, 1, &viewport);
            vkCmdSetScissor(commands, 0, 1, &scissor);
            vkCmdBindDescriptorSets(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 0, 1,
                                    &source, 0, nullptr);
            constants.direction[0] = x;
            constants.direction[1] = y;
            constants.in_size[0] = in_width;
            constants.in_size[1] = in_height;
            constants.radius = radius;
            vkCmdPushConstants(commands, layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0,
                               sizeof(constants), &constants);
            vkCmdDraw(commands, 3, 1, 0, 0);
            vkCmdEndRenderingKHR(commands);
            transition.oldLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            transition.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
            transition.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
            transition.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
            vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &transition);
        };

        if (flare) {







            constexpr float taps = 20, far = 4.2f;
            const float near_sigma = std::max(1.0f, glow.radius);
            const float far_sigma = near_sigma * std::sqrt(far * far - 1);
            const auto scaled = [&](float sigma) { return taps * 0.8f / sigma; };
            const float fw = static_cast<float>(width), fh = static_cast<float>(height);
            blur(slot.blurx, half_width, half_height, slot.mask_texture, 1, 0,
                 fw * scaled(near_sigma), fh * scaled(near_sigma), taps);
            blur(slot.halo, half_width, half_height, slot.blurx.texture, 0, 1,
                 fw * scaled(near_sigma), fh * scaled(near_sigma), taps);
            blur(slot.farx, far_width, far_height, slot.halo.texture, 1, 0,
                 fw * scaled(far_sigma), fh * scaled(far_sigma), taps);
            blur(slot.far, far_width, far_height, slot.farx.texture, 0, 1,
                 fw * scaled(far_sigma), fh * scaled(far_sigma), taps);
        } else if (!fill) {




            blur(slot.blurx, half_width, half_height, slot.mask_texture, 1, 0,
                 static_cast<float>(width), static_cast<float>(height),
                 std::max(1.0f, glow.radius));
            blur(slot.halo, half_width, half_height, slot.blurx.texture, 0, 1,
                 static_cast<float>(half_width), static_cast<float>(half_height),
                 std::max(1.0f, glow.radius * 0.5f));
        }



        attachment.imageView = color_view;
        attachment.imageLayout = VK_IMAGE_LAYOUT_GENERAL;
        attachment.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
        rendering.renderArea.extent = {width, height};
        vkCmdBeginRenderingKHR(commands, &rendering);
        vkCmdBindPipeline(commands, VK_PIPELINE_BIND_POINT_GRAPHICS,
                          fill ? fill_pipeline : glow.mode == flare_mode ? flare_pipeline : composite_pipeline);
        VkViewport viewport{0, 0, static_cast<float>(width), static_cast<float>(height), 0, 1};
        VkRect2D scissor{{0, 0}, {width, height}};
        vkCmdSetViewport(commands, 0, 1, &viewport);
        vkCmdSetScissor(commands, 0, 1, &scissor);
        vkCmdBindDescriptorSets(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 0, 1,
                                &slot.mask_texture, 0, nullptr);
        if (!fill)
            vkCmdBindDescriptorSets(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 1, 1,
                                    &slot.halo.texture, 0, nullptr);
        if (flare)
            vkCmdBindDescriptorSets(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 2, 1,
                                    &slot.far.texture, 0, nullptr);
        constants.direction[0] = constants.direction[1] = 0;
        constants.in_size[0] = static_cast<float>(width);
        constants.in_size[1] = static_cast<float>(height);
        constants.radius = glow.radius;
        vkCmdPushConstants(commands, layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0,
                           sizeof(constants), &constants);
        vkCmdDraw(commands, 3, 1, 0, 0);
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
                                static_cast<uint32_t>(index) * 2 + 1);
    }
};
}
