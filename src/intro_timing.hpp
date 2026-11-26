#pragma once
#include <algorithm>

namespace onyx {


inline constexpr float intro_duration = 3.4f;
inline constexpr float intro_entrance_start = 0.2f;
inline constexpr float intro_entrance_end = 1.2f;
inline constexpr float intro_entrance_duration = intro_entrance_end - intro_entrance_start;
inline constexpr float intro_reveal_end = 1.0f;
inline constexpr float intro_reveal_duration = intro_reveal_end - intro_entrance_start;
inline constexpr float intro_exit_start = 2.45f;
inline constexpr float intro_exit_duration = intro_duration - intro_exit_start;



inline constexpr float mark_morph_time = 0.55f;


inline float intro_ease(float value) {
    const float t = std::clamp(value, 0.0f, 1.0f);
    return t * t * t * (t * (t * 6 - 15) + 10);
}
}
