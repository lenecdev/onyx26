#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace onyx::weather {










inline std::uint32_t autumn_hash(int x, int y, int z, std::uint32_t seed) {
    std::uint32_t h = static_cast<std::uint32_t>(x) * 0x8DA6B343u ^ static_cast<std::uint32_t>(y) * 0xD8163841u
        ^ static_cast<std::uint32_t>(z) * 0xCB1AB31Fu ^ seed * 0x9E3779B9u;
    h ^= h >> 16; h *= 0x7FEB352Du; h ^= h >> 15; h *= 0x846CA68Bu; h ^= h >> 16;
    return h;
}
inline float autumn_unit(std::uint32_t h) { return static_cast<float>(h & 0xFFFFFF) / static_cast<float>(0x1000000); }

inline unsigned autumn_mix(unsigned a, unsigned b, float t) {
    unsigned out = 0;
    for (int shift : {16, 8, 0}) {
        const float from = static_cast<float>((a >> shift) & 0xFF), to = static_cast<float>((b >> shift) & 0xFF);
        out |= static_cast<unsigned>(std::lround(std::clamp(from + (to - from) * t, 0.0f, 255.0f))) << shift;
    }
    return out;
}
inline unsigned autumn_shade(unsigned rgb, float factor) {
    unsigned out = 0;
    for (int shift : {16, 8, 0})
        out |= static_cast<unsigned>(std::lround(std::clamp(((rgb >> shift) & 0xFF) * factor, 0.0f, 255.0f))) << shift;
    return out;
}


inline int autumn_leaves(int x, int y, int z, int stock) {



    static constexpr unsigned palette[]{
        0xF2D43A, 0xEBC22E, 0xE8AE28, 0xE89A22, 0xE5841E, 0xDF6E1C,
        0xF0E05A, 0xD3B238, 0xC4561C, 0x9A6A26, 0xB8B83A};
    static constexpr int weights[]{14, 14, 13, 11, 9, 6, 8, 8, 3, 3, 3};
    static constexpr int weight_total = 92;

    const std::uint32_t wobble = autumn_hash(x >> 2, y >> 3, z >> 2, 5);
    const auto floor_div = [](int a, int b) { return a >= 0 ? a / b : -((-a + b - 1) / b); };
    const int px = floor_div(x + static_cast<int>(wobble & 3), 5);
    const int py = floor_div(y + static_cast<int>((wobble >> 2) & 7), 11);
    const int pz = floor_div(z + static_cast<int>((wobble >> 5) & 3), 5);
    const auto pick = [&](std::uint32_t h) {
        int roll = static_cast<int>(h % weight_total);
        for (int i = 0; i < 11; ++i) {
            if (roll < weights[i]) return palette[i];
            roll -= weights[i];
        }
        return palette[0];
    };
    const unsigned main = pick(autumn_hash(px, py, pz, 11));

    const unsigned neighbour = pick(autumn_hash(px + 1, py, pz + 1, 11));
    const float blend = autumn_unit(autumn_hash(x, y, z, 17)) < 0.18f ? 0.45f : 0.0f;
    const float shade = 0.88f + 0.22f * autumn_unit(autumn_hash(x, y, z, 23));
    const unsigned rgb = autumn_shade(autumn_mix(main, neighbour, blend), shade);
    return static_cast<int>((static_cast<unsigned>(stock) & 0xFF000000u) | rgb);
}



inline int autumn_grass(int x, int z, int stock) {

    static constexpr unsigned palette[]{0xD2B24A, 0xC99A3E, 0xD4A845, 0xBF8A38, 0xCFA040};

    const float fx = static_cast<float>(x) / 12.0f, fz = static_cast<float>(z) / 12.0f;
    const int cx = static_cast<int>(std::floor(fx)), cz = static_cast<int>(std::floor(fz));
    const float tx = fx - cx, tz = fz - cz;
    const float ux = tx * tx * (3 - 2 * tx), uz = tz * tz * (3 - 2 * tz);
    const auto corner = [&](int dx, int dz) { return autumn_unit(autumn_hash(cx + dx, 0, cz + dz, 31)); };
    const float value = (corner(0, 0) * (1 - ux) + corner(1, 0) * ux) * (1 - uz)
                      + (corner(0, 1) * (1 - ux) + corner(1, 1) * ux) * uz;
    const float along = std::clamp(value, 0.0f, 0.9999f) * 4.0f;
    const int i = static_cast<int>(along);
    unsigned rgb = autumn_mix(palette[i], palette[i + 1], along - static_cast<float>(i));
    rgb = autumn_mix(rgb, static_cast<unsigned>(stock) & 0xFFFFFFu, 0.1f);
    rgb = autumn_shade(rgb, 0.95f + 0.1f * autumn_unit(autumn_hash(x, 1, z, 37)));
    return static_cast<int>((static_cast<unsigned>(stock) & 0xFF000000u) | rgb);
}
}
