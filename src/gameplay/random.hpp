#pragma once
#include <cstdint>
#include <random>

namespace onyx::gameplay {


class Random {
    std::uint64_t state_{};
    bool seeded_{};
    std::uint32_t bits(unsigned count) {
        if (!seeded_) {
            std::random_device entropy;
            seed((static_cast<std::uint64_t>(entropy()) << 32) ^ entropy());
        }
        state_ = (state_ * 0x5DEECE66Dull + 0xBull) & ((1ull << 48) - 1);
        return static_cast<std::uint32_t>(state_ >> (48 - count));
    }
public:
    void reset() { state_ = 0; seeded_ = false; }
    void seed(std::uint64_t value) { state_ = (value ^ 0x5DEECE66Dull) & ((1ull << 48) - 1); seeded_ = true; }
    float unitFloat() { return bits(24) * 0x1.0p-24f; }
    double unitDouble() {
        const auto high = static_cast<std::uint64_t>(bits(26)) << 27;
        return (high + bits(27)) * 0x1.0p-53;
    }
    float triangle(float deviation) { const float a = unitFloat(), b = unitFloat(); return deviation * (a - b); }
};
}
