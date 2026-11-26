#pragma once





#include "hypixel_gui/favourites.hpp"
#include "hypixel_gui/model.hpp"
#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace onyx::hypixel_gui {
enum class Stock { Buyable, Owned, Maxed, Locked };

struct Item {
    std::string path, title;
    int item = -1;
    int count = 1;
    Price price;
    int slot = -1;
    Stock stock = Stock::Buyable;
    std::string key() const { return item_key(path, title); }
    std::string tier() const { return tier_kind(path); }
};

struct Category {
    std::string title;
    int tab_slot = -1;
    int icon = -1;
    std::vector<Item> items;
    bool fresh = false;
};


inline Item item_of(const Card& card) {
    Item item;
    item.path = card.path;
    item.title = card.title;
    item.item = card.item;
    item.count = std::max(card.count, 1);
    item.price = card.price;
    item.slot = card.slot;
    item.stock = card.afford == Afford::Owned ? Stock::Owned : card.afford == Afford::Maxed ? Stock::Maxed
        : card.afford == Afford::Locked ? Stock::Locked : Stock::Buyable;
    return item;
}

inline bool same_item(const Item& a, const Item& b) {
    return a.path == b.path && a.title == b.title && a.item == b.item && a.count == b.count && a.slot == b.slot
        && a.stock == b.stock && a.price.amount == b.price.amount && a.price.unit == b.price.unit;
}




inline constexpr std::array<std::string_view, 8> shop_categories{
    "Blocks", "Melee", "Armor", "Tools", "Ranged", "Potions", "Utility", "Rotating Items"};

class Catalog {
    std::filesystem::path file_;
    std::vector<Category> categories_ = fixed();
    uint64_t version_ = 1;
    bool loaded_ = false;
    static constexpr std::string_view header = "onyx-hypixel-shop 1";

    static std::vector<std::string> fields(std::string_view line) {
        std::vector<std::string> out;
        for (size_t start = 0;;) {
            const size_t tab = line.find('\t', start);
            out.emplace_back(line.substr(start, tab == std::string_view::npos ? std::string_view::npos : tab - start));
            if (tab == std::string_view::npos) return out;
            start = tab + 1;
        }
    }
    static std::string clean(std::string text) {
        std::replace(text.begin(), text.end(), '\t', ' ');
        std::replace(text.begin(), text.end(), '\n', ' ');
        return text;
    }
    static int number(const std::string& text, int fallback) {
        try { return std::stoi(text); } catch (...) { return fallback; }
    }
    static std::vector<Category> fixed() {
        std::vector<Category> out;
        for (size_t i = 0; i < shop_categories.size(); ++i)
            out.push_back({std::string(shop_categories[i]), static_cast<int>(i) + 1, -1, {}, false});
        return out;
    }
    Category* slot_of(std::string_view title) {
        for (auto& category : categories_) if (category.title == title) return &category;
        return nullptr;
    }

public:


    static bool quick_buy(std::string_view title) { return lower(title) == "quick buy"; }

    void load(const std::filesystem::path& file) {
        if (loaded_) return;
        loaded_ = true;
        file_ = file;
        std::ifstream in(file_, std::ios::binary);
        if (!in) return;
        const std::string text{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
        size_t start = 0;
        bool first = true;
        Category* reading = nullptr;
        while (start <= text.size()) {
            size_t end = text.find('\n', start);
            if (end == std::string::npos) end = text.size();
            std::string_view line(text.data() + start, end - start);
            if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
            if (first) { first = false; if (line != header) return; }
            else if (!line.empty()) {
                const auto parts = fields(line);
                if (parts[0] == "C" && parts.size() >= 4 && !parts[1].empty()) {

                    reading = slot_of(parts[1]);
                    if (reading) reading->icon = number(parts[3], -1);
                } else if (parts[0] == "I" && parts.size() >= 10 && reading && !parts[2].empty()) {
                    Item item;
                    item.path = parts[1];
                    item.title = parts[2];
                    item.item = number(parts[3], -1);
                    item.count = std::max(1, number(parts[4], 1));
                    item.price.amount = number(parts[5], 0);
                    item.price.unit = parts[6];
                    item.price.currency = currency_of(item.price.unit);
                    item.price.rgb = currency_rgb(item.price.currency);
                    item.slot = number(parts[7], -1);
                    item.stock = static_cast<Stock>(std::clamp(number(parts[8], 0), 0, 3));
                    reading->items.push_back(std::move(item));
                }
            }
            if (end == text.size()) break;
            start = end + 1;
        }
        ++version_;
    }


    void save() const {
        if (file_.empty()) return;
        std::error_code code;
        std::filesystem::create_directories(file_.parent_path(), code);
        std::ofstream out(file_, std::ios::binary | std::ios::trunc);
        out << header << '\n';
        for (const auto& category : categories_) {
            out << "C\t" << clean(category.title) << '\t' << category.tab_slot << '\t' << category.icon << '\n';
            for (const auto& item : category.items)
                out << "I\t" << clean(item.path) << '\t' << clean(item.title) << '\t' << item.item << '\t' << item.count
                    << '\t' << item.price.amount << '\t' << clean(item.price.unit) << '\t' << item.slot << '\t'
                    << static_cast<int>(item.stock) << "\t-\n";
        }
    }

    const std::vector<Category>& categories() const { return categories_; }

    uint64_t version() const { return version_; }

    const Category* category(std::string_view title) const {
        for (const auto& category : categories_) if (category.title == title) return &category;
        return nullptr;
    }


    const Item* find(std::string_view key, std::string_view tier, const Category** where = nullptr) const {
        for (const auto& category : categories_)
            for (const auto& item : category.items)
                if (item.key() == key) { if (where) *where = &category; return &item; }
        if (!tier.empty())
            for (const auto& category : categories_)
                for (const auto& item : category.items)
                    if (item.tier() == tier) { if (where) *where = &category; return &item; }
        return nullptr;
    }


    void begin_visit() { for (auto& category : categories_) category.fresh = false; }



    bool merge(const View& view) {
        if (!view.shop || view.tabs.empty()) return false;
        bool changed = false;

        for (int index : view.tabs) {
            const Card& tab = view.cards[static_cast<size_t>(index)];
            Category* category = slot_of(tab.title);
            if (!category) continue;
            if (category->tab_slot != tab.slot || category->icon != tab.item) {
                category->tab_slot = tab.slot;
                category->icon = tab.item;
                changed = true;
            }
        }

        const std::string open = view.category();
        auto current = std::find_if(categories_.begin(), categories_.end(),
                                    [&](const Category& c) { return !open.empty() && c.title == open; });
        std::vector<Item> items;
        for (const auto& card : view.cards)
            if (card.kind == Kind::Content && !card.title.empty()
                && (card.price.valid() || card.afford == Afford::Owned || card.afford == Afford::Maxed))
                items.push_back(item_of(card));
        if (current != categories_.end()) {
            current->fresh = true;
            const bool same = items.size() == current->items.size()
                && std::equal(items.begin(), items.end(), current->items.begin(),
                              [](const Item& a, const Item& b) { return same_item(a, b); });
            if (!same) { current->items = std::move(items); changed = true; }
        } else {


            for (const auto& seen : items)
                for (auto& category : categories_)
                    for (auto& item : category.items) {
                        const bool match = item.key() == seen.key()
                            || (!seen.tier().empty() && item.tier() == seen.tier());
                        if (!match) continue;
                        Item next = seen;
                        next.slot = item.slot;
                        if (!same_item(next, item)) { item = std::move(next); changed = true; }
                    }
        }
        if (changed) { ++version_; save(); }
        return changed;
    }
};
}
