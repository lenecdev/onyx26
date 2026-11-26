#pragma once
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace onyx {
struct BooleanSetting { bool value{}; };
class NumberSetting {
    double value_;
    std::string minimum_label_;
    double minimum, maximum, step;
public:
    double low() const { return minimum; }
    double high() const { return maximum; }
    double increment() const { return step; }
    const std::string& minimum_label() const { return minimum_label_; }
    NumberSetting(double value, double low, double high, double increment, std::string minimumLabel = {})
        : value_(low), minimum_label_(std::move(minimumLabel)), minimum(low), maximum(high), step(increment) {
        if (!std::isfinite(low) || !std::isfinite(high) || !std::isfinite(increment) ||
            high <= low || increment <= 0 || !std::isfinite(high - low) ||
            !std::isfinite((high - low) / increment)) throw std::invalid_argument("Invalid number range");
        set(value);
    }
    double value() const { return value_; }
    void set(double value) {
        if (!std::isfinite(value)) return;
        const double clamped = std::clamp(value, minimum, maximum);
        value_ = clamped == maximum ? maximum : std::clamp(
            minimum + std::round((clamped - minimum) / step) * step, minimum, maximum);
    }
};
class SelectSetting {
    std::vector<std::string> options_;
    size_t value_;
    bool tabs_;
public:



    SelectSetting(std::vector<std::string> options, size_t selected = 0, bool tabs = false)
        : options_(std::move(options)), value_(selected), tabs_(tabs) {
        if (options_.empty() || selected >= options_.size()) throw std::invalid_argument("Invalid selection");
    }
    const auto& options() const { return options_; }
    size_t value() const { return value_; }
    bool tabs() const { return tabs_; }
    void set(size_t index) { if (index < options_.size()) value_ = index; }
};
class MultiSelectSetting {
    std::vector<std::string> options_;
    std::vector<bool> selected_;
    bool named_{};
public:
    MultiSelectSetting(std::vector<std::string> options, std::vector<bool> selected, bool named = false)
        : options_(std::move(options)), selected_(std::move(selected)), named_(named) {
        if (options_.empty() || options_.size() != selected_.size()) throw std::invalid_argument("Invalid multiselection");
    }
    const auto& options() const { return options_; }
    bool selected(size_t index) const { return index < selected_.size() && selected_[index]; }
    void toggle(size_t index) { if (index < selected_.size()) selected_[index] = !selected_[index]; }
    void set(size_t index, bool value) { if (index < selected_.size()) selected_[index] = value; }
    size_t count() const { return static_cast<size_t>(std::count(selected_.begin(), selected_.end(), true)); }
    bool named() const { return named_; }
    static bool identifier(const std::string& id) {
        const auto colon=id.find(':');
        if(colon==0 || colon==std::string::npos || colon+1==id.size() || id.size()>256) return false;
        for(size_t i=0;i<id.size();++i) {
            const char c=id[i];
            if(i==colon) continue;
            if(!((c>='a' && c<='z') || (c>='0' && c<='9') || c=='_' || c=='-' || c=='.' || (i>colon && c=='/'))) return false;
        }
        return true;
    }
    std::vector<std::string> names() const {
        std::vector<std::string> out;
        for(size_t i=0;i<options_.size();++i) if(selected_[i]) out.push_back(options_[i]);
        return out;
    }
    bool set_names(const std::vector<std::string>& names) {
        if(!named_ || names.size()>4096 || !std::all_of(names.begin(),names.end(),identifier)) return false;
        for(const auto& name:names) if(std::find(options_.begin(),options_.end(),name)==options_.end()) options_.push_back(name);
        std::sort(options_.begin(),options_.end());
        selected_.assign(options_.size(),false);
        for(size_t i=0;i<options_.size();++i) selected_[i]=std::find(names.begin(),names.end(),options_[i])!=names.end();
        return true;
    }
    void catalogue(std::vector<std::string> options) {
        if(!named_) return;
        auto selected=names();options.insert(options.end(),selected.begin(),selected.end());
        options.erase(std::remove_if(options.begin(),options.end(),[](const auto& s){return !identifier(s);}),options.end());
        std::sort(options.begin(),options.end());options.erase(std::unique(options.begin(),options.end()),options.end());
        if(options.empty()) options.push_back("minecraft:air");
        options_=std::move(options);set_names(selected);
    }
};



enum class AccentUse {
    Direct,
    Backdrop,
    None
};



class ColorSetting {
    unsigned rgb_;
    AccentUse use_;
    bool linked_{};
public:
    explicit ColorSetting(unsigned rgb, AccentUse use = AccentUse::Direct)
        : rgb_(rgb & 0xFFFFFFu), use_(use) {}



    unsigned rgb() const { return rgb_; }
    void set(unsigned rgb) { rgb_ = rgb & 0xFFFFFFu; }
    bool offers_accent() const { return use_ != AccentUse::None; }
    bool linked() const { return linked_; }
    void link(bool on) { linked_ = on && offers_accent(); }

    unsigned resolve(unsigned accent) const {
        if (!linked_) return rgb_;
        if (use_ == AccentUse::Direct) return accent & 0xFFFFFFu;




        const auto dim = [](unsigned channel) { return channel * 14u / 255u; };
        return dim((accent >> 16) & 0xFFu) << 16 | dim((accent >> 8) & 0xFFu) << 8 | dim(accent & 0xFFu);
    }
};




class BlockColorListSetting {
public:
    struct Entry {
        std::string id;
        unsigned rgb{};
        bool operator==(const Entry&) const = default;
    };
    static constexpr size_t limit = 64;
private:
    std::vector<Entry> entries_;
    std::vector<std::string> catalogue_;
public:
    explicit BlockColorListSetting(std::vector<Entry> initial = {}) {
        if (!assign(std::move(initial))) throw std::invalid_argument("Invalid block colour list");
    }
    const auto& entries() const { return entries_; }
    const auto& catalogue() const { return catalogue_; }
    size_t size() const { return entries_.size(); }
    bool full() const { return entries_.size() >= limit; }
    bool contains(const std::string& id) const {
        return std::any_of(entries_.begin(), entries_.end(), [&](const Entry& e) { return e.id == id; });
    }
    std::vector<std::string> ids() const {
        std::vector<std::string> out;
        for (const auto& e : entries_) out.push_back(e.id);
        return out;
    }


    static unsigned suggested_color(const std::string& id, size_t index) {
        static constexpr std::pair<const char*, unsigned> known[]{
            {"ancient_debris", 0xB0703Cu}, {"diamond", 0x4DE8E0u}, {"emerald", 0x3DDC6Bu},
            {"gold", 0xFFD34Du}, {"iron", 0xE3B999u}, {"redstone", 0xFF3B3Bu}, {"lapis", 0x3B6BFFu},
            {"coal", 0x8A8A8Au}, {"copper", 0xE07A4Fu}, {"quartz", 0xF2EDE6u}, {"spawner", 0xB07CFFu},
            {"amethyst", 0xC58CFFu}, {"chest", 0xFFA830u}, {"shulker", 0xFF6BD5u}, {"bed", 0xFF5C5Cu}};
        for (const auto& [name, rgb] : known)
            if (id.find(name) != std::string::npos) return rgb;
        static constexpr unsigned cycle[]{0x4DD8E0u, 0xFF5C5Cu, 0xFFD166u, 0x66D97Fu,
                                          0xB07CFFu, 0xFF9F45u, 0x4DA3FFu, 0xFF6BD5u};
        return cycle[index % std::size(cycle)];
    }


    bool add(const std::string& id) { return add(id, suggested_color(id, entries_.size())); }
    bool add(const std::string& id, unsigned rgb) {
        if (full() || !MultiSelectSetting::identifier(id) || contains(id)) return false;
        entries_.push_back({id, rgb & 0xFFFFFFu});
        return true;
    }
    void remove(size_t index) {
        if (index < entries_.size()) entries_.erase(entries_.begin() + static_cast<std::ptrdiff_t>(index));
    }
    void set_color(size_t index, unsigned rgb) {
        if (index < entries_.size()) entries_[index].rgb = rgb & 0xFFFFFFu;
    }


    bool assign(std::vector<Entry> entries) {
        if (entries.size() > limit) return false;
        for (size_t i = 0; i < entries.size(); ++i) {
            if (!MultiSelectSetting::identifier(entries[i].id)) return false;
            for (size_t j = 0; j < i; ++j) if (entries[j].id == entries[i].id) return false;
            entries[i].rgb &= 0xFFFFFFu;
        }
        entries_ = std::move(entries);
        return true;
    }
    void catalogue(std::vector<std::string> names) {
        names.erase(std::remove_if(names.begin(), names.end(),
                                   [](const auto& s) { return !MultiSelectSetting::identifier(s) || s == "minecraft:air"; }),
                    names.end());
        std::sort(names.begin(), names.end());
        names.erase(std::unique(names.begin(), names.end()), names.end());
        catalogue_ = std::move(names);
    }

    static std::string normalized(std::string_view typed) {
        std::string out;
        for (char c : typed) {
            if (c == ' ') c = '_';
            out += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
        const auto first = out.find_first_not_of('_'), last = out.find_last_not_of('_');
        return first == std::string::npos ? std::string{} : out.substr(first, last - first + 1);
    }




    std::vector<std::string> search(std::string_view typed, size_t most) const {
        const std::string query = normalized(typed);
        if (query.empty() || most == 0) return {};
        const bool spaced = query.find(':') != std::string::npos;
        std::vector<std::pair<int, const std::string*>> ranked;
        for (const auto& name : catalogue_) {
            const auto colon = name.find(':');
            const std::string_view path = spaced || colon == std::string::npos
                ? std::string_view(name) : std::string_view(name).substr(colon + 1);
            const int rank = path == query ? 0 : path.substr(0, query.size()) == query ? 1
                : path.find(query) != std::string_view::npos ? 2 : -1;
            if (rank >= 0 && !contains(name)) ranked.push_back({rank, &name});
        }
        std::stable_sort(ranked.begin(), ranked.end(), [](const auto& a, const auto& b) {
            if (a.first != b.first) return a.first < b.first;
            if (a.second->size() != b.second->size()) return a.second->size() < b.second->size();
            return *a.second < *b.second;
        });
        std::vector<std::string> out;
        for (size_t i = 0; i < ranked.size() && i < most; ++i) out.push_back(*ranked[i].second);
        return out;
    }



    std::string typed_id(std::string_view typed) const {
        std::string id = normalized(typed);
        if (id.empty()) return {};
        if (id.find(':') == std::string::npos) id = "minecraft:" + id;
        if (!MultiSelectSetting::identifier(id)) return {};
        if (!catalogue_.empty() && !std::binary_search(catalogue_.begin(), catalogue_.end(), id)) return {};
        return id;
    }
};


struct ButtonSetting {};



struct PreviewSetting {};
using SettingValue = std::variant<BooleanSetting, NumberSetting, SelectSetting, MultiSelectSetting, ColorSetting,
                                  ButtonSetting, PreviewSetting, BlockColorListSetting>;
struct Setting {
    std::string id, name;
    SettingValue value;
};
}
