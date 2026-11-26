#include "block_esp_ui.hpp"
#include "menu_fonts.hpp"
#include "menu_ui.hpp"
#include "modules/block_finder.hpp"
#include "modules/builtin_modules.hpp"
#include "modules/config.hpp"
#include "modules/storage_esp.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
#include <string>
#include <vector>
using namespace onyx;



static void list_test() {
    BlockColorListSetting list;
    assert(list.size() == 0);
    assert(list.add("minecraft:diamond_ore"));
    assert(list.entries()[0].rgb == 0x4DE8E0);
    assert(!list.add("minecraft:diamond_ore"));
    assert(!list.add("Diamond Ore") && !list.add("minecraft:") && !list.add(":stone"));
    assert(list.add("minecraft:obsidian") && list.entries()[1].rgb != 0);
    list.set_color(1, 0x1234567);
    assert(list.entries()[1].rgb == 0x234567);
    list.remove(0);
    assert(list.size() == 1 && list.entries()[0].id == "minecraft:obsidian");
    list.remove(7);
    assert(list.size() == 1);
    for (int i = 0; list.size() < BlockColorListSetting::limit; ++i) assert(list.add("test:block_" + std::to_string(i)));
    assert(list.full() && !list.add("minecraft:stone"));



    BlockColorListSetting search;
    search.catalogue({"minecraft:diamond_block", "minecraft:deepslate_diamond_ore", "minecraft:diamond_ore",
                      "minecraft:air", "minecraft:stone", "Bad Name", "minecraft:diamond_ore"});
    assert(search.catalogue().size() == 4);
    auto found = search.search("Diamond", 6);
    assert((found == std::vector<std::string>{"minecraft:diamond_ore", "minecraft:diamond_block",
                                              "minecraft:deepslate_diamond_ore"}));
    assert(search.search("diamond ore", 6).front() == "minecraft:diamond_ore");
    assert(search.search("stone", 6) == std::vector<std::string>{"minecraft:stone"});
    assert(search.search("", 6).empty() && search.search("   ", 6).empty() && search.search("diamond", 0).empty());
    assert(search.search("diamond", 1).size() == 1);
    assert(search.search("minecraft:deep", 6) == std::vector<std::string>{"minecraft:deepslate_diamond_ore"});
    search.add("minecraft:diamond_ore");
    assert(search.search("diamond", 6).front() == "minecraft:diamond_block");

    assert(search.typed_id("Stone") == "minecraft:stone");
    assert(search.typed_id("minecraft:stone") == "minecraft:stone");
    assert(search.typed_id("not_a_block").empty() && search.typed_id("!!").empty());
    BlockColorListSetting unknown;
    assert(unknown.typed_id("modded:thing") == "modded:thing");
}

static void config_test() {
    auto modules = make_module_manager();
    auto* finder = dynamic_cast<BlockFinderModule*>(modules.find("blockesp"));
    assert(finder && finder->category == Category::Visual && finder->name == "BlockESP");
    auto& blocks = finder->setting<BlockColorListSetting>("blocks");
    assert(blocks.size() == 3 && blocks.entries()[0].id == "minecraft:diamond_ore");
    assert(finder->ids().size() == 3);

    assert(config::encode(SettingValue{blocks}) ==
           "minecraft:diamond_ore=4DE8E0,minecraft:deepslate_diamond_ore=4DE8E0,minecraft:ancient_debris=B0703C");
    blocks.assign({});
    assert(config::encode(SettingValue{blocks}) == "-");
    blocks.add("minecraft:emerald_ore", 0x00FF00);
    blocks.add("minecraft:spawner", 0xABCDEF);
    finder->setting<NumberSetting>("distance").set(96);
    auto restored = make_module_manager();
    assert(apply_config(restored, serialize_config(modules)).empty());
    auto* back = dynamic_cast<BlockFinderModule*>(restored.find("blockesp"));
    const auto& again = back->setting<BlockColorListSetting>("blocks");
    assert((again.entries() == std::vector<BlockColorListSetting::Entry>{
        {"minecraft:emerald_ore", 0x00FF00}, {"minecraft:spawner", 0xABCDEF}}));
    assert(back->setting<NumberSetting>("distance").value() == 96);

    blocks.assign({});
    assert(apply_config(restored, serialize_config(modules)).empty());
    assert(back->setting<BlockColorListSetting>("blocks").size() == 0);

    SettingValue value{BlockColorListSetting{{{"minecraft:stone", 0x111111}}}};
    for (const char* bad : {"", "minecraft:stone", "minecraft:stone=12345", "minecraft:stone=GGGGGG",
                            "Stone=FFFFFF", "minecraft:stone=FFFFFF,minecraft:stone=000000",
                            "minecraft:stone=FFFFFF,", ",minecraft:stone=FFFFFF"})
        assert(!config::decode(value, bad));
    std::string many;
    for (size_t i = 0; i <= BlockColorListSetting::limit; ++i) many += (i ? "," : "") + std::string("test:b") + std::to_string(i) + "=FFFFFF";
    assert(!config::decode(value, many));
    assert(std::get<BlockColorListSetting>(value).entries()[0].id == "minecraft:stone");
    assert(config::decode(value, "minecraft:gold_ore=ffd34d"));
    assert(std::get<BlockColorListSetting>(value).entries()[0].rgb == 0xFFD34D);
    assert(config::decode(value, "-") && std::get<BlockColorListSetting>(value).size() == 0);
}

static void draw_test() {
    auto modules = make_module_manager();
    auto* finder = dynamic_cast<BlockFinderModule*>(modules.find("blockesp"));
    auto* storage = dynamic_cast<StorageEspModule*>(modules.find("storageesp"));
    auto config = finder->snapshot(0xFFFFFF);
    assert(!config.active());
    assert(config.found.size() == 3 && config.found[2] == 0xB0703C && config.kinds == 0);
    assert(config.wants(ONYX_BLOCK_FOUND) && !config.wants(ONYX_BLOCK_CHEST) && config.limited());
    assert(!storage->snapshot(0).wants(ONYX_BLOCK_FOUND));

    OnyxBlockBox ore{};
    ore.kind = ONYX_BLOCK_FOUND;
    unsigned rgb = 0;
    ore.extra = 2;
    assert(block_esp_color(ore, -1, config, rgb) && rgb == 0xB0703C);
    ore.extra = 3;
    assert(!block_esp_color(ore, -1, config, rgb));
    ore.extra = -1;
    assert(!block_esp_color(ore, -1, config, rgb));

    finder->setting<BlockColorListSetting>("blocks").assign({});
    assert(!finder->snapshot(0).draws());


    OnyxBlockBox boxes[3]{};
    for (int i = 0; i < 3; ++i) {
        boxes[i] = {-0.6f + 0.4f * i, -0.1f, 0, 0.2f, 0.2f, 0.2f, 4, ONYX_BLOCK_FOUND, i + 1, i % 2};
    }
    boxes[2].kind = ONYX_BLOCK_CHEST;
    boxes[2].extra = -1;
    OnyxBlockWorld world{};
    world.struct_size = sizeof(world);
    world.valid = 1;
    for (int i : {0, 5, 10, 15}) world.view_projection[i] = 1;
    world.own_bed_color = -1;
    world.boxes = boxes;
    world.count = 3;
    const auto drawn = [&](const BlockEspSnapshot& snapshot) {
        EntityFades<BlockTrail> fades;
        int vertices = 0;
        for (int frame = 0; frame < 20; ++frame) {
            ImGui::NewFrame();
            auto* draw = ImGui::GetBackgroundDrawList();
            draw_block_boxes(draw, &world, snapshot, ImGui::GetIO().DisplaySize, fades, 1.f / 60);
            vertices = draw->VtxBuffer.Size;
            for (const auto& v : draw->VtxBuffer) assert(std::isfinite(v.pos.x) && std::isfinite(v.pos.y));
            ImGui::Render();
        }
        return vertices;
    };
    config.fade = 1;
    config.mode = 1;
    config.distance = 0;
    const int two = drawn(config);
    config.found.resize(1);
    const int one = drawn(config);
    assert(one > 0 && two > one);
    config.found.clear();
    assert(drawn(config) == 0);
    auto chests = storage->snapshot(0);
    chests.fade = 1;
    chests.kinds = 1u << ONYX_BLOCK_CHEST;
    assert(drawn(chests) > 0);
    world.count = 2;
    assert(drawn(chests) == 0);
}




static void menu_test(MenuFonts& fonts) {
    auto& io = ImGui::GetIO();

    io.DisplaySize = {1280, 2000};
    auto modules = make_module_manager();
    auto* finder = dynamic_cast<BlockFinderModule*>(modules.find("blockesp"));
    finder->block_catalogue({"minecraft:diamond_ore", "minecraft:deepslate_diamond_ore", "minecraft:diamond_block",
                             "minecraft:emerald_ore", "minecraft:gold_ore", "minecraft:stone"});
    auto& blocks = finder->setting<BlockColorListSetting>("blocks");
    blocks.assign({});
    MenuUi menu;
    const auto frame = [&] {
        ImGui::NewFrame();
        ImGui::PushFont(fonts.fonts[0]);
        menu.draw(modules, true, true, io.DeltaTime);
        ImGui::PopFont();
        ImGui::Render();
        for (auto* list : ImGui::GetDrawData()->CmdLists)
            for (const auto& v : list->VtxBuffer) assert(std::isfinite(v.pos.x) && std::isfinite(v.pos.y));
    };
    const auto settle = [&] { for (int i = 0; i < 60; ++i) frame(); };
    const auto press = [&](float x, float y, int button = 0) {
        io.AddMousePosEvent(x, y);
        frame();
        io.AddMouseButtonEvent(button, true);
        frame();
        io.AddMouseButtonEvent(button, false);
        frame();
    };

    const float margin = std::min(ui::layout::outer_margin, io.DisplaySize.x * 0.05f);
    const float width = std::min(ui::layout::panel_width, io.DisplaySize.x - 2 * margin);
    const int columns = std::clamp(static_cast<int>((io.DisplaySize.x - 2 * margin + ui::layout::panel_gap) /
                                                    (width + ui::layout::panel_gap)), 1, 5);
    assert(columns == 5);
    const float left = (io.DisplaySize.x - columns * width - (columns - 1) * ui::layout::panel_gap) * 0.5f;
    const float x0 = left + 2 * (width + ui::layout::panel_gap) + ui::layout::body_padding;
    const float x1 = x0 + width - 2 * ui::layout::body_padding;
    int index = 0;
    for (const auto& module : modules.all()) {
        if (module.get() == finder) break;
        if (module->category == Category::Visual) ++index;
    }
    const float row = ui::layout::workspace_top + ui::layout::header_height + ui::layout::body_padding +
                      index * (ui::layout::module_height + ui::layout::module_gap);
    assert(row + 400 < io.DisplaySize.y);
    settle();
    press((x0 + x1) * 0.5f, row + 16, 1);
    settle();

    const float list = row + ui::layout::module_height + ui::layout::settings_padding + ui::layout::boolean_height;
    press((x0 + x1) * 0.5f, list + 30);
    settle();
    const float search = list + ui::layout::choice_height;
    const float cx = (x0 + ui::layout::row_padding + x1 - ui::layout::row_padding) * 0.5f;
    press(cx, search + 10);
    io.AddInputCharactersUTF8("diamond");
    frame();
    frame();
    settle();

    const float results = search + ui::layout::block_search_height;
    press(cx, results + ui::layout::option_height * 1.5f);
    settle();
    assert(blocks.size() == 1 && blocks.entries()[0].id == "minecraft:diamond_block");

    press(cx, search + 10);
    io.AddKeyEvent(ImGuiKey_Enter, true);
    frame();
    io.AddKeyEvent(ImGuiKey_Enter, false);
    frame();
    settle();
    assert(blocks.size() == 2 && blocks.entries()[1].id == "minecraft:diamond_ore");

    io.AddInputCharactersUTF8("stone");
    frame();
    io.AddKeyEvent(ImGuiKey_Enter, true);
    frame();
    io.AddKeyEvent(ImGuiKey_Enter, false);
    frame();
    settle();
    assert(blocks.size() == 3 && blocks.entries()[2].id == "minecraft:stone");

    const float entries = results + 4;
    const float entry_middle = ui::layout::block_entry_height * 0.5f;

    press(cx - 20, entries + entry_middle);
    settle();
    const float presets = entries + ui::layout::block_entry_height + ui::layout::color_gap +
                          ui::layout::color_field_height + ui::layout::color_gap + ui::layout::color_bar_height +
                          ui::layout::color_gap + ui::layout::color_preset * 0.5f;
    const float inner = x1 - x0 - 2 * ui::layout::row_padding;
    const float pitch = inner / 8;
    press(x0 + ui::layout::row_padding + pitch * 1.5f, presets);
    settle();
    assert(blocks.entries()[0].rgb == 0xFF5C5C);
    assert(blocks.entries()[1].rgb == 0x4DE8E0);

    press(cx - 20, entries + entry_middle);
    settle();
    press(x1 - ui::layout::row_padding - 11, entries + ui::layout::block_entry_height + entry_middle);
    settle();
    assert(blocks.size() == 2 && blocks.entries()[0].id == "minecraft:diamond_block" &&
           blocks.entries()[1].id == "minecraft:stone");

    auto restored = make_module_manager();
    assert(apply_config(restored, serialize_config(modules)).empty());
    assert(restored.find("blockesp")->setting<BlockColorListSetting>("blocks").entries() == blocks.entries());
}

int main() {
    ImGui::CreateContext();
    auto& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = {1280, 800};
    io.DeltaTime = 1.f / 60;
    MenuFonts fonts;
    fonts.init(io);
    unsigned char* pixels;
    int w, h;
    io.Fonts->GetTexDataAsRGBA32(&pixels, &w, &h);
    io.Fonts->SetTexID(1);
    list_test();
    config_test();
    draw_test();
    menu_test(fonts);
    ImGui::DestroyContext();
    std::cout << "BlockESP tests passed\n";
}
