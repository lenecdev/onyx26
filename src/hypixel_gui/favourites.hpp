#pragma once




#include "hypixel_gui/model.hpp"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace onyx::hypixel_gui {

inline std::string item_key(std::string_view path, std::string_view title) {
    std::string key(path);
    key += '|';
    key += title;
    return key;
}
inline std::string item_key(const Card& card) { return item_key(card.path, card.title); }




inline std::string family(std::string_view title) {
    std::vector<std::string> words;
    std::string word;
    for (char c : title) {
        if (c == ' ') { if (!word.empty()) words.push_back(lower(word)); word.clear(); }
        else word += c;
    }
    if (!word.empty()) words.push_back(lower(word));
    while (!words.empty()) {
        const std::string& last = words.back();
        if (last == "i" || last == "ii" || last == "iii" || last == "iv" || last == "v" || last == "tier")
            words.pop_back();
        else break;
    }
    return words.empty() ? std::string() : words.back();
}






inline std::string tier_kind(std::string_view path) {
    const size_t cut = path.rfind('_');
    const std::string_view kind = cut == std::string_view::npos ? path : path.substr(cut + 1);
    return kind == "pickaxe" || kind == "axe" ? std::string(kind) : std::string();
}

struct Favourite {
    std::string path, title;
    std::string shop;
    std::string category;
    int item = -1;
    int amount = 0;
    std::string unit;
    int slot = -1;
    std::string key() const { return item_key(path, title); }
    std::string tier() const { return tier_kind(path); }
};



inline bool same_item(const Favourite& favourite, const Card& card) {
    if (card.kind != Kind::Content) return false;
    if (item_key(card) == favourite.key()) return true;
    const std::string tier = favourite.tier();
    return !tier.empty() && tier == tier_kind(card.path);
}

class Favourites {
    std::filesystem::path file_;
    std::vector<Favourite> entries_;
    bool loaded_ = false;

    mutable uint64_t version_ = 1;
    static constexpr std::string_view header = "onyx-hypixel-favourites 1";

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

public:

    void load(const std::filesystem::path& file) {
        if (loaded_) return;
        loaded_ = true;
        file_ = file;
        std::ifstream in(file_, std::ios::binary);
        if (!in) return;
        const std::string text{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
        size_t start = 0;
        bool first = true;
        while (start <= text.size()) {
            size_t end = text.find('\n', start);
            if (end == std::string::npos) end = text.size();
            std::string_view line(text.data() + start, end - start);
            if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
            if (first) { first = false; if (line != header) return; }
            else if (!line.empty()) {
                const auto parts = fields(line);
                if (parts.size() >= 7 && !parts[1].empty()) {
                    Favourite entry{parts[0], parts[1], parts[2], parts[3], -1, 0, parts[6], -1};
                    try {
                        entry.item = std::stoi(parts[4]);
                        entry.amount = std::stoi(parts[5]);
                        if (parts.size() >= 8) entry.slot = std::stoi(parts[7]);
                    } catch (...) {}
                    entries_.push_back(std::move(entry));
                }
            }
            if (end == text.size()) break;
            start = end + 1;
        }
        ++version_;
    }


    void save() const {
        ++version_;
        if (file_.empty()) return;
        std::error_code code;
        std::filesystem::create_directories(file_.parent_path(), code);
        std::ofstream out(file_, std::ios::binary | std::ios::trunc);
        out << header << '\n';
        for (const auto& entry : entries_)
            out << clean(entry.path) << '\t' << clean(entry.title) << '\t' << clean(entry.shop) << '\t'
                << clean(entry.category) << '\t' << entry.item << '\t' << entry.amount << '\t'
                << clean(entry.unit) << '\t' << entry.slot << '\n';
    }
    const std::vector<Favourite>& entries() const { return entries_; }
    uint64_t version() const { return version_; }
    const Favourite* find(std::string_view key) const {
        for (const auto& entry : entries_) if (entry.key() == key) return &entry;
        return nullptr;
    }
    bool contains(std::string_view key) const { return find(key) != nullptr; }

    const Favourite* match(const Card& card, std::string_view shop) const {
        for (const auto& entry : entries_) if (entry.shop == shop && same_item(entry, card)) return &entry;
        return nullptr;
    }



    std::vector<std::pair<std::string, std::string>> follow(const std::vector<Card>& cards, std::string_view shop,
                                                            std::string_view category) {
        std::vector<std::pair<std::string, std::string>> renamed;
        bool changed = false;
        for (const auto& card : cards) {
            const std::string tier = card.kind == Kind::Content ? tier_kind(card.path) : std::string();
            if (tier.empty()) continue;
            bool kept = false;
            for (auto it = entries_.begin(); it != entries_.end();) {
                if (it->shop != shop || it->tier() != tier) { ++it; continue; }
                if (kept) { renamed.push_back({it->key(), item_key(card)}); it = entries_.erase(it); changed = true; continue; }
                kept = true;
                if (it->key() != item_key(card)) {
                    renamed.push_back({it->key(), item_key(card)});
                    it->path = card.path;
                    it->title = card.title;
                    if (card.item >= 0) it->item = card.item;
                    if (card.price.valid()) { it->amount = card.price.amount; it->unit = card.price.unit; }
                    changed = true;
                }
                if (!category.empty() && it->category != category) { it->category = category; changed = true; }
                ++it;
            }
        }
        if (changed) save();
        return renamed;
    }

    bool toggle(const Favourite& entry) {
        const std::string key = entry.key();
        const auto found = std::find_if(entries_.begin(), entries_.end(),
                                        [&](const Favourite& other) { return other.key() == key; });
        const bool adding = found == entries_.end();
        if (adding) entries_.push_back(entry); else entries_.erase(found);
        save();
        return adding;
    }


    void learn(const Card& card, std::string_view shop, std::string_view category) {
        const std::string key = item_key(card);
        for (auto& entry : entries_) {
            if (entry.key() != key || entry.shop != shop) continue;
            bool changed = false;
            if (!category.empty() && entry.category != category) { entry.category = category; changed = true; }
            if (card.item >= 0 && entry.item != card.item) { entry.item = card.item; changed = true; }
            if (!category.empty() && card.slot >= 0 && entry.slot != card.slot) { entry.slot = card.slot; changed = true; }
            if (card.price.valid() && (entry.amount != card.price.amount || entry.unit != card.price.unit)) {
                entry.amount = card.price.amount;
                entry.unit = card.price.unit;
                changed = true;
            }
            if (changed) save();
        }
    }






    std::vector<std::pair<std::string, std::string>> relink(const std::vector<Card>& cards, std::string_view shop,
                                                            std::string_view category) {
        std::vector<std::pair<std::string, std::string>> renamed;
        if (category.empty()) return renamed;
        for (auto& entry : entries_) {
            if (entry.shop != shop || entry.category != category) continue;
            const std::string key = entry.key();
            const Card* successor = nullptr;
            const std::string kind = family(entry.title);
            bool present = false;
            int same_kind = 0;
            for (const auto& card : cards) {
                if (card.kind != Kind::Content) continue;
                if (item_key(card) == key) { present = true; break; }
                if (kind.empty() || family(card.title) != kind) continue;
                ++same_kind;


                if (card.slot == entry.slot || entry.slot < 0) successor = &card;
            }
            if (entry.slot < 0 && same_kind != 1) successor = nullptr;
            if (present || !successor || contains(item_key(*successor))) continue;
            entry.slot = successor->slot;
            entry.path = successor->path;
            entry.title = successor->title;
            entry.item = successor->item;
            if (successor->price.valid()) { entry.amount = successor->price.amount; entry.unit = successor->price.unit; }
            renamed.push_back({key, entry.key()});
        }
        if (!renamed.empty()) save();
        return renamed;
    }


    void move(std::string_view shop, std::string_view key, int index) {
        const auto found = std::find_if(entries_.begin(), entries_.end(),
            [&](const Favourite& entry) { return entry.shop == shop && entry.key() == key; });
        if (found == entries_.end()) return;
        const Favourite moving = *found;
        entries_.erase(found);
        int seen = 0;
        auto at = entries_.end();
        for (auto it = entries_.begin(); it != entries_.end(); ++it)
            if (it->shop == shop && seen++ == std::max(index, 0)) { at = it; break; }
        entries_.insert(at, moving);
        save();
    }
};
}
