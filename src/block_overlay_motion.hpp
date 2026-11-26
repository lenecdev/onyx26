#pragma once
#include "modules/block_overlay.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>




namespace onyx::block_overlay {



struct Box {
    double min[3]{}, max[3]{};
    double centre(int axis) const { return (min[axis] + max[axis]) * 0.5; }
    double size(int axis) const { return max[axis] - min[axis]; }
    bool same(const Box& other) const {
        for (int i = 0; i < 3; ++i)
            if (std::abs(min[i] - other.min[i]) > 1e-6 || std::abs(max[i] - other.max[i]) > 1e-6) return false;
        return true;
    }
};
inline Box mix(const Box& a, const Box& b, double t) {
    Box out;
    for (int i = 0; i < 3; ++i) {
        out.min[i] = a.min[i] + (b.min[i] - a.min[i]) * t;
        out.max[i] = a.max[i] + (b.max[i] - a.max[i]) * t;
    }
    return out;
}

inline Box scaled(const Box& box, double factor) {
    Box out;
    for (int i = 0; i < 3; ++i) {
        const double half = box.size(i) * 0.5 * factor;
        out.min[i] = box.centre(i) - half;
        out.max[i] = box.centre(i) + half;
    }
    return out;
}

inline float ease(BlockOverlayEasing easing, float travel) {
    const float t = std::clamp(travel, 0.0f, 1.0f);
    switch (easing) {
        case BlockOverlayEasing::Linear: return t;
        case BlockOverlayEasing::Overshoot: {

            constexpr float c1 = 1.70158f, c3 = c1 + 1;
            const float u = t - 1;
            return 1 + c3 * u * u * u + c1 * u * u;
        }
        case BlockOverlayEasing::Smooth:
        default: {
            const float u = 1 - t;
            return 1 - u * u * u;
        }
    }
}


inline Box break_box(const Box& box, BlockOverlayBreak mode, double progress) {
    const double p = std::clamp(progress, 0.0, 1.0);
    Box out = box;
    switch (mode) {
        case BlockOverlayBreak::Center: return scaled(box, p);
        case BlockOverlayBreak::TopDown: out.min[1] = box.max[1] - box.size(1) * p; return out;
        case BlockOverlayBreak::BottomUp: out.max[1] = box.min[1] + box.size(1) * p; return out;
        case BlockOverlayBreak::Off:
        default: return out;
    }
}



struct Layer {
    Box box;
    float alpha{};
    float breaking{};
    float break_fade{};
};



inline constexpr float break_chase_seconds = 0.06f;

inline constexpr float break_fade_seconds = 0.15f;

class Animator {
    bool has_{};
    int32_t id_{};
    Box target_, from_;
    float travel_ = 1;
    float presence_{};

    bool ghost_{};
    Layer ghost_layer_;
    float ghost_travel_{};
    float progress_{};
    int32_t progress_id_{};
    float break_fade_{};
    float shown_progress_{};

    Box shown(const BlockOverlaySnapshot& config) const {
        const float t = ease(config.easing, travel_);
        switch (config.motion) {
            case BlockOverlayMotion::Slide: return mix(from_, target_, t);
            case BlockOverlayMotion::Pop:
                return scaled(target_, 0.55 + 0.45 * static_cast<double>(t) * ease(config.easing, presence_));
            default: return target_;
        }
    }
    float alpha(const BlockOverlaySnapshot& config) const {
        const float in = std::clamp(ease(BlockOverlayEasing::Smooth, presence_), 0.0f, 1.0f);
        if (config.motion == BlockOverlayMotion::Fade || config.motion == BlockOverlayMotion::Pop)
            return in * std::clamp(ease(BlockOverlayEasing::Smooth, travel_), 0.0f, 1.0f);
        return in;
    }
public:



    void advance(const BlockOverlaySnapshot& config, const Box* target, int32_t id, float progress, float delta) {
        const bool instant = config.motion == BlockOverlayMotion::None || !(config.duration > 0);
        const float step = instant ? 1.0f : delta / config.duration;
        if (target) {
            const bool moved = !has_ || id != id_ || !target->same(target_);
            if (moved) {
                if (instant) {
                    from_ = *target;
                    travel_ = 1;
                } else if (config.motion == BlockOverlayMotion::Slide) {



                    from_ = presence_ > 0 ? shown(config) : *target;
                    travel_ = 0;
                } else {
                    if (has_ && presence_ > 0) {
                        ghost_ = true;
                        ghost_layer_ = {shown(config), alpha(config), 0};
                        ghost_travel_ = 0;
                    }
                    travel_ = 0;
                }
                target_ = *target;
                id_ = id;
            }
            has_ = true;
            presence_ = std::min(1.0f, presence_ + step);
        } else {
            has_ = false;
            presence_ = std::max(0.0f, presence_ - step);
        }
        travel_ = std::min(1.0f, travel_ + step);
        if (ghost_) {
            ghost_travel_ += step;
            if (ghost_travel_ >= 1) ghost_ = false;
        }


        const bool breaking = target && progress >= 0 && config.breaking != BlockOverlayBreak::Off;
        const float fade_step = std::max(delta, 0.0f) / break_fade_seconds;
        break_fade_ = breaking ? std::min(1.0f, break_fade_ + fade_step) : std::max(0.0f, break_fade_ - fade_step);
        if (!breaking) {
            progress_ = 0;
        } else if (id != progress_id_ || progress < progress_ - 0.05f) {


            progress_ = 0;
            progress_id_ = id;
            const float keep = std::exp(-std::max(delta, 0.0f) / break_chase_seconds);
            progress_ = progress + (progress_ - progress) * keep;
        } else {
            const float keep = std::exp(-std::max(delta, 0.0f) / break_chase_seconds);
            progress_ = progress + (progress_ - progress) * keep;
        }

        if (breaking) shown_progress_ = progress_;
        else if (break_fade_ <= 0) shown_progress_ = 0;
    }

    int layers(const BlockOverlaySnapshot& config, Layer out[2]) const {
        int count = 0;
        if (ghost_) {
            Layer leaving = ghost_layer_;
            leaving.alpha *= 1 - std::clamp(ease(BlockOverlayEasing::Smooth, ghost_travel_), 0.0f, 1.0f);
            if (leaving.alpha > 0) out[count++] = leaving;
        }
        const float a = alpha(config);
        if (a > 0 && (has_ || presence_ > 0))
            out[count++] = {shown(config), a, has_ ? shown_progress_ : 0.0f, has_ ? ease(BlockOverlayEasing::Smooth, break_fade_) : 0.0f};
        return count;
    }

    struct TrailBox { Box box; int32_t id{}; float alpha{}, age{}; unsigned hidden{}; };
    static constexpr float trail_seconds = .65f;
    void advance_trail(const Box* boxes, const int32_t* ids, int count, float delta,
                       const unsigned* hidden=nullptr) {
        delta=std::isfinite(delta)?std::max(0.f,delta):0.f;
        for(auto& entry:trail_)entry.age+=delta;
        for(int i=0;i<count && i<3;i++) {
            auto found=std::find_if(trail_.begin(),trail_.end(),[&](const TrailBox& e){return e.id==ids[i];});
            if(found==trail_.end() && std::find(observed_.begin(),observed_.end(),ids[i])==observed_.end()) {
                trail_.push_back({boxes[i],ids[i],.45f,0,hidden?hidden[i]:0});
                found=trail_.end()-1;
            }
            if(found!=trail_.end()) {found->box=boxes[i];found->hidden=hidden?hidden[i]:0;}
        }
        observed_.clear();
        for(int i=0;i<count && i<3;i++)observed_.push_back(ids[i]);
        for(auto& entry:trail_) {
            float t=std::clamp(entry.age/trail_seconds,0.f,1.f);
            entry.alpha=.45f*(1-t*t*(3-2*t));
        }
        std::erase_if(trail_,[](const TrailBox& e){return e.age>=trail_seconds;});
    }
    const std::vector<TrailBox>& trail() const { return trail_; }
    void forget() { *this = {}; }
private:
    std::vector<TrailBox> trail_;
    std::vector<int32_t> observed_;
};
}
