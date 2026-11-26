#pragma once
#include <algorithm>
#include <cmath>

namespace onyx::ui {


struct Motion {
    float value{}, velocity{};
    float update(float target, float delta, float speed = 22) {
        if (!std::isfinite(delta) || delta <= 0) return value;
        delta = std::min(delta, 0.05f);
        const float offset = value - target;
        const float impulse = velocity + speed * offset;
        const float decay = std::exp(-speed * delta);
        value = target + (offset + impulse * delta) * decay;
        velocity = (velocity - speed * impulse * delta) * decay;
        if (std::abs(value - target) < 0.0005f && std::abs(velocity) < 0.005f) {
            value = target;
            velocity = 0;
        }
        return value;
    }
};
}
