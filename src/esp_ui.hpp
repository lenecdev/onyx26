#pragma once
#include "onyx/api.h"
#include "modules/esp.hpp"
#include "ui/widgets.hpp"
#include "world_fade.hpp"
#include "imgui.h"

namespace onyx {
























class EspOrder {
public:
    void begin(ImDrawList* draw);


    void channel(ImDrawList* draw, float distance);
    void end(ImDrawList* draw);
private:
    ImDrawListSplitter splitter_;
    bool open_{};
};





bool book_icon(OnyxItemIcons* icons, int32_t entity, int32_t slot, ImVec2 at, float size,
               float opacity);




void draw_esp(const ui::Painter& painter, const OnyxEspWorld* world, const EspSnapshot& config,
              ImVec2 display, const ImTextureID* atlases, ImTextureID backdrop, bool flip_y,
              EntityFades<EspTrail>& fades, float delta, float seconds, OnyxItemIcons* icons,
              EspOrder& layers);
}
