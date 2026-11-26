#pragma once
#include "rain.hpp"
#include "weather_policy.hpp"
#include <algorithm>
#include <cmath>
#include <vector>

namespace onyx::weather {










inline constexpr float speed_of_sound = 343;
inline constexpr float strike_life = 1.3f;
inline constexpr int bolt_segments_max = 700;



inline constexpr float bolt_drawn_at = 150;

struct BoltSegment { float ax, ay, az, width, bx, by, bz, brightness; };

struct Strike {
    float azimuth{};
    float distance{};
    float age{};
    float strokes[4]{};
    int stroke_count{};
    std::vector<BoltSegment> bolt;
};



inline float strike_brightness(const Strike& strike, float age) {
    if (age < 0 || age > strike_life) return 0;
    float light = 0;
    for (int i = 0; i < strike.stroke_count; ++i) {
        const float since = age - strike.strokes[i];
        if (since >= 0) light += std::exp(-since / 0.045f) * (i == 0 ? 1.0f : 0.8f);
    }
    light += 0.25f * std::exp(-age / 0.35f);
    return std::clamp(light, 0.0f, 1.5f);
}




inline void grow_bolt(std::vector<BoltSegment>& out, Random& random, float ax, float ay, float az,
                      float bx, float by, float bz, float width, float brightness, int depth, int branching) {
    if (out.size() >= static_cast<size_t>(bolt_segments_max)) return;
    const float dx = bx - ax, dy = by - ay, dz = bz - az;
    const float length = std::sqrt(dx * dx + dy * dy + dz * dz);
    if (depth <= 0 || length < 1.5f) {
        out.push_back({ax, ay, az, width, bx, by, bz, brightness});
        return;
    }
    const float jag = length * 0.22f;
    const float mx = (ax + bx) * 0.5f + random.range(-jag, jag);
    const float my = (ay + by) * 0.5f + random.range(-jag, jag) * 0.3f;
    const float mz = (az + bz) * 0.5f + random.range(-jag, jag);
    grow_bolt(out, random, ax, ay, az, mx, my, mz, width, brightness, depth - 1, branching);
    grow_bolt(out, random, mx, my, mz, bx, by, bz, width, brightness, depth - 1, branching);
    if (branching > 0 && random.unit() < 0.22f) {
        const float reach = length * random.range(0.5f, 1.1f);
        const float angle = random.range(0, 6.2831853f);
        const float ex = mx + std::cos(angle) * reach * 0.6f;
        const float ez = mz + std::sin(angle) * reach * 0.6f;
        const float ey = my - reach * random.range(0.5f, 0.9f);
        grow_bolt(out, random, mx, my, mz, ex, ey, ez, width * 0.55f, brightness * 0.6f,
                  std::max(depth - 2, 1), branching - 1);
    }
}

inline Strike make_strike(Random& random) {
    Strike strike;
    strike.azimuth = random.range(0, 6.2831853f);

    strike.distance = random.unit() < 0.15f ? random.range(90, 220) : random.range(220, 1200);
    strike.stroke_count = 2 + static_cast<int>(random.next() % 3);
    float at = 0;
    for (int i = 0; i < strike.stroke_count; ++i) {
        strike.strokes[i] = at;
        at += random.range(0.04f, 0.14f);
    }

    const float top = random.range(170, 240);
    const float drift = random.range(-40, 40);
    grow_bolt(strike.bolt, random, drift, top, random.range(-40, 40), 0, 0, 0, 2.2f, 1, 7, 3);
    return strike;
}


struct Thunder { float delay{}; float azimuth{}; float distance{}; bool impact{}; };

class Storm {
    std::vector<Strike> strikes_;
    std::vector<Thunder> pending_;
    float until_ = 2;
public:
    const std::vector<Strike>& strikes() const { return strikes_; }
    void forget() { strikes_.clear(); pending_.clear(); until_ = 2; }

    bool quiet() const { return strikes_.empty() && pending_.empty(); }




    template<class Due>
    void advance(const WeatherSnapshot& weather, float delta, Random& random, Due&& due) {
        if (!std::isfinite(delta) || delta < 0) delta = 0;
        for (auto& strike : strikes_) strike.age += delta;
        strikes_.erase(std::remove_if(strikes_.begin(), strikes_.end(),
            [](const Strike& strike) { return strike.age > strike_life; }), strikes_.end());
        for (auto& thunder : pending_) thunder.delay -= delta;
        for (const auto& thunder : pending_) if (thunder.delay <= 0) due(thunder);
        pending_.erase(std::remove_if(pending_.begin(), pending_.end(),
            [](const Thunder& thunder) { return thunder.delay <= 0; }), pending_.end());
        if (weather.active() != WeatherKind::Thunder) return;
        until_ -= delta;
        if (until_ > 0) return;
        const float rate = std::clamp(std::isfinite(weather.bolt_rate) ? weather.bolt_rate : 6.0f, 0.5f, 60.0f) / 60.0f;
        until_ = -std::log(std::max(1e-4f, 1 - random.unit())) / rate;
        until_ = std::clamp(until_, 0.3f, 120.0f);
        if (strikes_.size() >= 3) return;
        Strike strike = make_strike(random);
        const float delay = strike.distance / speed_of_sound;
        pending_.push_back({delay, strike.azimuth, strike.distance, false});
        if (strike.distance < 260) pending_.push_back({delay * 0.9f, strike.azimuth, strike.distance, true});
        strikes_.push_back(std::move(strike));
    }


    float flash(float& azimuth, float& distance) const {
        float best = 0;
        for (const auto& strike : strikes_) {

            const float light = strike_brightness(strike, strike.age) *
                std::clamp(1.35f - strike.distance / 1400.0f, 0.35f, 1.0f);
            if (light > best) { best = light; azimuth = strike.azimuth; distance = strike.distance; }
        }
        return best;
    }





    int segments(std::vector<float>& out) const {
        int count = 0;
        for (const auto& strike : strikes_) {
            const float light = strike_brightness(strike, strike.age);
            if (light <= 0.01f) continue;
            const float scale = bolt_drawn_at / strike.distance;
            const float fx = -std::sin(strike.azimuth) * strike.distance;
            const float fz = std::cos(strike.azimuth) * strike.distance;


            const float fy = -24;
            for (const auto& s : strike.bolt) {
                if (count >= bolt_segments_max) return count;
                out.insert(out.end(), {(fx + s.ax) * scale, (fy + s.ay) * scale, (fz + s.az) * scale,
                                       s.width * scale, (fx + s.bx) * scale, (fy + s.by) * scale,
                                       (fz + s.bz) * scale, light * s.brightness, scale, 0, 0, 0});
                ++count;
            }
        }
        return count;
    }
};
}
