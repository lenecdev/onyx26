#include "boxes_ui.hpp"
#include "boxes/projection.hpp"
#include <algorithm>

namespace onyx {
namespace {
ImU32 rgba(unsigned rgb, float alpha) {
    const int a = static_cast<int>(std::clamp(alpha, 0.0f, 1.0f) * 255.0f + 0.5f);
    return IM_COL32((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF, a);
}
void segment(ImDrawList* draw, ImVec2 a, ImVec2 b, ImU32 colour, float thickness) {
    draw->AddLine(a, b, colour, thickness);
}
}

void draw_boxes(ImDrawList* draw, const OnyxWorld* world, const BoxesSnapshot& config, ImVec2 display,
                EntityFades<BoxTrail>& fades, float delta) {
    if (!draw || !config.active()) { fades.forget(); return; }
    if (!(display.x > 0) || !(display.y > 0)) return;
    if (!world || !world->valid || world->struct_size != sizeof(OnyxWorld)) return;
    boxes::Matrix matrix;
    for (int i = 0; i < 16; ++i) {
        if (!std::isfinite(world->view_projection[i])) return;
        matrix.m[i] = world->view_projection[i];
    }
    const auto range = static_cast<float>(config.distance);
    const auto thickness = static_cast<float>(config.thickness);
    fades.advance(delta);



    const auto emit = [&](const OnyxBoxEntity& entity, float fade) {
        const float opacity = fade_ease(fade) * fade_ease(config.fade)
                            * distance_fade(entity.distance, config.limited() ? range : 0);
        if (!(opacity > 0)) return;
        const auto shape = boxes::shape_of(matrix, {entity.x, entity.y, entity.z},
                                           entity.width, entity.height, {display.x, display.y});
        if (!shape.on_screen({display.x, display.y})) return;
        const ImU32 fill = rgba(config.fill_rgb, static_cast<float>(config.fill_opacity) * opacity);
        const ImU32 outline = rgba(config.outline_rgb,
                                   static_cast<float>(config.outline_opacity) * opacity);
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
                draw->AddRect({shape.min.x, shape.min.y}, {shape.max.x, shape.max.y},
                              outline, 0, 0, thickness);
            } else for (int e = 0; e < shape.edge_total; ++e) {
                segment(draw, {shape.edges[e].a.x, shape.edges[e].a.y},
                        {shape.edges[e].b.x, shape.edges[e].b.y}, outline, thickness);
            }
        }
    };
    for (uint32_t i = 0; i < world->entity_count; ++i) {
        const OnyxBoxEntity& entity = world->entities[i];
        if (entity.flags & ONYX_BOX_SELF) continue;


        if (!config.wants(box_kind(entity.flags))) continue;
        if (!std::isfinite(entity.distance)) continue;
        if (config.limited() && entity.distance > range) continue;
        const auto& track = fades.see(entity.id, entity, delta);
        emit(entity, track.alpha);
    }



    fades.leaving([&](EntityFades<BoxTrail>::Track& track) { emit(track.trail.entity(), track.alpha); });
}
}
