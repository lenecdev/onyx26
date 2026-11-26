#pragma once
#include "module_manager.hpp"
#include "onyx/api.h"
#include <algorithm>
#include <array>

namespace onyx {


enum class GlowGroup { Self, Enemy, Team, Mobs };
inline constexpr size_t glow_groups = 4;






inline bool glow_group(unsigned flags, GlowGroup& group) {
    if (!(flags & ONYX_BOX_LIVING)) return false;
    if (flags & ONYX_BOX_INERT) return false;
    if (flags & ONYX_BOX_SELF) { group = GlowGroup::Self; return true; }
    if (flags & ONYX_BOX_PLAYER) {
        group = (flags & ONYX_BOX_TEAM) ? GlowGroup::Team : GlowGroup::Enemy;
        return true;
    }
    group = GlowGroup::Mobs;
    return true;
}




inline constexpr double glow_time_wrap = 10000;

struct GlowSnapshot {
    bool enabled{};




    float fade{};
    int mode{};
    double radius = 14;
    double intensity = 40;
    unsigned targets = 1u << static_cast<unsigned>(GlowGroup::Enemy);
    std::array<unsigned, glow_groups> colors{};


    unsigned friend_color = 0x5CFF8A;
    bool wants(GlowGroup group) const { return (targets & (1u << static_cast<unsigned>(group))) != 0; }


    bool draws() const { return intensity > 0 && targets != 0; }
    bool active() const { return fade > 0 && draws(); }



    unsigned packed(GlowGroup group) const {
        return 0xFF000000u | (colors[static_cast<size_t>(group)] & 0xFFFFFFu);
    }
    unsigned packed_friend() const { return 0xFF000000u | (friend_color & 0xFFFFFFu); }
};

class GlowModule final : public Module {
public:
    GlowModule() : Module("glow", "GlowESP", Category::Visual) {
        settings = {
            {"mode", "Mode", SelectSetting{{"Outline", "Fill"}, 0, true}},



            {"radius", "Radius", NumberSetting{14, 2, 24, 1}},
            {"intensity", "Intensity", NumberSetting{40, 10, 100, 5}},
            {"targets", "Targets", MultiSelectSetting{
                {"Self", "Enemy", "Team", "Mobs"}, {false, true, false, false}}},



            {"self_color", "Self colour", ColorSetting{0xD8E4F0}},
            {"enemy_color", "Enemy colour", ColorSetting{0x78D7FF}},
            {"team_color", "Team colour", ColorSetting{0x7CFFA0}},
            {"mobs_color", "Mobs colour", ColorSetting{0xD09BFF}}
        };
    }


    bool setting_visible(std::string_view id) const override {
        if (id == "radius") return setting<SelectSetting>("mode").value() == 0;
        for (size_t i = 0; i < glow_groups; ++i)
            if (id == color_id(i)) return setting<MultiSelectSetting>("targets").selected(i);
        return true;
    }
    GlowSnapshot snapshot(unsigned accent) const {
        const auto& targets = setting<MultiSelectSetting>("targets");
        GlowSnapshot glow{};
        glow.enabled = enabled();
        glow.fade = visibility();
        glow.mode = static_cast<int>(setting<SelectSetting>("mode").value());
        glow.radius = setting<NumberSetting>("radius").value();
        glow.intensity = setting<NumberSetting>("intensity").value();
        glow.targets = 0;
        for (size_t i = 0; i < glow_groups; ++i) {
            if (i < targets.options().size() && targets.selected(i)) glow.targets |= 1u << i;
            glow.colors[i] = setting<ColorSetting>(color_id(i)).resolve(accent);
        }
        return glow;
    }
private:
    static const char* color_id(size_t group) {
        static const char* const ids[glow_groups]{"self_color", "enemy_color", "team_color",
                                                  "mobs_color"};
        return ids[group];
    }
};
}
