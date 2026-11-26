#include "block_overlay_ui.hpp"
#include "boxes/projection.hpp"
#include "world_fade.hpp"
#include <algorithm>
#include <cmath>

namespace onyx {
namespace {
using boxes::Clip;
using boxes::Vec3;

ImU32 rgba(unsigned rgb, float alpha) {
    const int a = static_cast<int>(std::clamp(alpha, 0.0f, 1.0f) * 255.0f + 0.5f);
    return IM_COL32((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF, a);
}



struct Projected {
    Vec3 low, high;
    Clip corners[8];



    unsigned always{}, hidden{};



    bool facing(int face) const {
        if (hidden & (1u << face)) return false;
        if (always & (1u << face)) return true;
        switch (face) {
            case 0: return high.x < 0; case 1: return low.x > 0;
            case 2: return high.y < 0; case 3: return low.y > 0;
            case 4: return high.z < 0; default: return low.z > 0;
        }
    }
};
Projected project(const boxes::Matrix& matrix, const block_overlay::Box& box, const double camera[3]) {
    Projected out;
    out.low = {static_cast<float>(box.min[0] - camera[0]), static_cast<float>(box.min[1] - camera[1]),
               static_cast<float>(box.min[2] - camera[2])};
    out.high = {static_cast<float>(box.max[0] - camera[0]), static_cast<float>(box.max[1] - camera[1]),
                static_cast<float>(box.max[2] - camera[2])};
    Vec3 points[8];
    boxes::corners(out.low, {out.high.x - out.low.x, out.high.y - out.low.y, out.high.z - out.low.z}, points);
    for (int i = 0; i < 8; ++i) out.corners[i] = boxes::transform(matrix, points[i]);
    return out;
}



void fill_face(ImDrawList* draw, const Projected& box, int face, ImVec2 display, ImU32 colour) {
    Clip in[4], out[8];
    for (int i = 0; i < 4; ++i) in[i] = box.corners[boxes::face_indices[face][i]];
    int count = 0;
    for (int i = 0; i < 4; ++i) {
        const Clip& a = in[i];
        const Clip& b = in[(i + 1) % 4];
        if (!a.finite() || !b.finite()) return;
        const bool front_a = a.w >= boxes::near_w, front_b = b.w >= boxes::near_w;
        if (front_a) out[count++] = a;
        if (front_a != front_b) out[count++] = boxes::mix(a, b, (boxes::near_w - a.w) / (b.w - a.w));
    }
    if (count < 3) return;
    ImVec2 points[8];
    for (int i = 0; i < count; ++i) {
        const auto p = boxes::to_screen(out[i], {display.x, display.y});
        if (!std::isfinite(p.x) || !std::isfinite(p.y)) return;
        points[i] = {p.x, p.y};
    }


    float area = 0;
    for (int i = 0; i < count; ++i) {
        const ImVec2& a = points[i];
        const ImVec2& b = points[(i + 1) % count];
        area += a.x * b.y - b.x * a.y;
    }
    if (area > 0) std::reverse(points, points + count);
    draw->AddConvexPolyFilled(points, count, colour);
}


void fill_box(ImDrawList* draw, const Projected& box, ImVec2 display, ImU32 colour) {
    for (int face = 0; face < boxes::face_count; ++face)
        if (box.facing(face)) fill_face(draw, box, face, display, colour);
}




void outline_box(ImDrawList* draw, const Projected& box, ImVec2 display, ImU32 colour, float thickness) {
    bool wanted[boxes::edge_count]{};
    bool any = false;
    for (int face = 0; face < boxes::face_count; ++face) {
        if (!box.facing(face)) continue;
        any = true;
        const auto& corners = boxes::face_indices[face];
        for (int i = 0; i < 4; ++i) {
            const int a = corners[i], b = corners[(i + 1) % 4];
            for (int e = 0; e < boxes::edge_count; ++e) {
                const auto& edge = boxes::edge_indices[e];
                if ((edge[0] == a && edge[1] == b) || (edge[0] == b && edge[1] == a)) wanted[e] = true;
            }
        }
    }
    for (int e = 0; e < boxes::edge_count; ++e) {
        if ((any || box.hidden) && !wanted[e]) continue;
        Clip a, b;
        if (!boxes::clip_segment(box.corners[boxes::edge_indices[e][0]], box.corners[boxes::edge_indices[e][1]], a, b))
            continue;
        const auto from = boxes::to_screen(a, {display.x, display.y});
        const auto to = boxes::to_screen(b, {display.x, display.y});
        if (!std::isfinite(from.x) || !std::isfinite(from.y) || !std::isfinite(to.x) || !std::isfinite(to.y)) continue;
        draw->AddLine({from.x, from.y}, {to.x, to.y}, colour, thickness);
    }
}
}

void draw_block_overlay(ImDrawList* draw, const OnyxBlockOverlay* record, const BlockOverlaySnapshot& config,
                        ImVec2 display, block_overlay::Animator& motion, float delta) {
    if (!draw || !config.active()) { motion.forget(); return; }
    if (!(display.x > 0) || !(display.y > 0)) return;
    if (!record || !record->valid || record->struct_size != sizeof(OnyxBlockOverlay)) return;
    boxes::Matrix matrix;
    for (int i = 0; i < 16; ++i) {
        if (!std::isfinite(record->view_projection[i])) return;
        matrix.m[i] = record->view_projection[i];
    }
    for (double axis : record->camera) if (!std::isfinite(axis)) return;
    block_overlay::Box target;
    bool has_target = record->has_target != 0;
    for (int i = 0; i < 3 && has_target; ++i) {
        target.min[i] = record->min[i];
        target.max[i] = record->max[i];
        has_target = std::isfinite(target.min[i]) && std::isfinite(target.max[i]) && target.max[i] >= target.min[i];
    }
    const float progress = std::isfinite(record->progress) ? record->progress : -1.0f;
    motion.advance(config, has_target ? &target : nullptr, record->id, progress, delta);
    block_overlay::Box trail[3];
    int32_t trail_ids[3]{};
    unsigned trail_hidden[3]{};
    const int trail_count = record->scaffolding ? std::clamp(record->trail_count, 0, 3) : 0;
    for (int i = 0; i < trail_count; ++i) {
        for (int k = 0; k < 3; ++k) {
            trail[i].min[k] = record->trail_min[i][k];
            trail[i].max[k] = record->trail_max[i][k];
        }
        trail_ids[i] = record->trail_id[i];
        trail_hidden[i]=record->trail_hidden_faces[i];
    }
    motion.advance_trail(trail, trail_ids, trail_count, delta,trail_hidden);

    block_overlay::Layer layers[2];
    const int count = motion.layers(config, layers);
    const float module = fade_ease(config.fade);
    auto hidden_faces=[&](const block_overlay::Box& box,unsigned mask) {
        auto cover=[&](const block_overlay::Box& other) {
            for(int face=0;face<6;face++) {
                const int axis=face/2,u=(axis+1)%3,v=(axis+2)%3;
                const double plane=face%2==0?box.max[axis]:box.min[axis];
                const double adjacent=face%2==0?other.min[axis]:other.max[axis];
                if(std::abs(plane-adjacent)<1e-5 && other.min[u]<=box.min[u]+1e-5
                    && other.max[u]>=box.max[u]-1e-5 && other.min[v]<=box.min[v]+1e-5
                    && other.max[v]>=box.max[v]-1e-5)mask|=1u<<face;
            }
        };
        for(const auto& entry:motion.trail())cover(entry.box);
        if(record->scaffolding && has_target)cover(target);
        return mask;
    };


    for (const auto& entry : motion.trail()) {
        const float alpha = entry.alpha * module;
        if (!(alpha > 0)) continue;
        auto box=project(matrix, entry.box, record->camera);box.hidden=hidden_faces(entry.box,entry.hidden);
        fill_box(draw, box, display, rgba(config.rgb, alpha));
    }
    for (int i = 0; i < count; ++i) {
        const auto& layer = layers[i];
        const float alpha = layer.alpha * module;
        if (!(alpha > 0)) continue;
        Projected box = project(matrix, layer.box, record->camera);
        if(record->scaffolding)box.hidden=hidden_faces(layer.box,record->hidden_faces);
        if (config.style == BlockOverlayStyle::Fill)
            fill_box(draw, box, display, rgba(config.rgb, config.fill_opacity * alpha));
        if (config.breaking != BlockOverlayBreak::Off && layer.breaking > 0.001f && layer.break_fade > 0.001f) {


            Projected inner = project(matrix, block_overlay::break_box(layer.box, config.breaking,
                                                                        layer.breaking), record->camera);

            if (config.breaking == BlockOverlayBreak::TopDown) inner.always = 1u << 3;
            if (config.breaking == BlockOverlayBreak::BottomUp) inner.always = 1u << 2;
            const float shown = alpha * layer.break_fade;
            fill_box(draw, inner, display, rgba(config.rgb, config.break_opacity * shown));
            outline_box(draw, inner, display, rgba(config.rgb, 0.6f * shown), std::max(1.0f, config.thickness * 0.6f));
        }
        outline_box(draw, box, display, rgba(config.rgb, alpha), config.thickness);
    }
}
}
