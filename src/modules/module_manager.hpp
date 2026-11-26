#pragma once
#include "setting.hpp"
#include "key_bind.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <deque>
#include <memory>
#include <string_view>
#include <utility>

namespace onyx {
enum class Category { Combat, Movement, Visual, Player, Client };
inline constexpr std::array categories{Category::Combat, Category::Movement, Category::Visual, Category::Player, Category::Client};
inline constexpr std::array category_names{"Combat", "Movement", "Visual", "Player", "Client"};



inline constexpr float module_fade_seconds = 0.2f;

class ModuleManager;


class Module {
    friend class ModuleManager;



    const ModuleManager* owner_{};
    bool enabled_{};



    std::chrono::steady_clock::time_point switched_{};
protected:
    virtual void on_enable() {}
    virtual void on_disable() {}
public:
    const std::string id, name;
    const Category category;
    std::vector<Setting> settings;
    KeyBind bind;
    Module(std::string key, std::string label, Category group)
        : id(std::move(key)), name(std::move(label)), category(group) {}
    virtual ~Module() = default;
    const ModuleManager* owner() const { return owner_; }
    virtual bool setting_visible(std::string_view) const { return true; }

    virtual void on_action(std::string_view) {}



    virtual bool announces() const { return true; }
    template<class T> const T& setting(std::string_view key) const {
        for (const auto& setting : settings) if (setting.id == key) return std::get<T>(setting.value);
        throw std::out_of_range("Unknown setting");
    }
    bool enabled() const { return enabled_; }


    float visibility() const {
        const float elapsed = std::chrono::duration<float>(
            std::chrono::steady_clock::now() - switched_).count();
        const float travel = std::clamp(elapsed / module_fade_seconds, 0.0f, 1.0f);
        return enabled_ ? travel : 1.0f - travel;
    }
    void set_enabled(bool value) {
        if (value == enabled_) return;


        const float reached = value ? visibility() : 1.0f - visibility();
        if (value) on_enable(); else on_disable();
        enabled_ = value;
        switched_ = std::chrono::steady_clock::now()
            - std::chrono::duration_cast<std::chrono::steady_clock::duration>(
                  std::chrono::duration<float>(reached * module_fade_seconds));
    }
    void toggle() { set_enabled(!enabled_); }
    template<class T> T& setting(std::string_view key) {
        for (auto& setting : settings) if (setting.id == key) return std::get<T>(setting.value);
        throw std::out_of_range("Unknown setting");
    }
};

struct Toast {
    std::string id, name;
    bool on{};
    std::chrono::steady_clock::time_point at;
    const char* word=nullptr;
};
class ModuleManager {
    std::vector<std::unique_ptr<Module>> modules_;
    std::string binding_;
    std::array<bool, 349> held_{}, consumed_{};


    static constexpr size_t toast_limit = 16;
    std::deque<Toast> toasts_;
public:
    ModuleManager() = default;



    ModuleManager(ModuleManager&& other) noexcept { *this = std::move(other); }
    ModuleManager& operator=(ModuleManager&& other) noexcept {
        if (this == &other) return *this;
        modules_ = std::move(other.modules_);
        binding_ = std::move(other.binding_);
        held_ = other.held_;
        consumed_ = other.consumed_;
        toasts_ = std::move(other.toasts_);
        for (auto& module : modules_) module->owner_ = this;
        return *this;
    }



    void user_set(Module& module, bool value) {
        if (module.enabled() == value) return;
        module.set_enabled(value);
        if (module.enabled() != value || !module.announces()) return;
        if (toasts_.size() == toast_limit) toasts_.pop_front();
        toasts_.push_back({module.id, module.name, value, std::chrono::steady_clock::now()});
    }
    void projectile_notice(bool hit,int count) {
        const auto* notifications=find("notifications");
        if(!notifications || !notifications->enabled())return;
        if(toasts_.size()==toast_limit)toasts_.pop_front();
        toasts_.push_back({hit?"aimbot:hit":"aimbot:miss", "Aimbot"+(count>1?" x"+std::to_string(count):std::string{}),
            hit,std::chrono::steady_clock::now(),hit?"Hit":"Miss*"});
    }
    void user_toggle(Module& module) { user_set(module, !module.enabled()); }

    std::deque<Toast> take_toasts() { return std::exchange(toasts_, {}); }
    bool toasts_waiting() const { return !toasts_.empty(); }
    const std::string& binding() const { return binding_; }
    void cancel_binding() { binding_.clear(); }
    void begin_binding(const Module& module) { binding_ = module.id; }



    void reset_input() {
        cancel_binding();
        held_.fill(false);
        consumed_.fill(false);
        for (const auto& module : modules_) if (module->bind.holds()) user_set(*module, false);
    }



    void reset_activity_binds() {



        for(const char* id:{"killaura","scaffold","stasis","speed","jumpreset"})if(auto* module=find(id))module->set_enabled(false);
    }
    bool capture_key(int key) {
        if (binding_.empty() || (key != 256 && !KeyBind::valid_key(key))) return false;
        if (auto* module = find(binding_)) {
            if (key == 256) module->bind.clear(); else module->bind.set(key);
        }
        cancel_binding();
        return true;
    }




    bool key_event(int key, int action, bool focused, bool gameplay, bool menu) {
        if (!focused || !menu) cancel_binding();
        if (key < 0 || key >= static_cast<int>(held_.size())) return false;
        if (action == 0) {
            const bool consumed = consumed_[key];
            held_[key] = consumed_[key] = false;


            for (const auto& module : modules_)
                if (module->bind.holds() && module->bind.matches(key)) user_set(*module, false);
            return consumed;
        }
        if (action != 1 && action != 2) return false;
        const bool held = held_[key];
        held_[key] = true;
        if (consumed_[key]) return true;
        if (!focused || held || action != 1) return false;
        if (menu && capture_key(key)) { consumed_[key] = true; return true; }
        if (gameplay && !menu)
            for (const auto& module : modules_) {
                if (!module->bind.matches(key)) continue;
                if (module->bind.holds()) user_set(*module, true); else user_toggle(*module);
            }
        return false;
    }
    Module& add(std::unique_ptr<Module> module) {
        if (!module || module->id.empty() || find(module->id)) throw std::invalid_argument("Duplicate/empty module ID");
        if (static_cast<size_t>(module->category) >= categories.size()) throw std::invalid_argument("Invalid category");
        for (size_t i = 0; i < module->settings.size(); ++i) {
            if (module->settings[i].id.empty()) throw std::invalid_argument("Empty setting ID");
            for (size_t j = 0; j < i; ++j)
                if (module->settings[i].id == module->settings[j].id) throw std::invalid_argument("Duplicate setting ID");
        }
        module->owner_ = this;
        modules_.push_back(std::move(module));
        return *modules_.back();
    }
    Module* find(std::string_view id) const {
        for (auto& module : modules_) if (module->id == id) return module.get();
        return nullptr;
    }
    const auto& all() const { return modules_; }
    size_t enabled_count() const {
        return static_cast<size_t>(std::count_if(modules_.begin(), modules_.end(), [](const auto& m) { return m->enabled(); }));
    }
};
}
