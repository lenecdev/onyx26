#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace onyx {
















enum class AmbienceBright {
    Off = 0,
    Fullbright = 1,
    Night = 2
};
inline constexpr int ambience_bright_count = 3;


inline constexpr long long ambience_day = 24000;



inline constexpr float ambience_stall = 0.25f;




inline constexpr int ambience_tint_kinds = 3;
enum class AmbienceTintKind { Grass = 0, Foliage = 1, DryFoliage = 2, Water = 3 };



inline int ambience_tint_slot(int kind) {
    switch (static_cast<AmbienceTintKind>(kind)) {
        case AmbienceTintKind::Grass: return 0;
        case AmbienceTintKind::Foliage:
        case AmbienceTintKind::DryFoliage: return 1;
        case AmbienceTintKind::Water: return 2;
    }
    return -1;
}








inline std::uint32_t ambience_tint_pack(unsigned rgb, float strength) {
    if (!std::isfinite(strength) || strength <= 0) return 0;
    const auto amount = static_cast<unsigned>(
        std::lround(std::clamp(strength, 0.0f, 1.0f) * 255.0f));
    return amount == 0 ? 0u : (amount << 24) | (rgb & 0xFFFFFFu);
}




inline int ambience_tint_apply(std::uint32_t packed, int stock) {
    const unsigned amount = packed >> 24;
    if (amount == 0) return stock;
    const auto value = static_cast<unsigned>(stock);
    unsigned out = value & 0xFF000000u;
    for (int shift : {16, 8, 0}) {
        const unsigned from = (value >> shift) & 0xFFu;
        const unsigned to = (packed >> shift) & 0xFFu;
        out |= ((from * (255u - amount) + to * amount + 127u) / 255u) << shift;
    }
    return static_cast<int>(out);
}





inline constexpr float ambience_rebuild_delay = 0.25f;





inline constexpr float ambience_floor_minimum = 0.02f;




struct AmbienceSnapshot;
inline void ambience_world_tints(const AmbienceSnapshot& ambience,
                                 std::uint32_t (&out)[ambience_tint_kinds]);

struct AmbienceSnapshot {
    bool enabled{};
    std::uint32_t epoch{};

    bool force_time{};
    float time = 6000;



    float red = 1, green = 1, blue = 1;
    float tint{};
    int bright = static_cast<int>(AmbienceBright::Fullbright);



    float gamma = 1;


    float moonlight = 0.14f;
    float moon_red = 0.55f, moon_green = 0.65f, moon_blue = 0.88f;
    float moon_tint = 1;



    unsigned grass_rgb = 0x79C05A, leaves_rgb = 0x59AE30, water_rgb = 0x3F76E4;
    float grass_tint{}, leaves_tint{}, water_tint{};

    AmbienceBright mode() const {
        return bright >= 0 && bright < ambience_bright_count
            ? static_cast<AmbienceBright>(bright) : AmbienceBright::Off;
    }


    bool forcing_time() const { return enabled && force_time; }
};















struct AmbienceLight {
    float sky_red{}, sky_green{}, sky_blue{};
    float sky_factor{};
    float ambient_red{}, ambient_green{}, ambient_blue{};
    float brightness{};
    float darkness{};
};

inline void ambience_world_tints(const AmbienceSnapshot& ambience,
                                 std::uint32_t (&out)[ambience_tint_kinds]) {
    const bool on = ambience.enabled;
    out[0] = on ? ambience_tint_pack(ambience.grass_rgb, ambience.grass_tint) : 0;
    out[1] = on ? ambience_tint_pack(ambience.leaves_rgb, ambience.leaves_tint) : 0;
    out[2] = on ? ambience_tint_pack(ambience.water_rgb, ambience.water_tint) : 0;
}




class AmbienceRebuild {


    static constexpr int words = ambience_tint_kinds + 1;
    std::uint32_t seen_[words]{};
    std::uint32_t applied_[words]{};
    float settled_{};
public:
    bool advance(const std::uint32_t (&tint)[ambience_tint_kinds], float delta, std::uint32_t extra = 0) {
        std::uint32_t now[words]{};
        for (int i = 0; i < ambience_tint_kinds; ++i) now[i] = tint[i];
        now[ambience_tint_kinds] = extra;
        bool moved = false;
        for (int i = 0; i < words; ++i)
            if (seen_[i] != now[i]) { seen_[i] = now[i]; moved = true; }
        if (moved) { settled_ = 0; return false; }
        bool differs = false;
        for (int i = 0; i < words; ++i) differs = differs || applied_[i] != now[i];
        if (!differs) { settled_ = 0; return false; }
        if (std::isfinite(delta) && delta > 0) settled_ += std::min(delta, ambience_stall);
        if (settled_ < ambience_rebuild_delay) return false;
        for (int i = 0; i < words; ++i) applied_[i] = now[i];
        settled_ = 0;
        return true;
    }


    void forget() {
        for (int i = 0; i < words; ++i) { seen_[i] = 0; applied_[i] = 0; }
        settled_ = 0;
    }
};


inline long long ambience_floor_mod(long long value, long long divisor) {
    const long long remainder = value % divisor;
    return remainder < 0 ? remainder + divisor : remainder;
}





inline long long ambience_clock(const AmbienceSnapshot& ambience, long long stock) {
    if (!ambience.forcing_time()) return stock;
    if (!std::isfinite(ambience.time)) return stock;
    const long long wanted = std::clamp(
        static_cast<long long>(std::llround(ambience.time)), 0LL, ambience_day - 1);
    const long long day = stock - ambience_floor_mod(stock, ambience_day);
    return day + wanted;
}




inline bool apply_ambience(const AmbienceSnapshot& ambience, AmbienceLight& light) {
    if (!ambience.enabled) return false;
    const auto finite = [](float value, float fallback) {
        return std::isfinite(value) ? value : fallback;
    };
    const auto unit = [&](float value) { return std::clamp(finite(value, 0.0f), 0.0f, 1.0f); };
    bool changed = false;



    const float mix = unit(ambience.tint);
    if (mix > 0) {
        const auto blend = [mix](float stock, float chosen) {
            return std::isfinite(stock) ? stock + (chosen - stock) * mix : chosen;
        };
        light.sky_red = blend(light.sky_red, unit(ambience.red));
        light.sky_green = blend(light.sky_green, unit(ambience.green));
        light.sky_blue = blend(light.sky_blue, unit(ambience.blue));
        changed = true;
    }




    const auto floor_at = [&](float red, float green, float blue) {
        light.ambient_red = std::max(finite(light.ambient_red, 0.0f), red);
        light.ambient_green = std::max(finite(light.ambient_green, 0.0f), green);
        light.ambient_blue = std::max(finite(light.ambient_blue, 0.0f), blue);
    };

    switch (ambience.mode()) {
        case AmbienceBright::Fullbright: {
            const float level = std::max(unit(ambience.gamma), ambience_floor_minimum);
            floor_at(level, level, level);


            light.darkness = 0;
            changed = true;
            break;
        }
        case AmbienceBright::Night: {
            const float level = std::clamp(finite(ambience.moonlight, 0.14f),
                                           ambience_floor_minimum, 1.0f);




            const float tint = unit(ambience.moon_tint);
            const auto tinted = [&](float channel) {
                return std::max((1 - tint + tint * unit(channel)) * level, ambience_floor_minimum);
            };
            floor_at(tinted(ambience.moon_red), tinted(ambience.moon_green),
                     tinted(ambience.moon_blue));











            const float sky_cap = level * 0.5f;
            light.sky_factor = std::isfinite(light.sky_factor)
                ? std::min(light.sky_factor, sky_cap) : sky_cap;


            light.brightness = 0;
            light.darkness = 0;
            changed = true;
            break;
        }
        case AmbienceBright::Off:
            break;
    }
    return changed;
}
}
