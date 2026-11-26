#include "arrows_ui.hpp"
#include <algorithm>
#include <cmath>

namespace onyx {
namespace {


constexpr float ring_tau_ms = 90;
constexpr float max_frame_ms = 100;
constexpr float first_frame_ms = 16;


constexpr float inventory_push = 100;

constexpr float edge = 0.99f;

uint32_t alpha_of(uint32_t argb) { return argb >> 24; }

int java_round(float value) { return static_cast<int>(std::floor(value + 0.5f)); }

ImU32 im_color(uint32_t argb, float fade) {
    const int alpha = java_round(static_cast<float>(alpha_of(argb)) * std::clamp(fade, 0.0f, 1.0f));
    return IM_COL32((argb >> 16) & 0xFF, (argb >> 8) & 0xFF, argb & 0xFF, std::clamp(alpha, 0, 255));
}
}

const ArrowLevel* ArrowArt::level(ArrowDesign design, float pixels) const {
    const auto& levels = designs[static_cast<size_t>(design)];
    if (levels.empty()) return nullptr;
    const ArrowLevel* best = &levels.front();
    for (const auto& candidate : levels)
        if (candidate.size >= pixels) best = &candidate;
    return best;
}

uint32_t arrow_with_alpha(uint32_t argb, float alpha) {
    const auto byte = static_cast<uint32_t>(java_round(std::clamp(alpha, 0.0f, 1.0f) * 255.0f));
    return (argb & 0xFFFFFFu) | byte << 24;
}

uint32_t arrow_mix(uint32_t from, uint32_t to, float amount) {
    const auto channel = [&](int shift) {
        const float a = static_cast<float>((from >> shift) & 0xFFu);
        const float b = static_cast<float>((to >> shift) & 0xFFu);
        return static_cast<uint32_t>(std::clamp(java_round(a + (b - a) * amount), 0, 255)) << shift;
    };
    return channel(24) | channel(16) | channel(8) | channel(0);
}

float arrow_bearing(float x, float z, float yaw) {
    const double radians = yaw * 3.14159265358979323846 / 180.0;
    const double cos = std::cos(radians), sin = std::sin(radians);
    const double rot_y = -(z * cos - x * sin);
    const double rot_x = -(x * cos + z * sin);
    return static_cast<float>(std::atan2(rot_y, rot_x));
}

float arrow_ring_step(float step, float target, float milliseconds) {
    return step + (target - step) * static_cast<float>(1.0 - std::exp(-milliseconds / ring_tau_ms));
}

int draw_arrows(ImDrawList* draw, const OnyxArrows* world, const ArrowsSnapshot& config,
                ImVec2 display, float layer_scale, const ArrowArt& art, ArrowRing& ring,
                float delta, AdditiveHook additive) {
    if (!config.active()) { ring = {}; return 0; }
    if (!draw || !world || !world->valid || world->struct_size != sizeof(OnyxArrows)) return 0;
    if (!(display.x > 0) || !(display.y > 0) || !(layer_scale > 0)) return 0;
    if (!std::isfinite(world->yaw) || !(world->gui_scale >= 1)) return 0;

    if (!world->first_person) return 0;

    const float target = config.distance + (world->inventory ? inventory_push : 0.0f);
    const float milliseconds = ring.started ? std::min(delta * 1000.0f, max_frame_ms) : first_frame_ms;
    ring.started = true;
    ring.step = arrow_ring_step(ring.step, target, milliseconds);
    if (!world->count || !art.ready(config.design)) return 0;



    const float unit = world->gui_scale / layer_scale;
    const ImVec2 centre(display.x * 0.5f, display.y * 0.5f);
    const float fade = config.fade;
    const uint32_t start = arrow_with_alpha(0xFF000000u | config.first, config.opacity);
    const uint32_t end = arrow_with_alpha(0xFF000000u | config.second, config.opacity);
    const uint32_t friend_start = arrow_with_alpha(0xFF000000u | config.friend_color, config.opacity);
    const uint32_t friend_end = arrow_with_alpha(0xFF000000u | hue_shift(config.friend_color, 30), config.opacity);
    const float glow = config.glow;

    draw->PushTextureID(art.texture);
    if (additive.begin) draw->AddCallback(additive.begin, additive.data);


    const auto sprite = [&](ImVec2 at, float bearing, float size, uint32_t from, uint32_t to) {
        const ArrowLevel* level = art.level(config.design, size * world->gui_scale);
        if (!level) return;
        const float x0 = (-size / 2 + size / 18) * unit, y0 = -size / 2 * unit;
        const float x1 = x0 + size * unit, y1 = y0 + size * unit;
        const float cos = std::cos(bearing), sin = std::sin(bearing);
        const auto place = [&](float x, float y) {
            return ImVec2(at.x + x * cos - y * sin, at.y + x * sin + y * cos);
        };
        const auto uv = [&](float u, float v) {
            return ImVec2(level->uv_min.x + (level->uv_max.x - level->uv_min.x) * u,
                          level->uv_min.y + (level->uv_max.y - level->uv_min.y) * v);
        };


        const ImDrawIdx base = static_cast<ImDrawIdx>(draw->_VtxCurrentIdx);
        draw->PrimReserve(6, 4);
        draw->PrimWriteIdx(base); draw->PrimWriteIdx(base + 1); draw->PrimWriteIdx(base + 2);
        draw->PrimWriteIdx(base); draw->PrimWriteIdx(base + 2); draw->PrimWriteIdx(base + 3);
        draw->PrimWriteVtx(place(x0, y0), uv(0, edge), im_color(from, fade));
        draw->PrimWriteVtx(place(x0, y1), uv(edge, edge), im_color(arrow_mix(from, to, 1.0f / 3), fade));
        draw->PrimWriteVtx(place(x1, y1), uv(edge, 0), im_color(arrow_mix(from, to, 2.0f / 3), fade));
        draw->PrimWriteVtx(place(x1, y0), uv(0, 0), im_color(to, fade));
    };
    int drawn = 0;
    for (uint32_t i = 0; i < world->count; ++i) {
        const OnyxArrowPlayer& player = world->players[i];
        if (!std::isfinite(player.x) || !std::isfinite(player.z)) continue;
        const float angle = arrow_bearing(player.x, player.z, world->yaw);
        const ImVec2 at(centre.x + ring.step * unit * std::cos(angle),
                        centre.y + ring.step * unit * std::sin(angle));
        const bool friendly = (player.flags & ONYX_BOX_FRIEND) != 0;
        const uint32_t from = friendly ? friend_start : start, to = friendly ? friend_end : end;
        if (glow > 0) {
            const float halo = config.size * (1 + 0.5f * std::min(glow, 2.0f));
            const float faint = 0.22f * std::min(glow, 1.5f);
            sprite(at, angle, halo, arrow_with_alpha(from, alpha_of(from) / 255.0f * faint),
                   arrow_with_alpha(to, alpha_of(to) / 255.0f * faint));
        }
        sprite(at, angle, config.size, from, to);
        ++drawn;
    }
    if (additive.begin) draw->AddCallback(ImDrawCallback_ResetRenderState, nullptr);
    draw->PopTextureID();
    return drawn;
}
}
