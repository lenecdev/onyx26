#pragma once
#include "module_manager.hpp"

namespace onyx {
struct HitSoundSnapshot {
    bool enabled{};
    int sound{};
    float volume = .4f, pitch = 1, variation = .06f;
    int delayMs = 25;
    bool confirmed = true, mute = true, all = false, removeHurt = false;

    bool tracksHits() const { return mute || removeHurt; }
    bool soften = true;
};



class HitSoundModule final : public Module {
public:
    HitSoundModule() : Module("hitsound", "HitSound", Category::Combat) {
        settings = {


            {"sound", "Sound", SelectSetting{{"Mouse", "Soft click", "Tap", "Tick", "Pop",
                                              "Pen click", "Mech switch", "Bubble wrap", "Droplet",
                                              "Wood block", "Glass tap", "Marble",
                                              "MC Pop", "MC Bubble", "MC Click", "MC Tick"}}},

            {"volume", "Volume", NumberSetting{40, 0, 150, 5}},


            {"confirmed", "Server confirmed", BooleanSetting{true}},

            {"hits", "Hits", SelectSetting{{"KillAura", "All hits"}}},



            {"mute", "Replace vanilla sound", BooleanSetting{true}},


            {"remove_hurt", "Remove hurt sound", BooleanSetting{false}},
            {"pitch", "Pitch", NumberSetting{1, 0.5, 2, 0.05}},


            {"variation", "Variation", NumberSetting{6, 0, 20, 1}},


            {"delay", "Min delay (ms)", NumberSetting{25, 0, 1000, 5}},


            {"soften", "Soften bursts", BooleanSetting{true}}
        };
    }
    bool announces() const override { return false; }
    HitSoundSnapshot snapshot() const {
        return {enabled(), static_cast<int>(setting<SelectSetting>("sound").value()),
            static_cast<float>(setting<NumberSetting>("volume").value() / 100),
            static_cast<float>(setting<NumberSetting>("pitch").value()),
            static_cast<float>(setting<NumberSetting>("variation").value() / 100),
            static_cast<int>(setting<NumberSetting>("delay").value()),
            setting<BooleanSetting>("confirmed").value, setting<BooleanSetting>("mute").value,
            setting<SelectSetting>("hits").value() == 1, setting<BooleanSetting>("remove_hurt").value,
            setting<BooleanSetting>("soften").value};
    }
};
}
