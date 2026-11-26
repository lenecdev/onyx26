#pragma once
#include "imgui.h"
#include "modules/boxes.hpp"
#include "onyx/api.h"
#include "world_fade.hpp"

namespace onyx {









void draw_boxes(ImDrawList* draw, const OnyxWorld* world, const BoxesSnapshot& config, ImVec2 display,
                EntityFades<BoxTrail>& fades, float delta);
}
