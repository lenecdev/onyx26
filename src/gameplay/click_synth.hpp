#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <vector>

namespace onyx::gameplay::click {





constexpr int rate = 48000;
constexpr int sounds = 12;
constexpr int variants = 4;




struct Mode { float freq{}, decayMs = 1, amp{}, sweepFrom = 0, sweepMs = 0; unsigned strikes = ~0u; };
struct Strike { float atMs{}, gain{}; };
struct Voice {
    std::array<Mode, 6> modes;
    std::array<Strike, 4> strikes;
    float noise, noiseMs, lowpass, highpass, lengthMs, attackMs;
};
inline const std::array<Voice, sounds>& voices() {
    static const std::array<Voice, sounds> table{{

        {{{{2900, 2.2f, .55f}, {5200, 1.4f, .35f}, {7600, .9f, .2f}, {190, 6, .22f}}},
         {{{0, 1}, {1.6f, .45f}}}, .5f, .6f, 9000, 1500, 25, .08f},

        {{{{1450, 3, .5f}, {2600, 1.8f, .25f}, {240, 7, .3f}, {0, 1, 0}}},
         {{{0, 1}, {1.2f, .3f}}}, .25f, .8f, 4000, 400, 30, .25f},

        {{{{520, 6, .5f}, {1150, 3.5f, .3f}, {2300, 1.6f, .15f}, {125, 10, .3f}}},
         {{{0, 1}, {0, 0}}}, .35f, 1.5f, 5000, 200, 45, .2f},

        {{{{4200, 1, .5f}, {8100, .6f, .3f}, {0, 1, 0}, {0, 1, 0}}},
         {{{0, 1}, {0, 0}}}, .3f, .3f, 12000, 3000, 12, .05f},

        {{{{380, 9, 1, 1100, 6}, {0, 1, 0}, {0, 1, 0}, {0, 1, 0}}},
         {{{0, 1}, {0, 0}}}, 0, 1, 1, 0, 50, 1},

        {{{{3600, 1.5f, .5f}, {6100, 1, .3f}, {1800, 2.5f, .3f}, {0, 1, 0}}},
         {{{0, 1}, {7, .6f}}}, .45f, .5f, 10000, 1200, 28, .06f},




        {{{{3200, 3, .5f, 0, 0, 0b1011}, {4800, 2, .35f, 0, 0, 0b1011},
           {1300, 5, .35f, 0, 0, 0b0100}, {950, 6, .1f, 0, 0, 0b0100}, {480, 8, .1f, 0, 0, 0b0100},
           {6400, 90, .05f, 0, 0, 0b0101}}},
         {{{0, 1}, {2.5f, .6f}, {16, .6f}, {125, .3f}}}, .45f, .7f, 10000, 900, 200, .05f},

        {{{{260, 7, .7f, 700, 3}, {1900, 1.2f, .15f}, {0, 1, 0}, {0, 1, 0}}},
         {{{0, 1}, {0, 0}}}, .9f, 1, 14000, 500, 40, .05f},

        {{{{1400, 12, 1, 500, 8}, {0, 1, 0}, {0, 1, 0}, {0, 1, 0}}},
         {{{0, 1}, {0, 0}}}, 0, 1, 1, 0, 60, 1.5f},

        {{{{850, 18, .6f}, {2300, 8, .3f}, {3900, 4, .15f}, {0, 1, 0}}},
         {{{0, 1}, {0, 0}}}, .25f, .6f, 6000, 300, 80, .1f},

        {{{{2400, 60, .5f}, {5900, 35, .3f}, {9800, 20, .15f}, {0, 1, 0}}},
         {{{0, 1}, {0, 0}}}, .08f, .2f, 12000, 2000, 150, .05f},

        {{{{3300, 4, .5f}, {6800, 2.5f, .3f}, {10500, 1.5f, .15f}, {0, 1, 0}}},
         {{{0, 1}, {18, .35f}}}, .3f, .3f, 14000, 2500, 45, .04f},
    }};
    return table;
}

inline std::vector<std::int16_t> render(int sound, int variant) {
    std::uint32_t seed = 0x9E3779B9u * static_cast<std::uint32_t>(sound * variants + variant + 1);
    auto unit = [&] { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return (seed >> 8) * 0x1.0p-24f; };
    auto jitter = [&](float value, float spread) { return value * (1 + spread * (2 * unit() - 1)); };
    Voice v = voices()[std::clamp(sound, 0, sounds - 1)];
    for (auto& mode : v.modes) { mode.freq = jitter(mode.freq, .04f); mode.decayMs = jitter(mode.decayMs, .1f); }
    for (auto& strike : v.strikes) strike.atMs = jitter(strike.atMs, .2f);

    const int length = static_cast<int>(v.lengthMs * rate / 1000);
    const float dt = 1.f / rate, tau = 2 * std::numbers::pi_v<float>;
    std::vector<float> out(length);

    const float lpA = 1 - std::exp(-tau * v.lowpass / rate), hpA = 1 - std::exp(-tau * v.highpass / rate);
    float lp = 0, hp = 0;
    for (int i = 0; i < length && v.noise > 0; ++i) {
        const float t = i * dt * 1000;
        float excite = 0;
        for (const auto& strike : v.strikes)
            if (strike.gain > 0 && t >= strike.atMs) excite += strike.gain * std::exp(-(t - strike.atMs) / v.noiseMs);
        lp += lpA * ((2 * unit() - 1) * excite - lp);
        hp += hpA * (lp - hp);
        out[i] += v.noise * (lp - hp);
    }

    for (const auto& mode : v.modes) {
        if (mode.amp <= 0) continue;
        for (size_t index = 0; index < v.strikes.size(); ++index) {
            const auto& strike = v.strikes[index];
            if (strike.gain <= 0 || !(mode.strikes >> index & 1)) continue;
            const int start = static_cast<int>(strike.atMs * rate / 1000);
            float phase = unit() * tau * .1f;
            for (int i = start; i < length; ++i) {
                const float t = (i - start) * dt * 1000;
                const float freq = mode.sweepMs > 0 ? mode.freq + (mode.sweepFrom - mode.freq) * std::exp(-t / mode.sweepMs) : mode.freq;
                phase += tau * freq * dt;
                out[i] += strike.gain * mode.amp * std::exp(-t / mode.decayMs) * std::sin(phase);
            }
        }
    }


    const int attack = std::max(1, static_cast<int>(v.attackMs * rate / 1000));
    const int fade = std::min(length, rate / 1000 * 3);
    float peak = 1e-6f;
    for (int i = 0; i < length; ++i) {
        if (i < attack) out[i] *= .5f - .5f * std::cos(std::numbers::pi_v<float> * i / attack);
        if (i >= length - fade) out[i] *= static_cast<float>(length - i) / fade;
        peak = std::max(peak, std::abs(out[i]));
    }
    std::vector<std::int16_t> pcm(length);
    for (int i = 0; i < length; ++i) pcm[i] = static_cast<std::int16_t>(std::lround(out[i] / peak * .9f * 32767));
    return pcm;
}
}
