#pragma once
#include "onyx/api.h"
#include "imgui.h"
#include "imgui_impl_vulkan.h"
#include "skybox_policy.hpp"
#include "skybox_aurora_spv.hpp"
#include "skybox_upscale_spv.hpp"
#include "skybox_plasma_spv.hpp"
#include "skybox_plasma_upscale_spv.hpp"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <vector>

namespace onyx {



















class SkyboxPass {
    struct Slot {
        VkImage image{}; VkDeviceMemory memory{}; VkImageView view{}; VkDescriptorSet texture{};
        uint32_t width{}, height{};
    };
    OnyxVulkanConfig config{};
    VkFormat format{};




    static constexpr VkFormat density_format = VK_FORMAT_R16G16_SFLOAT;
    VkPhysicalDeviceMemoryProperties memory{};
    std::vector<Slot> slots;
    size_t next{};
    VkSampler sampler{};
    VkDescriptorSetLayout descriptor_layout{};



    VkPipelineLayout aurora_layout{}, upscale_layout{};
    VkPipeline aurora_pipeline{}, upscale_pipeline{};
    VkPipeline plasma_pipeline{}, plasma_upscale_pipeline{};
    VkShaderModule aurora_vertex{}, aurora_fragment{}, upscale_vertex{}, upscale_fragment{};
    VkShaderModule plasma_vertex{}, plasma_fragment{}, plasma_upscale_vertex{}, plasma_upscale_fragment{};




    struct Constants {
        float inverse[16];
        float sky[4];
        float accent[4];
        float params[4];
    };
    static_assert(sizeof(Constants) == 112);





    bool timing{};
    VkQueryPool timers{};
    double timestamp_ms{};
    std::vector<bool> timed;
    double gathered_ms{};
    int gathered{};
    std::chrono::steady_clock::time_point reported{};

#define DISPATCH(name) PFN_##name name{}
    DISPATCH(vkCreateImage); DISPATCH(vkDestroyImage);
    DISPATCH(vkGetImageMemoryRequirements); DISPATCH(vkAllocateMemory);
    DISPATCH(vkFreeMemory); DISPATCH(vkBindImageMemory);
    DISPATCH(vkCreateImageView); DISPATCH(vkDestroyImageView);
    DISPATCH(vkCreateSampler); DISPATCH(vkDestroySampler);
    DISPATCH(vkCreateDescriptorSetLayout); DISPATCH(vkDestroyDescriptorSetLayout);
    DISPATCH(vkCreatePipelineLayout); DISPATCH(vkDestroyPipelineLayout);
    DISPATCH(vkCreateShaderModule); DISPATCH(vkDestroyShaderModule);
    DISPATCH(vkCreateGraphicsPipelines); DISPATCH(vkDestroyPipeline);
    DISPATCH(vkCmdBeginRenderingKHR); DISPATCH(vkCmdEndRenderingKHR);
    DISPATCH(vkCmdBindPipeline); DISPATCH(vkCmdBindDescriptorSets);
    DISPATCH(vkCmdSetViewport); DISPATCH(vkCmdSetScissor);
    DISPATCH(vkCmdPushConstants); DISPATCH(vkCmdDraw); DISPATCH(vkCmdPipelineBarrier);
    DISPATCH(vkCreateQueryPool); DISPATCH(vkDestroyQueryPool);
    DISPATCH(vkCmdResetQueryPool); DISPATCH(vkCmdWriteTimestamp); DISPATCH(vkGetQueryPoolResults);
#undef DISPATCH
    static void check(VkResult result) {
        if (result != VK_SUCCESS) throw std::runtime_error("Skybox pass Vulkan creation failed");
    }

    VkPipeline make_pipeline(VkPipelineLayout pipeline_layout, VkShaderModule vertex,
                             VkShaderModule fragment, bool write_alpha, VkFormat target) {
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


        attachment.blendEnable = VK_FALSE;
        attachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
            VK_COLOR_COMPONENT_B_BIT | (write_alpha ? VK_COLOR_COMPONENT_A_BIT : 0);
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
        info.layout = pipeline_layout;
        VkPipeline built{};
        check(vkCreateGraphicsPipelines(config.device, VK_NULL_HANDLE, 1, &info, nullptr, &built));
        return built;
    }

    VkShaderModule module_from(const uint32_t* code, size_t bytes) {
        VkShaderModuleCreateInfo shader{};
        shader.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
        shader.codeSize = bytes;
        shader.pCode = code;
        VkShaderModule built{};
        check(vkCreateShaderModule(config.device, &shader, nullptr, &built));
        return built;
    }

    void start_timing(const OnyxVulkanConfig& c) {
#if !ONYX_DIAGNOSTICS
        return;
#endif
        const char* wanted = std::getenv("ONYX_SKYBOX_TIMING");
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
        if (families) queue_properties(c.physical_device, &families, queues.data());
        if (properties.limits.timestampPeriod <= 0 || c.queue_family >= families ||
            queues[c.queue_family].timestampValidBits == 0) {
            std::fprintf(stderr, "[onyx] Skybox timing unavailable: this queue keeps no timestamps.\n");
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
    void collect(size_t slot, uint32_t width, uint32_t height, int divisor, int detail,
                 const char* counted) {
        if (slot < timed.size() && timed[slot]) {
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
        if (seconds >= 1.0 && gathered > 0) {


            std::fprintf(stderr, "[onyx] Skybox: %.3f ms a pass on the GPU, %d passes in %.2f s; "
                         "%ux%u drawn at 1/%d, %d %s.\n",
                         gathered_ms / gathered, gathered, seconds, width, height, divisor,
                         detail, counted);
            reported = now;
            gathered_ms = 0;
            gathered = 0;
        }
    }

    Slot create_slot(uint32_t width, uint32_t height) {
        Slot slot{};
        slot.width = width;
        slot.height = height;
        try {
            VkImageCreateInfo info{};
            info.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
            info.imageType = VK_IMAGE_TYPE_2D;
            info.format = density_format;
            info.extent = {width, height, 1};
            info.mipLevels = info.arrayLayers = 1;
            info.samples = VK_SAMPLE_COUNT_1_BIT;
            info.tiling = VK_IMAGE_TILING_OPTIMAL;
            info.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
            check(vkCreateImage(config.device, &info, nullptr, &slot.image));
            VkMemoryRequirements requirements{};
            vkGetImageMemoryRequirements(config.device, slot.image, &requirements);
            uint32_t type = 0;
            while (type < memory.memoryTypeCount && (!(requirements.memoryTypeBits & (1u << type)) ||
                !(memory.memoryTypes[type].propertyFlags & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT))) ++type;
            if (type == memory.memoryTypeCount) throw std::runtime_error("No skybox image memory type");
            VkMemoryAllocateInfo allocation{};
            allocation.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
            allocation.allocationSize = requirements.size;
            allocation.memoryTypeIndex = type;
            check(vkAllocateMemory(config.device, &allocation, nullptr, &slot.memory));
            check(vkBindImageMemory(config.device, slot.image, slot.memory, 0));
            VkImageViewCreateInfo view{};
            view.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
            view.image = slot.image;
            view.viewType = VK_IMAGE_VIEW_TYPE_2D;
            view.format = density_format;
            view.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
            check(vkCreateImageView(config.device, &view, nullptr, &slot.view));
            slot.texture = ImGui_ImplVulkan_AddTexture(sampler, slot.view,
                                                       VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
            if (!slot.texture) throw std::runtime_error("Unable to allocate a skybox descriptor");
        } catch (...) {

            destroy_slot(slot);
            throw;
        }
        return slot;
    }
    void destroy_slot(Slot& slot) {
        if (slot.texture) ImGui_ImplVulkan_RemoveTexture(slot.texture);
        if (slot.view) vkDestroyImageView(config.device, slot.view, nullptr);
        if (slot.image) vkDestroyImage(config.device, slot.image, nullptr);
        if (slot.memory) vkFreeMemory(config.device, slot.memory, nullptr);
        slot = {};
    }
public:
    bool ready() const { return aurora_pipeline != VK_NULL_HANDLE; }

    void init(const OnyxVulkanConfig& c, VkFormat color_format) {
        config = c;
        format = color_format;
#define LOAD(name) name = reinterpret_cast<PFN_##name>(c.get_device_proc_addr(c.device, #name)); \
        if (!name) throw std::runtime_error("Missing skybox pass dispatch: " #name)
        LOAD(vkCreateImage); LOAD(vkDestroyImage); LOAD(vkGetImageMemoryRequirements);
        LOAD(vkAllocateMemory); LOAD(vkFreeMemory); LOAD(vkBindImageMemory);
        LOAD(vkCreateImageView); LOAD(vkDestroyImageView);
        LOAD(vkCreateSampler); LOAD(vkDestroySampler);
        LOAD(vkCreateDescriptorSetLayout); LOAD(vkDestroyDescriptorSetLayout);
        LOAD(vkCreatePipelineLayout); LOAD(vkDestroyPipelineLayout);
        LOAD(vkCreateShaderModule); LOAD(vkDestroyShaderModule);
        LOAD(vkCreateGraphicsPipelines); LOAD(vkDestroyPipeline);
        LOAD(vkCmdBeginRenderingKHR); LOAD(vkCmdEndRenderingKHR);
        LOAD(vkCmdBindPipeline); LOAD(vkCmdBindDescriptorSets);
        LOAD(vkCmdSetViewport); LOAD(vkCmdSetScissor);
        LOAD(vkCmdPushConstants); LOAD(vkCmdDraw); LOAD(vkCmdPipelineBarrier);
        LOAD(vkCreateQueryPool); LOAD(vkDestroyQueryPool);
        LOAD(vkCmdResetQueryPool); LOAD(vkCmdWriteTimestamp); LOAD(vkGetQueryPoolResults);
#undef LOAD
        auto memory_properties = reinterpret_cast<PFN_vkGetPhysicalDeviceMemoryProperties>(
            c.get_instance_proc_addr(c.instance, "vkGetPhysicalDeviceMemoryProperties"));
        auto format_properties = reinterpret_cast<PFN_vkGetPhysicalDeviceFormatProperties>(
            c.get_instance_proc_addr(c.instance, "vkGetPhysicalDeviceFormatProperties"));
        if (!memory_properties || !format_properties)
            throw std::runtime_error("Missing skybox physical-device dispatch");
        VkFormatProperties support{};
        format_properties(c.physical_device, format, &support);
        if (!(support.optimalTilingFeatures & VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT))
            throw std::runtime_error("Colour format cannot be drawn into by the skybox");
        format_properties(c.physical_device, density_format, &support);
        constexpr auto required = VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT |
            VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT;
        if ((support.optimalTilingFeatures & required) != required)
            throw std::runtime_error("This device cannot carry a magnified skybox density");
        memory_properties(c.physical_device, &memory);
        try {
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
            VkDescriptorSetLayoutCreateInfo set_layout{};
            set_layout.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
            set_layout.bindingCount = 1;
            set_layout.pBindings = &binding;
            check(vkCreateDescriptorSetLayout(c.device, &set_layout, nullptr, &descriptor_layout));
            VkPushConstantRange constants{VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(Constants)};
            VkPipelineLayoutCreateInfo aurora_info{};
            aurora_info.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
            aurora_info.pushConstantRangeCount = 1;
            aurora_info.pPushConstantRanges = &constants;
            check(vkCreatePipelineLayout(c.device, &aurora_info, nullptr, &aurora_layout));



            VkPipelineLayoutCreateInfo upscale_info{};
            upscale_info.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
            upscale_info.setLayoutCount = 1;
            upscale_info.pSetLayouts = &descriptor_layout;
            upscale_info.pushConstantRangeCount = 1;
            upscale_info.pPushConstantRanges = &constants;
            check(vkCreatePipelineLayout(c.device, &upscale_info, nullptr, &upscale_layout));
            aurora_vertex = module_from(skybox_aurora_vert, sizeof(skybox_aurora_vert));
            aurora_fragment = module_from(skybox_aurora_frag, sizeof(skybox_aurora_frag));
            upscale_vertex = module_from(skybox_upscale_vert, sizeof(skybox_upscale_vert));
            upscale_fragment = module_from(skybox_upscale_frag, sizeof(skybox_upscale_frag));
            plasma_vertex = module_from(skybox_plasma_vert, sizeof(skybox_plasma_vert));
            plasma_fragment = module_from(skybox_plasma_frag, sizeof(skybox_plasma_frag));
            plasma_upscale_vertex = module_from(skybox_plasma_upscale_vert, sizeof(skybox_plasma_upscale_vert));
            plasma_upscale_fragment = module_from(skybox_plasma_upscale_frag, sizeof(skybox_plasma_upscale_frag));






            aurora_pipeline = make_pipeline(aurora_layout, aurora_vertex, aurora_fragment,
                                            true, density_format);
            upscale_pipeline = make_pipeline(upscale_layout, upscale_vertex, upscale_fragment,
                                             false, format);
            plasma_pipeline = make_pipeline(aurora_layout, plasma_vertex, plasma_fragment,
                                           true, density_format);
            plasma_upscale_pipeline = make_pipeline(upscale_layout, plasma_upscale_vertex,
                                                   plasma_upscale_fragment, false, format);
            slots.resize(c.image_count);
            start_timing(c);
        } catch (...) {
            shutdown();
            throw;
        }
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
        for (VkPipeline* pipeline : {&aurora_pipeline, &upscale_pipeline,
                                     &plasma_pipeline, &plasma_upscale_pipeline})
            if (*pipeline) { vkDestroyPipeline(config.device, *pipeline, nullptr); *pipeline = VK_NULL_HANDLE; }
        for (VkShaderModule* shader : {&aurora_vertex, &aurora_fragment, &upscale_vertex,
                                       &upscale_fragment, &plasma_vertex, &plasma_fragment,
                                       &plasma_upscale_vertex, &plasma_upscale_fragment})
            if (*shader) { vkDestroyShaderModule(config.device, *shader, nullptr); *shader = VK_NULL_HANDLE; }
        if (aurora_layout) vkDestroyPipelineLayout(config.device, aurora_layout, nullptr);
        if (upscale_layout) vkDestroyPipelineLayout(config.device, upscale_layout, nullptr);
        if (descriptor_layout) vkDestroyDescriptorSetLayout(config.device, descriptor_layout, nullptr);
        if (sampler) vkDestroySampler(config.device, sampler, nullptr);
        aurora_layout = upscale_layout = VK_NULL_HANDLE;
        descriptor_layout = VK_NULL_HANDLE;
        sampler = VK_NULL_HANDLE;
    }


    void record(VkCommandBuffer commands, VkImageView color_view,
                uint32_t width, uint32_t height, const SkyboxFrame& frame) {



        const bool plasma = frame.style == static_cast<int>(SkyboxStyle::Plasma);
        const VkPipeline small_pipeline = plasma ? plasma_pipeline : aurora_pipeline;
        const VkPipeline composite_pipeline = plasma ? plasma_upscale_pipeline : upscale_pipeline;
        const uint32_t divisor = static_cast<uint32_t>(frame.divisor);
        const uint32_t small_width = std::max(1u, (width + divisor - 1) / divisor);
        const uint32_t small_height = std::max(1u, (height + divisor - 1) / divisor);
        const size_t index = next % slots.size();
        auto& slot = slots[index];
        if (timing) {


            collect(index, width, height, frame.divisor, frame.detail,
                    plasma ? "octaves of turbulence" : "curtains");
            vkCmdResetQueryPool(commands, timers, static_cast<uint32_t>(index) * 2, 2);


            vkCmdWriteTimestamp(commands, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, timers,
                                static_cast<uint32_t>(index) * 2);
            timed[index] = true;
        }
        if (slot.width != small_width || slot.height != small_height) {
            auto replacement = create_slot(small_width, small_height);


            destroy_slot(slot);
            slot = replacement;
        }
        ++next;


        VkImageMemoryBarrier transition{};
        transition.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        transition.srcQueueFamilyIndex = transition.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        transition.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        transition.image = slot.image;


        transition.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        transition.newLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        transition.srcAccessMask = 0;
        transition.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
        vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
            VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, 0, 0, nullptr, 0, nullptr, 1, &transition);

        VkRenderingAttachmentInfo attachment{};
        attachment.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
        attachment.imageView = slot.view;
        attachment.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        attachment.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        attachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        VkRenderingInfo rendering{};
        rendering.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
        rendering.renderArea.extent = {small_width, small_height};
        rendering.layerCount = rendering.colorAttachmentCount = 1;
        rendering.pColorAttachments = &attachment;
        vkCmdBeginRenderingKHR(commands, &rendering);
        vkCmdBindPipeline(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, small_pipeline);
        VkViewport viewport{0, 0, static_cast<float>(small_width), static_cast<float>(small_height), 0, 1};
        VkRect2D scissor{{0, 0}, {small_width, small_height}};
        vkCmdSetViewport(commands, 0, 1, &viewport);
        vkCmdSetScissor(commands, 0, 1, &scissor);
        Constants constants{};
        for (int i = 0; i < 16; ++i) constants.inverse[i] = frame.inverse[i];
        constants.sky[0] = frame.sky_red; constants.sky[1] = frame.sky_green;
        constants.sky[2] = frame.sky_blue;



        constants.sky[3] = 0.0f;
        constants.accent[0] = frame.red; constants.accent[1] = frame.green;
        constants.accent[2] = frame.blue;



        constants.accent[3] = 0.0f;
        constants.params[0] = frame.phase; constants.params[1] = frame.brightness;
        constants.params[2] = frame.coverage;
        constants.params[3] = static_cast<float>(frame.detail);
        vkCmdPushConstants(commands, aurora_layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0,
                           sizeof(constants), &constants);
        vkCmdDraw(commands, 3, 1, 0, 0);
        vkCmdEndRenderingKHR(commands);


        transition.oldLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        transition.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        transition.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
        transition.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
        vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
            VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &transition);




        attachment.imageView = color_view;
        attachment.imageLayout = VK_IMAGE_LAYOUT_GENERAL;
        attachment.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
        rendering.renderArea.extent = {width, height};
        vkCmdBeginRenderingKHR(commands, &rendering);
        vkCmdBindPipeline(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, composite_pipeline);
        viewport = {0, 0, static_cast<float>(width), static_cast<float>(height), 0, 1};
        scissor = {{0, 0}, {width, height}};
        vkCmdSetViewport(commands, 0, 1, &viewport);
        vkCmdSetScissor(commands, 0, 1, &scissor);
        auto texture = static_cast<VkDescriptorSet>(slot.texture);
        vkCmdBindDescriptorSets(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, upscale_layout,
                                0, 1, &texture, 0, nullptr);
        vkCmdPushConstants(commands, upscale_layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0,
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
