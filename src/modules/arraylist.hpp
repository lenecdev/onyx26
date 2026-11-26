#pragma once
#include "module_manager.hpp"
#include <cmath>
#include <string_view>

namespace onyx {




class ArrayListModule final : public Module {
public:
    enum Style { blocks, blobs };
    enum Mode { fixed, gradient, rainbow };
    ArrayListModule() : Module("arraylist", "ArrayList", Category::Visual) {
        std::vector<std::string> groups(category_names.begin(), category_names.end());
        ColorSetting colour{0x30D163};
        colour.link(true);
        settings = {



            {"x", "X", NumberSetting{100, 0, 100, 0.001}},
            {"y", "Y", NumberSetting{0, 0, 100, 0.001}},
            {"style", "Style", SelectSetting{{"Blocks", "Blobs"}, 0, true}},
            {"categories", "Categories", MultiSelectSetting{std::move(groups), std::vector<bool>(category_names.size(), true)}},
            {"hide_hud", "Hide HUD elements", BooleanSetting{true}},
            {"sort", "Sort", SelectSetting{{"Length", "Alphabetical"}, 0, true}},
            {"colour_mode", "Colour mode", SelectSetting{{"Static", "Gradient", "Rainbow"}, 0, true}},
            {"colour", "Colour", colour},
            {"colour2", "Second colour", ColorSetting{0xFFFFFF}},
            {"speed", "Speed", NumberSetting{1, 0.1, 5, 0.1}},
            {"colour_bar", "Colour accent bar", BooleanSetting{true}},
            {"colour_bg", "Colour background", BooleanSetting{false}},
            {"colour_text", "Colour text", BooleanSetting{false}},
            {"bar_width", "Bar width", NumberSetting{2, 1, 4, 0.5}},
            {"match_hud", "Match HUD", BooleanSetting{false}},
            {"rounding", "Rounding", NumberSetting{6, 0, 20, 0.5}},
            {"spacing", "Spacing", NumberSetting{3, 0, 10, 0.5}}
        };
        set_enabled(true);
    }
    bool announces() const override { return false; }
    bool setting_visible(std::string_view id) const override {
        if (id == "x" || id == "y") return false;
        const bool block = style() == blocks;
        const auto colouring = mode();
        if (id == "colour_bar" || id == "bar_width") return block;
        if (id == "match_hud") return block;
        if (id == "rounding") return block && !setting<BooleanSetting>("match_hud").value;
        if (id == "spacing") return !block;
        if (id == "colour2") return colouring == gradient;
        if (id == "speed") return colouring != fixed;
        if (id == "colour") return colouring != rainbow;
        return true;
    }
    Style style() const { return Style(setting<SelectSetting>("style").value()); }
    Mode mode() const { return Mode(setting<SelectSetting>("colour_mode").value()); }
    static bool hud(std::string_view id) {
        return id == "watermark" || id == "keybinds" || id == "targethud" || id == "potions" || id == "notifications"
            || id == "hud";
    }

    bool listed(const Module& module) const {
        if (module.id == "appearance" || module.id == id) return false;
        if (hud(module.id) && setting<BooleanSetting>("hide_hud").value) return false;
        return setting<MultiSelectSetting>("categories").selected(static_cast<size_t>(module.category));
    }


    unsigned colour_at(float time, float phase, unsigned accent) const {
        const unsigned first = setting<ColorSetting>("colour").resolve(accent);
        const float speed = static_cast<float>(setting<NumberSetting>("speed").value());
        constexpr float tau = 6.28318531f;
        switch (mode()) {
        case fixed: return first;
        case gradient: {
            const unsigned second = setting<ColorSetting>("colour2").resolve(accent);
            return mix(first, second, .5f + .5f * std::sin(tau * (time * speed * .5f - phase)));
        }
        case rainbow: {
            const float hue = time * speed * .2f + phase;
            return hsv(hue - std::floor(hue), .55f, 1);
        }
        }
        return first;
    }
    static unsigned mix(unsigned from, unsigned to, float t) {
        t = std::clamp(t, 0.0f, 1.0f);
        unsigned out = 0;
        for (int shift = 0; shift <= 16; shift += 8) {
            const float a = float((from >> shift) & 0xFFu), b = float((to >> shift) & 0xFFu);
            out |= unsigned(std::lround(a + (b - a) * t)) << shift;
        }
        return out;
    }
    static unsigned hsv(float h, float s, float v) {
        const auto channel = [&](float n) {
            const float k = std::fmod(n + h * 6, 6.0f);
            const float c = v - v * s * std::clamp(std::min(k, 4 - k), 0.0f, 1.0f);
            return unsigned(std::lround(std::clamp(c, 0.0f, 1.0f) * 255));
        };
        return channel(5) << 16 | channel(3) << 8 | channel(1);
    }
};
}
