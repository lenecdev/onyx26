#pragma once




#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <vector>

namespace onyx::hand {


struct Sprite {
    int side{};
    std::vector<std::uint32_t> argb;
    bool valid() const { return side > 0 && argb.size() == static_cast<size_t>(side) * side; }
    std::uint32_t at(int x, int y) const { return argb[static_cast<size_t>(y) * side + x]; }
    bool opaque(int x, int y) const {
        return x >= 0 && y >= 0 && x < side && y < side && (at(x, y) >> 24) != 0;
    }
};



inline constexpr float block_seconds = 0.18f, attack_seconds = 0.30f, swing_seconds = 0.30f;


inline float ease(int type, float t) {
    switch (type) {
    case 1: return t;
    case 2: return 1 - (1 - t) * (1 - t) * (1 - t);
    case 3: {
        const float c1 = 1.70158f, c3 = c1 + 1, u = t - 1;
        return 1 + c3 * u * u * u + c1 * u * u;
    }
    case 4: return t;
    default: return t * t * (3 - 2 * t);
    }
}

inline float block_weight(int type, float travel, bool rising) {
    return rising ? ease(type, travel) : 1 - ease(type, 1 - travel);
}

inline float attack_curve(int type, float p) {
    if (!(p >= 0 && p < 1)) return 0;
    constexpr float pi = std::numbers::pi_v<float>;
    switch (type) {
    case 1: { const float s = std::sin(p * pi); return s * s; }
    case 2: {
        if (p < 0.25f) { const float u = 1 - p / 0.25f; return 1 - u * u; }
        const float u = 1 - (p - 0.25f) / 0.75f;
        return u * u;
    }
    case 3: return 1 - std::abs(2 * p - 1);
    default: return std::sin(std::sqrt(p) * pi);
    }
}
}
