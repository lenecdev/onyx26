#pragma once
#include "module_manager.hpp"

namespace onyx {
struct ChestStealerSnapshot {
    bool enabled{}, autoClose{true};
    int delay{2};
};
class ChestStealerModule final : public Module {
public:
    ChestStealerModule() : Module("cheststealer", "ChestStealer", Category::Player) {
        settings = {
            {"delay", "Delay (ticks)", NumberSetting{2, 1, 20, 1}},
            {"auto_close", "Auto close on finish", BooleanSetting{true}},
        };
    }
    ChestStealerSnapshot snapshot() const {
        return {enabled(), setting<BooleanSetting>("auto_close").value,
            static_cast<int>(setting<NumberSetting>("delay").value())};
    }
};
}
