#pragma once
#include "module_manager.hpp"

namespace onyx {
struct InventoryManagerSnapshot {
    bool enabled{}, armor{true}, preventClose{}, autoClose{}, discardWeaker{}, filterReady{true};
    std::array<bool,27> allowed{};
    std::vector<int> allowedItems;
    std::array<int,9> exact{};
    int delay{2};
    std::array<int,9> slots{2,8,9,9,9,9,9,9,16};
};
class InventoryManagerModule final : public Module {
public:
    struct Item {
        int id{};std::string key,name;
        struct Art {float u0{},v0{},u1{},v1{};int atlas{};bool valid{},model{};} art;
    };
    std::vector<Item> catalogue;
    std::vector<int> icon_requests;
    bool editor_open{};
    static constexpr int preset_count=23;
    int choice(int slot) const {
        auto names=setting<MultiSelectSetting>("item"+std::to_string(slot+1)).names();
        if(!names.empty())for(size_t i=0;i<catalogue.size();++i)if(catalogue[i].key==names.front())return preset_count+static_cast<int>(i);
        return static_cast<int>(setting<SelectSetting>("slot"+std::to_string(slot+1)).value());
    }
    void assign(int slot,int choice) {
        if(slot<0 || slot>=9 || choice<0)return;
        auto& exact=setting<MultiSelectSetting>("item"+std::to_string(slot+1));
        if(choice<preset_count) {
            exact.set_names({});setting<SelectSetting>("slot"+std::to_string(slot+1)).set(choice);
        } else if(choice-preset_count<static_cast<int>(catalogue.size())) {
            exact.set_names({catalogue[choice-preset_count].key});
            setting<SelectSetting>("slot"+std::to_string(slot+1)).set(9);
        }
    }
    int icon_item(int choice) const {
        if(choice==-2) {for(size_t i=0;i<catalogue.size();++i)if(catalogue[i].key=="minecraft:diamond_chestplate")return static_cast<int>(i);return -1;}
        if(choice>=preset_count)return choice-preset_count<static_cast<int>(catalogue.size())?choice-preset_count:-1;
        static const char* keys[]{"","","diamond_sword","diamond_axe","diamond_pickaxe","shears","snowball",
            "fishing_rod","golden_apple","oak_planks","bow","crossbow","trident","mace","diamond_shovel",
            "diamond_hoe","ender_pearl","shield","cooked_beef","netherite_sword","netherite_pickaxe","diamond_spear","egg"};
        if(choice<2)return -1;
        for(size_t i=0;i<catalogue.size();++i)if(catalogue[i].key==std::string("minecraft:")+keys[choice])return static_cast<int>(i);
        return -1;
    }
    std::string label(int choice) const {
        if(choice==-2)return "Armor";
        if(choice>=preset_count)return choice-preset_count<static_cast<int>(catalogue.size())?catalogue[choice-preset_count].name:"Unknown item";
        return choice>=0?setting<SelectSetting>("slot1").options()[choice]:"";
    }
    std::string whitelist_key(int choice) const {
        if(choice==-2)return "preset:armor";
        if(choice>=2 && choice<preset_count)return "preset:"+std::to_string(choice);
        if(choice>=preset_count && choice-preset_count<static_cast<int>(catalogue.size()))return catalogue[choice-preset_count].key;
        return {};
    }
    std::vector<std::string> whitelist_names() const {
        auto names=setting<MultiSelectSetting>("whitelist").names();
        for(int h=0;h<9;++h) {
            const auto exact=setting<MultiSelectSetting>("item"+std::to_string(h+1)).names();
            const int preset=static_cast<int>(setting<SelectSetting>("slot"+std::to_string(h+1)).value());
            if(!exact.empty())names.push_back(exact.front());
            else if(preset>=2)names.push_back("preset:"+std::to_string(preset));
            if(preset>=2)names.push_back("preset:9");
        }
        const auto excluded=setting<MultiSelectSetting>("whitelist_excluded").names();
        std::erase_if(names,[&](const auto& key){return std::find(excluded.begin(),excluded.end(),key)!=excluded.end();});
        std::sort(names.begin(),names.end());names.erase(std::unique(names.begin(),names.end()),names.end());
        return names;
    }
    bool whitelisted(int choice) const {
        auto names=whitelist_names();auto key=whitelist_key(choice);
        return !key.empty() && std::find(names.begin(),names.end(),key)!=names.end();
    }
    void toggle_whitelist(int choice) {
        const auto key=whitelist_key(choice);if(key.empty())return;
        bool on=whitelisted(choice);
        auto extra=setting<MultiSelectSetting>("whitelist").names();
        auto excluded=setting<MultiSelectSetting>("whitelist_excluded").names();
        std::erase(extra,key);std::erase(excluded,key);
        if(on)excluded.push_back(key);else extra.push_back(key);
        setting<MultiSelectSetting>("whitelist").set_names(extra);
        setting<MultiSelectSetting>("whitelist_excluded").set_names(excluded);
    }
    bool setting_visible(std::string_view id) const override {return !id.starts_with("slot") && !id.starts_with("item") && !id.starts_with("whitelist");}
    InventoryManagerModule() : Module("inventorymanager", "InventoryManager", Category::Player) {
        settings = {
            {"armor", "Equip best armor", BooleanSetting{true}},
            {"delay", "Move delay (ticks)", NumberSetting{2,1,10,1}},
            {"prevent_close", "Prevent close while sorting", BooleanSetting{false}},
            {"auto_close", "Auto close when done", BooleanSetting{false}},
            {"discard_weaker", "Discard weaker / duplicate gear", BooleanSetting{false}},
            {"whitelist", "Whitelist", MultiSelectSetting{{"preset:armor"},{true},true}},
            {"whitelist_excluded", "Whitelist exclusions", MultiSelectSetting{{"preset:armor"},{false},true}},
        };
        const std::vector<std::string> choices{"Keep", "Empty", "Sword", "Axe", "Pickaxe", "Shears",
            "Snowballs", "Fishing rod", "Golden apples", "Blocks", "Bow", "Crossbow", "Trident", "Mace",
            "Shovel", "Hoe", "Ender pearls", "Shield", "Food", "Any weapon", "Any tool", "Spear", "Eggs"};
        const InventoryManagerSnapshot defaults;
        for(int i=0;i<9;++i)settings.push_back({"slot"+std::to_string(i+1), "Slot "+std::to_string(i+1),
            SelectSetting{choices,static_cast<size_t>(defaults.slots[i])}});
        for(int i=0;i<9;++i)settings.push_back({"item"+std::to_string(i+1),"Specific item",
            MultiSelectSetting{{"minecraft:air"},{false},true}});
    }
    InventoryManagerSnapshot snapshot() const {
        InventoryManagerSnapshot out;
        out.enabled=enabled();out.armor=setting<BooleanSetting>("armor").value;
        out.delay=static_cast<int>(setting<NumberSetting>("delay").value());
        for(int i=0;i<9;++i)out.slots[i]=static_cast<int>(setting<SelectSetting>("slot"+std::to_string(i+1)).value());
        out.preventClose=setting<BooleanSetting>("prevent_close").value;
        out.autoClose=setting<BooleanSetting>("auto_close").value;
        for(int i=0;i<9;++i) {
            auto names=setting<MultiSelectSetting>("item"+std::to_string(i+1)).names();
            if(names.empty())continue;
            out.exact[i]=-1;
            for(const auto& entry:catalogue)if(entry.key==names.front()){out.exact[i]=entry.id+1;break;}
        }
        out.discardWeaker=setting<BooleanSetting>("discard_weaker").value;
        for(const auto& key:whitelist_names()) {
            if(key=="preset:armor") {for(int i=23;i<27;++i)out.allowed[i]=true;}
            else if(key.starts_with("preset:")) {
                for(int i=2;i<preset_count;++i)if(key=="preset:"+std::to_string(i))out.allowed[i]=true;
            } else {
                bool found=false;
                for(const auto& entry:catalogue)if(entry.key==key) {out.allowedItems.push_back(entry.id+1);found=true;break;}
                if(!found)out.filterReady=false;
            }
        }
        return out;
    }
};
}
