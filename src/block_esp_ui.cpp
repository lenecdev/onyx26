#include "block_esp_ui.hpp"
#include "boxes/projection.hpp"
#include <algorithm>
#include <cmath>

namespace onyx {
namespace {
ImU32 rgba(unsigned rgb, float alpha) {
    const int a = static_cast<int>(std::clamp(alpha, 0.0f, 1.0f) * 255.0f + 0.5f);
    return IM_COL32((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF, a);
}
}

bool block_esp_color(const OnyxBlockBox& box, int32_t own_bed_color, const BlockEspSnapshot& config,
                     unsigned& rgb) {
    if (!config.wants(box.kind)) return false;
    if (box.kind == ONYX_BLOCK_FOUND) {
        if (box.extra < 0 || static_cast<size_t>(box.extra) >= config.found.size()) return false;
        rgb = config.found[static_cast<size_t>(box.extra)];
        return true;
    }
    rgb = config.colors[box.kind];


    if (box.kind == ONYX_BLOCK_BED && own_bed_color >= 0 && box.extra == own_bed_color) {
        if (config.hide_own) return false;
        rgb = config.own_rgb;
    }
    return true;
}

void draw_block_boxes(ImDrawList* draw, const OnyxBlockWorld* world, const BlockEspSnapshot& config,
                      ImVec2 display, EntityFades<BlockTrail>& fades, float delta) {
    if (!draw || !config.active()) { fades.forget(); return; }
    if (!(display.x > 0) || !(display.y > 0)) return;
    if (!world || !world->valid || world->struct_size != sizeof(OnyxBlockWorld)) return;
    boxes::Matrix matrix;
    for (int i = 0; i < 16; ++i) {
        if (!std::isfinite(world->view_projection[i])) return;
        matrix.m[i] = world->view_projection[i];
    }
    const auto range = static_cast<float>(config.distance);
    const auto thickness = static_cast<float>(config.thickness);
    const int32_t own = world->own_bed_color;
    fades.advance(delta);
    const auto emit = [&](const OnyxBlockBox& box, float fade) {
        unsigned rgb = 0;
        if (!block_esp_color(box, own, config, rgb)) return;
        const float opacity = fade_ease(fade) * fade_ease(config.fade)
                            * distance_fade(box.distance, config.limited() ? range : 0);
        if (!(opacity > 0)) return;
        const auto shape = boxes::shape_of_box(matrix, {box.x, box.y, box.z}, {box.sx, box.sy, box.sz},
                                               {display.x, display.y});
        if (!shape.on_screen({display.x, display.y})) return;
        const ImU32 fill = rgba(rgb, static_cast<float>(config.fill_opacity) * opacity);
        const ImU32 outline = rgba(rgb, static_cast<float>(config.outline_opacity) * opacity);
        if (config.filled()) {
            if (config.mode == 0) {
                draw->AddRectFilled({shape.min.x, shape.min.y}, {shape.max.x, shape.max.y}, fill);
            } else for (int f = 0; f < shape.face_total; ++f) {
                ImVec2 quad[4];
                for (int i = 0; i < 4; ++i) quad[i] = {shape.faces[f].points[i].x, shape.faces[f].points[i].y};
                draw->AddConvexPolyFilled(quad, 4, fill);
            }
        }
        if (config.outlined()) {
            if (config.mode == 0) {
                draw->AddRect({shape.min.x, shape.min.y}, {shape.max.x, shape.max.y}, outline, 0, 0, thickness);
            } else for (int e = 0; e < shape.edge_total; ++e) {
                draw->AddLine({shape.edges[e].a.x, shape.edges[e].a.y},
                              {shape.edges[e].b.x, shape.edges[e].b.y}, outline, thickness);
            }
        }
    };
    for (uint32_t i = 0; i < world->count; ++i) {
        const OnyxBlockBox& box = world->boxes[i];
        if (!config.wants(box.kind) || !std::isfinite(box.distance)) continue;
        if (config.limited() && box.distance > range) continue;
        const auto& track = fades.see(box.id, box, delta);
        emit(box, track.alpha);
    }
    fades.leaving([&](EntityFades<BlockTrail>::Track& track) { emit(track.trail.entity(), track.alpha); });
}
}
