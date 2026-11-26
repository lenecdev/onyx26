#pragma once
#include "swarm.hpp"
#include "ui/motion.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>

namespace onyx::target_esp {











inline constexpr float fade_in_speed = 38;
inline constexpr float fade_out_speed = 58;
inline constexpr float faded_out = .004f;




inline constexpr float profile_grows = 4;
inline constexpr float profile_shrinks = .35f;



inline ModelProfile follow(const ModelProfile& held, const ModelProfile& now, float delta) {
    if (!held.valid() || !now.valid()) return now;
    const auto toward = [delta](float from, float to, bool outward) {
        const float rate = outward ? profile_grows : profile_shrinks;
        return from + std::clamp(to - from, -rate * delta, rate * delta);
    };
    ModelProfile out;


    const bool wider = now.bottom < held.bottom || now.top > held.top;
    out.bottom = toward(held.bottom, now.bottom, wider);
    out.top = toward(held.top, now.top, wider);
    for (int i = 0; i < profile_bands; ++i)
        out.reach[i] = toward(held.reach[i], now.reach[i], now.reach[i] > held.reach[i]);
    return out;
}

struct SwarmMotion {
    std::chrono::steady_clock::time_point clock{};
    float seconds{};
    ui::Motion presence;
    int32_t entity_id = -1;
    SwarmTarget target{};
    bool held{};

    struct Step {
        float delta{};
        float fade{};
        bool draws{};
    };



    float measure() {
        const auto now = std::chrono::steady_clock::now();
        const float measured = clock.time_since_epoch().count() == 0
            ? 1.0f / 60
            : std::chrono::duration<float>(now - clock).count();
        clock = now;
        return std::clamp(measured, 0.0f, swarm_stall);
    }




    Step update(float delta, bool valid, int32_t id, const SwarmTarget& incoming, float speed) {
        if (!std::isfinite(delta) || delta < 0) delta = 0;
        delta = std::min(delta, swarm_stall);
        seconds = swarm_phase(seconds, delta, speed);



        const bool same = valid && held && id == entity_id;
        if (valid && (!held || presence.value <= faded_out)) {
            entity_id = id;
            target = incoming;
            held = true;
        } else if (same) {

            const ModelProfile shape = follow(target.shape, incoming.shape, delta);
            target = incoming;
            target.shape = shape;
        }
        const bool arriving = valid && held && id == entity_id;
        const float goal = arriving ? 1.0f : 0.0f;
        presence.update(goal, delta, goal > presence.value ? fade_in_speed : fade_out_speed);
        if (!arriving && presence.value <= faded_out && !valid) {


            held = false;
            entity_id = -1;
            presence = {};
        }
        return {delta, std::clamp(presence.value, 0.0f, 1.0f),
                held && presence.value > faded_out};
    }


    Step tick(bool valid, int32_t id, const SwarmTarget& incoming, float speed) {
        return update(measure(), valid, id, incoming, speed);
    }
    void forget() { *this = {}; }
};
}
