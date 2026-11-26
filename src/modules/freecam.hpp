#pragma once
#include "module_manager.hpp"
#include "../free_camera_policy.hpp"

namespace onyx {



class FreeCamModule final : public Module {
public:
    FreeCamModule() : Module("freecam", "FreeCam", Category::Player) {
        settings = {
            {"speed", "Speed", NumberSetting{10, 1, 50, 0.5}},
            {"vertical", "Vertical speed", NumberSetting{1, 0.1, 2, 0.05}},
            {"hide_viewmodel", "Hide viewmodel", BooleanSetting{true}}
        };
    }
    void fill(FreeCameraSnapshot& camera) const {
        camera.freecam = enabled();
        camera.speed = static_cast<float>(setting<NumberSetting>("speed").value());
        camera.vertical = static_cast<float>(setting<NumberSetting>("vertical").value());
        camera.hide_hand = setting<BooleanSetting>("hide_viewmodel").value;
    }
};
}
