#pragma once
#include "module_manager.hpp"
#include <algorithm>
#include <array>
#include <string>
#include <string_view>

namespace onyx {




class HudInfoModule final : public Module {
public:
    static constexpr std::array<const char*, 4> fields{"fps", "ping", "name", "server"};
    HudInfoModule() : Module("hud", "HUD", Category::Visual) {
        settings = {
            {"info", "Info", BooleanSetting{true}},
            {"player", "Player", BooleanSetting{true}},
            {"fields", "Info shows", MultiSelectSetting{{"FPS", "Ping", "Username", "Server"}, {true, true, true, true}}},
            {"order_fps", "FPS slot", NumberSetting{0, 0, 3, 1}},
            {"order_ping", "Ping slot", NumberSetting{1, 0, 3, 1}},
            {"order_name", "Username slot", NumberSetting{2, 0, 3, 1}},
            {"order_server", "Server slot", NumberSetting{3, 0, 3, 1}},
            {"info_x", "Info X", NumberSetting{0, 0, 100, 0.001}},
            {"info_y", "Info Y", NumberSetting{95, 0, 100, 0.001}},
            {"player_x", "Player X", NumberSetting{100, 0, 100, 0.001}},
            {"player_y", "Player Y", NumberSetting{95, 0, 100, 0.001}},
            {"hide_idle", "Hide player when idle", BooleanSetting{true}}
        };
    }
    bool setting_visible(std::string_view id) const override {
        if (id.starts_with("order_") || id.ends_with("_x") || id.ends_with("_y")) return false;
        if (id == "fields") return setting<BooleanSetting>("info").value;
        if (id == "hide_idle") return setting<BooleanSetting>("player").value;
        return true;
    }
    bool announces() const override { return false; }


    std::array<int, 4> order() const {
        std::array<int, 4> items{0, 1, 2, 3};
        std::stable_sort(items.begin(), items.end(), [&](int a, int b) { return rank(a) < rank(b); });
        return items;
    }
    void set_order(const std::array<int, 4>& items) {
        for (int slot = 0; slot < 4; ++slot)
            setting<NumberSetting>(std::string("order_") + fields[items[slot]]).set(slot);
    }
private:
    double rank(int item) const { return setting<NumberSetting>(std::string("order_") + fields[item]).value(); }
};
}
