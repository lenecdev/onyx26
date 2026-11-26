#pragma once
#include "onyx/api.h"
#include "imgui.h"
#include "imgui_impl_vulkan.h"
#include "shaders_composite_spv.hpp"
#include "intro_backdrop.hpp"
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <vector>

namespace onyx {






class ShadersPass {
    struct Copy {
        VkImage image{}; VkDeviceMemory memory{}; VkImageView view{}; VkDescriptorSet texture{};
        uint32_t width{}, height{};
    };





    struct Slot {
        Copy copy; VkImageView depth_view{}; VkDescriptorSet depth{};
        VkBuffer lights{}; VkDeviceMemory lights_memory{}; void* lights_mapped{}; VkDescriptorSet light_set{};
    };
public:
    static constexpr uint32_t max_lights = 64;


    struct LightBlock {
        float header[4];
        float inverse[16];
        float lights[max_lights][16];
    };
private:
    VkDescriptorSetLayout light_layout{};
    VkDescriptorPool light_pool{};
    OnyxVulkanConfig config{};
    VkFormat format{};
    VkPhysicalDeviceMemoryProperties memory{};
    IntroBackdrop backdrop;
    VkDescriptorSetLayout descriptor_layout{};
    VkPipelineLayout layout{};
    VkPipeline pipeline{};
    VkShaderModule vertex{}, fragment{};
    VkSampler linear{}, nearest{};
    std::vector<Slot> slots;
    size_t next{};
    bool built{};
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
    DISPATCH(vkCmdCopyImage);
    DISPATCH(vkCreateBuffer); DISPATCH(vkDestroyBuffer); DISPATCH(vkGetBufferMemoryRequirements);
    DISPATCH(vkBindBufferMemory); DISPATCH(vkMapMemory);
    DISPATCH(vkCreateDescriptorPool); DISPATCH(vkDestroyDescriptorPool);
    DISPATCH(vkAllocateDescriptorSets); DISPATCH(vkUpdateDescriptorSets);
#undef DISPATCH
    static void check(VkResult result) {
        if (result != VK_SUCCESS) throw std::runtime_error("Shaders pass Vulkan creation failed");
    }
    Copy create_copy(uint32_t width, uint32_t height) {
        Copy copy{};
        copy.width = width;
        copy.height = height;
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
            if (type == memory.memoryTypeCount) throw std::runtime_error("No shaders scene memory type");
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
            copy.texture = ImGui_ImplVulkan_AddTexture(linear, copy.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
            if (!copy.texture) throw std::runtime_error("Unable to allocate a shaders scene descriptor");
        } catch (...) {
            destroy_copy(copy);
            throw;
        }
        return copy;
    }
    void destroy_copy(Copy& copy) {
        if (copy.texture) ImGui_ImplVulkan_RemoveTexture(copy.texture);
        if (copy.view) vkDestroyImageView(config.device, copy.view, nullptr);
        if (copy.image) vkDestroyImage(config.device, copy.image, nullptr);
        if (copy.memory) vkFreeMemory(config.device, copy.memory, nullptr);
        copy = {};
    }
public:

    struct Constants {
        float projection[4];
        float sun[4];
        float sun_color[4];
        float fog_color[4];
        float effects[4];
        float grade[4];
        float screen[4];
    };
    static_assert(sizeof(Constants) <= 128);

    bool ready() const { return built; }
    void init(const OnyxVulkanConfig& c, VkFormat color_format) {
        config = c;
        format = color_format;
#define LOAD(name) name = reinterpret_cast<PFN_##name>(c.get_device_proc_addr(c.device, #name)); \
        if (!name) throw std::runtime_error("Missing shaders pass dispatch: " #name)
        LOAD(vkCreateDescriptorSetLayout); LOAD(vkDestroyDescriptorSetLayout);
        LOAD(vkCreatePipelineLayout); LOAD(vkDestroyPipelineLayout);
        LOAD(vkCreateShaderModule); LOAD(vkDestroyShaderModule);
        LOAD(vkCreateGraphicsPipelines); LOAD(vkDestroyPipeline);
        LOAD(vkCreateSampler); LOAD(vkDestroySampler);
        LOAD(vkCreateImage); LOAD(vkDestroyImage);
        LOAD(vkGetImageMemoryRequirements); LOAD(vkAllocateMemory);
        LOAD(vkFreeMemory); LOAD(vkBindImageMemory);
        LOAD(vkCreateImageView); LOAD(vkDestroyImageView);
        LOAD(vkCmdBeginRenderingKHR); LOAD(vkCmdEndRenderingKHR);
        LOAD(vkCmdBindPipeline); LOAD(vkCmdBindDescriptorSets);
        LOAD(vkCmdSetViewport); LOAD(vkCmdSetScissor);
        LOAD(vkCmdPushConstants); LOAD(vkCmdDraw); LOAD(vkCmdPipelineBarrier);
        LOAD(vkCmdCopyImage);
        LOAD(vkCreateBuffer); LOAD(vkDestroyBuffer); LOAD(vkGetBufferMemoryRequirements);
        LOAD(vkBindBufferMemory); LOAD(vkMapMemory);
        LOAD(vkCreateDescriptorPool); LOAD(vkDestroyDescriptorPool);
        LOAD(vkAllocateDescriptorSets); LOAD(vkUpdateDescriptorSets);
#undef LOAD
        auto memory_properties = reinterpret_cast<PFN_vkGetPhysicalDeviceMemoryProperties>(
            c.get_instance_proc_addr(c.instance, "vkGetPhysicalDeviceMemoryProperties"));
        if (!memory_properties) throw std::runtime_error("Missing shaders physical-device dispatch");
        memory_properties(c.physical_device, &memory);

        backdrop.init(c, color_format);
        VkSamplerCreateInfo sampling{};
        sampling.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
        sampling.magFilter = sampling.minFilter = VK_FILTER_LINEAR;
        sampling.addressModeU = sampling.addressModeV = sampling.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        check(vkCreateSampler(c.device, &sampling, nullptr, &linear));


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
        VkDescriptorSetLayoutBinding block{};
        block.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        block.descriptorCount = 1;
        block.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
        descriptors.pBindings = &block;
        check(vkCreateDescriptorSetLayout(c.device, &descriptors, nullptr, &light_layout));


        const VkDescriptorSetLayout layouts[]{descriptor_layout, descriptor_layout, descriptor_layout,
                                              light_layout};
        VkPushConstantRange constants{VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(Constants)};
        VkPipelineLayoutCreateInfo pipeline_layout{};
        pipeline_layout.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        pipeline_layout.setLayoutCount = 4;
        pipeline_layout.pSetLayouts = layouts;
        pipeline_layout.pushConstantRangeCount = 1;
        pipeline_layout.pPushConstantRanges = &constants;
        check(vkCreatePipelineLayout(c.device, &pipeline_layout, nullptr, &layout));
        VkShaderModuleCreateInfo shader{};
        shader.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
        shader.codeSize = sizeof(shaders_composite_vert);
        shader.pCode = shaders_composite_vert;
        check(vkCreateShaderModule(c.device, &shader, nullptr, &vertex));
        shader.codeSize = sizeof(shaders_composite_frag);
        shader.pCode = shaders_composite_frag;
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
        slots.resize(c.image_count);
        const auto count = static_cast<uint32_t>(slots.size());
        VkDescriptorPoolSize size{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, count};
        VkDescriptorPoolCreateInfo pooling{};
        pooling.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
        pooling.maxSets = count;
        pooling.poolSizeCount = 1;
        pooling.pPoolSizes = &size;
        check(vkCreateDescriptorPool(c.device, &pooling, nullptr, &light_pool));
        for (auto& slot : slots) create_lights(slot);
        built = true;
    }
    void create_lights(Slot& slot) {
        const auto& c = config;
        VkBufferCreateInfo buffer{};
        buffer.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
        buffer.size = sizeof(LightBlock);
        buffer.usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
        check(vkCreateBuffer(c.device, &buffer, nullptr, &slot.lights));
        VkMemoryRequirements needs{};
        vkGetBufferMemoryRequirements(c.device, slot.lights, &needs);
        const auto wanted = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
        uint32_t type = 0;
        while (type < memory.memoryTypeCount && (!(needs.memoryTypeBits & (1u << type)) ||
            (memory.memoryTypes[type].propertyFlags & wanted) != wanted)) ++type;
        if (type == memory.memoryTypeCount) throw std::runtime_error("No host-visible memory for the shaders lights");
        VkMemoryAllocateInfo allocation{};
        allocation.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
        allocation.allocationSize = needs.size;
        allocation.memoryTypeIndex = type;
        check(vkAllocateMemory(c.device, &allocation, nullptr, &slot.lights_memory));
        check(vkBindBufferMemory(c.device, slot.lights, slot.lights_memory, 0));
        check(vkMapMemory(c.device, slot.lights_memory, 0, VK_WHOLE_SIZE, 0, &slot.lights_mapped));
        VkDescriptorSetAllocateInfo sets{};
        sets.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        sets.descriptorPool = light_pool;
        sets.descriptorSetCount = 1;
        sets.pSetLayouts = &light_layout;
        check(vkAllocateDescriptorSets(c.device, &sets, &slot.light_set));
        VkDescriptorBufferInfo range{slot.lights, 0, sizeof(LightBlock)};
        VkWriteDescriptorSet write{};
        write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        write.dstSet = slot.light_set;
        write.descriptorCount = 1;
        write.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        write.pBufferInfo = &range;
        vkUpdateDescriptorSets(c.device, 1, &write, 0, nullptr);
    }
    void shutdown() {
        for (auto& slot : slots) {
            destroy_copy(slot.copy);
            if (slot.depth) ImGui_ImplVulkan_RemoveTexture(slot.depth);

            if (slot.lights) vkDestroyBuffer(config.device, slot.lights, nullptr);
            if (slot.lights_memory) vkFreeMemory(config.device, slot.lights_memory, nullptr);
        }
        slots.clear();
        if (light_pool) vkDestroyDescriptorPool(config.device, light_pool, nullptr);
        if (light_layout) vkDestroyDescriptorSetLayout(config.device, light_layout, nullptr);
        light_pool = VK_NULL_HANDLE;
        light_layout = VK_NULL_HANDLE;
        next = 0;
        built = false;
        backdrop.shutdown();
        if (pipeline) vkDestroyPipeline(config.device, pipeline, nullptr);
        if (vertex) vkDestroyShaderModule(config.device, vertex, nullptr);
        if (fragment) vkDestroyShaderModule(config.device, fragment, nullptr);
        if (layout) vkDestroyPipelineLayout(config.device, layout, nullptr);
        if (descriptor_layout) vkDestroyDescriptorSetLayout(config.device, descriptor_layout, nullptr);
        if (linear) vkDestroySampler(config.device, linear, nullptr);
        if (nearest) vkDestroySampler(config.device, nearest, nullptr);
        pipeline = VK_NULL_HANDLE;
        vertex = fragment = VK_NULL_HANDLE;
        layout = VK_NULL_HANDLE;
        descriptor_layout = VK_NULL_HANDLE;
        linear = nearest = VK_NULL_HANDLE;
    }
    void record(VkCommandBuffer commands, VkImage color, VkImageView color_view, VkImageView depth_view,
                uint32_t width, uint32_t height, const Constants& constants, const float (&inverse)[16],
                bool grade, float tint, const OnyxShaderLight* lights, uint32_t light_count) {
        auto& slot = slots[next % slots.size()];

        auto* block = static_cast<LightBlock*>(slot.lights_mapped);
        light_count = lights ? std::min(light_count, max_lights) : 0;
        block->header[0] = static_cast<float>(light_count);
        block->header[1] = grade ? 1.0f : 0.0f;
        block->header[2] = tint;
        block->header[3] = 0;
        std::memcpy(block->inverse, inverse, sizeof(block->inverse));
        for (uint32_t i = 0; i < light_count; ++i) {
            const auto& light = lights[i];
            const float packed[16]{light.x, light.y, light.z, light.radius,
                                   light.red, light.green, light.blue, light.intensity,
                                   light.ring, light.span, light.body, 0,
                                   light.half_x, light.half_y, light.half_z, 0};
            std::memcpy(block->lights[i], packed, sizeof(packed));
        }
        if (slot.copy.width != width || slot.copy.height != height) {
            auto replacement = create_copy(width, height);
            destroy_copy(slot.copy);
            slot.copy = replacement;
        }
        if (slot.depth_view != depth_view) {
            if (slot.depth) ImGui_ImplVulkan_RemoveTexture(slot.depth);

            slot.depth = ImGui_ImplVulkan_AddTexture(nearest, depth_view, VK_IMAGE_LAYOUT_GENERAL);
            slot.depth_view = slot.depth ? depth_view : VK_NULL_HANDLE;
            if (!slot.depth) throw std::runtime_error("Unable to allocate a shaders depth descriptor");
        }
        ++next;

        VkMemoryBarrier scene{};
        scene.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
        scene.srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT;
        scene.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
        VkImageMemoryBarrier target{};
        target.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        target.srcQueueFamilyIndex = target.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        target.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        target.image = slot.copy.image;
        target.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        target.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        target.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
            0, 1, &scene, 0, nullptr, 1, &target);
        VkImageCopy region{};
        region.srcSubresource = region.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
        region.extent = {width, height, 1};
        vkCmdCopyImage(commands, color, VK_IMAGE_LAYOUT_GENERAL, slot.copy.image,
            VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
        target.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        target.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        target.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        target.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
        vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
            0, 0, nullptr, 0, nullptr, 1, &target);



        auto bloomed = reinterpret_cast<VkDescriptorSet>(
            static_cast<uintptr_t>(backdrop.record(commands, color, width, height, 1.5f, 0, 2)));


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
        const VkDescriptorSet sets[]{slot.copy.texture, bloomed, slot.depth, slot.light_set};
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
