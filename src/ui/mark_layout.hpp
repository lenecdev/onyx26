#pragma once
#include "imgui.h"
#include <algorithm>
#include <cmath>

namespace onyx::ui {






inline constexpr char mark_title[] = "Onyx Client";
inline constexpr unsigned mark_title_length = sizeof(mark_title) - 1;



inline constexpr int mark_logo_source_width = 256, mark_logo_source_height = 184;
inline constexpr float mark_logo_aspect =
    static_cast<float>(mark_logo_source_width) / mark_logo_source_height;
inline constexpr float mark_logo_scale = 1.65f;
inline constexpr float mark_gap_scale = 0.24f;






inline constexpr float mark_home_logo_width = 96;

struct MarkLayout {
    ImVec2 centre{};
    float title_size = 0;
};


struct MarkBlock {
    ImVec2 logo_min{}, logo_max{};
    ImVec2 title_at{};
    float height = 0;
};

inline MarkBlock mark_block(const MarkLayout& mark, ImVec2 title_extent) {
    const float logo_width = mark.title_size * mark_logo_scale;
    const float logo_height = logo_width / mark_logo_aspect;
    const float gap = mark.title_size * mark_gap_scale;
    MarkBlock block{};
    block.height = logo_height + gap + title_extent.y;
    const float top = mark.centre.y - block.height * 0.5f;
    block.logo_min = ImVec2(mark.centre.x - logo_width * 0.5f, top);
    block.logo_max = ImVec2(block.logo_min.x + logo_width, top + logo_height);
    block.title_at = ImVec2(mark.centre.x - title_extent.x * 0.5f, block.logo_max.y + gap);
    return block;
}






inline constexpr float home_mark_size = mark_home_logo_width / mark_logo_scale;
static_assert(home_mark_size * mark_logo_scale <= mark_home_logo_width * 1.0001f,
              "the home mark must never be drawn wider than the copy packed for it");



inline MarkLayout home_mark_layout(ImVec2 display, float ui_scale = 1) {
    const float cap = home_mark_size * ui_scale;
    MarkLayout mark{};


    const float fit = std::min({cap, display.x * 0.09f, display.y * 0.135f});
    mark.title_size = std::min(cap, std::max(fit, 16.0f));
    mark.centre = ImVec2(display.x * 0.5f, display.y * 0.235f);
    return mark;
}

inline MarkLayout mark_lerp(const MarkLayout& from, const MarkLayout& to, float t) {
    const float k = std::clamp(t, 0.0f, 1.0f);
    MarkLayout mark{};
    mark.centre = ImVec2(from.centre.x + (to.centre.x - from.centre.x) * k,
                         from.centre.y + (to.centre.y - from.centre.y) * k);
    mark.title_size = from.title_size + (to.title_size - from.title_size) * k;
    return mark;
}
}
