#pragma once
#include "module_manager.hpp"
#include "../hand_drag.hpp"
#include "../hand_animation.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <string>

namespace onyx {









struct HandSnapshot {

    using Pose = std::array<float, 7>;
    static constexpr Pose vanilla{0, 0, 0, 0, 0, 0, 1};
    bool enabled{};
    Pose main = vanilla, off = vanilla;

    bool capture{};

    float outline_main{}, outline_off{};
    unsigned outline_rgb = 0xFFFFFF;

    bool outline_arm{};

















    using Animation = std::array<float, 24>;
    Animation animation{};




    int effect{};
    unsigned effect_rgb = 0xFFFFFF;
    float effect_size = 1;
    unsigned glass_rgb = 0xE8F4FF;
    float glass_frost = 0.6f, glass_reflect = 0.5f, glass_thickness = 0.5f;
};

class HandModule final : public Module {
    hand::Drag drag_;
    hand::Sprite sprite_;
    double snapped(const char* id) const {
        const auto& number = setting<NumberSetting>(id);
        return std::round(number.value() / number.increment()) * number.increment();
    }
    static constexpr const char* sides[2]{"main", "off"};
    static constexpr std::array<const char*, 7> fields{"x", "y", "z", "rx", "ry", "rz", "scale"};
    HandSnapshot::Pose pose(const char* side) const {
        HandSnapshot::Pose out{};
        for (size_t i = 0; i < fields.size(); ++i) {



            const auto& number = setting<NumberSetting>(std::string(side) + '_' + fields[i]);
            out[i] = static_cast<float>(std::round(number.value() / number.increment()) * number.increment());
        }
        return out;
    }
public:
    HandModule() : Module("hand", "Hand", Category::Visual) {
        settings = {{"page", "Page", SelectSetting{{"Position", "Animations", "Effects"}, 0, true}},
                    {"side", "Hand", SelectSetting{{"Main hand", "Offhand"}, 0, true}},

                    {"position_preview", "Preview", PreviewSetting{}}};
        for (const char* side : {"main", "off"}) {
            const std::string prefix = std::string(side) + '_';
            settings.push_back({prefix + "x", "X offset", NumberSetting{0, -1, 1, 0.01}});
            settings.push_back({prefix + "y", "Y offset", NumberSetting{0, -1, 1, 0.01}});
            settings.push_back({prefix + "z", "Z offset", NumberSetting{0, -1, 1, 0.01}});
            settings.push_back({prefix + "rx", "Pitch", NumberSetting{0, -180, 180, 1}});
            settings.push_back({prefix + "ry", "Yaw", NumberSetting{0, -180, 180, 1}});
            settings.push_back({prefix + "rz", "Roll", NumberSetting{0, -180, 180, 1}});
            settings.push_back({prefix + "scale", "Scale", NumberSetting{1, 0.1, 2, 0.01}});
        }
        settings.push_back({"reset", "Reset to vanilla", ButtonSetting{}});

        settings.push_back({"animation", "Animation",
                            SelectSetting{{"Blocking", "Attack", "Attack + Blocking"}, 0, true}});

        settings.push_back({"preview", "Preview", PreviewSetting{}});

        settings.push_back({"block", "Blocking", BooleanSetting{false}});


        settings.push_back({"block_x", "X offset", NumberSetting{0, -1, 1, 0.01}});
        settings.push_back({"block_y", "Y offset", NumberSetting{0, -1, 1, 0.01}});
        settings.push_back({"block_z", "Z offset", NumberSetting{0, -1, 1, 0.01}});
        settings.push_back({"block_rx", "Pitch", NumberSetting{0, -180, 180, 1}});
        settings.push_back({"block_ry", "Yaw", NumberSetting{0, -180, 180, 1}});
        settings.push_back({"block_rz", "Roll", NumberSetting{0, -180, 180, 1}});
        settings.push_back({"block_speed", "Speed", NumberSetting{1, 0.25, 3, 0.05}});
        settings.push_back({"block_type", "Transition",
                            SelectSetting{{"Smooth", "Linear", "Snappy", "Spring", "Instant"}, 0}});

        settings.push_back({"attack", "Attack", BooleanSetting{false}});
        settings.push_back({"attack_rx", "Pitch", NumberSetting{0, -180, 180, 1}});
        settings.push_back({"attack_ry", "Yaw", NumberSetting{0, -180, 180, 1}});
        settings.push_back({"attack_rz", "Roll", NumberSetting{0, -180, 180, 1}});
        settings.push_back({"attack_speed", "Speed", NumberSetting{1, 0.25, 3, 0.05}});
        settings.push_back({"attack_type", "Curve",
                            SelectSetting{{"Swing", "Smooth", "Punch", "Linear"}, 0}});


        settings.push_back({"combo", "Attack + Blocking", BooleanSetting{false}});
        settings.push_back({"combo_rx", "Pitch", NumberSetting{0, -180, 180, 1}});
        settings.push_back({"combo_ry", "Yaw", NumberSetting{0, -180, 180, 1}});
        settings.push_back({"combo_rz", "Roll", NumberSetting{0, -180, 180, 1}});
        settings.push_back({"combo_speed", "Speed", NumberSetting{1, 0.25, 3, 0.05}});
        settings.push_back({"combo_type", "Curve",
                            SelectSetting{{"Swing", "Smooth", "Punch", "Linear"}, 0}});
        settings.push_back({"reset_animations", "Reset animations", ButtonSetting{}});


        settings.push_back({"effect", "Effect", SelectSetting{{"None", "Aura", "Glass"}, 0}});
        settings.push_back({"aura_color", "Colour", ColorSetting{0xFFFFFF}});
        settings.push_back({"aura_size", "Glow size", NumberSetting{1, 0.5, 2, 0.05}});
        settings.push_back({"glass_tint", "Tint", ColorSetting{0xE8F4FF}});
        settings.push_back({"glass_frost", "Frost", NumberSetting{0.6, 0, 1, 0.05}});
        settings.push_back({"glass_reflect", "Reflection", NumberSetting{0.5, 0, 1, 0.05}});
        settings.push_back({"glass_thickness", "Thickness", NumberSetting{0.5, 0, 1, 0.05}});
    }
    bool setting_visible(std::string_view id) const override {
        if (id == "page") return true;
        const auto page = setting<SelectSetting>("page").value();
        const bool position = page == 0;

        if (id == "effect") return page == 2;
        if (id.starts_with("aura_")) return page == 2 && setting<SelectSetting>("effect").value() == 1;
        if (id.starts_with("glass_")) return page == 2 && setting<SelectSetting>("effect").value() == 2;
        if (page == 2) return false;


        if (id == "side" || id == "position_preview" || id == "reset") return position;
        const bool main = setting<SelectSetting>("side").value() == 0;
        if (id.starts_with("main_")) return position && main;
        if (id.starts_with("off_")) return position && !main;


        if (position) return false;
        if (id == "animation" || id == "reset_animations") return true;

        static constexpr const char* tabs[]{"block", "attack", "combo"};
        const char* tab = tabs[std::min<size_t>(setting<SelectSetting>("animation").value(), 2)];
        const bool on = setting<BooleanSetting>(tab).value;

        if (id == "preview") return on;
        for (const char* other : tabs) {
            const std::string_view name = other;
            if (id == name) return name == tab;
            if (id.starts_with(name) && id.size() > name.size() && id[name.size()] == '_')
                return name == tab && on;
        }
        return true;
    }
    void on_action(std::string_view id) override {
        if (id == "reset") {

            for (const char* side : {"main", "off"})
                for (size_t i = 0; i < fields.size(); ++i)
                    setting<NumberSetting>(std::string(side) + '_' + fields[i]).set(HandSnapshot::vanilla[i]);
        } else if (id == "reset_animations") {


            const HandModule fresh;
            for (auto& entry : settings) {
                if (!entry.id.starts_with("block") && !entry.id.starts_with("attack")
                    && !entry.id.starts_with("combo")) continue;
                for (const auto& original : fresh.settings)
                    if (original.id == entry.id) entry.value = original.value;
            }
        }
    }

    HandSnapshot::Animation animation() const {
        HandSnapshot::Animation out{};
        out[0] = setting<BooleanSetting>("block").value ? 1.0f : 0.0f;
        out[1] = static_cast<float>(snapped("block_x"));
        out[2] = static_cast<float>(snapped("block_y"));
        out[3] = static_cast<float>(snapped("block_z"));
        out[4] = static_cast<float>(snapped("block_rx"));
        out[5] = static_cast<float>(snapped("block_ry"));
        out[6] = static_cast<float>(snapped("block_rz"));
        out[8] = static_cast<float>(snapped("block_speed"));
        out[9] = static_cast<float>(setting<SelectSetting>("block_type").value());
        out[10] = setting<BooleanSetting>("attack").value ? 1.0f : 0.0f;
        out[11] = static_cast<float>(snapped("attack_rx"));
        out[12] = static_cast<float>(snapped("attack_ry"));
        out[13] = static_cast<float>(snapped("attack_rz"));
        out[14] = static_cast<float>(snapped("attack_speed"));
        out[15] = static_cast<float>(setting<SelectSetting>("attack_type").value());
        out[16] = setting<BooleanSetting>("combo").value ? 1.0f : 0.0f;
        out[17] = static_cast<float>(snapped("combo_rx"));
        out[18] = static_cast<float>(snapped("combo_ry"));
        out[19] = static_cast<float>(snapped("combo_rz"));
        out[20] = static_cast<float>(snapped("combo_speed"));
        out[21] = static_cast<float>(setting<SelectSetting>("combo_type").value());
        if (const auto* manager = owner())
            if (const auto* aura = manager->find("killaura")) {
                out[22] = static_cast<float>(aura->setting<NumberSetting>("unblock_grace").value() / 1000);



                out[23] = aura->enabled() && aura->setting<SelectSetting>("combat_mode").value() == 1 ? 1.0f : 0.0f;
            }
        return out;
    }

    void sprite(hand::Sprite next) { if (next.valid()) sprite_ = std::move(next); }
    const hand::Sprite& sprite() const { return sprite_; }

    void polled(const hand::Poll& game) {
        drag_.game = game;
        drag_.wheel += game.wheel;
    }



    void chat_frame(const hand::Pointer& pointer, float delta, hand::Viewport view,
                    bool reduced, bool free = true) {
        const std::array target{pose("main"), pose("off")};
        const bool live = enabled() && view.valid();
        if (!live) {

            drag_.release();
            drag_.was_down = true;
            drag_.settle({HandSnapshot::vanilla, HandSnapshot::vanilla});
            drag_.outline = {};
            return;
        }

        if (!drag_.seeded) drag_.settle(target);
        const bool active = pointer.active && std::isfinite(pointer.x) && std::isfinite(pointer.y);
        const bool pressed = active && pointer.down && !drag_.was_down;
        drag_.was_down = !active || pointer.down;
        if (!active || !pointer.down) drag_.grabbed = -1;
        if (drag_.grabbed >= 0 && !drag_.game.drawn[drag_.grabbed]) drag_.grabbed = -1;
        const hand::Pixel mouse{pointer.x, pointer.y};



        drag_.hovered = -1;
        if (active && drag_.grabbed < 0) {
            float best = 0;
            for (int h = 0; h < 2; ++h) {
                if (!drag_.game.drawn[h]) continue;


                float distance = -1;
                if (drag_.game.boxed(h)) {
                    distance = hand::box_reach(view, drag_.game.box[h], mouse);
                } else {
                    const auto shown = drag_.shown(h);
                    const auto point = hand::centre(drag_.side(h), shown[0], shown[1], shown[2]);
                    const auto at = hand::project(view, point);
                    const float away = std::hypot(mouse.x - at.x, mouse.y - at.y);
                    if (away <= hand::radius(view, shown[6], point.z)) distance = away;
                }
                if (distance >= 0 && (drag_.hovered < 0 || distance < best)) {
                    drag_.hovered = h;
                    best = distance;
                }
            }
        }
        if (pressed && free && drag_.hovered >= 0) {


            const int h = drag_.grabbed = drag_.hovered;
            const auto point = hand::centre(drag_.side(h), target[h][0], target[h][1], target[h][2]);
            const auto at = hand::project(view, point);
            drag_.grab_offset = {mouse.x - at.x, mouse.y - at.y};
            drag_.grab_depth = point.z;
            drag_.last = mouse;
        }
        const float step = std::isfinite(delta) && delta > 0 ? std::min(delta, 0.05f) : 0;
        std::array sway_roll{0.0f, 0.0f}, sway_pitch{0.0f, 0.0f};
        if (drag_.grabbed >= 0) {
            const int h = drag_.grabbed;
            const auto point = hand::unproject(view, {mouse.x - drag_.grab_offset.x, mouse.y - drag_.grab_offset.y},
                                               drag_.grab_depth);
            const std::string side = sides[h];
            setting<NumberSetting>(side + "_x").set(point.x - drag_.side(h) * hand::anchor_x);
            setting<NumberSetting>(side + "_y").set(point.y - hand::anchor_y);


            if (step > 0) {
                const float vx = (mouse.x - drag_.last.x) / step / view.height;
                const float vy = (mouse.y - drag_.last.y) / step / view.height;
                sway_roll[h] = std::clamp(-vx * 9, -14.0f, 14.0f);
                sway_pitch[h] = std::clamp(vy * 6, -10.0f, 10.0f);
            }
            drag_.last = mouse;
        }
        const int wheeled = drag_.grabbed >= 0 ? drag_.grabbed : drag_.hovered;
        if (drag_.wheel != 0 && wheeled >= 0 && std::isfinite(drag_.wheel)) {
            auto& scale = setting<NumberSetting>(std::string(sides[wheeled]) + "_scale");
            scale.set(scale.value() * std::pow(1.1, static_cast<double>(drag_.wheel)));
        }
        drag_.wheel = 0;

        const std::array now{pose("main"), pose("off")};
        for (int h = 0; h < 2; ++h) {
            const float shows = !active || !drag_.game.drawn[h] ? 0.0f
                : h == drag_.grabbed ? 1.0f : h == drag_.hovered ? 0.6f : 0.28f;
            if (reduced) drag_.outline[h] = {shows, 0};
            else drag_.outline[h].update(shows, step, shows > drag_.outline[h].value ? 24.0f : 14.0f);
            auto& hand = drag_.hands[h];
            const float lift = h == drag_.grabbed ? 1.0f : h == drag_.hovered ? 0.35f : 0.0f;
            if (reduced) {

                for (size_t i = 0; i < hand::Drag::fields; ++i) hand.shown[i] = {now[h][i], 0};
                hand.lift = hand.sway_roll = hand.sway_pitch = {};
                continue;
            }

            const float follow = h == drag_.grabbed ? 38.0f : 16.0f;
            for (size_t i = 0; i < hand::Drag::fields; ++i) hand.shown[i].update(now[h][i], step, follow);
            hand.lift.update(lift, step, lift > hand.lift.value ? 20.0f : 13.0f);
            hand.sway_roll.update(sway_roll[h], step, 14);
            hand.sway_pitch.update(sway_pitch[h], step, 14);
        }
    }
    HandSnapshot snapshot(unsigned accent = 0x30D163) const {
        HandSnapshot out;
        out.enabled = enabled();
        if (enabled()) {
            out.animation = animation();
            out.effect = static_cast<int>(setting<SelectSetting>("effect").value());
            out.outline_arm = out.effect == 1 || out.effect == 2;
            out.effect_rgb = setting<ColorSetting>("aura_color").rgb();
            out.effect_size = static_cast<float>(snapped("aura_size"));
            out.glass_rgb = setting<ColorSetting>("glass_tint").resolve(accent);
            out.glass_frost = static_cast<float>(snapped("glass_frost"));
            out.glass_reflect = static_cast<float>(snapped("glass_reflect"));
            out.glass_thickness = static_cast<float>(snapped("glass_thickness"));
        }
        if (drag_.seeded && enabled()) {
            out.main = drag_.shown(0);
            out.off = drag_.shown(1);
            out.capture = drag_.capturing();
            out.outline_main = drag_.outline[0].value;
            out.outline_off = drag_.outline[1].value;
        } else {
            out.main = pose("main");
            out.off = pose("off");
        }
        return out;
    }

    HandSnapshot target() const {
        HandSnapshot out;
        out.enabled = enabled();
        out.main = pose("main");
        out.off = pose("off");
        return out;
    }
    const hand::Drag& drag() const { return drag_; }
};
}
