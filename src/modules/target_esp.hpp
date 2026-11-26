#pragma once
#include "module_manager.hpp"
#include "../target_esp/swarm.hpp"

namespace onyx {









struct TargetEspSnapshot {
    bool enabled{};



    float fade{};
    target_esp::SwarmSettings swarm{};
    bool draws() const { return swarm.glow > 0 && swarm.blob_size > 0; }


    bool active() const { return fade > 0 && draws(); }
};

class TargetEspModule final : public Module {
public:
    TargetEspModule() : Module("targetesp", "Target ESP", Category::Visual) {
        settings = {


            {"color", "Colour", ColorSetting{0x4FE7FF}},



            {"speed", "Speed", NumberSetting{1, 0, 4, 0.05}},


            {"orbit", "Orbit radius", NumberSetting{0.75, 0.3, 1, 0.05}},


            {"size", "Droplet size", NumberSetting{0.4, 0.05, 1.5, 0.02}},


            {"tail", "Tail length", NumberSetting{2.1, 0, 6, 0.1}},



            {"glow", "Glow", NumberSetting{1, 0, 3, 0.05}}
        };
    }


    bool setting_visible(std::string_view id) const override {


        return id == "glow" || setting<NumberSetting>("glow").value() > 0;
    }
    static float channel(unsigned packed, int shift) {
        return static_cast<float>((packed >> shift) & 0xFFu) / 255.0f;
    }
    TargetEspSnapshot snapshot(unsigned accent) const {
        const unsigned rgb = setting<ColorSetting>("color").resolve(accent);
        TargetEspSnapshot values{};
        values.enabled = enabled();
        values.fade = visibility();
        auto& swarm = values.swarm;
        swarm.blob_size = static_cast<float>(setting<NumberSetting>("size").value());
        swarm.tail_length = static_cast<float>(setting<NumberSetting>("tail").value());
        swarm.glow = static_cast<float>(setting<NumberSetting>("glow").value());
        swarm.orbit_scale = static_cast<float>(setting<NumberSetting>("orbit").value());
        swarm.red = channel(rgb, 16);
        swarm.green = channel(rgb, 8);
        swarm.blue = channel(rgb, 0);
        swarm.fade = values.fade;
        return values;
    }



    float speed() const { return static_cast<float>(setting<NumberSetting>("speed").value()); }
};
}
