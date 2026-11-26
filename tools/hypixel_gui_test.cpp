

#include "hypixel_gui/buyer.hpp"
#include "hypixel_gui/catalog.hpp"
#include "hypixel_gui/favourites.hpp"
#include "hypixel_gui/model.hpp"
#include <filesystem>
#include <cassert>
#include <cstdio>
#include <initializer_list>
#include <string>

using namespace onyx::hypixel_gui;

namespace {

const std::string S = "\xC2\xA7";
std::string c(char code) { return S + code; }

RawSlot item(std::string path, std::string name, std::initializer_list<std::string> lore = {}, int count = 1) {
    RawSlot slot;
    slot.count = count;
    slot.path = std::move(path);
    slot.name = parse_line(name, 0xFFFFFF);
    for (const auto& line : lore) slot.lore.push_back(parse_line(line, 0xAA00AA));
    return slot;
}

RawMenu menu(int rows, std::string title) {
    RawMenu out;
    out.rows = rows;
    out.container_id = 7;
    out.title = parse_line(title, 0x404040);
    out.slots.resize(static_cast<size_t>(rows * 9 + 36));
    return out;
}
void put(RawMenu& m, int row, int col, RawSlot slot) { m.slots[static_cast<size_t>(row * 9 + col)] = std::move(slot); }

void shop_tabs(RawMenu& m, int active) {
    const char* paths[]{"nether_star", "terracotta", "golden_sword", "chainmail_boots", "stone_pickaxe", "bow",
                        "brewing_stand", "tnt", "redstone_torch"};
    const char* names[]{"Quick Buy", "Blocks", "Melee", "Armor", "Tools", "Ranged", "Potions", "Utility",
                        "Rotating Items"};
    for (int col = 0; col < 9; ++col) {
        put(m, 0, col, item(paths[col], c('a') + names[col], {c('e') + "Click to view!"}));
        put(m, 1, col, item(col == active ? "lime_stained_glass_pane" : "gray_stained_glass_pane",
                            c('8') + "\xE2\x87\xA7 Categories", {c('8') + "\xE2\x87\xA9 Items"}));
    }
}
RawSlot ware(std::string path, std::string name, int cost, std::string unit, bool affordable, bool quick,
             int count = 1) {
    return item(std::move(path), (affordable ? c('a') : c('c')) + name,
                {c('7') + "Cost: " + c('f') + std::to_string(cost) + " " + unit, "",
                 c('7') + "Some description.", "",
                 c('b') + (quick ? "Shift Click to remove from Quick Buy!" : "Shift Click to add to Quick Buy"),
                 affordable ? c('e') + "Click to purchase!" : c('c') + "You don't have enough " + unit + "!"},
                count);
}

const Card& card_at(const View& view, int slot) {
    for (const auto& card : view.cards) if (card.slot == slot) return card;
    std::fprintf(stderr, "no card at slot %d\n", slot);
    assert(false);
    return view.cards.front();
}

void quick_buy() {
    auto m = menu(6, c('8') + "Quick Buy\xEE\x80\x81\xEE\x80\x82");
    shop_tabs(m, 0);
    put(m, 2, 1, ware("white_wool", "Wool", 4, "Iron", false, true, 16));
    put(m, 2, 2, ware("stone_sword", "Stone Sword", 10, "Iron", false, true));
    put(m, 2, 3, ware("chainmail_boots", "Permanent Chainmail Armor", 24, "Iron", false, true));
    put(m, 2, 4, ware("wooden_pickaxe", "Wooden Pickaxe", 10, "Iron", false, true));
    put(m, 2, 5, ware("bow", "Bow", 12, "Gold", false, true));
    put(m, 2, 6, ware("potion", "Speed II Potion (45 seconds)", 1, "Emerald", false, true));
    put(m, 2, 7, ware("tnt", "TNT", 4, "Gold", false, true));
    put(m, 3, 1, ware("oak_planks", "Wood", 4, "Gold", false, true, 16));
    put(m, 3, 2, ware("iron_sword", "Iron Sword", 7, "Gold", false, true));
    put(m, 3, 3, ware("iron_boots", "Permanent Iron Armor", 12, "Gold", false, true));
    put(m, 3, 4, ware("shears", "Permanent Shears", 20, "Iron", false, true));
    put(m, 3, 5, ware("arrow", "Arrow", 2, "Gold", false, true, 6));
    put(m, 3, 6, ware("potion", "Invisibility Potion (30 seconds)", 2, "Emerald", false, true));
    put(m, 3, 7, ware("water_bucket", "Water Bucket", 3, "Gold", false, true));
    for (int col = 1; col <= 7; ++col)
        put(m, 4, col, item("red_stained_glass_pane", c('c') + "Empty slot!",
                            {c('7') + "This is a Quick Buy Slot! " + c('b') + "Sneak Click" + c('7')
                             + " any item in the shop to add it here."}));
    put(m, 5, 0, item("compass", c('a') + "Tracker Shop", {c('e') + "Click to view!"}));
    put(m, 5, 8, item("blaze_powder", c('a') + "Settings", {c('e') + "Click to open!"}));
    m.slots[static_cast<size_t>(6 * 9 + 27)] = item("iron_ingot", "Iron", {}, 3);

    const View view = classify(m);
    assert(view.title == "Quick Buy");
    assert(view.shop);
    assert(view.tabs.size() == 9);
    assert(view.active_tab == 0);
    const Card& wool = card_at(view, 19);
    assert(wool.title == "Wool");
    assert(wool.price.amount == 4 && wool.price.currency == Currency::Iron);
    assert(wool.afford == Afford::No);
    assert(wool.quick_buy);
    assert(wool.count == 16);
    assert(wool.subtitle == "Some description.");
    assert(card_at(view, 24).price.currency == Currency::Emerald);
    int placeholders = 0;
    for (const auto& card : view.cards) if (card.kind == Kind::Placeholder) ++placeholders;
    assert(placeholders == 7);
    assert(view.actions.size() == 2);
    assert(view.resources[0] == 3 && view.priced_in_resources);

    for (const auto& card : view.cards) assert(card.row != 1);
    assert(view.body_first_row == 2);
    assert(wool.path == "white_wool");
    std::puts("quick buy ok");
}

void utility() {
    auto m = menu(6, c('8') + "Utility");
    shop_tabs(m, 7);
    put(m, 2, 1, ware("golden_apple", "Golden Apple", 3, "Gold", true, false));
    put(m, 2, 2, ware("snowball", "Bedbug", 24, "Iron", true, false));
    put(m, 2, 3, ware("iron_golem_spawn_egg", "Dream Defender", 120, "Iron", false, false));
    put(m, 2, 4, ware("fire_charge", "Fireball", 40, "Iron", false, false));
    put(m, 3, 1, ware("egg", "Bridge Egg", 1, "Emerald", false, false));
    put(m, 3, 4, ware("chest", "Compact Pop-up Tower", 24, "Iron", false, false));

    put(m, 3, 5, ware("sponge", "Sponge", 3, "Gold", false, false, 4));
    m.slots[static_cast<size_t>(6 * 9 + 28)] = item("gold_ingot", "Gold", {}, 5);
    const View view = classify(m);
    assert(view.shop);
    assert(view.active_tab == 7 && view.category() == "Utility");
    assert(view.cards[static_cast<size_t>(view.tabs[7])].title == "Utility");
    assert(card_at(view, 19).afford == Afford::Yes);
    assert(card_at(view, 32).afford == Afford::Yes && !card_at(view, 32).judged);
    assert(card_at(view, 22).afford == Afford::No);
    assert(card_at(view, 19).quick_buy);
    std::puts("utility ok");
}

void upgrades() {


    auto m = menu(6, "Upgrades & Traps");
    const char* names[]{"Sharpened Swords", "Reinforced Armor I", "Maniac Miner I", "Iron Forge I", "Heal Pool",
                        "Dragon Buff"};
    const char* paths[]{"iron_sword", "iron_chestplate", "golden_pickaxe", "furnace", "beacon", "end_crystal"};
    for (int i = 0; i < 6; ++i)
        put(m, 1, 1 + i, item(paths[i], c('c') + names[i],
                              {c('7') + "Cost: " + c('b') + "4 Diamonds", "", c('c') + "You don't have enough Diamonds!"}));
    put(m, 2, 1, item("tripwire_hook", c('a') + "Buy a trap", {c('7') + "Cost: " + c('b') + "1 Diamond", "",
                                                                 c('e') + "Click to browse!"}));
    for (int col = 0; col < 9; ++col)
        put(m, 3, col, item("gray_stained_glass_pane", c('8') + "\xE2\xAC\x86 Purchasable",
                            {c('8') + "\xE2\xAC\x87 Traps Queue"}));
    for (int i = 0; i < 3; ++i)
        put(m, 4, 3 + i, item("light_gray_stained_glass_pane", c('c') + "Trap #" + std::to_string(i + 1) + ": No Trap!",
                              {c('7') + "The first enemy to walk into your base will trigger this trap!"}));
    const View view = classify(m);
    assert(view.tabs.empty());
    assert(!view.shop);
    assert(card_at(view, 10).price.currency == Currency::Diamond);
    for (const auto& card : view.cards) assert(card.row != 3);
    std::puts("upgrades ok");
}

void game_menu() {
    auto m = menu(6, "Game Menu");
    const char* games[]{"Bed Wars", "SkyWars", "Duels", "Murder Mystery", "Build Battle", "The Pit", "Arcade"};
    for (int i = 0; i < 7; ++i)
        put(m, 1, 1 + i, item("red_bed", c('a') + games[i],
                              {c('8') + "Team Survival", "", c('7') + "Protect your bed along with your",
                               c('7') + "teammates.", "", c('a') + "\xE2\x96\xB8 Click to Connect",
                               c('7') + "3,501 currently playing!"}));
    for (int i = 0; i < 7; ++i)
        put(m, 3, 1 + i, item("tnt", c('a') + "Mode " + std::to_string(i),
                              {c('8') + "Classic", "", c('a') + "\xE2\x96\xB8 Click to Connect",
                               c('7') + "12 currently playing!"}));
    put(m, 0, 4, item("bookshelf", c('a') + "Main Lobby", {c('e') + "Click to teleport!"}));
    put(m, 5, 4, item("chest", c('a') + "Collectibles", {c('e') + "Click to browse!"}));
    put(m, 5, 5, item("map", c('a') + "Map Selector", {c('e') + "Click to browse!"}));
    const View view = classify(m);
    assert(!view.shop);
    const Card& bedwars = card_at(view, 10);
    assert(bedwars.launcher);
    assert(bedwars.badge == "3,501 playing");
    assert(bedwars.subtitle == "Team Survival");
    assert(bedwars.action == "Click to Connect");
    assert(view.actions.size() == 2);
    assert(view.tabs.empty());
    std::puts("game menu ok");
}

void play_bedwars() {
    auto m = menu(4, "Play Bed Wars");
    put(m, 1, 3, item("red_bed", c('a') + "Bed Wars (Solo)",
                      {c('7') + "Play a game of Bed Wars Solo.", "", c('7') + "Fight against 7 other players!",
                       c('7') + "Destroy enemy beds to stop them", "", c('e') + "Click to play!"}));
    put(m, 1, 4, item("red_bed", c('a') + "Bed Wars (Doubles)", {c('e') + "Click to play!"}, 2));
    put(m, 1, 5, item("red_bed", c('a') + "Bed Wars (3v3v3v3)", {c('e') + "Click to play!"}, 3));
    put(m, 3, 0, item("purple_shulker_box", c('a') + "Map Selector", {c('e') + "Click to browse!"}));
    put(m, 3, 1, item("campfire", c('c') + "Close"));
    const View view = classify(m);
    assert(!view.shop);
    assert(card_at(view, 12).badge.empty());
    assert(card_at(view, 12).subtitle == "Play a game of Bed Wars Solo.");
    assert(view.actions.size() == 2 || card_at(view, 28).kind == Kind::Action);
    std::puts("play bed wars ok");
}

void favourites() {
    const auto file = std::filesystem::temp_directory_path() / "onyx-hypixel-favourites-test.txt";
    std::filesystem::remove(file);
    {
        Favourites store;
        store.load(file);
        assert(store.entries().empty());
        assert(store.toggle({"white_wool", "Wool", "Quick Buy", "Blocks", 42, 4, "Iron"}));
        assert(store.toggle({"tnt", "TNT", "Quick Buy", "", 7, 4, "Gold"}));
        Card tnt;
        tnt.path = "tnt";
        tnt.title = "TNT";
        tnt.item = 7;
        tnt.price.amount = 8;
        tnt.price.unit = "Gold";
        tnt.price.currency = Currency::Gold;
        store.learn(tnt, "Quick Buy", "Utility");
    }
    Favourites reloaded;
    reloaded.load(file);
    assert(reloaded.entries().size() == 2);
    const Favourite* tnt = reloaded.find(item_key("tnt", "TNT"));
    assert(tnt && tnt->category == "Utility" && tnt->amount == 8);
    assert(!reloaded.toggle(*tnt));
    Favourites again;
    again.load(file);
    assert(again.entries().size() == 1 && again.entries()[0].title == "Wool");

    Favourites tools;
    tools.load(file);
    tools.toggle({"wooden_pickaxe", "Wooden Pickaxe", "Quick Buy", "Tools", 1, 10, "Iron", 21});
    tools.toggle({"stone_sword", "Stone Sword", "Quick Buy", "Melee", 2, 10, "Iron", 20});
    std::vector<Card> window(3);
    window[0].path = "iron_pickaxe"; window[0].title = "Iron Pickaxe"; window[0].slot = 21;
    window[1].path = "shears"; window[1].title = "Permanent Shears"; window[1].slot = 20;
    window[2].path = "iron_axe"; window[2].title = "Iron Axe"; window[2].slot = 22;
    const auto renamed = tools.relink(window, "Quick Buy", "Tools");
    assert(renamed.size() == 1 && renamed[0].second == item_key("iron_pickaxe", "Iron Pickaxe"));
    assert(tools.contains(item_key("iron_pickaxe", "Iron Pickaxe")));

    assert(tools.relink(window, "Quick Buy", "Melee").empty());
    assert(family("Permanent Iron Armor") == "armor" && family("Speed II Potion") == "potion");

    tools.move("Quick Buy", item_key("stone_sword", "Stone Sword"), 0);
    std::vector<std::string> order;
    for (const auto& entry : tools.entries()) if (entry.shop == "Quick Buy") order.push_back(entry.title);
    assert(order.front() == "Stone Sword");


    tools.toggle({"golden_pickaxe", "Golden Pickaxe", "Quick Buy", "", 3, 3, "Gold", -1});
    std::vector<Card> quick(2);
    quick[0].path = "wooden_pickaxe"; quick[0].title = "Wooden Pickaxe"; quick[0].slot = 24;
    quick[0].price.amount = 10; quick[0].price.unit = "Iron"; quick[0].price.currency = Currency::Iron;
    quick[1].path = "iron_sword"; quick[1].title = "Iron Sword"; quick[1].slot = 20;
    tools.follow(quick, "Quick Buy", "");
    int pickaxes = 0;
    for (const auto& entry : tools.entries()) if (entry.tier() == "pickaxe") { ++pickaxes; assert(entry.title == "Wooden Pickaxe"); }
    assert(pickaxes == 1);
    assert(tools.match(quick[0], "Quick Buy"));

    assert(!tools.match(quick[1], "Quick Buy"));
    assert(tier_kind("wooden_axe") == "axe" && tier_kind("diamond_pickaxe") == "pickaxe" && tier_kind("stone_sword").empty());
    std::filesystem::remove(file);
    std::puts("favourites ok");
}



View window(int active, std::initializer_list<std::pair<int, RawSlot>> wares, std::array<int, 4> money,
            uint64_t version) {
    const char* names[]{"Quick Buy", "Blocks", "Melee", "Armor", "Tools", "Ranged", "Potions", "Utility",
                        "Rotating Items"};
    auto m = menu(6, c('8') + names[active]);
    m.container_id = 10 + static_cast<int>(version);
    m.version = version;
    shop_tabs(m, active);
    for (const auto& [slot, ware] : wares) m.slots[static_cast<size_t>(slot)] = ware;
    const char* coins[]{"iron_ingot", "gold_ingot", "diamond", "emerald"};
    for (int i = 0; i < 4; ++i)
        if (money[static_cast<size_t>(i)] > 0)
            m.slots[static_cast<size_t>(6 * 9 + i)] = item(coins[i], "coin", {}, money[static_cast<size_t>(i)]);
    return classify(m);
}
int clicks_at(const std::vector<Click>& clicks, int slot) {
    int n = 0;
    for (const auto& click : clicks) n += click.slot == slot;
    return n;
}

void catalog() {
    const auto file = std::filesystem::temp_directory_path() / "onyx-hypixel-shop-test.txt";
    std::filesystem::remove(file);
    {
        Catalog shop;
        shop.load(file);
        const View quick = window(0, {{19, ware("white_wool", "Wool", 4, "Iron", true, true, 16)}}, {8, 0, 0, 0}, 1);
        shop.merge(quick);
        assert(shop.categories().size() == 8);
        assert(shop.categories().front().title == "Blocks" && shop.categories().front().tab_slot == 1);
        const View blocks = window(1, {{19, ware("white_wool", "Wool", 4, "Iron", true, true, 16)},
                                       {20, ware("oak_planks", "Wood", 4, "Gold", false, false, 16)}},
                                   {8, 0, 0, 0}, 2);
        assert(shop.merge(blocks));
        assert(!shop.merge(blocks));
        const Category* where = nullptr;
        const Item* wool = shop.find(item_key("white_wool", "Wool"), "", &where);
        assert(wool && where && where->title == "Blocks" && wool->slot == 19 && wool->count == 16);
        assert(wool->price.amount == 4 && wool->price.currency == Currency::Iron);
        assert(where->fresh);
    }
    Catalog again;
    again.load(file);
    assert(again.categories().size() == 8);
    assert(again.category("Blocks") && again.category("Blocks")->items.size() == 2);
    assert(!again.category("Blocks")->fresh);
    std::filesystem::remove(file);
    std::puts("catalog ok");
}

void buyer() {
    const RawSlot wool = ware("white_wool", "Wool", 4, "Iron", true, true, 16);
    const RawSlot wood = ware("oak_planks", "Wood", 4, "Gold", true, false, 16);
    Catalog shop;
    shop.merge(window(1, {{19, wool}, {20, wood}}, {}, 1));
    const Item wool_item = *shop.find(item_key("white_wool", "Wool"), "");


    {
        Buyer b;
        std::vector<Click> clicks;
        const View quick = window(0, {{19, wool}}, {8, 0, 0, 0}, 2);
        b.order(wool_item, "Blocks", false);
        b.tick(quick, shop, {}, 0, 0, 0.016f, clicks);
        assert(clicks_at(clicks, 19) == 1 && clicks_at(clicks, 1) == 0);
    }


    {
        Buyer b;
        b.visit();
        std::vector<Click> clicks;
        const View quick = window(0, {}, {12, 0, 0, 0}, 3);
        b.order(wool_item, "Blocks", true);
        b.tick(quick, shop, {}, 0, 0, 0.016f, clicks);
        b.tick(quick, shop, {}, 0, 0, 0.016f, clicks);
        assert(clicks_at(clicks, 1) == 1);
        clicks.clear();
        const View blocks = window(1, {{19, wool}, {20, wood}}, {12, 0, 0, 0}, 4);
        b.tick(blocks, shop, {}, 0, 0, 0.016f, clicks);
        b.tick(blocks, shop, {}, 0, 0, 0.025f, clicks);
        b.tick(blocks, shop, {}, 0, 0, 0.025f, clicks);
        assert(clicks_at(clicks, 19) == 3);

        const View broke = window(1, {{19, wool}, {20, wood}}, {0, 0, 0, 0}, 5);
        b.tick(broke, shop, {}, 0, 0, 0.2f, clicks);
        assert(b.busy() && clicks_at(clicks, 19) == 3);
        b.tick(broke, shop, {}, 0, 0, 0.2f, clicks);
        assert(!b.busy());
        assert(clicks_at(clicks, 1) == 0);
        const Progress* done = b.progress(item_key("white_wool", "Wool"));
        assert(done && done->state == Progress::State::Done && done->bought == 3);
    }


    {
        Buyer b;
        std::vector<Click> clicks;
        b.order(wool_item, "Blocks", true);
        View blocks = window(1, {{19, wool}}, {12, 0, 0, 0}, 12);
        b.tick(blocks, shop, {}, 0, 0, 0.016f, clicks);
        View lifted = window(1, {}, {12, 0, 0, 0}, 13);
        lifted.container_id = blocks.container_id;
        b.tick(lifted, shop, {}, 0, 0, 0.025f, clicks);
        b.tick(lifted, shop, {}, 1, 0, 0.025f, clicks);
        assert(b.busy() && clicks_at(clicks, 19) == 3 && clicks_at(clicks, 1) == 0);
    }

    {
        Buyer b;
        std::vector<Click> clicks;
        const Item wood_item = *shop.find(item_key("oak_planks", "Wood"), "");
        b.order(wool_item, "Blocks", true);
        b.order(wood_item, "Blocks", true);
        const View blocks = window(1, {{19, wool}, {20, wood}}, {8, 8, 0, 0}, 6);
        b.tick(blocks, shop, {}, 0, 0, 0.016f, clicks);
        assert(clicks_at(clicks, 19) == 1 && clicks_at(clicks, 20) == 0);
        b.tick(blocks, shop, {}, 2, 1, 0.016f, clicks);
        assert(clicks_at(clicks, 20) == 1);
    }

    {
        Catalog tools_shop;
        tools_shop.merge(window(4, {{21, ware("wooden_pickaxe", "Wooden Pickaxe", 10, "Iron", true, false)}}, {}, 7));
        const Item pickaxe = *tools_shop.find(item_key("wooden_pickaxe", "Wooden Pickaxe"), "");
        Buyer b;
        std::vector<Click> clicks;
        b.order(pickaxe, "Tools", true);
        b.tick(window(4, {{21, ware("wooden_pickaxe", "Wooden Pickaxe", 10, "Iron", true, false)}}, {20, 0, 0, 0}, 8),
               tools_shop, {}, 0, 0, 0.016f, clicks);
        assert(clicks_at(clicks, 21) == 1);
        b.tick(window(4, {{21, ware("iron_pickaxe", "Iron Pickaxe", 10, "Iron", true, false)}}, {10, 0, 0, 0}, 9),
               tools_shop, {}, 1, 0, 0.025f, clicks);
        assert(clicks_at(clicks, 21) == 2);
        assert(b.progress(item_key("iron_pickaxe", "Iron Pickaxe")));
        RawSlot top = item("diamond_pickaxe", c('a') + "Diamond Pickaxe", {c('7') + "Cost: 6 Gold", c('b') + "MAXED!"});
        b.tick(window(4, {{21, top}}, {10, 0, 0, 0}, 10), tools_shop, {}, 2, 0, 0.016f, clicks);
        assert(!b.busy());
    }

    {
        Buyer b;
        b.visit();
        shop.begin_visit();
        std::vector<Click> clicks;
        const View quick = window(0, {}, {}, 11);
        shop.merge(quick);
        b.tick(quick, shop, {}, 0, 0, 0.016f, clicks);
        assert(clicks.size() == 1 && clicks[0].slot == 1 && b.crawling());
    }


    {
        Buyer b;
        b.visit();
        shop.begin_visit();
        const std::vector<Want> wants{{item_key("white_wool", "Wool"), "", "Blocks"}};
        std::vector<Click> clicks;
        const View quick = window(0, {}, {}, 20);
        b.tick(quick, shop, wants, 0, 0, 0.016f, clicks);
        assert(clicks.size() == 1 && clicks[0].slot == 1 && b.syncing());
        clicks.clear();
        const View blocks = window(1, {{19, wool}, {20, wood}}, {}, 21);
        b.tick(blocks, shop, wants, 0, 0, 0.016f, clicks);
        assert(clicks.size() == 1 && clicks[0].slot == 19 && clicks[0].mode == 1);
        clicks.clear();
        auto picker_menu = menu(6, "Adding to Quick Buy...");
        picker_menu.container_id = 50;
        const View picker = classify(picker_menu);
        assert(quick_buy_picker(picker));
        b.tick(picker, shop, wants, 0, 0, 0.016f, clicks);
        assert(clicks.size() == 1 && clicks[0].slot == 19 && clicks[0].mode == 0 && clicks[0].container == 50);
        clicks.clear();
        const View back = window(0, {{19, wool}}, {}, 22);
        b.tick(back, shop, wants, 0, 0, 0.016f, clicks);
        b.tick(back, shop, wants, 0, 0, 0.016f, clicks);
        assert(!b.syncing());
    }
    std::puts("buyer ok");
}

void encoding() {
    const Line line = parse_line("\x01" "55FF550Bed Wars \x01" "55FFFF1DREAM" "\x01" "------0 " + c('c') + "red", 0xFFFFFF);
    assert(line.size() == 4);
    assert(line[0].rgb == 0x55FF55 && line[0].text == "Bed Wars ");
    assert(line[1].flags == run_bold);
    assert(line[3].rgb == 0xFF5555 && line[3].text == "red");
    assert(plain(line) == "Bed Wars DREAM red");
    std::puts("encoding ok");
}
}

int main() {
    encoding();
    quick_buy();
    utility();
    game_menu();
    upgrades();
    play_bedwars();
    catalog();
    buyer();
    favourites();
    std::puts("all hypixel gui checks passed");
}
