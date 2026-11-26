#pragma once
#include "module_manager.hpp"

namespace onyx {
struct ParticlesSnapshot {
    bool enabled{};
    float amount = 2;
    float spread = 1;
};






class ParticlesModule final : public Module {
public:
    ParticlesModule() : Module("particles", "Particles", Category::Visual) {
        settings = {
            {"amount", "Amount", NumberSetting{2, 0.1, 10, 0.1}},


            {"spread", "Spread", NumberSetting{100, 0, 200, 5}}
        };
    }
    ParticlesSnapshot snapshot() const {
        return {enabled(), static_cast<float>(setting<NumberSetting>("amount").value()),
            static_cast<float>(setting<NumberSetting>("spread").value() / 100)};
    }
};
}
