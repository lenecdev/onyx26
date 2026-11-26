#pragma once








#include "ui/motion.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace onyx::hand {
inline constexpr float fov_degrees = 70;
inline constexpr float anchor_x = 0.56f, anchor_y = -0.52f, anchor_z = -0.72f;

inline constexpr float grab_radius = 0.24f;

struct Vec3 { float x{}, y{}, z{}; };
struct Pixel { float x{}, y{}; };
struct Viewport {
    float width{}, height{};
    bool valid() const { return width > 0 && height > 0 && std::isfinite(width) && std::isfinite(height); }
    float focal() const { return 1.0f / std::tan(fov_degrees * 0.5f * 3.14159265f / 180.0f); }
    float aspect() const { return width / height; }
};


inline Vec3 centre(float side, float x, float y, float z) {
    return {side * anchor_x + x, anchor_y + y, anchor_z + z};
}
inline Pixel project(const Viewport& view, Vec3 point) {
    const float depth = std::max(-point.z, 0.01f);
    const float nx = view.focal() / view.aspect() * point.x / depth;
    const float ny = view.focal() * point.y / depth;
    return {(nx + 1) * 0.5f * view.width, (1 - ny) * 0.5f * view.height};
}

inline Vec3 unproject(const Viewport& view, Pixel pixel, float z) {
    const float depth = std::max(-z, 0.01f);
    const float nx = pixel.x / view.width * 2 - 1;
    const float ny = 1 - pixel.y / view.height * 2;
    return {nx * depth * view.aspect() / view.focal(), ny * depth / view.focal(), z};
}

inline float radius(const Viewport& view, float scale, float z) {
    return grab_radius * scale * view.focal() / std::max(-z, 0.01f) * 0.5f * view.height;
}


struct Poll {
    bool drawn[2]{};
    bool main_right = true;
    float wheel{};


    static constexpr float none = std::numeric_limits<float>::quiet_NaN();
    float box[2][4]{{none, none, none, none}, {none, none, none, none}};
    bool boxed(int hand) const {
        const auto& b = box[hand];
        return std::isfinite(b[0]) && std::isfinite(b[1]) && std::isfinite(b[2]) && std::isfinite(b[3])
            && b[0] <= b[2] && b[1] <= b[3];
    }
};

inline constexpr float box_margin = 0.025f;


inline float box_reach(const Viewport& view, const float (&box)[4], Pixel pixel) {
    const float left = (box[0] + 1) * 0.5f * view.width, right = (box[2] + 1) * 0.5f * view.width;
    const float top = (1 - box[3]) * 0.5f * view.height, bottom = (1 - box[1]) * 0.5f * view.height;
    const float margin = box_margin * view.height;
    const float dx = std::max({left - pixel.x, 0.0f, pixel.x - right});
    const float dy = std::max({top - pixel.y, 0.0f, pixel.y - bottom});
    if (dx > margin || dy > margin) return -1;

    return std::hypot(pixel.x - (left + right) * 0.5f, pixel.y - (top + bottom) * 0.5f);
}

struct Pointer {
    bool active{};
    float x{}, y{};
    bool down{};
};




struct Drag {
    static constexpr size_t fields = 7;
    struct Hand {
        std::array<ui::Motion, fields> shown;
        ui::Motion lift, sway_roll, sway_pitch;
    };
    std::array<Hand, 2> hands;


    std::array<ui::Motion, 2> outline;
    Poll game;
    float wheel{};
    int hovered = -1, grabbed = -1;
    bool was_down = true;
    Pixel grab_offset;
    float grab_depth{};
    Pixel last{};
    bool seeded{};


    float side(int hand) const {
        const bool right = hand == 0 ? game.main_right : !game.main_right;
        return right ? 1.0f : -1.0f;
    }
    void release() {
        hovered = grabbed = -1;
        wheel = 0;
    }

    void settle(const std::array<std::array<float, fields>, 2>& target) {
        for (size_t h = 0; h < 2; ++h) {
            for (size_t i = 0; i < fields; ++i) hands[h].shown[i] = {target[h][i], 0};
            hands[h].lift = hands[h].sway_roll = hands[h].sway_pitch = {};
        }
        seeded = true;
    }


    std::array<float, fields> shown(int hand) const {
        const auto& h = hands[hand];
        std::array<float, fields> out{};
        for (size_t i = 0; i < fields; ++i) out[i] = h.shown[i].value;
        const float lift = h.lift.value;
        if (lift != 0 || h.sway_roll.value != 0 || h.sway_pitch.value != 0) {
            out[2] += 0.06f * lift;
            out[3] += 8 * lift + h.sway_pitch.value;
            out[5] += h.sway_roll.value;
            out[6] *= 1 + 0.08f * lift;
        }
        return out;
    }
    bool capturing() const { return grabbed >= 0 || hovered >= 0; }

    struct Frame { Pixel centre; float radius{}, strength{}; };
    Frame frame(int hand, const Viewport& view) const {
        const auto pose = shown(hand);
        const auto point = centre(side(hand), pose[0], pose[1], pose[2]);
        return {project(view, point), radius(view, pose[6], point.z), outline[hand].value};
    }
};
}
