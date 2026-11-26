#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace onyx::weather::wind {









inline constexpr int rate = 22050;
inline constexpr int loop_seconds = 8;
inline constexpr int layers = 3;
enum Layer { Rumble = 0, Body = 1, Whistle = 2 };


struct Biquad {
    float b0{}, b1{}, b2{}, a1{}, a2{};
    float x1{}, x2{}, y1{}, y2{};
    static Biquad lowpass(float frequency, float q) { return make(frequency, q, 0); }
    static Biquad bandpass(float frequency, float q) { return make(frequency, q, 1); }
    float step(float x) {
        const float y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
        x2 = x1; x1 = x; y2 = y1; y1 = y;
        return y;
    }
    void tune(float frequency, float q, int kind) {
        const Biquad next = make(frequency, q, kind);
        b0 = next.b0; b1 = next.b1; b2 = next.b2; a1 = next.a1; a2 = next.a2;
    }
private:
    static Biquad make(float frequency, float q, int kind) {
        const float w = 2.0f * 3.14159265f * std::clamp(frequency, 10.0f, rate * 0.45f) / rate;
        const float alpha = std::sin(w) / (2.0f * q);
        const float c = std::cos(w);
        Biquad f;
        const float a0 = 1 + alpha;
        if (kind == 0) {
            f.b0 = (1 - c) * 0.5f / a0; f.b1 = (1 - c) / a0; f.b2 = f.b0;
        } else {
            f.b0 = alpha / a0; f.b1 = 0; f.b2 = -alpha / a0;
        }
        f.a1 = -2 * c / a0; f.a2 = (1 - alpha) / a0;
        return f;
    }
};

struct Noise {
    std::uint32_t state;
    float white() {
        state ^= state << 13; state ^= state >> 17; state ^= state << 5;
        return static_cast<float>(state & 0xFFFFFF) / static_cast<float>(0x800000) - 1.0f;
    }
};



inline std::vector<std::int16_t> render(int layer) {
    const int length = rate * loop_seconds;
    const int fade = rate / 2;
    std::vector<float> raw(static_cast<size_t>(length + fade));
    Noise noise{0x2545F491u + static_cast<std::uint32_t>(layer) * 0x9E3779B9u};
    const float period = static_cast<float>(length);
    const float tau = 6.2831853f;
    Biquad first = layer == Rumble ? Biquad::lowpass(140, 0.7f) : Biquad::bandpass(620, 0.6f);
    Biquad second = layer == Rumble ? Biquad::lowpass(220, 0.7f) : Biquad::bandpass(900, 0.8f);
    Biquad ring = Biquad::bandpass(800, 14);
    float brown = 0;
    for (int i = 0; i < length + fade; ++i) {
        const float t = static_cast<float>(i) / period;
        const float white = noise.white();
        float sample = 0;
        switch (layer) {
            case Rumble:

                brown = brown * 0.995f + white * 0.06f;
                sample = second.step(first.step(brown)) * 3.2f;
                break;
            case Body: {

                const float swell = 0.65f + 0.2f * std::sin(tau * 2 * t) + 0.15f * std::sin(tau * 3 * t + 1.3f);
                sample = second.step(first.step(white)) * swell * 1.6f;
                break;
            }
            case Whistle: {

                if ((i & 31) == 0) {
                    const float centre = 820 + 330 * std::sin(tau * 2 * t) + 160 * std::sin(tau * 5 * t + 0.7f);
                    ring.tune(centre, 14, 1);
                }
                const float presence = std::pow(0.5f + 0.5f * std::sin(tau * 3 * t - 0.4f), 2.0f);
                sample = ring.step(white) * (0.25f + 0.75f * presence) * 2.4f;
                break;
            }
        }
        raw[static_cast<size_t>(i)] = sample;
    }


    std::vector<float> loop(raw.begin(), raw.begin() + length);
    for (int i = 0; i < fade; ++i) {
        const float in = std::sin(0.5f * 3.14159265f * static_cast<float>(i) / fade);
        const float out = std::cos(0.5f * 3.14159265f * static_cast<float>(i) / fade);
        loop[static_cast<size_t>(i)] = raw[static_cast<size_t>(i)] * in + raw[static_cast<size_t>(length + i)] * out;
    }
    float peak = 1e-6f;
    for (float v : loop) peak = std::max(peak, std::abs(v));
    std::vector<std::int16_t> pcm(loop.size());
    for (size_t i = 0; i < loop.size(); ++i)
        pcm[i] = static_cast<std::int16_t>(std::lround(std::clamp(loop[i] / peak * 0.9f, -1.0f, 1.0f) * 32767));
    return pcm;
}




struct Mix { float gain[layers]{}; float pitch[layers]{}; };
inline Mix mix(float strength, float gust, float volume) {
    Mix out;
    const float s = std::clamp(std::isfinite(strength) ? strength : 0.0f, 0.0f, 1.0f);
    const float g = std::clamp(std::isfinite(gust) ? gust : 0.0f, 0.0f, 1.6f);
    const float v = std::clamp(std::isfinite(volume) ? volume : 0.0f, 0.0f, 1.0f);
    out.gain[Rumble] = v * s * (0.45f + 0.35f * g);
    out.gain[Body] = v * s * (0.2f + 0.55f * g);
    out.gain[Whistle] = v * s * std::clamp((g - 0.55f) * 0.9f, 0.0f, 0.75f);
    out.pitch[Rumble] = 0.9f + 0.15f * g;
    out.pitch[Body] = 0.85f + 0.3f * g;
    out.pitch[Whistle] = 0.8f + 0.45f * g;
    return out;
}
}
