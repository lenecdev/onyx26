#pragma once
#include <cmath>
#include <cstdint>
#include <vector>

namespace onyx::weather {








inline constexpr int fog_noise_size = 64;

inline float fog_lattice(std::uint32_t x, std::uint32_t y, std::uint32_t z, std::uint32_t seed) {
    std::uint32_t h = x * 0x8DA6B343u ^ y * 0xD8163841u ^ z * 0xCB1AB31Fu ^ seed * 0x9E3779B9u;
    h ^= h >> 16; h *= 0x7FEB352Du; h ^= h >> 15; h *= 0x846CA68Bu; h ^= h >> 16;
    return static_cast<float>(h & 0xFFFFFF) / static_cast<float>(0xFFFFFF);
}



inline float fog_value(float x, float y, float z, int period, std::uint32_t seed) {
    const int ix = static_cast<int>(std::floor(x)), iy = static_cast<int>(std::floor(y)), iz = static_cast<int>(std::floor(z));
    const float fx = x - ix, fy = y - iy, fz = z - iz;
    const auto fade = [](float t) { return t * t * t * (t * (t * 6 - 15) + 10); };
    const float ux = fade(fx), uy = fade(fy), uz = fade(fz);
    const auto at = [&](int dx, int dy, int dz) {
        const auto wrap = [period](int v) { return static_cast<std::uint32_t>(((v % period) + period) % period); };
        return fog_lattice(wrap(ix + dx), wrap(iy + dy), wrap(iz + dz), seed);
    };
    const auto mix = [](float a, float b, float t) { return a + (b - a) * t; };
    return mix(mix(mix(at(0, 0, 0), at(1, 0, 0), ux), mix(at(0, 1, 0), at(1, 1, 0), ux), uy),
               mix(mix(at(0, 0, 1), at(1, 0, 1), ux), mix(at(0, 1, 1), at(1, 1, 1), ux), uy), uz);
}


inline std::vector<std::uint8_t> fog_noise() {
    const int n = fog_noise_size;
    std::vector<std::uint8_t> texels(static_cast<size_t>(n) * n * n * 4);
    const int periods[4]{4, 8, 16, 4};
    size_t index = 0;
    for (int z = 0; z < n; ++z)
        for (int y = 0; y < n; ++y)
            for (int x = 0; x < n; ++x)
                for (int channel = 0; channel < 4; ++channel) {
                    const float scale = static_cast<float>(periods[channel]) / n;
                    const float value = fog_value(x * scale, y * scale, z * scale, periods[channel],
                                                  static_cast<std::uint32_t>(channel + 1));
                    texels[index++] = static_cast<std::uint8_t>(std::lround(value * 255));
                }
    return texels;
}
}
