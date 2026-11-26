#pragma once
#include "module_manager.hpp"
#include <cstdint>

namespace onyx {
struct DepositSnapshot {
    bool enabled{}, close{}, scroll{};
    int containers{}, items{};
    int openMin = 1, openMax = 2, clickMin = 1, clickMax = 2, closeMin = 1, closeMax = 2;
    std::uint32_t epoch{};
    bool silent{};
};



class DepositModule final : public Module {
    std::uint32_t epoch_{};
    void on_enable() override { ++epoch_; }
    void on_disable() override { ++epoch_; }
    int mask(const char* id) const {
        const auto& select = setting<MultiSelectSetting>(id);
        int result = 0;
        for (size_t i = 0; i < select.options().size(); ++i) if (select.selected(i)) result |= 1 << i;
        return result;
    }
    int ticks(const char* id) const { return static_cast<int>(setting<NumberSetting>(id).value()); }
public:
    DepositModule() : Module("deposit", "Deposit", Category::Player) {
        settings = {
            {"containers", "Containers", MultiSelectSetting{{"Chest", "Ender chest", "Trapped chest"}, {true, true, false}}},
            {"scroll", "Require scroll", BooleanSetting{true}},

            {"silent", "Silent", BooleanSetting{false}},
            {"items", "Items", MultiSelectSetting{{"Iron", "Gold", "Diamond", "Emerald"}, {true, true, true, true}}},
            {"open_min", "Open delay min (ticks)", NumberSetting{1, 0, 20, 1}},
            {"open_max", "Open delay max (ticks)", NumberSetting{2, 0, 20, 1}},
            {"click_min", "Click delay min (ticks)", NumberSetting{1, 0, 10, 1}},
            {"click_max", "Click delay max (ticks)", NumberSetting{2, 0, 10, 1}},
            {"close", "Close when done", BooleanSetting{true}},
            {"close_min", "Close delay min (ticks)", NumberSetting{1, 0, 20, 1}},
            {"close_max", "Close delay max (ticks)", NumberSetting{2, 0, 20, 1}},
        };
    }
    bool setting_visible(std::string_view id) const override {

        if (id == "close") return !setting<BooleanSetting>("silent").value;
        if (id == "close_min" || id == "close_max")
            return setting<BooleanSetting>("close").value || setting<BooleanSetting>("silent").value;
        return true;
    }
    DepositSnapshot snapshot() const {
        DepositSnapshot out{enabled(), setting<BooleanSetting>("close").value, setting<BooleanSetting>("scroll").value, mask("containers"), mask("items"),
            ticks("open_min"), ticks("open_max"), ticks("click_min"), ticks("click_max"),
            ticks("close_min"), ticks("close_max"), epoch_};
        out.silent = setting<BooleanSetting>("silent").value;
        return out;
    }
};
}
