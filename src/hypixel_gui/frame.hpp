#pragma once



#include "hypixel_gui/model.hpp"
#include <array>
#include <string>
#include <vector>

namespace onyx::hypixel_gui {


struct Event {
    int type = 0, code = 0;
    bool down = false;
    int mods = 0;
};
struct Input {
    float mouse_x = 0, mouse_y = 0;
    bool focused = false;
    float wheel = 0;
    bool shift = false;
    std::vector<Event> events;


    int purchases = 0, refusals = 0;

    std::array<int, 4> resource_items{-1, -1, -1, -1};

    std::array<int, 8> category_items{-1, -1, -1, -1, -1, -1, -1, -1};

    bool hotkeys_only = false;
};

struct Click {
    int container = -1, slot = -1, button = 0, mode = 0;
};
struct Icon {
    int slot = -1;
    float x = 0, y = 0, size = 0;
};
}

struct OnyxContainerFrame {
    const onyx::hypixel_gui::View* view{};
    onyx::hypixel_gui::Input input;
    std::vector<onyx::hypixel_gui::Click> clicks;
    std::vector<onyx::hypixel_gui::Icon> icons;
    bool hold_escape{};
    std::vector<std::string> journal;
};
