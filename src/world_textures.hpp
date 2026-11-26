#pragma once
#include "onyx/api.h"
#include "imgui.h"
#include "imgui_impl_vulkan.h"
#include <array>
#include <stdexcept>
#include <vector>

namespace onyx {










class WorldTextures {
public:



    static constexpr size_t channels = 3;
private:
    OnyxVulkanConfig config{};
    VkSampler sampler{};
    struct Slot { VkImageView view{}; VkDescriptorSet texture{}; };


    std::array<std::vector<Slot>, channels> slots;
    size_t next{};
#define DISPATCH(name) PFN_##name name{}
    DISPATCH(vkCreateSampler); DISPATCH(vkDestroySampler);
#undef DISPATCH
public:
    void init(const OnyxVulkanConfig& c) {
        config = c;
#define LOAD(name) name = reinterpret_cast<PFN_##name>(c.get_device_proc_addr(c.device, #name)); \
        if (!name) throw std::runtime_error("Missing world texture Vulkan dispatch: " #name)
        LOAD(vkCreateSampler); LOAD(vkDestroySampler);
#undef LOAD
        VkSamplerCreateInfo sampling{};
        sampling.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;





        sampling.magFilter = VK_FILTER_NEAREST;
        sampling.minFilter = VK_FILTER_LINEAR;



        sampling.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
        sampling.minLod = sampling.maxLod = 0;
        sampling.addressModeU = sampling.addressModeV = sampling.addressModeW =
            VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        if (vkCreateSampler(c.device, &sampling, nullptr, &sampler) != VK_SUCCESS)
            throw std::runtime_error("Unable to create the world texture sampler");
        for (auto& ring : slots) ring.resize(c.image_count ? c.image_count : 2);
    }
    bool ready() const { return sampler != VK_NULL_HANDLE; }



    ImTextureID bind(size_t channel, VkImageView view) {
        if (!ready() || !view || channel >= slots.size() || slots[channel].empty()) return 0;
        Slot& slot = slots[channel][next % slots[channel].size()];
        if (slot.view != view) {
            if (slot.texture) ImGui_ImplVulkan_RemoveTexture(slot.texture);
            slot.texture = nullptr;
            slot.view = VK_NULL_HANDLE;


            slot.texture = ImGui_ImplVulkan_AddTexture(sampler, view, VK_IMAGE_LAYOUT_GENERAL);
            if (!slot.texture) return 0;
            slot.view = view;
        }
        return reinterpret_cast<ImTextureID>(slot.texture);
    }
    void advance() { ++next; }


    void shutdown() {
        for (auto& ring : slots) {
            for (auto& slot : ring)
                if (slot.texture) ImGui_ImplVulkan_RemoveTexture(slot.texture);
            ring.clear();
        }
        next = 0;
        if (sampler && vkDestroySampler) vkDestroySampler(config.device, sampler, nullptr);
        sampler = VK_NULL_HANDLE;
        config = {};
    }
};
}
