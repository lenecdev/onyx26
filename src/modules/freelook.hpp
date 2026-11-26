#pragma once
#include "module_manager.hpp"
#include "../free_camera_policy.hpp"

namespace onyx {



class FreeLookModule final : public Module {
public:
    FreeLookModule() : Module("freelook", "FreeLook", Category::Visual) {
        settings = {



            {"perspective", "Perspective", SelectSetting{{"Third person", "Second person", "Keep current"}, 0, true}}
        };
    }
    void fill(FreeCameraSnapshot& camera) const {
        camera.freelook = enabled();
        camera.perspective = static_cast<int>(setting<SelectSetting>("perspective").value());
    }
};
}
