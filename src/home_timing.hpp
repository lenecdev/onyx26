#pragma once
#include "intro_timing.hpp"
#include <algorithm>
#include <array>
#include <cmath>

namespace onyx {

enum class HomeStart {
    Intro,
    Title,
    Swapped,
};




struct HomeSession {
    bool observed = false;
    bool active = false;
    bool requested = false;
    HomeStart start = HomeStart::Title;
    float seconds = 0;

    void update(int screen, float intro_seconds) {
        const bool first = !observed;
        observed = true;
        if (screen == 0) {
            active = requested = false;
            seconds = 0;
            return;
        }
        if (!active)
            start = first && screen == 1 && intro_seconds < intro_duration
                ? HomeStart::Intro : screen == 2 ? HomeStart::Swapped : HomeStart::Title;
        active = true;
        seconds = start == HomeStart::Intro ? intro_seconds : 0;
    }
};



class HomeBackgroundClock {
    double phase = 0;
public:
    float advance(float delta, bool reduced) {
        if (!reduced && std::isfinite(delta) && delta > 0)
            phase = std::fmod(phase + std::min(delta, 0.05f) * 0.065, 6.283185307179586);
        return static_cast<float>(phase);
    }
};

inline constexpr int home_buttons = 5;

struct HomeFrame {
    float wipe = 0;
    float mark = 0;
    bool covered = false;
    std::array<float, home_buttons> button{};
};


inline float home_ramp(float seconds, float start, float duration) {
    if (!std::isfinite(seconds) || duration <= 0) return 0;
    return intro_ease((seconds - start) / duration);
}



inline HomeFrame home_frame(float seconds, HomeStart start, bool intro_active, bool reduced) {
    HomeFrame frame{};
    if (!std::isfinite(seconds) || seconds < 0) return frame;
    if (start != HomeStart::Intro) {
        frame.wipe = frame.mark = 1;
        frame.covered = true;
        frame.button.fill(1);
        return frame;
    }
    const float quick = reduced ? 0.4f : 1.0f;


    constexpr float wipe_start = 0.35f, wipe_time = 0.80f;
    constexpr float mark_start = 0, mark_time = 0.001f;
    constexpr float button_start = intro_exit_start + 0.05f;
    constexpr float button_step = 0.09f, button_time = 0.55f;
    frame.wipe = home_ramp(seconds, wipe_start, wipe_time * quick);
    frame.covered = frame.wipe >= 1;
    frame.mark = intro_active ? 0.0f : home_ramp(seconds, mark_start, mark_time * quick);


    if (frame.covered)
        for (int i = 0; i < home_buttons; ++i) {


            const float delay = (i < 4 ? i : 3.45f) * button_step * quick;
            frame.button[i] = home_ramp(seconds, button_start + delay, button_time * quick);
        }
    return frame;
}
}
