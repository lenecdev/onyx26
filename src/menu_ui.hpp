#pragma once
#include "modules/module_manager.hpp"
#include "ui/widgets.hpp"
#include <array>
#include <string>
#include <unordered_map>
#include <vector>

namespace onyx {
class MenuUi {
    struct ItemState {
        bool expanded{};



        bool present = true;
        ui::Motion presence;
        ui::Motion expansion, enabled, hover;
        ui::Motion slide;
        std::array<char,96> filter{};
        size_t page{};
        size_t matches{};





        float hue{}, saturation{}, brightness{};
        unsigned synced = 0xFFFFFFFFu;
    };
    std::unordered_map<std::string, ItemState> items;
    std::array<bool, categories.size()> collapsed{};
    std::array<ui::Motion, categories.size()> category_motion{};



    std::array<ui::Motion, categories.size()> category_scroll{};
    std::array<float, categories.size()> category_scroll_target{};
    ui::Motion opening, scrolling;
    ui::Painter::ShadowCache shadow_cache;
    float scroll_target{};
    bool binding_drawn{};
    struct InventoryEditor {
        ui::Motion reveal,scroll,settings_scroll;
        float scroll_target{},settings_target{};
        int selected{},tab{},page{},tab_direction{1};
        ui::Motion tab_position,tab_content{1,0};
        std::array<ui::Motion,2> tab_hover;
        ui::Motion whitelist_scroll;float whitelist_target{};
        std::array<char,96> search{};
        std::array<ui::Motion,9> hover,landing;
        ui::Motion drag_x,drag_y,drag_alpha,drag_size;
        ImVec2 drag_origin{};
        int drag_choice=-1,drag_from=-1,drop_slot=-1;
        bool dragging{};
    } inventory_editor;
    void draw_inventory(ModuleManager&,bool,bool,float,const ui::Painter&);
    float setting_height(const Setting& setting, const std::string& key) const;

    float presence(const std::string& key) const;
    float module_height(const Module& module) const;
    void draw_block_list(Setting&, MultiSelectSetting&, const std::string&, ui::Rect, const ui::Painter&);
    void draw_color(Setting&, ColorSetting&, const std::string&, ui::Rect, const ui::Painter&, float);


    void draw_picker(ItemState& state, unsigned& rgb, float left, float right, float top, const ui::Painter&);
    void draw_block_colors(Setting&, BlockColorListSetting&, const std::string&, ui::Rect, const ui::Painter&);

    static std::string entry_key(const std::string& key, const std::string& id) { return key + "#" + id; }
    void draw_setting(Module& module, Setting& setting, const std::string& key, ui::Rect rect, const ui::Painter& painter, float delta);
    void draw_module(ModuleManager& modules, Module& module, ui::Rect rect, const ui::Painter& painter, float delta);
public:
    std::array<ImTextureID,2> inventory_atlases{};
    ImTextureID inventory_blur{};
    ImDrawCallback inventory_capture{};
    void* inventory_capture_data{};
    bool inventory_visible(ModuleManager&) const;
    float opacity() const { return opening.value; }


    bool needs_backdrop(ModuleManager& modules, bool visible, bool home_opaque = false) const;



    bool needs_glass(ModuleManager& modules, bool visible, bool home_opaque = false) const;
    void draw(ModuleManager& modules, bool visible, bool interactive, float delta,
              ImTextureID backdrop = 0, ImTextureID glass = 0, bool flip_y = false,
              ImFont* heading = nullptr, ui::Sprite logo = {}, bool home_opaque = false);
};
}
