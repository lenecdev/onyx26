#pragma once
#include "imgui.h"
#include "modules/arrows.hpp"
#include "onyx/api.h"
#include <array>
#include <cstdint>
#include <vector>

namespace onyx {




struct ArrowLevel {
    ImVec2 uv_min{}, uv_max{};
    int size{};
};
struct ArrowArt {
    ImTextureID texture{};
    std::array<std::vector<ArrowLevel>, 3> designs{};
    bool ready(ArrowDesign design) const {
        return texture && !designs[static_cast<size_t>(design)].empty();
    }
    const ArrowLevel* level(ArrowDesign design, float pixels) const;
};




struct ArrowRing {
    float step{};
    bool started{};
};



struct AdditiveHook {
    ImDrawCallback begin{};
    void* data{};
};



uint32_t arrow_with_alpha(uint32_t argb, float alpha);
uint32_t arrow_mix(uint32_t from, uint32_t to, float amount);



float arrow_bearing(float x, float z, float yaw);

float arrow_ring_step(float step, float target, float milliseconds);





int draw_arrows(ImDrawList* draw, const OnyxArrows* world, const ArrowsSnapshot& config,
                ImVec2 display, float layer_scale, const ArrowArt& art, ArrowRing& ring,
                float delta, AdditiveHook additive);
}
