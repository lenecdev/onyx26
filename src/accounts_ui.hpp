#pragma once
#include "accounts.hpp"
#include "ui/widgets.hpp"
#include "ui/preferences.hpp"
#include "ui/account_login_icon.hpp"
#include <array>
namespace onyx {
class AccountsUi {
public:
    bool opened{};

    void draw(bool interactive, float scale, float delta, const ui::Preferences& preferences,
              ui::Glass glass = {});
    bool visible() const { return opened || enter.value > 0.001f; }


    float cover() const { return std::clamp(enter.value, 0.0f, 1.0f); }
    void close();
    void reset();


    void open_proxy();
    void reserve_icons(ImFontAtlas& atlas) { login_icon.reserve(atlas); }
    bool fill_icons(ImFontAtlas& atlas) { return login_icon.fill(atlas); }
private:
    ui::AccountLoginIcon login_icon;
    accounts::View shown_view;
    enum class Page { list, add, detail, proxy, store };
    Page page = Page::list, shown_page = Page::list;
    int shown_selected = -1;
    ui::Motion page_fade{1,0};
    int tab{}, store_tab{}, selected = -1;
    bool premium{}, proxy_enabled{}, awaiting_add{}, store_buying{};
    bool proxy_only{}, proxy_fields_pending{};
    std::size_t before_add{};
    int protocol{};
    std::array<char, 16385> value{};
    std::array<char, 512> address{}, username{}, password{};
    ImVec2 offset{};
    ui::Motion enter;
    ui::Painter::ShadowCache shadow;
    void clear_input();
};
}
