#pragma once
#include "onyx/api.h"
#include <algorithm>
#include <cmath>
#include <string>
#include <unordered_map>

namespace onyx {




inline constexpr float entity_fade_in = 0.14f;
inline constexpr float entity_fade_out = 0.22f;




inline constexpr float distance_fade_blocks = 6;



inline float fade_ease(float travel) {
    const float t = std::clamp(travel, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}



inline float distance_fade(float distance, float limit) {
    if (!(limit > 0)) return 1;
    const float span = std::min(distance_fade_blocks, limit * 0.25f);
    if (!(span > 0)) return distance <= limit ? 1.0f : 0.0f;
    return fade_ease((limit - distance) / span);
}





inline constexpr float health_roll_seconds = 0.09f;




inline constexpr float health_roll_floor = 10;






struct BoxTrail {
    using Entity = OnyxBoxEntity;
    Entity data{};
    void capture(const Entity& entity) { data = entity; }
    Entity& entity() { return data; }
};




struct EspTrail {
    using Entity = OnyxEspEntity;
    Entity data{};
    std::string label;



    float reading{};
    bool reading_started{};
    void capture(const Entity& entity) {
        data = entity;
        label.assign(entity.name ? entity.name : "");
    }
    Entity& entity() {
        data.name = label.empty() ? nullptr : label.c_str();
        return data;
    }





    void roll(float health, float delta) {
        if (!std::isfinite(health)) return;
        const float value = std::round(health);
        if (!reading_started) { reading = value; reading_started = true; return; }
        if (!(delta > 0)) return;
        const float remaining = value - reading;
        const float step = std::max(std::abs(remaining) * (1.0f - std::exp(-delta / health_roll_seconds)),
                                    health_roll_floor * delta);
        if (std::abs(remaining) <= step) reading = value;
        else reading += remaining < 0 ? -step : step;
    }
};





template <class Trail>
class EntityFades {
public:


    struct Track {
        Trail trail;
        float alpha{};
        bool seen{};
    };

private:
    std::unordered_map<int32_t, Track> tracks_;

public:


    void advance(float delta) {
        const float rise = delta / entity_fade_in, fall = delta / entity_fade_out;
        for (auto it = tracks_.begin(); it != tracks_.end();) {
            Track& track = it->second;
            track.alpha = std::clamp(track.alpha + (track.seen ? rise : -fall), 0.0f, 1.0f);
            const bool finished = !track.seen && track.alpha <= 0;
            track.seen = false;
            if (finished) it = tracks_.erase(it); else ++it;
        }
    }




    Track& see(int32_t id, const typename Trail::Entity& entity, float delta) {
        Track& track = tracks_[id];
        track.seen = true;
        track.trail.capture(entity);
        if (track.alpha <= 0) track.alpha = std::min(1.0f, delta / entity_fade_in);
        return track;
    }



    template <class Draw>
    void leaving(Draw&& draw) {
        for (auto& [id, track] : tracks_) if (!track.seen && track.alpha > 0) draw(track);
    }


    void forget() { tracks_.clear(); }
    bool empty() const { return tracks_.empty(); }
};
}
