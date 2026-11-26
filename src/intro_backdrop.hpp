#pragma once
#include "onyx/api.h"
#include "imgui.h"
#include "imgui_impl_vulkan.h"
#include "intro_gaussian.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
#include <vector>

namespace onyx {














class IntroBackdrop {
    struct Image {
        VkImage image{}; VkDeviceMemory memory{}; VkImageView view{}; VkDescriptorSet texture{};
        uint32_t width{}, height{};
    };



    struct Slot { std::vector<Image> images; uint32_t width{}, height{}; int levels = 1; };
    OnyxVulkanConfig config{};
    VkFormat format{};
    VkPhysicalDeviceMemoryProperties memory{};
    IntroGaussian gaussian;
    std::vector<Slot> slots;
    size_t next{};
    VkSampler sampler{};
#define DISPATCH(name) PFN_##name name{}
    DISPATCH(vkCreateImage); DISPATCH(vkDestroyImage);
    DISPATCH(vkGetImageMemoryRequirements); DISPATCH(vkAllocateMemory);
    DISPATCH(vkFreeMemory); DISPATCH(vkBindImageMemory);
    DISPATCH(vkCreateImageView); DISPATCH(vkDestroyImageView);
    DISPATCH(vkCreateSampler); DISPATCH(vkDestroySampler);
    DISPATCH(vkCmdPipelineBarrier); DISPATCH(vkCmdBlitImage);
#undef DISPATCH
    static void check(VkResult result) {
        if (result != VK_SUCCESS) throw std::runtime_error("Intro backdrop Vulkan allocation failed");
    }
public:
    void init(const OnyxVulkanConfig& c, VkFormat color_format) {
        config = c;
        format = color_format;
#define LOAD(name) name = reinterpret_cast<PFN_##name>(c.get_device_proc_addr(c.device, #name)); \
        if (!name) throw std::runtime_error("Missing intro Vulkan dispatch: " #name)
        LOAD(vkCreateImage); LOAD(vkDestroyImage); LOAD(vkGetImageMemoryRequirements);
        LOAD(vkAllocateMemory); LOAD(vkFreeMemory); LOAD(vkBindImageMemory);
        LOAD(vkCreateImageView); LOAD(vkDestroyImageView); LOAD(vkCreateSampler);
        LOAD(vkDestroySampler); LOAD(vkCmdPipelineBarrier); LOAD(vkCmdBlitImage);
#undef LOAD
        auto properties = reinterpret_cast<PFN_vkGetPhysicalDeviceFormatProperties>(
            c.get_instance_proc_addr(c.instance, "vkGetPhysicalDeviceFormatProperties"));
        auto memory_properties = reinterpret_cast<PFN_vkGetPhysicalDeviceMemoryProperties>(
            c.get_instance_proc_addr(c.instance, "vkGetPhysicalDeviceMemoryProperties"));
        if (!properties || !memory_properties) throw std::runtime_error("Missing intro physical-device dispatch");
        VkFormatProperties support{};
        properties(c.physical_device, format, &support);
        constexpr auto required = VK_FORMAT_FEATURE_BLIT_SRC_BIT | VK_FORMAT_FEATURE_BLIT_DST_BIT |
            VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT |
            VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT;
        if ((support.optimalTilingFeatures & required) != required)
            throw std::runtime_error("Source format does not support linear backdrop blur");
        memory_properties(c.physical_device, &memory);
        VkSamplerCreateInfo sampling{};
        sampling.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
        sampling.magFilter = sampling.minFilter = VK_FILTER_LINEAR;
        sampling.addressModeU = sampling.addressModeV = sampling.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        check(vkCreateSampler(c.device, &sampling, nullptr, &sampler));
        gaussian.init(c, format);
        slots.resize(c.image_count);
    }
    bool ready() const { return !slots.empty(); }
private:
    Slot create_slot(uint32_t width, uint32_t height, int levels) {
        Slot slot{};
        slot.width = width;
        slot.height = height;
        slot.levels = levels;
        slot.images.resize(static_cast<size_t>(levels) + 2);
        const auto& c = config;
        try {
            for (size_t index = 0; index < slot.images.size(); ++index) {
                auto& image = slot.images[index];


                const int step = std::min(static_cast<int>(index), levels - 1);
                image.width = std::max(1u, width >> step);
                image.height = std::max(1u, height >> step);
                VkImageCreateInfo info{};
                info.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
                info.imageType = VK_IMAGE_TYPE_2D;
                info.format = format;
                info.extent = {image.width, image.height, 1};
                info.mipLevels = info.arrayLayers = 1;
                info.samples = VK_SAMPLE_COUNT_1_BIT;
                info.tiling = VK_IMAGE_TILING_OPTIMAL;
                info.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT |
                    VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
                check(vkCreateImage(c.device, &info, nullptr, &image.image));
                VkMemoryRequirements requirements{};
                vkGetImageMemoryRequirements(c.device, image.image, &requirements);
                uint32_t type = 0;
                while (type < memory.memoryTypeCount && (!(requirements.memoryTypeBits & (1u << type)) ||
                    !(memory.memoryTypes[type].propertyFlags & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT))) ++type;
                if (type == memory.memoryTypeCount) throw std::runtime_error("No backdrop image memory type");
                VkMemoryAllocateInfo allocation{};
                allocation.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
                allocation.allocationSize = requirements.size;
                allocation.memoryTypeIndex = type;
                check(vkAllocateMemory(c.device, &allocation, nullptr, &image.memory));
                check(vkBindImageMemory(c.device, image.image, image.memory, 0));
                VkImageViewCreateInfo view{};
                view.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
                view.image = image.image;
                view.viewType = VK_IMAGE_VIEW_TYPE_2D;
                view.format = format;
                view.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
                check(vkCreateImageView(c.device, &view, nullptr, &image.view));
                image.texture = ImGui_ImplVulkan_AddTexture(sampler, image.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
                if (!image.texture) throw std::runtime_error("Unable to allocate backdrop descriptor");
            }
        } catch (...) {
            destroy_slot(slot);
            throw;
        }
        return slot;
    }
    void destroy_slot(Slot& slot) {
        for (auto& image : slot.images) {
            if (image.texture) ImGui_ImplVulkan_RemoveTexture(image.texture);
            if (image.view) vkDestroyImageView(config.device, image.view, nullptr);
            if (image.image) vkDestroyImage(config.device, image.image, nullptr);
            if (image.memory) vkFreeMemory(config.device, image.memory, nullptr);
        }
        slot = {};
    }
public:
    void shutdown() {
        for (auto& slot : slots) destroy_slot(slot);
        slots.clear();
        gaussian.shutdown();
        if (sampler) vkDestroySampler(config.device, sampler, nullptr);
        sampler = VK_NULL_HANDLE;
        next = 0;
    }











    ImTextureID prepare(uint32_t width, uint32_t height, uint32_t long_edge_cap = 960, int levels = 1) {
        levels = std::clamp(levels, 1, 6);
        auto& slot = slots[next % slots.size()];
        const double factor = long_edge_cap
            ? std::min(0.5, static_cast<double>(long_edge_cap) / std::max(width, height)) : 0.5;
        const uint32_t base_width = std::max(1u, static_cast<uint32_t>(std::ceil(width * factor)));
        const uint32_t base_height = std::max(1u, static_cast<uint32_t>(std::ceil(height * factor)));
        if (slot.width != base_width || slot.height != base_height || slot.levels != levels) {
            auto replacement = create_slot(base_width, base_height, levels);


            destroy_slot(slot);
            slot = replacement;
        }
        return (ImTextureID)slot.images.back().texture;
    }
    ImTextureID record(VkCommandBuffer commands, VkImage source, uint32_t width, uint32_t height,
                       float spread = 1, uint32_t long_edge_cap = 960, int levels = 1) {
        levels = std::clamp(levels, 1, 6);
        prepare(width, height, long_edge_cap, levels);
        auto& slot = slots[next % slots.size()];
        ++next;
        VkMemoryBarrier scene{};
        scene.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
        scene.srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT;
        scene.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
        vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
            0, 1, &scene, 0, nullptr, 0, nullptr);
        VkImageMemoryBarrier target{};
        target.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        target.srcQueueFamilyIndex = target.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        target.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        const auto blit = [&](VkImage from, VkImageLayout from_layout, uint32_t from_width,
                              uint32_t from_height, const Image& to) {
            target.image = to.image;
            target.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
            target.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
            target.srcAccessMask = 0;
            target.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
            vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
                0, 0, nullptr, 0, nullptr, 1, &target);
            VkImageBlit region{};
            region.srcSubresource = region.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
            region.srcOffsets[1] = {static_cast<int32_t>(from_width), static_cast<int32_t>(from_height), 1};
            region.dstOffsets[1] = {static_cast<int32_t>(to.width), static_cast<int32_t>(to.height), 1};
            vkCmdBlitImage(commands, from, from_layout, to.image,
                VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region, VK_FILTER_LINEAR);
        };
        const auto readable = [&](const Image& image, VkImageLayout layout, VkAccessFlags access,
                                  VkPipelineStageFlags stage) {
            target.image = image.image;
            target.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
            target.newLayout = layout;
            target.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
            target.dstAccessMask = access;
            vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_TRANSFER_BIT, stage,
                0, 0, nullptr, 0, nullptr, 1, &target);
        };


        blit(source, VK_IMAGE_LAYOUT_GENERAL, width, height, slot.images[0]);
        for (int level = 1; level < levels; ++level) {
            readable(slot.images[level - 1], VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                     VK_ACCESS_TRANSFER_READ_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);
            blit(slot.images[level - 1].image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                 slot.images[level - 1].width, slot.images[level - 1].height, slot.images[level]);
        }
        const Image& reduced = slot.images[static_cast<size_t>(levels) - 1];
        readable(reduced, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                 VK_ACCESS_SHADER_READ_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
        const Image& pass = slot.images[static_cast<size_t>(levels)];
        const Image& out = slot.images[static_cast<size_t>(levels) + 1];
        gaussian.record(commands, reduced.texture, pass.image, pass.view,
            pass.width, pass.height, true, spread);
        gaussian.record(commands, pass.texture, out.image, out.view,
            out.width, out.height, false, spread);

        scene.srcAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
        scene.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
        vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
            0, 1, &scene, 0, nullptr, 0, nullptr);
        return (ImTextureID)out.texture;
    }
};
}
