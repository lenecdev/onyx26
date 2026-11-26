#pragma once
#include "imgui.h"
#include "modules/block_esp.hpp"
#include "onyx/api.h"
#include "world_fade.hpp"

namespace onyx {

struct BlockTrail {
    using Entity = OnyxBlockBox;
    Entity data{};
    void capture(const Entity& box) { data = box; }
    Entity& entity() { return data; }
};



bool block_esp_color(const OnyxBlockBox& box, int32_t own_bed_color, const BlockEspSnapshot& config,
                     unsigned& rgb);




void draw_block_boxes(ImDrawList* draw, const OnyxBlockWorld* world, const BlockEspSnapshot& config,
                      ImVec2 display, EntityFades<BlockTrail>& fades, float delta);
}
