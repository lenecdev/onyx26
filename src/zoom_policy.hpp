#pragma once
#include <algorithm>
#include <cmath>

namespace onyx {






struct ZoomSnapshot {
    bool enabled{};
    float distance = 4;
    float animation = 0.15f;
    bool smooth_camera = true;
    bool hide_hand{};
};





inline bool zoom_hides_hand(const ZoomSnapshot& zoom, float progress) {
    return zoom.hide_hand && (zoom.enabled || (std::isfinite(progress) && progress > 0));
}



inline float zoom_ease(float t) {
    const float clamped = std::isfinite(t) ? std::clamp(t, 0.0f, 1.0f) : 0.0f;
    return clamped * clamped * (3.0f - 2.0f * clamped);
}





inline float zoom_magnification(const ZoomSnapshot& zoom, float eased) {
    const float distance = std::isfinite(zoom.distance) ? std::clamp(zoom.distance, 1.0f, 64.0f) : 1.0f;
    const float progress = std::isfinite(eased) ? std::clamp(eased, 0.0f, 1.0f) : 0.0f;
    const float magnification = std::pow(distance, progress);
    return std::isfinite(magnification) && magnification >= 1 ? magnification : 1.0f;
}




inline float zoom_fov(const ZoomSnapshot& zoom, float stock, float eased) {
    if (!std::isfinite(stock) || stock <= 0) return stock;
    const float fov = stock / zoom_magnification(zoom, eased);
    return std::isfinite(fov) && fov > 0 ? std::max(fov, 0.05f) : stock;
}




class ZoomRuntime {
    float progress_{};
    bool holding_{};
    bool restore_{};
public:
    struct Frame {
        float fov{};
        bool write_smooth{};
        bool smooth{};
    };
    float progress() const { return progress_; }
    bool holding() const { return holding_; }




    Frame advance(const ZoomSnapshot& zoom, float stock, bool current_smooth, float delta) {
        const float step = std::isfinite(delta) ? std::clamp(delta, 0.0f, 0.25f) : 0.0f;
        const float duration = std::isfinite(zoom.animation) ? std::clamp(zoom.animation, 0.0f, 5.0f) : 0.0f;
        const float target = zoom.enabled ? 1.0f : 0.0f;
        if (duration <= 0.0001f) progress_ = target;
        else if (progress_ < target) progress_ = std::min(target, progress_ + step / duration);
        else if (progress_ > target) progress_ = std::max(target, progress_ - step / duration);

        Frame frame{};
        frame.fov = zoom_fov(zoom, stock, zoom_ease(progress_));





        const bool wants = zoom.enabled && zoom.smooth_camera;
        if (wants && !holding_) {
            holding_ = true;
            restore_ = current_smooth;
        }
        if (holding_) {
            const bool give_back = !wants && (progress_ <= 0 || !zoom.smooth_camera);
            frame.write_smooth = true;
            frame.smooth = give_back ? restore_ : true;
            if (give_back) holding_ = false;
        }
        return frame;
    }




    void forget() { progress_ = 0; holding_ = false; restore_ = false; }



    bool release(bool& value) {
        if (!holding_) return false;
        value = restore_;
        forget();
        return true;
    }
};
}
