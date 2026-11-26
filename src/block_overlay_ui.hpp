#pragma once
#include "block_overlay_motion.hpp"
#include "imgui.h"
#include "modules/block_overlay.hpp"
#include "onyx/api.h"

namespace onyx {


void draw_block_overlay(ImDrawList* draw, const OnyxBlockOverlay* record, const BlockOverlaySnapshot& config,
                        ImVec2 display, block_overlay::Animator& motion, float delta);
}
