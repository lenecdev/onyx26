#pragma once
#include "module_manager.hpp"
#include "../zoom_policy.hpp"

namespace onyx {


class ZoomModule final : public Module {
public:
    ZoomModule() : Module("zoom", "Zoom", Category::Visual) {
        settings = {
            {"distance", "Distance", NumberSetting{4, 1.2, 20, 0.1}},
            {"animation", "Animation", NumberSetting{150, 0, 600, 10}},
            {"smooth_camera", "Smooth camera", BooleanSetting{true}},
            {"hide_viewmodel", "Hide viewmodel", BooleanSetting{false}}
        };
    }
    ZoomSnapshot snapshot() const {
        ZoomSnapshot zoom{};
        zoom.enabled = enabled();
        zoom.distance = static_cast<float>(setting<NumberSetting>("distance").value());


        zoom.animation = static_cast<float>(setting<NumberSetting>("animation").value()) / 1000.0f;
        zoom.smooth_camera = setting<BooleanSetting>("smooth_camera").value;
        zoom.hide_hand = setting<BooleanSetting>("hide_viewmodel").value;
        return zoom;
    }
};
}
