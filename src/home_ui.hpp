#pragma once
#include "home_timing.hpp"
#include "accounts_ui.hpp"
#include "modules/module_manager.hpp"
#include "ui/mark_layout.hpp"
#include "ui/widgets.hpp"
#include <array>

namespace onyx {


enum HomeAction {
    home_action_none = 0,
    home_action_singleplayer,
    home_action_multiplayer,
    home_action_options,
    home_action_quit,
    home_action_back,
};




class HomeUi {
public:

    struct Layout {
        std::array<ui::Rect, home_buttons> rows{};
        bool room = false;
    };
    static Layout layout_for(ImVec2 display, const ui::MarkLayout& mark, ImFont* mark_font,
                             float ui_scale);










    int draw(ModuleManager& modules, const HomeFrame& frame, const ui::MarkLayout& mark,
             ImFont* mark_font, bool interactive, float ui_scale, float delta, ImDrawList* list,
             const ui::Sprite* icons = nullptr, bool background_drawn = false,
             ui::Glass account_glass = {}, float account_scale = 1);

    static ui::MarkLayout slot(ImVec2 display, float ui_scale = 1) {
        return ui::home_mark_layout(display, ui_scale);
    }

    static bool opaque(const HomeFrame& frame) { return frame.wipe >= 1; }
    bool accounts_visible() const { return accounts.visible(); }


    float accounts_cover() const { return accounts.cover(); }
    void reserve_account_icons(ImFontAtlas& atlas) { accounts.reserve_icons(atlas); }
    bool fill_account_icons(ImFontAtlas& atlas) { return accounts.fill_icons(atlas); }
    void leave() { if (accounts.visible()) accounts.reset(); returning = false; }


    void open_proxy() { accounts.open_proxy(); returning = true; }
private:
    AccountsUi accounts;
    std::array<ui::Motion, home_buttons> hover{};
    bool returning{};
};
}
