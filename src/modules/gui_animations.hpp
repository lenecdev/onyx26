#pragma once
#include "module_manager.hpp"
#include <array>

namespace onyx {



struct GuiAnimationsSnapshot {
    bool open{};
    int duration = 300;
    float from = 0.92f;
    bool fade = true;
    bool glide{};
    bool pop{};
    float dim = 1;
    bool chat{};
    float lift = 14;
    int chat_duration = 300;
    bool status{};
    bool animate = true;
    bool trail = true;
};

class GuiAnimationsModule final : public Module {
    static constexpr std::array<const char*, 4> layout_ids{"scoreboard_x", "scoreboard_y", "bossbar_x", "bossbar_y"};

public:
    GuiAnimationsModule() : Module("guianimations", "GUI animations", Category::Visual) {
        settings = {
            {"open", "Open animation", BooleanSetting{true}},
            {"duration", "Duration", NumberSetting{300, 80, 600, 10}},

            {"from", "Scale from", NumberSetting{0.92, 0.5, 1.0, 0.01}},

            {"fade", "Fade", BooleanSetting{true}},

            {"glide", "Slot glide", BooleanSetting{true}},

            {"pop", "Item pop", BooleanSetting{true}},

            {"dim", "Background dim", NumberSetting{100, 0, 100, 1}},

            {"chat", "Chat lift", BooleanSetting{true}},
            {"lift", "Hotbar lift", NumberSetting{14, 0, 32, 1}},
            {"chat_duration", "Chat duration", NumberSetting{300, 80, 600, 10}},

            {"status", "Status bars", BooleanSetting{true}},

            {"animate", "Animate", BooleanSetting{true}},

            {"trail", "Damage trail", BooleanSetting{true}},



            {"scoreboard_x", "Scoreboard X", NumberSetting{0, -100, 100, 0.001}},
            {"scoreboard_y", "Scoreboard Y", NumberSetting{0, -100, 100, 0.001}},
            {"bossbar_x", "Boss bar X", NumberSetting{0, -100, 100, 0.001}},
            {"bossbar_y", "Boss bar Y", NumberSetting{0, -100, 100, 0.001}}
        };
    }

    std::array<float, 4> layout() const {
        std::array<float, 4> out{};
        for (size_t i = 0; i < out.size(); ++i)
            out[i] = static_cast<float>(setting<NumberSetting>(layout_ids[i]).value());
        return out;
    }
    void set_layout(const std::array<float, 4>& offsets) {
        for (size_t i = 0; i < offsets.size(); ++i) setting<NumberSetting>(layout_ids[i]).set(offsets[i]);
    }
    bool setting_visible(std::string_view id) const override {
        for (const char* layout_id : layout_ids) if (id == layout_id) return false;
        if (id == "duration" || id == "from" || id == "fade") return setting<BooleanSetting>("open").value;
        if (id == "lift" || id == "chat_duration") return setting<BooleanSetting>("chat").value;
        if (id == "animate" || id == "trail") return setting<BooleanSetting>("status").value;
        return true;
    }
    GuiAnimationsSnapshot snapshot() const {
        GuiAnimationsSnapshot out;
        const bool on = enabled();
        out.open = on && setting<BooleanSetting>("open").value;
        out.duration = static_cast<int>(setting<NumberSetting>("duration").value());
        out.from = static_cast<float>(setting<NumberSetting>("from").value());
        out.fade = setting<BooleanSetting>("fade").value;
        out.glide = on && setting<BooleanSetting>("glide").value;
        out.pop = on && setting<BooleanSetting>("pop").value;
        out.dim = on ? static_cast<float>(setting<NumberSetting>("dim").value() / 100.0) : 1.0f;
        out.chat = on && setting<BooleanSetting>("chat").value;
        out.lift = static_cast<float>(setting<NumberSetting>("lift").value());
        out.chat_duration = static_cast<int>(setting<NumberSetting>("chat_duration").value());
        out.status = on && setting<BooleanSetting>("status").value;
        out.animate = setting<BooleanSetting>("animate").value;
        out.trail = setting<BooleanSetting>("trail").value;
        return out;
    }
};
}
