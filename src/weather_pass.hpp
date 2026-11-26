#pragma once
#include "onyx/api.h"
#include "imgui.h"
#include "imgui_impl_vulkan.h"
#include "intro_backdrop.hpp"
#include "weather/fog_noise.hpp"
#include "weather/heightfield.hpp"
#include "weather/runtime.hpp"
#include "weather_fog_composite_spv.hpp"
#include "weather_fog_spv.hpp"
#include "weather_particles_spv.hpp"
#include "weather_surface_spv.hpp"
#include "weather_wetness_spv.hpp"
#include <cstdint>
#include <algorithm>
#include <cstring>
#include <stdexcept>
#include <vector>

namespace onyx {















class WeatherPass {
    OnyxVulkanConfig config{};
    VkFormat format{};
    IntroBackdrop backdrop;
    VkPhysicalDeviceMemoryProperties memory{};
    VkDescriptorSetLayout texture_layout{}, frame_layout{};
    VkDescriptorPool pool{};
    VkPipelineLayout layout{};
    VkPipeline surface{}, particles{}, glow{}, fog{}, fog_composite{}, wetness{};
    VkShaderModule modules[9]{};


    static constexpr VkFormat fog_format = VK_FORMAT_R16G16_SFLOAT;
    static constexpr uint32_t fog_divisor = 4;
    VkSampler fog_sampler{};
    VkSampler depth_sampler{};


    VkImage noise_image{};
    VkDeviceMemory noise_memory{};
    VkImageView noise_view{};
    VkSampler noise_sampler{};
    VkDescriptorSet noise{};
    VkBuffer noise_staging{};
    VkDeviceMemory noise_staging_memory{};
    bool noise_uploaded{};
    struct Slot {
        VkBuffer buffer{};
        VkDeviceMemory memory{};
        void* mapped{};
        VkDescriptorSet frame{};
        VkImageView depth_view{};
        VkDescriptorSet depth{};
        VkImage fog_image{};
        VkDeviceMemory fog_memory{};
        VkImageView fog_view{};
        VkDescriptorSet fog{};
        uint32_t fog_width{}, fog_height{};
        VkImage wetness_image{};
        VkDeviceMemory wetness_memory{};
        VkImageView wetness_view{};
        VkDescriptorSet wetness{};
        uint32_t wetness_width{}, wetness_height{};
    };
    std::vector<Slot> slots;
    size_t next{};


    VkDescriptorSet pending_backdrop{};
public:

    static constexpr uint32_t item_capacity = weather::item_capacity;
private:
    static constexpr VkDeviceSize heights_size = sizeof(float) * weather::field_size * weather::field_size;
    static constexpr VkDeviceSize block_size =
        sizeof(OnyxWeatherFrame) + heights_size + sizeof(float) * 4 * item_capacity;
#define DISPATCH(name) PFN_##name name{}
    DISPATCH(vkCreateDescriptorSetLayout); DISPATCH(vkDestroyDescriptorSetLayout);
    DISPATCH(vkCreateDescriptorPool); DISPATCH(vkDestroyDescriptorPool);
    DISPATCH(vkAllocateDescriptorSets); DISPATCH(vkUpdateDescriptorSets);
    DISPATCH(vkCreatePipelineLayout); DISPATCH(vkDestroyPipelineLayout);
    DISPATCH(vkCreateShaderModule); DISPATCH(vkDestroyShaderModule);
    DISPATCH(vkCreateGraphicsPipelines); DISPATCH(vkDestroyPipeline);
    DISPATCH(vkCreateSampler); DISPATCH(vkDestroySampler);
    DISPATCH(vkCreateBuffer); DISPATCH(vkDestroyBuffer);
    DISPATCH(vkGetBufferMemoryRequirements); DISPATCH(vkAllocateMemory); DISPATCH(vkFreeMemory);
    DISPATCH(vkBindBufferMemory); DISPATCH(vkMapMemory);
    DISPATCH(vkCmdBeginRenderingKHR); DISPATCH(vkCmdEndRenderingKHR);
    DISPATCH(vkCmdBindPipeline); DISPATCH(vkCmdBindDescriptorSets);
    DISPATCH(vkCmdSetViewport); DISPATCH(vkCmdSetScissor);
    DISPATCH(vkCmdPushConstants); DISPATCH(vkCmdDraw); DISPATCH(vkCmdPipelineBarrier);
    DISPATCH(vkCreateImage); DISPATCH(vkDestroyImage); DISPATCH(vkGetImageMemoryRequirements);
    DISPATCH(vkBindImageMemory); DISPATCH(vkCreateImageView); DISPATCH(vkDestroyImageView);
    DISPATCH(vkCmdCopyBufferToImage); DISPATCH(vkUnmapMemory);
#undef DISPATCH
    static void check(VkResult result) {
        if (result != VK_SUCCESS) throw std::runtime_error("Weather pass Vulkan creation failed");
    }
    struct Draw { int32_t mode[4]; };

    VkShaderModule module(const uint32_t* code, size_t size) {
        VkShaderModuleCreateInfo info{};
        info.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
        info.codeSize = size;
        info.pCode = code;
        VkShaderModule made{};
        check(vkCreateShaderModule(config.device, &info, nullptr, &made));
        return made;
    }
    enum class Blend { Over, Add, Replace };
    VkPipeline pipeline(VkShaderModule vertex, VkShaderModule fragment, Blend mode = Blend::Over,
                        VkFormat target = VK_FORMAT_UNDEFINED) {
        const bool additive = mode == Blend::Add;
        VkFormat attachment_format = target == VK_FORMAT_UNDEFINED ? format : target;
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
        attachment.blendEnable = mode == Blend::Replace ? VK_FALSE : VK_TRUE;

        if (mode == Blend::Replace) attachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT;

        attachment.srcColorBlendFactor = additive ? VK_BLEND_FACTOR_ONE : VK_BLEND_FACTOR_SRC_ALPHA;
        attachment.dstColorBlendFactor = additive ? VK_BLEND_FACTOR_ONE : VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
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
        rendering.pColorAttachmentFormats = &attachment_format;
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
        VkPipeline made{};
        check(vkCreateGraphicsPipelines(config.device, VK_NULL_HANDLE, 1, &info, nullptr, &made));
        return made;
    }
    uint32_t memory_type(uint32_t bits, VkMemoryPropertyFlags wanted, bool required) const {
        for (uint32_t type = 0; type < memory.memoryTypeCount; ++type)
            if ((bits & (1u << type)) && (memory.memoryTypes[type].propertyFlags & wanted) == wanted) return type;
        if (!required)
            for (uint32_t type = 0; type < memory.memoryTypeCount; ++type)
                if (bits & (1u << type)) return type;
        throw std::runtime_error("No suitable memory for the weather");
    }
    void create_noise() {
        const auto texels = weather::fog_noise();
        const uint32_t n = weather::fog_noise_size;
        VkBufferCreateInfo buffer{};
        buffer.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
        buffer.size = texels.size();
        buffer.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
        check(vkCreateBuffer(config.device, &buffer, nullptr, &noise_staging));
        VkMemoryRequirements needs{};
        vkGetBufferMemoryRequirements(config.device, noise_staging, &needs);
        VkMemoryAllocateInfo allocation{};
        allocation.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
        allocation.allocationSize = needs.size;
        allocation.memoryTypeIndex = memory_type(needs.memoryTypeBits,
            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, true);
        check(vkAllocateMemory(config.device, &allocation, nullptr, &noise_staging_memory));
        check(vkBindBufferMemory(config.device, noise_staging, noise_staging_memory, 0));
        void* mapped{};
        check(vkMapMemory(config.device, noise_staging_memory, 0, VK_WHOLE_SIZE, 0, &mapped));
        std::memcpy(mapped, texels.data(), texels.size());
        vkUnmapMemory(config.device, noise_staging_memory);
        VkImageCreateInfo image{};
        image.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
        image.imageType = VK_IMAGE_TYPE_3D;
        image.format = VK_FORMAT_R8G8B8A8_UNORM;
        image.extent = {n, n, n};
        image.mipLevels = image.arrayLayers = 1;
        image.samples = VK_SAMPLE_COUNT_1_BIT;
        image.tiling = VK_IMAGE_TILING_OPTIMAL;
        image.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
        image.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        check(vkCreateImage(config.device, &image, nullptr, &noise_image));
        vkGetImageMemoryRequirements(config.device, noise_image, &needs);
        allocation.allocationSize = needs.size;
        allocation.memoryTypeIndex = memory_type(needs.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, false);
        check(vkAllocateMemory(config.device, &allocation, nullptr, &noise_memory));
        check(vkBindImageMemory(config.device, noise_image, noise_memory, 0));
        VkImageViewCreateInfo view{};
        view.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        view.image = noise_image;
        view.viewType = VK_IMAGE_VIEW_TYPE_3D;
        view.format = VK_FORMAT_R8G8B8A8_UNORM;
        view.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        check(vkCreateImageView(config.device, &view, nullptr, &noise_view));
        VkSamplerCreateInfo sampling{};
        sampling.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
        sampling.magFilter = sampling.minFilter = VK_FILTER_LINEAR;
        sampling.addressModeU = sampling.addressModeV = sampling.addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT;
        check(vkCreateSampler(config.device, &sampling, nullptr, &noise_sampler));
        noise = texture_set();
        write_texture(noise, noise_sampler, noise_view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    }
    void upload_noise(VkCommandBuffer commands) {
        const uint32_t n = weather::fog_noise_size;
        VkImageMemoryBarrier barrier{};
        barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        barrier.srcQueueFamilyIndex = barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.image = noise_image;
        barrier.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        barrier.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
            0, 0, nullptr, 0, nullptr, 1, &barrier);
        VkBufferImageCopy region{};
        region.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
        region.imageExtent = {n, n, n};
        vkCmdCopyBufferToImage(commands, noise_staging, noise_image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
        barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
        vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
            0, 0, nullptr, 0, nullptr, 1, &barrier);
        noise_uploaded = true;
    }



    VkDescriptorSet texture_set() {
        VkDescriptorSetAllocateInfo sets{};
        sets.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        sets.descriptorPool = pool;
        sets.descriptorSetCount = 1;
        sets.pSetLayouts = &texture_layout;
        VkDescriptorSet made{};
        check(vkAllocateDescriptorSets(config.device, &sets, &made));
        return made;
    }
    void write_texture(VkDescriptorSet set, VkSampler sampler, VkImageView view, VkImageLayout layout_) {
        VkDescriptorImageInfo image{sampler, view, layout_};
        VkWriteDescriptorSet write{};
        write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        write.dstSet = set;
        write.descriptorCount = 1;
        write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        write.pImageInfo = &image;
        vkUpdateDescriptorSets(config.device, 1, &write, 0, nullptr);
    }
    void create_slot(Slot& slot) {
        VkBufferCreateInfo buffer{};
        buffer.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
        buffer.size = block_size;
        buffer.usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
        check(vkCreateBuffer(config.device, &buffer, nullptr, &slot.buffer));
        VkMemoryRequirements needs{};
        vkGetBufferMemoryRequirements(config.device, slot.buffer, &needs);
        const auto wanted = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
        uint32_t type = 0;
        while (type < memory.memoryTypeCount && (!(needs.memoryTypeBits & (1u << type)) ||
            (memory.memoryTypes[type].propertyFlags & wanted) != wanted)) ++type;
        if (type == memory.memoryTypeCount) throw std::runtime_error("No host-visible memory for the weather");
        VkMemoryAllocateInfo allocation{};
        allocation.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
        allocation.allocationSize = needs.size;
        allocation.memoryTypeIndex = type;
        check(vkAllocateMemory(config.device, &allocation, nullptr, &slot.memory));
        check(vkBindBufferMemory(config.device, slot.buffer, slot.memory, 0));
        check(vkMapMemory(config.device, slot.memory, 0, VK_WHOLE_SIZE, 0, &slot.mapped));
        VkDescriptorSetAllocateInfo sets{};
        sets.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        sets.descriptorPool = pool;
        sets.descriptorSetCount = 1;
        sets.pSetLayouts = &frame_layout;
        check(vkAllocateDescriptorSets(config.device, &sets, &slot.frame));
        VkDescriptorBufferInfo range{slot.buffer, 0, block_size};
        VkWriteDescriptorSet write{};
        write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        write.dstSet = slot.frame;
        write.descriptorCount = 1;
        write.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        write.pBufferInfo = &range;
        vkUpdateDescriptorSets(config.device, 1, &write, 0, nullptr);
        slot.depth = texture_set();
        slot.fog = texture_set();
        slot.wetness = texture_set();
    }
    void destroy_fog_target(Slot& slot) {
        if (slot.fog_view) vkDestroyImageView(config.device, slot.fog_view, nullptr);
        if (slot.fog_image) vkDestroyImage(config.device, slot.fog_image, nullptr);
        if (slot.fog_memory) vkFreeMemory(config.device, slot.fog_memory, nullptr);
        slot.fog_view = VK_NULL_HANDLE;
        slot.fog_image = VK_NULL_HANDLE;
        slot.fog_memory = VK_NULL_HANDLE;
        slot.fog_width = slot.fog_height = 0;
    }

    void fog_target(Slot& slot, uint32_t width, uint32_t height) {
        if (slot.fog_image && slot.fog_width == width && slot.fog_height == height) return;
        destroy_fog_target(slot);
        VkImageCreateInfo image{};
        image.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
        image.imageType = VK_IMAGE_TYPE_2D;
        image.format = fog_format;
        image.extent = {width, height, 1};
        image.mipLevels = image.arrayLayers = 1;
        image.samples = VK_SAMPLE_COUNT_1_BIT;
        image.tiling = VK_IMAGE_TILING_OPTIMAL;
        image.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
        image.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        check(vkCreateImage(config.device, &image, nullptr, &slot.fog_image));
        VkMemoryRequirements needs{};
        vkGetImageMemoryRequirements(config.device, slot.fog_image, &needs);
        VkMemoryAllocateInfo allocation{};
        allocation.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
        allocation.allocationSize = needs.size;
        allocation.memoryTypeIndex = memory_type(needs.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, false);
        check(vkAllocateMemory(config.device, &allocation, nullptr, &slot.fog_memory));
        check(vkBindImageMemory(config.device, slot.fog_image, slot.fog_memory, 0));
        VkImageViewCreateInfo view{};
        view.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        view.image = slot.fog_image;
        view.viewType = VK_IMAGE_VIEW_TYPE_2D;
        view.format = fog_format;
        view.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        check(vkCreateImageView(config.device, &view, nullptr, &slot.fog_view));
        write_texture(slot.fog, fog_sampler, slot.fog_view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        slot.fog_width = width;
        slot.fog_height = height;
    }


    void march_fog(VkCommandBuffer commands, Slot& slot, uint32_t width, uint32_t height) {
        const uint32_t small_width = std::max(1u, (width + fog_divisor - 1) / fog_divisor);
        const uint32_t small_height = std::max(1u, (height + fog_divisor - 1) / fog_divisor);
        fog_target(slot, small_width, small_height);
        VkImageMemoryBarrier barrier{};
        barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        barrier.srcQueueFamilyIndex = barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.image = slot.fog_image;
        barrier.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        barrier.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        barrier.newLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        barrier.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
        vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
            0, 0, nullptr, 0, nullptr, 1, &barrier);
        VkRenderingAttachmentInfo attachment{};
        attachment.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
        attachment.imageView = slot.fog_view;
        attachment.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        attachment.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        attachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        VkRenderingInfo rendering{};
        rendering.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
        rendering.renderArea.extent = {small_width, small_height};
        rendering.layerCount = rendering.colorAttachmentCount = 1;
        rendering.pColorAttachments = &attachment;
        vkCmdBeginRenderingKHR(commands, &rendering);
        VkViewport viewport{0, 0, static_cast<float>(small_width), static_cast<float>(small_height), 0, 1};
        VkRect2D scissor{{0, 0}, {small_width, small_height}};
        vkCmdSetViewport(commands, 0, 1, &viewport);
        vkCmdSetScissor(commands, 0, 1, &scissor);
        const VkDescriptorSet sets[]{noise, slot.depth, slot.frame};
        vkCmdBindPipeline(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, fog);
        vkCmdBindDescriptorSets(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 0, 3, sets, 0, nullptr);
        const Draw constants{{0, 0, 0, 0}};
        vkCmdPushConstants(commands, layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
                           0, sizeof(constants), &constants);
        vkCmdDraw(commands, 3, 1, 0, 0);
        vkCmdEndRenderingKHR(commands);
        barrier.oldLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        barrier.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
        barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
        vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
            VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);
    }

    void destroy_wetness_target(Slot& slot) {
        if (slot.wetness_view) vkDestroyImageView(config.device, slot.wetness_view, nullptr);
        if (slot.wetness_image) vkDestroyImage(config.device, slot.wetness_image, nullptr);
        if (slot.wetness_memory) vkFreeMemory(config.device, slot.wetness_memory, nullptr);
        slot.wetness_view = VK_NULL_HANDLE;
        slot.wetness_image = VK_NULL_HANDLE;
        slot.wetness_memory = VK_NULL_HANDLE;
        slot.wetness_width = slot.wetness_height = 0;
    }

    void wetness_target(Slot& slot, uint32_t width, uint32_t height) {
        if (slot.wetness_image && slot.wetness_width == width && slot.wetness_height == height) return;
        destroy_wetness_target(slot);
        VkImageCreateInfo image{};
        image.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
        image.imageType = VK_IMAGE_TYPE_2D;
        image.format = fog_format;
        image.extent = {width, height, 1};
        image.mipLevels = image.arrayLayers = 1;
        image.samples = VK_SAMPLE_COUNT_1_BIT;
        image.tiling = VK_IMAGE_TILING_OPTIMAL;
        image.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
        image.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        check(vkCreateImage(config.device, &image, nullptr, &slot.wetness_image));
        VkMemoryRequirements needs{};
        vkGetImageMemoryRequirements(config.device, slot.wetness_image, &needs);
        VkMemoryAllocateInfo allocation{};
        allocation.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
        allocation.allocationSize = needs.size;
        allocation.memoryTypeIndex = memory_type(needs.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, false);
        check(vkAllocateMemory(config.device, &allocation, nullptr, &slot.wetness_memory));
        check(vkBindImageMemory(config.device, slot.wetness_image, slot.wetness_memory, 0));
        VkImageViewCreateInfo view{};
        view.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        view.image = slot.wetness_image;
        view.viewType = VK_IMAGE_VIEW_TYPE_2D;
        view.format = fog_format;
        view.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        check(vkCreateImageView(config.device, &view, nullptr, &slot.wetness_view));
        write_texture(slot.wetness, fog_sampler, slot.wetness_view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        slot.wetness_width = width;
        slot.wetness_height = height;
    }


    void march_wetness(VkCommandBuffer commands, Slot& slot, uint32_t width, uint32_t height) {
        const uint32_t small_width = std::max(1u, (width + fog_divisor - 1) / fog_divisor);
        const uint32_t small_height = std::max(1u, (height + fog_divisor - 1) / fog_divisor);
        wetness_target(slot, small_width, small_height);
        VkImageMemoryBarrier barrier{};
        barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        barrier.srcQueueFamilyIndex = barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.image = slot.wetness_image;
        barrier.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        barrier.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        barrier.newLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        barrier.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
        vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
            0, 0, nullptr, 0, nullptr, 1, &barrier);
        VkRenderingAttachmentInfo attachment{};
        attachment.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
        attachment.imageView = slot.wetness_view;
        attachment.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        attachment.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        attachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        VkRenderingInfo rendering{};
        rendering.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
        rendering.renderArea.extent = {small_width, small_height};
        rendering.layerCount = rendering.colorAttachmentCount = 1;
        rendering.pColorAttachments = &attachment;
        vkCmdBeginRenderingKHR(commands, &rendering);
        VkViewport viewport{0, 0, static_cast<float>(small_width), static_cast<float>(small_height), 0, 1};
        VkRect2D scissor{{0, 0}, {small_width, small_height}};
        vkCmdSetViewport(commands, 0, 1, &viewport);
        vkCmdSetScissor(commands, 0, 1, &scissor);
        const VkDescriptorSet sets[]{slot.depth, slot.depth, slot.frame};
        vkCmdBindPipeline(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, wetness);
        vkCmdBindDescriptorSets(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 0, 3, sets, 0, nullptr);
        const Draw constants{{0, 0, 0, 0}};
        vkCmdPushConstants(commands, layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
                           0, sizeof(constants), &constants);
        vkCmdDraw(commands, 3, 1, 0, 0);
        vkCmdEndRenderingKHR(commands);
        barrier.oldLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        barrier.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
        barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
        vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
            VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);
    }
public:
    bool ready() const { return particles != VK_NULL_HANDLE; }
    void init(const OnyxVulkanConfig& c, VkFormat color_format) {
        config = c;
        format = color_format;
#define LOAD(name) name = reinterpret_cast<PFN_##name>(c.get_device_proc_addr(c.device, #name)); \
        if (!name) throw std::runtime_error("Missing weather pass dispatch: " #name)
        LOAD(vkCreateDescriptorSetLayout); LOAD(vkDestroyDescriptorSetLayout);
        LOAD(vkCreateDescriptorPool); LOAD(vkDestroyDescriptorPool);
        LOAD(vkAllocateDescriptorSets); LOAD(vkUpdateDescriptorSets);
        LOAD(vkCreatePipelineLayout); LOAD(vkDestroyPipelineLayout);
        LOAD(vkCreateShaderModule); LOAD(vkDestroyShaderModule);
        LOAD(vkCreateGraphicsPipelines); LOAD(vkDestroyPipeline);
        LOAD(vkCreateSampler); LOAD(vkDestroySampler);
        LOAD(vkCreateBuffer); LOAD(vkDestroyBuffer);
        LOAD(vkGetBufferMemoryRequirements); LOAD(vkAllocateMemory); LOAD(vkFreeMemory);
        LOAD(vkBindBufferMemory); LOAD(vkMapMemory);
        LOAD(vkCmdBeginRenderingKHR); LOAD(vkCmdEndRenderingKHR);
        LOAD(vkCmdBindPipeline); LOAD(vkCmdBindDescriptorSets);
        LOAD(vkCmdSetViewport); LOAD(vkCmdSetScissor);
        LOAD(vkCmdPushConstants); LOAD(vkCmdDraw); LOAD(vkCmdPipelineBarrier);
        LOAD(vkCreateImage); LOAD(vkDestroyImage); LOAD(vkGetImageMemoryRequirements);
        LOAD(vkBindImageMemory); LOAD(vkCreateImageView); LOAD(vkDestroyImageView);
        LOAD(vkCmdCopyBufferToImage); LOAD(vkUnmapMemory);
#undef LOAD
        auto properties = reinterpret_cast<PFN_vkGetPhysicalDeviceMemoryProperties>(
            c.get_instance_proc_addr(c.instance, "vkGetPhysicalDeviceMemoryProperties"));
        if (!properties) throw std::runtime_error("Missing weather pass dispatch: vkGetPhysicalDeviceMemoryProperties");
        properties(c.physical_device, &memory);
        backdrop.init(c, color_format);
        VkSamplerCreateInfo sampling{};
        sampling.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
        sampling.magFilter = sampling.minFilter = VK_FILTER_NEAREST;
        sampling.addressModeU = sampling.addressModeV = sampling.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        check(vkCreateSampler(c.device, &sampling, nullptr, &depth_sampler));

        check(vkCreateSampler(c.device, &sampling, nullptr, &fog_sampler));


        VkDescriptorSetLayoutBinding texture{};
        texture.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        texture.descriptorCount = 1;
        texture.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
        VkDescriptorSetLayoutCreateInfo descriptors{};
        descriptors.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
        descriptors.bindingCount = 1;
        descriptors.pBindings = &texture;
        check(vkCreateDescriptorSetLayout(c.device, &descriptors, nullptr, &texture_layout));
        VkDescriptorSetLayoutBinding block{};
        block.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        block.descriptorCount = 1;
        block.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
        descriptors.pBindings = &block;
        check(vkCreateDescriptorSetLayout(c.device, &descriptors, nullptr, &frame_layout));

        slots.resize(static_cast<size_t>(c.image_count) * 2);

        const auto count = static_cast<uint32_t>(slots.size());
        VkDescriptorPoolSize sizes[]{{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, count},
                                     {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, count * 3 + 1}};
        VkDescriptorPoolCreateInfo pooling{};
        pooling.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
        pooling.maxSets = count * 4 + 1;
        pooling.poolSizeCount = 2;
        pooling.pPoolSizes = sizes;
        check(vkCreateDescriptorPool(c.device, &pooling, nullptr, &pool));
        const VkDescriptorSetLayout layouts[]{texture_layout, texture_layout, frame_layout, texture_layout};
        VkPushConstantRange constants{VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(Draw)};
        VkPipelineLayoutCreateInfo pipeline_layout{};
        pipeline_layout.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        pipeline_layout.setLayoutCount = 4;
        pipeline_layout.pSetLayouts = layouts;
        pipeline_layout.pushConstantRangeCount = 1;
        pipeline_layout.pPushConstantRanges = &constants;
        check(vkCreatePipelineLayout(c.device, &pipeline_layout, nullptr, &layout));
        modules[0] = module(weather_surface_vert, sizeof(weather_surface_vert));
        modules[1] = module(weather_surface_frag, sizeof(weather_surface_frag));
        modules[2] = module(weather_particles_vert, sizeof(weather_particles_vert));
        modules[3] = module(weather_particles_frag, sizeof(weather_particles_frag));
        modules[4] = module(weather_fog_vert, sizeof(weather_fog_vert));
        modules[5] = module(weather_fog_frag, sizeof(weather_fog_frag));
        surface = pipeline(modules[0], modules[1]);
        modules[8] = module(weather_wetness_frag, sizeof(weather_wetness_frag));
        wetness = pipeline(modules[0], modules[8], Blend::Replace, fog_format);
        modules[6] = module(weather_fog_composite_vert, sizeof(weather_fog_composite_vert));
        modules[7] = module(weather_fog_composite_frag, sizeof(weather_fog_composite_frag));
        fog = pipeline(modules[4], modules[5], Blend::Replace, fog_format);
        fog_composite = pipeline(modules[6], modules[7]);
        glow = pipeline(modules[2], modules[3], Blend::Add);
        for (auto& slot : slots) create_slot(slot);
        create_noise();

        particles = pipeline(modules[2], modules[3]);
    }
    void shutdown() {
        for (auto& slot : slots) {
            destroy_fog_target(slot);
            destroy_wetness_target(slot);
            if (slot.buffer) vkDestroyBuffer(config.device, slot.buffer, nullptr);
            if (slot.memory) vkFreeMemory(config.device, slot.memory, nullptr);
        }
        slots.clear();
        next = 0;
        if (noise_sampler) vkDestroySampler(config.device, noise_sampler, nullptr);
        if (noise_view) vkDestroyImageView(config.device, noise_view, nullptr);
        if (noise_image) vkDestroyImage(config.device, noise_image, nullptr);
        if (noise_memory) vkFreeMemory(config.device, noise_memory, nullptr);
        if (noise_staging) vkDestroyBuffer(config.device, noise_staging, nullptr);
        if (noise_staging_memory) vkFreeMemory(config.device, noise_staging_memory, nullptr);
        noise = VK_NULL_HANDLE;
        noise_sampler = VK_NULL_HANDLE;
        noise_view = VK_NULL_HANDLE;
        noise_image = VK_NULL_HANDLE;
        noise_memory = noise_staging_memory = VK_NULL_HANDLE;
        noise_staging = VK_NULL_HANDLE;
        noise_uploaded = false;
        pending_backdrop = VK_NULL_HANDLE;
        backdrop.shutdown();
        if (surface) vkDestroyPipeline(config.device, surface, nullptr);
        if (wetness) vkDestroyPipeline(config.device, wetness, nullptr);
        if (particles) vkDestroyPipeline(config.device, particles, nullptr);
        if (glow) vkDestroyPipeline(config.device, glow, nullptr);
        if (fog) vkDestroyPipeline(config.device, fog, nullptr);
        if (fog_composite) vkDestroyPipeline(config.device, fog_composite, nullptr);
        if (fog_sampler) vkDestroySampler(config.device, fog_sampler, nullptr);
        fog_sampler = VK_NULL_HANDLE;
        for (auto& shader : modules)
            if (shader) vkDestroyShaderModule(config.device, shader, nullptr);
        if (layout) vkDestroyPipelineLayout(config.device, layout, nullptr);
        if (pool) vkDestroyDescriptorPool(config.device, pool, nullptr);
        if (frame_layout) vkDestroyDescriptorSetLayout(config.device, frame_layout, nullptr);
        if (texture_layout) vkDestroyDescriptorSetLayout(config.device, texture_layout, nullptr);
        if (depth_sampler) vkDestroySampler(config.device, depth_sampler, nullptr);
        surface = particles = glow = fog = fog_composite = wetness = VK_NULL_HANDLE;
        for (auto& shader : modules) shader = VK_NULL_HANDLE;
        layout = VK_NULL_HANDLE;
        pool = VK_NULL_HANDLE;
        frame_layout = texture_layout = VK_NULL_HANDLE;
        depth_sampler = VK_NULL_HANDLE;
    }

    void record(VkCommandBuffer commands, VkImage color, VkImageView color_view, VkImageView depth_view,
                uint32_t width, uint32_t height, const OnyxWeather& weather) {
        auto& slot = slots[next % slots.size()];
        ++next;
        if (slot.depth_view != depth_view) {


            write_texture(slot.depth, depth_sampler, depth_view, VK_IMAGE_LAYOUT_GENERAL);
            slot.depth_view = depth_view;
        }
        if (!noise_uploaded) upload_noise(commands);
        std::memcpy(slot.mapped, &weather.frame, sizeof(OnyxWeatherFrame));
        const size_t cells = static_cast<size_t>(weather::field_size) * weather::field_size;
        auto* heights = static_cast<float*>(slot.mapped) + sizeof(OnyxWeatherFrame) / sizeof(float);
        if (weather.heights) std::memcpy(heights, weather.heights, cells * sizeof(float));
        else std::fill(heights, heights + cells, weather::field_unknown);
        const uint32_t items = weather.items ? std::min(weather.item_count, item_capacity) : 0;
        if (items) std::memcpy(heights + cells, weather.items, sizeof(float) * 4 * items);




        VkDescriptorSet scene = weather.stage == 1 ? pending_backdrop : VK_NULL_HANDLE;
        pending_backdrop = VK_NULL_HANDLE;
        if (!scene)
            scene = reinterpret_cast<VkDescriptorSet>(static_cast<uintptr_t>(
                backdrop.record(commands, color, width, height, 0.35f, 0, 1)));
        if (weather.stage == 0) pending_backdrop = scene;

        VkMemoryBarrier written{};
        written.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
        written.srcAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT | VK_ACCESS_MEMORY_WRITE_BIT;
        written.dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_READ_BIT |
            VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
        vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
            VK_PIPELINE_STAGE_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT |
            VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, 0, 1, &written, 0, nullptr, 0, nullptr);
        const bool fogging = weather.stage == 0 && weather.frame.fog_color[3] > 0.001f;
        if (fogging) march_fog(commands, slot, width, height);
        const bool wet = weather.stage == 0 && weather.frame.rain[1] > 0.0f;
        if (wet) march_wetness(commands, slot, width, height);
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
        VkViewport viewport{0, 0, static_cast<float>(width), static_cast<float>(height), 0, 1};
        VkRect2D scissor{{0, 0}, {width, height}};
        vkCmdSetViewport(commands, 0, 1, &viewport);
        vkCmdSetScissor(commands, 0, 1, &scissor);
        const auto draw = [&](VkPipeline which, int mode, uint32_t vertices, uint32_t instances) {
            if (!vertices || !instances) return;

            const VkDescriptorSet sets[]{which == fog_composite ? slot.fog : scene, slot.depth, slot.frame,
                wet ? slot.wetness : scene};
            vkCmdBindPipeline(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, which);
            vkCmdBindDescriptorSets(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 0, 4, sets, 0, nullptr);
            const Draw constants{{mode, 0, 0, 0}};
            vkCmdPushConstants(commands, layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
                               0, sizeof(constants), &constants);
            vkCmdDraw(commands, vertices, instances, 0, 0);
        };
        const auto count = [](float value) {
            return value > 0 && value < 1e6f ? static_cast<uint32_t>(value) : 0u;
        };
        if (weather.stage == 0) {


            const auto& f = weather.frame;
            if (f.sky[3] > 0.001f || f.rain[1] > 0.001f || f.counts[3] > 0.001f || f.haze[0] > 0.001f)
                draw(surface, 0, 3, 1);

            if (fogging) draw(fog_composite, 0, 3, 1);
        } else {

            if (weather.frame.extra[1] > 0.001f) draw(glow, 3, 3, 1);
            draw(glow, 2, 6, std::min(count(weather.frame.counts[0]), items / 3));
            draw(particles, 1, 6, count(weather.frame.depth[3]));
            draw(particles, 0, 6, count(weather.frame.depth[2]));
            draw(particles, 4, 6, count(weather.frame.counts[1]));
        }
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
