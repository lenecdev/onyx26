#include "jump_circles_ui.hpp"
#include "boxes/projection.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>
#include <unordered_set>

namespace onyx {
namespace {
using boxes::Clip;

constexpr float two_pi = 6.28318530718f;

constexpr float lift = 0.015f;


constexpr int segments = 96;




struct Stop { float at, alpha; };
constexpr Stop profile[] = {
    {0.0000f, 0.0059f}, {0.7374f, 0.0392f}, {0.8251f, 0.0601f}, {0.8889f, 0.0936f}, {0.9287f, 0.1429f},
    {0.9447f, 0.1784f}, {0.9606f, 0.2443f}, {0.9845f, 0.3765f}, {0.9925f, 0.3882f}, {1.0005f, 0.7059f},
    {1.0085f, 0.9963f}, {1.0164f, 0.9277f}, {1.0244f, 0.4887f}, {1.0324f, 0.3792f}, {1.0403f, 0.3442f},
    {1.0643f, 0.2137f}, {1.0802f, 0.1562f}, {1.0961f, 0.1272f}, {1.1360f, 0.0797f}, {1.2077f, 0.0450f},
    {1.3114f, 0.0264f}, {2.0408f, 0.0000f}};
constexpr int rings = static_cast<int>(std::size(profile));

constexpr float text_inset = 0.35f;

constexpr float text_spin = 40 * two_pi / 360;



struct Lettering {
    std::string_view unit;
    float height;
    int copies;
};
constexpr Lettering text_lettering{"ONYX  ", 0.22f, 0};
constexpr Lettering branded_lettering{"ONYX", 0.09f, 4};

ImU32 light(unsigned rgb, float alpha) {
    const int a = static_cast<int>(std::clamp(alpha, 0.0f, 1.0f) * 255.0f + 0.5f);
    return IM_COL32((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF, a);
}


struct Point { Clip clip; ImVec2 uv; ImU32 colour; };





void clipped_quad(ImDrawList* draw, const std::array<Point, 4>& in, ImVec2 display) {
    Point out[8];
    int count = 0;
    const auto mix = [](const Point& a, const Point& b, float t) {
        const ImVec4 ca = ImGui::ColorConvertU32ToFloat4(a.colour), cb = ImGui::ColorConvertU32ToFloat4(b.colour);
        return Point{boxes::mix(a.clip, b.clip, t),
                     ImVec2(a.uv.x + (b.uv.x - a.uv.x) * t, a.uv.y + (b.uv.y - a.uv.y) * t),
                     ImGui::ColorConvertFloat4ToU32(ImVec4(ca.x + (cb.x - ca.x) * t, ca.y + (cb.y - ca.y) * t,
                                                           ca.z + (cb.z - ca.z) * t, ca.w + (cb.w - ca.w) * t))};
    };
    for (int i = 0; i < 4; ++i) {
        const Point& a = in[i];
        const Point& b = in[(i + 1) % 4];
        if (!a.clip.finite() || !b.clip.finite()) return;
        const bool front_a = a.clip.w >= boxes::near_w, front_b = b.clip.w >= boxes::near_w;
        if (front_a) out[count++] = a;
        if (front_a != front_b) out[count++] = mix(a, b, (boxes::near_w - a.clip.w) / (b.clip.w - a.clip.w));
    }
    if (count < 3) return;


    draw->PrimReserve((count - 2) * 3, count);
    const ImDrawIdx base = static_cast<ImDrawIdx>(draw->_VtxCurrentIdx);
    for (int i = 0; i < count; ++i) {
        const auto p = boxes::to_screen(out[i].clip, {display.x, display.y});
        draw->PrimWriteVtx(std::isfinite(p.x) && std::isfinite(p.y) ? ImVec2(p.x, p.y) : ImVec2(0, 0),
                           out[i].uv, out[i].colour);
    }
    for (int i = 1; i + 1 < count; ++i) {
        draw->PrimWriteIdx(base);
        draw->PrimWriteIdx(static_cast<ImDrawIdx>(base + i));
        draw->PrimWriteIdx(static_cast<ImDrawIdx>(base + i + 1));
    }
}




void ring(ImDrawList* draw, const boxes::Matrix& matrix, boxes::Vec3 centre, float radius,
          unsigned rgb, float alpha, ImVec2 display, ImVec2 white) {
    std::vector<Clip> grid(static_cast<size_t>(rings * segments));
    for (int r = 0; r < rings; ++r)
        for (int s = 0; s < segments; ++s) {
            const float angle = two_pi * s / segments, reach = profile[r].at * radius;
            grid[r * segments + s] = boxes::transform(matrix, {centre.x + std::cos(angle) * reach, centre.y + lift,
                                                               centre.z + std::sin(angle) * reach});
        }
    const auto front = [&](int r, int s) {
        const Clip& c = grid[r * segments + s % segments];
        return c.finite() && c.w >= boxes::near_w;
    };
    draw->PrimReserve(0, rings * segments);
    const ImDrawIdx base = static_cast<ImDrawIdx>(draw->_VtxCurrentIdx);
    for (int r = 0; r < rings; ++r) {
        const ImU32 colour = light(rgb, alpha * profile[r].alpha);
        for (int s = 0; s < segments; ++s) {
            const Clip& c = grid[r * segments + s];
            ImVec2 at(0, 0);
            if (c.finite() && c.w >= boxes::near_w) {
                const auto p = boxes::to_screen(c, {display.x, display.y});
                if (std::isfinite(p.x) && std::isfinite(p.y)) at = ImVec2(p.x, p.y);
            }
            draw->PrimWriteVtx(at, white, colour);
        }
    }


    std::vector<std::array<Point, 4>> clipped;
    for (int r = 0; r + 1 < rings; ++r) {

        if (alpha * std::max(profile[r].alpha, profile[r + 1].alpha) * 255 < 0.5f) continue;
        for (int s = 0; s < segments; ++s) {
            const int n = (s + 1) % segments;
            if (front(r, s) && front(r, n) && front(r + 1, s) && front(r + 1, n)) {
                const ImDrawIdx a = static_cast<ImDrawIdx>(base + r * segments + s);
                const ImDrawIdx b = static_cast<ImDrawIdx>(base + r * segments + n);
                const ImDrawIdx c = static_cast<ImDrawIdx>(base + (r + 1) * segments + n);
                const ImDrawIdx d = static_cast<ImDrawIdx>(base + (r + 1) * segments + s);
                draw->PrimReserve(6, 0);
                draw->PrimWriteIdx(a); draw->PrimWriteIdx(b); draw->PrimWriteIdx(c);
                draw->PrimWriteIdx(a); draw->PrimWriteIdx(c); draw->PrimWriteIdx(d);
            } else {
                const ImU32 inner = light(rgb, alpha * profile[r].alpha);
                const ImU32 outer = light(rgb, alpha * profile[r + 1].alpha);
                clipped.push_back({Point{grid[r * segments + s], white, inner},
                                   Point{grid[r * segments + n], white, inner},
                                   Point{grid[(r + 1) * segments + n], white, outer},
                                   Point{grid[(r + 1) * segments + s], white, outer}});
            }
        }
    }
    for (const auto& quad : clipped) clipped_quad(draw, quad, display);
}











void lettering(ImDrawList* draw, const boxes::Matrix& matrix, boxes::Vec3 centre, float full_radius,
               const Lettering& text, float growth, float seconds, ImU32 colour, ImVec2 display, ImFont* font) {
    const ImFontGlyph* cap = font->FindGlyph('H');
    if (!cap || cap->Y1 <= cap->Y0 || full_radius <= 0) return;

    const float full_scale = text.height / (cap->Y1 - cap->Y0);

    const float full_baseline = full_radius - text.height * (1 + text_inset);
    if (full_baseline <= 0) return;
    float unit_width = 0;
    for (char c : text.unit)
        if (const ImFontGlyph* glyph = font->FindGlyph(static_cast<ImWchar>(c))) unit_width += glyph->AdvanceX;
    unit_width *= full_scale;
    if (unit_width <= 0) return;
    const float circumference = two_pi * full_baseline;
    const int repeats = text.copies > 0 ? text.copies
                                        : std::max(1, static_cast<int>(std::lround(circumference / unit_width)));

    const float stretch = text.copies > 0 ? std::min(1.0f, circumference / (repeats * unit_width))
                                          : circumference / (repeats * unit_width);
    const float scale = full_scale * growth, baseline = full_baseline * growth;
    const float spin = text_spin * seconds;
    for (int repeat = 0; repeat < repeats; ++repeat) {


        float pen = (circumference * repeat / repeats
                     - (text.copies > 0 ? unit_width * stretch / 2 : 0)) * growth;
        for (char c : text.unit) {
            const ImFontGlyph* glyph = font->FindGlyph(static_cast<ImWchar>(c));
            if (!glyph) continue;
            if (glyph->Visible) {
                const float width = (glyph->X1 - glyph->X0) * scale;
                const float middle = pen + (glyph->X0 * scale + width / 2) * stretch;
                const float angle = spin + middle / baseline;
                const float cos = std::cos(angle), sin = std::sin(angle), half = width / 2;


                const float outer = baseline - (glyph->Y0 - font->Ascent) * scale;
                const float inner = baseline - (glyph->Y1 - font->Ascent) * scale;
                const auto corner = [&](float radius, float along, ImVec2 uv) {
                    return Point{boxes::transform(matrix, {centre.x + radius * cos - along * sin, centre.y + lift,
                                                           centre.z + radius * sin + along * cos}),
                                 uv, colour};
                };
                clipped_quad(draw, {corner(outer, -half, {glyph->U0, glyph->V0}),
                                    corner(inner, -half, {glyph->U0, glyph->V1}),
                                    corner(inner, half, {glyph->U1, glyph->V1}),
                                    corner(outer, half, {glyph->U1, glyph->V0})}, display);
            }
            pen += glyph->AdvanceX * scale * stretch;
        }
    }
}
}

void JumpTracker::forget() {
    ground_.clear();
    circles_.clear();
    has_level_ = false;
}

void JumpTracker::update(const OnyxJumpCircles& world, float delta, float lifetime) {
    if (!has_level_ || world.level != level_) {
        forget();
        level_ = world.level;
        has_level_ = true;
    }
    for (auto& circle : circles_) circle.age += std::max(delta, 0.0f);
    std::erase_if(circles_, [&](const JumpCircle& circle) { return circle.age >= lifetime; });
    std::unordered_set<int32_t> seen;
    for (uint32_t i = 0; world.players && i < world.count; ++i) {
        const OnyxJumpPlayer& player = world.players[i];
        seen.insert(player.id);
        if (player.on_ground) {
            ground_[player.id] = {player.x, player.y, player.z, 0};
            continue;
        }

        const auto footing = ground_.find(player.id);
        if (footing == ground_.end()) continue;
        const JumpCircle take_off = footing->second;
        ground_.erase(footing);


        if (player.rise > 0 || player.y > take_off.y + min_climb) circles_.push_back(take_off);
    }
    std::erase_if(ground_, [&](const auto& entry) { return !seen.contains(entry.first); });
    if (circles_.size() > circle_limit)
        circles_.erase(circles_.begin(), circles_.end() - static_cast<std::ptrdiff_t>(circle_limit));
}

float jump_circle_radius(float radius, float age) {
    const float left = 1 - std::clamp(age, 0.0f, 1.0f);
    return radius * (1 - left * left * left * left);
}

bool jump_lenses(const OnyxJumpCircles& world, const JumpCirclesSnapshot& config, const JumpTracker& tracker,
                 JumpLensFrame& out) {
    out = {};
    if (!world.valid || !config.active() || !config.distortion || !(config.lifetime > 0)) return false;
    if (config.blur <= 0 && config.warp <= 0) return false;
    boxes::Matrix matrix;
    std::copy(std::begin(world.view_projection), std::end(world.view_projection), matrix.m);



    const auto row = [&](int r, float (&axis)[3]) {
        const float x = matrix.m[r], y = matrix.m[4 + r], z = matrix.m[8 + r];
        const float length = std::sqrt(x * x + y * y + z * z);
        if (!(length > 1e-6f) || !std::isfinite(length)) return 0.0f;
        axis[0] = x / length; axis[1] = y / length; axis[2] = z / length;
        return length;
    };
    const float scale_x = row(0, out.right), scale_y = row(1, out.up);
    if (!(scale_x > 0) || !(scale_y > 0) || !(row(3, out.forward) > 0)) return false;
    out.tan_half[0] = 1 / scale_x;
    out.tan_half[1] = 1 / scale_y;


    const auto& circles = tracker.circles();
    for (auto it = circles.rbegin(); it != circles.rend() && out.count < JumpLensFrame::limit; ++it) {
        const float age = std::clamp(it->age / config.lifetime, 0.0f, 1.0f);
        const float fade = (1 - age) * config.fade;

        const float radius = jump_circle_radius(config.radius, age);

        if (fade <= 0 || radius < 0.05f) continue;
        const boxes::Vec3 centre{static_cast<float>(it->x - world.camera[0]),
                                 static_cast<float>(it->y - world.camera[1]),
                                 static_cast<float>(it->z - world.camera[2])};
        if (!std::isfinite(centre.x) || !std::isfinite(centre.y) || !std::isfinite(centre.z)) continue;


        bool ahead = false, left = true, right = true, below = true, above = true;
        for (int i = 0; i < 16; ++i) {
            const float angle = two_pi * i / 16, reach = radius * 1.03f;
            const Clip clip = boxes::transform(matrix, {centre.x + std::cos(angle) * reach, centre.y,
                                                        centre.z + std::sin(angle) * reach});
            if (!clip.finite() || clip.w < boxes::near_w) { left = right = below = above = false; continue; }
            ahead = true;
            left = left && clip.x < -clip.w; right = right && clip.x > clip.w;
            below = below && clip.y < -clip.w; above = above && clip.y > clip.w;
        }
        if (!ahead || left || right || below || above) continue;
        const float distance = std::max(std::sqrt(centre.x * centre.x + centre.y * centre.y + centre.z * centre.z), 0.1f);

        const float size = std::min(radius * scale_y * 0.5f / distance, 0.3f);
        out.lenses[out.count++] = {{centre.x, centre.y, centre.z}, radius, fade, size};
    }
    return out.count > 0;
}

int draw_jump_circles(ImDrawList* draw, const OnyxJumpCircles* world, const JumpCirclesSnapshot& config,
                      const JumpTracker& tracker, ImVec2 display, ImFont* font, AdditiveHook additive) {
    if (!draw || !world || !world->valid || !config.active() || tracker.circles().empty()) return 0;
    if (!(display.x > 0) || !(display.y > 0) || !(config.lifetime > 0)) return 0;
    boxes::Matrix matrix;
    std::copy(std::begin(world->view_projection), std::end(world->view_projection), matrix.m);


    const ImFontAtlas* atlas = font && font->ContainerAtlas ? font->ContainerAtlas : ImGui::GetIO().Fonts;
    const ImTextureID texture = atlas->TexID;
    const ImVec2 white = atlas->TexUvWhitePixel;
    draw->PushTextureID(texture);
    if (additive.begin) draw->AddCallback(additive.begin, additive.data);
    int drawn = 0;
    for (const JumpCircle& circle : tracker.circles()) {
        const float age = std::clamp(circle.age / config.lifetime, 0.0f, 1.0f);
        const float fade = 1 - age;
        const float radius = jump_circle_radius(config.radius, age);
        const float alpha = config.opacity * fade * config.fade;
        if (radius <= 0 || alpha <= 0) continue;
        const boxes::Vec3 centre{static_cast<float>(circle.x - world->camera[0]),
                                 static_cast<float>(circle.y - world->camera[1]),
                                 static_cast<float>(circle.z - world->camera[2])};
        if (!std::isfinite(centre.x) || !std::isfinite(centre.y) || !std::isfinite(centre.z)) continue;
        ring(draw, matrix, centre, radius, config.color, alpha, display, white);
        if (config.mode != JumpCircleMode::Ring && font)
            lettering(draw, matrix, centre, config.radius,
                      config.mode == JumpCircleMode::Branded ? branded_lettering : text_lettering,
                      radius / config.radius, circle.age, light(config.color, alpha), display, font);
        ++drawn;
    }
    if (additive.begin) draw->AddCallback(ImDrawCallback_ResetRenderState, nullptr);
    draw->PopTextureID();
    return drawn;
}
}
