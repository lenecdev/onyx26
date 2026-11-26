#pragma once
#include "esp_ui.hpp"
#include "imgui.h"
#include "modules/bed_plates.hpp"
#include "onyx/api.h"
#include "ui/widgets.hpp"
#include "world_fade.hpp"

namespace onyx {

struct BedPlateTrail {
    using Entity = OnyxBedPlate;
    Entity data{};
    void capture(const Entity& plate) { data = plate; }
    Entity& entity() { return data; }
};






void draw_bed_plates(const ui::Painter& painter, const OnyxBedPlates* world,
                     const BedPlatesSnapshot& config, ImVec2 display, ImTextureID backdrop,
                     bool flip_y, EntityFades<BedPlateTrail>& fades, float delta,
                     OnyxItemIcons* icons, EspOrder& layers);
}
