#pragma once
#include "onyx/api.h"
#include <array>
#include <cstddef>
#include <vector>

namespace onyx {




inline constexpr double block_esp_unlimited_range = 512;
inline constexpr size_t block_kinds = ONYX_BLOCK_KINDS;
inline constexpr size_t storage_kinds = ONYX_BLOCK_BED;



struct BlockEspSnapshot {
    bool enabled{};
    float fade{};
    int mode{};
    unsigned kinds{};
    std::array<unsigned, block_kinds> colors{};
    double fill_opacity = 0.25;
    double outline_opacity = 1;
    double thickness = 1.5;
    double distance{};

    bool hide_own{};
    unsigned own_rgb{};

    bool beds_anywhere{};


    std::vector<unsigned> found;

    unsigned request() const { return kinds | (beds_anywhere ? ONYX_BLOCK_BEDS_ANYWHERE : 0u); }
    bool wants(unsigned kind) const {
        if (kind == ONYX_BLOCK_FOUND) return !found.empty();
        return kind < block_kinds && (kinds & (1u << kind)) != 0;
    }
    bool outlined() const { return thickness > 0 && outline_opacity > 0; }
    bool filled() const { return fill_opacity > 0; }
    bool draws() const { return (kinds != 0 || !found.empty()) && (outlined() || filled()); }
    bool active() const { return fade > 0 && draws(); }
    bool limited() const { return distance > 0; }
    double reach() const { return limited() ? distance : block_esp_unlimited_range; }
};
}
