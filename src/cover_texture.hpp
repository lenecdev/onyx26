#pragma once
#include "onyx/api.h"
#include "imgui.h"
#include "imgui_impl_vulkan.h"
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <vector>

namespace onyx {






class CoverTexture {
    OnyxVulkanConfig config{};
    VkPhysicalDeviceMemoryProperties memory{};
    VkSampler sampler{};
    struct Slot {
        VkImage image{};
        VkDeviceMemory image_memory{};
        VkImageView view{};
        VkBuffer staging{};
        VkDeviceMemory staging_memory{};
        void* mapped{};
        VkDescriptorSet texture{};
        uint64_t used{};
        bool initialized{};
    };
    std::vector<Slot> slots;
    uint32_t side{};
    int current = -1;
    uint64_t version{}, frame{1};
#define DISPATCH(name) PFN_##name name{}
    DISPATCH(vkCreateSampler); DISPATCH(vkDestroySampler);
    DISPATCH(vkCreateBuffer); DISPATCH(vkDestroyBuffer);
    DISPATCH(vkGetBufferMemoryRequirements); DISPATCH(vkAllocateMemory); DISPATCH(vkFreeMemory);
    DISPATCH(vkBindBufferMemory); DISPATCH(vkMapMemory); DISPATCH(vkUnmapMemory);
    DISPATCH(vkCreateImage); DISPATCH(vkDestroyImage); DISPATCH(vkGetImageMemoryRequirements);
    DISPATCH(vkBindImageMemory); DISPATCH(vkCreateImageView); DISPATCH(vkDestroyImageView);
    DISPATCH(vkCmdPipelineBarrier); DISPATCH(vkCmdCopyBufferToImage);
#undef DISPATCH
    static void check(VkResult result) {
        if (result != VK_SUCCESS) throw std::runtime_error("Cover texture Vulkan creation failed");
    }
    uint32_t memory_type(uint32_t bits, VkMemoryPropertyFlags wanted, bool required) const {
        for (uint32_t type = 0; type < memory.memoryTypeCount; ++type)
            if ((bits & (1u << type)) && (memory.memoryTypes[type].propertyFlags & wanted) == wanted) return type;
        if (!required)
            for (uint32_t type = 0; type < memory.memoryTypeCount; ++type)
                if (bits & (1u << type)) return type;
        throw std::runtime_error("No suitable memory for the cover texture");
    }
    void create(Slot& slot) {
        const VkDeviceSize bytes = VkDeviceSize(side) * side * 4;
        VkBufferCreateInfo buffer{};
        buffer.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
        buffer.size = bytes;
        buffer.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
        check(vkCreateBuffer(config.device, &buffer, nullptr, &slot.staging));
        VkMemoryRequirements needs{};
        vkGetBufferMemoryRequirements(config.device, slot.staging, &needs);
        VkMemoryAllocateInfo allocation{};
        allocation.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
        allocation.allocationSize = needs.size;
        allocation.memoryTypeIndex = memory_type(needs.memoryTypeBits,
            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, true);
        check(vkAllocateMemory(config.device, &allocation, nullptr, &slot.staging_memory));
        check(vkBindBufferMemory(config.device, slot.staging, slot.staging_memory, 0));
        check(vkMapMemory(config.device, slot.staging_memory, 0, VK_WHOLE_SIZE, 0, &slot.mapped));
        VkImageCreateInfo image{};
        image.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
        image.imageType = VK_IMAGE_TYPE_2D;
        image.format = VK_FORMAT_R8G8B8A8_UNORM;
        image.extent = {side, side, 1};
        image.mipLevels = image.arrayLayers = 1;
        image.samples = VK_SAMPLE_COUNT_1_BIT;
        image.tiling = VK_IMAGE_TILING_OPTIMAL;
        image.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
        image.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        check(vkCreateImage(config.device, &image, nullptr, &slot.image));
        vkGetImageMemoryRequirements(config.device, slot.image, &needs);
        allocation.allocationSize = needs.size;
        allocation.memoryTypeIndex = memory_type(needs.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, false);
        check(vkAllocateMemory(config.device, &allocation, nullptr, &slot.image_memory));
        check(vkBindImageMemory(config.device, slot.image, slot.image_memory, 0));
        VkImageViewCreateInfo view{};
        view.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        view.image = slot.image;
        view.viewType = VK_IMAGE_VIEW_TYPE_2D;
        view.format = VK_FORMAT_R8G8B8A8_UNORM;
        view.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        check(vkCreateImageView(config.device, &view, nullptr, &slot.view));
        slot.texture = ImGui_ImplVulkan_AddTexture(sampler, slot.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        if (!slot.texture) throw std::runtime_error("Unable to allocate the cover descriptor");
    }
    void destroy(Slot& slot) {
        if (slot.texture) ImGui_ImplVulkan_RemoveTexture(slot.texture);
        if (slot.view) vkDestroyImageView(config.device, slot.view, nullptr);
        if (slot.image) vkDestroyImage(config.device, slot.image, nullptr);
        if (slot.image_memory) vkFreeMemory(config.device, slot.image_memory, nullptr);
        if (slot.mapped) vkUnmapMemory(config.device, slot.staging_memory);
        if (slot.staging) vkDestroyBuffer(config.device, slot.staging, nullptr);
        if (slot.staging_memory) vkFreeMemory(config.device, slot.staging_memory, nullptr);
        slot = {};
    }
public:

    void init(const OnyxVulkanConfig& c, uint32_t size) {
        config = c;
        side = size;
#define LOAD(name) name = reinterpret_cast<PFN_##name>(c.get_device_proc_addr(c.device, #name)); \
        if (!name) throw std::runtime_error("Missing cover texture dispatch: " #name)
        LOAD(vkCreateSampler); LOAD(vkDestroySampler);
        LOAD(vkCreateBuffer); LOAD(vkDestroyBuffer);
        LOAD(vkGetBufferMemoryRequirements); LOAD(vkAllocateMemory); LOAD(vkFreeMemory);
        LOAD(vkBindBufferMemory); LOAD(vkMapMemory); LOAD(vkUnmapMemory);
        LOAD(vkCreateImage); LOAD(vkDestroyImage); LOAD(vkGetImageMemoryRequirements);
        LOAD(vkBindImageMemory); LOAD(vkCreateImageView); LOAD(vkDestroyImageView);
        LOAD(vkCmdPipelineBarrier); LOAD(vkCmdCopyBufferToImage);
#undef LOAD
        auto properties = reinterpret_cast<PFN_vkGetPhysicalDeviceMemoryProperties>(
            c.get_instance_proc_addr(c.instance, "vkGetPhysicalDeviceMemoryProperties"));
        if (!properties) throw std::runtime_error("Missing cover texture dispatch: vkGetPhysicalDeviceMemoryProperties");
        properties(c.physical_device, &memory);
        VkSamplerCreateInfo sampling{};
        sampling.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;

        sampling.magFilter = sampling.minFilter = VK_FILTER_LINEAR;
        sampling.addressModeU = sampling.addressModeV = sampling.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        check(vkCreateSampler(c.device, &sampling, nullptr, &sampler));
        slots.resize(c.image_count > 1 ? c.image_count + 1 : 3);
    }
    bool ready() const { return sampler != VK_NULL_HANDLE; }
    uint64_t shown_version() const { return version; }


    ImTextureID update(VkCommandBuffer commands, uint64_t art_version, const std::vector<uint8_t>& rgba) {
        ++frame;
        if (art_version == 0) { version = 0; current = -1; return 0; }
        if (art_version != version && rgba.size() == size_t(side) * side * 4) {

            int chosen = -1;
            for (int i = 0; i < int(slots.size()); ++i) {
                if (i == current || slots[i].used + slots.size() > frame) continue;
                if (chosen < 0 || slots[i].used < slots[chosen].used) chosen = i;
            }
            if (chosen >= 0) {
                Slot& slot = slots[chosen];
                if (!slot.texture) create(slot);
                std::memcpy(slot.mapped, rgba.data(), rgba.size());
                VkImageMemoryBarrier barrier{};
                barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
                barrier.srcQueueFamilyIndex = barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
                barrier.image = slot.image;
                barrier.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
                barrier.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
                barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
                barrier.srcAccessMask = slot.initialized ? VK_ACCESS_SHADER_READ_BIT : 0;
                barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
                vkCmdPipelineBarrier(commands, slot.initialized ? VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT
                                                                : VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
                    VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);
                VkBufferImageCopy region{};
                region.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
                region.imageExtent = {side, side, 1};
                vkCmdCopyBufferToImage(commands, slot.staging, slot.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
                barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
                barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
                barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
                barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
                vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                    0, 0, nullptr, 0, nullptr, 1, &barrier);
                slot.initialized = true;
                current = chosen;
                version = art_version;
            }
        }
        if (current < 0) return 0;
        slots[current].used = frame;
        return reinterpret_cast<ImTextureID>(slots[current].texture);
    }
    void shutdown() {
        for (auto& slot : slots) destroy(slot);
        slots.clear();
        if (sampler && vkDestroySampler) vkDestroySampler(config.device, sampler, nullptr);
        sampler = VK_NULL_HANDLE;
        current = -1;
        version = 0;
        config = {};
    }
};
}
