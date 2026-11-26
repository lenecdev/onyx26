#pragma once
#include "module_manager.hpp"
#include <array>
#include <cstdint>

namespace onyx {


class KillAuraModule final : public Module {
    std::uint32_t epoch_{};
    void on_enable() override { ++epoch_; }
    void on_disable() override { ++epoch_; }
public:
    static constexpr size_t snapshot_size = 31;


    static constexpr size_t gameplay_settings = snapshot_size - 4;
    KillAuraModule() : Module("killaura", "KillAura", Category::Combat) {
        settings = {
            {"combat_mode", "Combat mode", SelectSetting{{"1.9", "1.8"}}},
            {"block_mode", "Block mode", SelectSetting{{"Off", "Manual", "Watchdog"}, 1}},
            {"distance", "Distance", NumberSetting{3, 3, 6, 0.05}},
            {"targets", "Targets", MultiSelectSetting{{"Players", "Teammates", "Naked", "Naked invisible", "Invisible", "Mobs", "Animals"}, {true, false, true, true, true, false, false}}},
            {"through_walls", "Through walls", BooleanSetting{false}},
            {"criticals", "Criticals", SelectSetting{{"Off", "Smart", "Always"}, 1}},
            {"stop_sprinting", "Stop sprinting", BooleanSetting{true}},
            {"hit_check", "Hit check", SelectSetting{{"Off", "Angle", "Raycast"}, 2}},
            {"hit_angle", "Hit angle", NumberSetting{8, 1, 45, 1}},
            {"switch_delay", "Switch delay", NumberSetting{0, 0, 20, 1}},
            {"cps_min", "CPS min", NumberSetting{8, 1, 20, 1}},
            {"cps_max", "CPS max", NumberSetting{12, 1, 20, 1}},
            {"rotation", "Rotation", SelectSetting{{"Instant", "Linear", "Smooth", "Accelerate"}, 2}},
            {"yaw_speed", "Yaw speed", NumberSetting{45, 1, 180, 1}},
            {"pitch_speed", "Pitch speed", NumberSetting{30, 1, 180, 1}},
            {"smoothing", "Smoothing", NumberSetting{70, 0, 95, 5}},
            {"acceleration", "Acceleration", NumberSetting{15, 1, 90, 1}},
            {"start_speed", "Start speed", NumberSetting{25, 5, 100, 5}},
            {"speed_variance", "Speed variance", BooleanSetting{true}},
            {"yaw_speed_max", "Yaw speed max", NumberSetting{75, 1, 180, 1}},
            {"pitch_speed_max", "Pitch speed max", NumberSetting{50, 1, 180, 1}},
            {"yaw_jitter", "Yaw jitter", NumberSetting{0, 0, 5, 0.1}},
            {"pitch_jitter", "Pitch jitter", NumberSetting{0, 0, 5, 0.1}},
            {"aim_spread", "Aim spread", NumberSetting{25, 0, 100, 5}},
            {"aim_reroll", "Aim re-roll", NumberSetting{0, 0, 60, 5}},
            {"sensitivity_fix", "Sensitivity fix", BooleanSetting{true}},
            {"move_fix", "Move fix", SelectSetting{{"Off", "Strict", "Silent"}, 2}},



            {"unblock_grace", "Unblock grace", NumberSetting{150, 0, 1000, 10}}
        };
    }
    bool setting_visible(std::string_view key) const override {
        const auto rotation = setting<SelectSetting>("rotation").value();
        if (key == "hit_angle") return setting<SelectSetting>("hit_check").value() == 1;
        if (key == "yaw_speed" || key == "pitch_speed" || key == "speed_variance") return rotation != 0;
        if (key == "smoothing") return rotation == 2;
        if (key == "acceleration" || key == "start_speed") return rotation == 3;
        if (key == "yaw_speed_max" || key == "pitch_speed_max") return rotation != 0 && setting<BooleanSetting>("speed_variance").value;
        if (key == "aim_reroll") return setting<NumberSetting>("aim_spread").value() > 0;
        if (key == "unblock_grace") return setting<SelectSetting>("block_mode").value() != 0;
        return true;
    }
    std::array<double, snapshot_size> snapshot() const {
        if (settings.size() != gameplay_settings + 1 || settings[gameplay_settings].id != "unblock_grace")
            throw std::logic_error("KillAura snapshot schema mismatch");
        std::array<double, snapshot_size> out{};
        out[0] = enabled() ? 1 : 0;
        out[1] = epoch_;
        out[2] = 1;
        out[3] = gameplay_settings;
        for (size_t i = 0; i < gameplay_settings; ++i) {
            out[i + 4] = std::visit([](const auto& value) -> double {
                using T = std::decay_t<decltype(value)>;
                if constexpr (std::is_same_v<T, BooleanSetting>) return value.value ? 1 : 0;
                else if constexpr (std::is_same_v<T, MultiSelectSetting>) {
                    unsigned mask = 0;
                    for (size_t bit = 0; bit < value.options().size(); ++bit)
                        if (value.selected(bit)) mask |= 1u << bit;
                    return mask;
                } else if constexpr (std::is_same_v<T, ColorSetting>) return value.rgb();
                else if constexpr (std::is_same_v<T, ButtonSetting> || std::is_same_v<T, PreviewSetting>
                                   || std::is_same_v<T, BlockColorListSetting>) return 0;
                else return static_cast<double>(value.value());
            }, settings[i].value);
        }
        return out;
    }
};
}
