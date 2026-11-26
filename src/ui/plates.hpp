#pragma once
#include "widgets.hpp"

namespace onyx::ui {

inline constexpr float plate_pad_x = 6, plate_pad_y = 4;
inline constexpr float plate_radius = 2 * layout::tab_radius;
inline constexpr float plate_bar_height = 3, plate_bar_gap = 3;

inline void plate_surface(const Painter& p, Rect r, Glass glass, unsigned background,
                          float opacity, float radius = plate_radius, bool border = true) {
    if (glass.valid()) p.frosted(r, glass.backdrop, glass.display, glass.flip_y, radius);
    if (opacity > 0) p.draw->AddRectFilled(r.min, r.max, p.rgb(background, opacity), radius);
    if (border) p.draw->AddRect(r.min, r.max, p.white(0.085f), radius);
}


inline unsigned health_rgb(float ratio) {
    ratio = std::clamp(ratio, 0.0f, 1.0f);
    const float red = ratio < 0.5f ? 1.0f : 1.0f - (ratio - 0.5f) * 2.0f * 0.71f;
    const float green = ratio < 0.5f ? ratio * 2.0f * 0.87f : 0.87f;
    const float blue = ratio < 0.5f ? 0.27f * ratio * 2.0f : 0.27f + (ratio - 0.5f) * 2.0f * 0.23f;
    const auto channel = [](float value) {
        return static_cast<unsigned>(std::clamp(value, 0.0f, 1.0f) * 255.0f + 0.5f);
    };
    return (channel(red) << 16) | (channel(green) << 8) | channel(blue);
}
}
