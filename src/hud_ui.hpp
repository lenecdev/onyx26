#pragma once
#include "onyx/api.h"
#include "modules/module_manager.hpp"
#include "modules/arraylist.hpp"
#include "modules/hud_info.hpp"
#include "now_playing/now_playing.hpp"
#include "ui/preferences.hpp"
#include "ui/plates.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
#include <unordered_map>

namespace onyx {




struct HudScaffoldRun {
    uint64_t serial{};
    int32_t blocks{};
    OnyxSprite icon{};
    ImTextureID atlas{};
    float bps{};
};


struct HudBedRun {
    uint64_t serial{}, broken{};
    bool mining{};
    float progress{};
};



struct HudExtras {
    const OnyxHudInfo* info = nullptr;
    const now_playing::Track* track = nullptr;
    ImTextureID cover = 0;
};
class HudUi {
public:
    using ScaffoldRun = HudScaffoldRun;
    using BedRun = HudBedRun;
    using Extras = HudExtras;
private:
    struct Surface {
        ImVec2 grab{};
        int snap_x = -1, snap_y = -1;
    };
    struct Row {
        std::string name, key;
        float fade;
        const OnyxHudEffect* effect = nullptr;
    };


    static constexpr std::array<const char*, 5> ids{"watermark", "keybinds", "targethud", "potions",
                                                    "notifications"};
    static constexpr std::array<const char*, 5> windows{"##onyx-watermark", "##onyx-keybinds",
                                                        "##onyx-targethud", "##onyx-potions",
                                                        "##onyx-notifications"};
    std::array<Surface, ids.size()> surfaces;

    static constexpr int list_slot = static_cast<int>(ids.size());
    static constexpr float list_row_height = 22, list_pad_x = 7, list_wave = 250;
    Surface list_surface;

    static constexpr int info_slot = list_slot + 1, player_slot = list_slot + 2;
    Surface info_surface, player_surface;



    std::array<ui::Motion, 4> item_x{}, item_shown{};
    bool items_placed{};
    int info_reorder = -1;
    float reorder_grab{};
    bool chat_right_was_down = true;


    bool info_menu{};
    ui::Rect menu_rect{};
    ui::Motion menu_presence;
    std::array<int, 4> menu_order{0, 1, 2, 3};
    ui::Motion info_presence, player_presence;


    std::array<ui::Motion, 4> bars{};
    std::array<float, 4> bar_goals{};
    float bar_clock{};
    uint32_t bar_random = 0x9e3779b9u;
    float bar_goal() {
        bar_random ^= bar_random << 13; bar_random ^= bar_random >> 17; bar_random ^= bar_random << 5;
        return .25f + .75f * float(bar_random & 0xffffu) / 65535.0f;
    }
    static constexpr float item_gap = 16, player_cover = 20, player_title_max = 220;
    static constexpr float bars_width = 4 * 3 + 3 * 2, bars_height = 12;
    ui::Motion player_span;


    ui::Motion info_grip;
    static constexpr float grip_width = 14;

    static constexpr float info_pad_x = 14;
    static constexpr unsigned ping_green = 0x3DDC84, ping_yellow = 0xFFC940, ping_red = 0xFF5252;

    std::unordered_map<std::string, ui::Motion> list_reveals;


    std::unordered_map<std::string, ui::Motion> key_reveals;


    struct EffectRow {
        OnyxHudEffect effect{};
        ui::Motion motion;
        bool present{};
    };
    std::unordered_map<int32_t, EffectRow> effect_rows;


    struct Particle { ImVec2 at, velocity; float life; };
    struct TargetState {
        bool valid{};
        int32_t id{};
        float hurt{};
        ui::Motion health;
        float trail{};
        float hold{};
        float flash{};
        float seen{};
        ui::Motion outcome;
        int verdict{};
        std::vector<Particle> particles;
        uint32_t random = 0x6d2b79f5u;


        float velocity() {
            random ^= random << 13; random ^= random >> 17; random ^= random << 5;
            return (float(random & 0xffffu) / 65535.0f - .5f) * 360;
        }
    } target_state;




    struct Combat {
        int32_t id{};


        float dealt{}, taken{};
        float target_hp{}, self_hp{};
    } combat;
    struct Outcome {
        bool label{}, bar{};
        int method{};
    };

    struct CardStyle { bool bold_name{}, particles{}, gradient_name{}; };


    struct Notice {
        std::string id, name;
        bool on{};
        std::chrono::steady_clock::time_point at;
        ui::Motion motion;
        const char* word = nullptr;
    };
    std::vector<Notice> notices;



    struct Counter {
        bool on{};
        uint64_t since{};
        int blocks{}, reference{};
        float bps{}, speed{};
        uint64_t speedSerial{};
        std::array<float,40> speedHistory{};
        size_t speedCount{}, speedNext{};


        OnyxSprite icon{};
        ImTextureID atlas{};
        ui::Motion motion, fill;
    } counter;



    struct BedProgress {
        bool on{}, seen{};
        uint64_t broken{};
        float progress{};
        ui::Motion motion, fill;
    } bed;
    static constexpr float notice_width = 200, notice_height = 30, counter_height = 40, notice_gap = 6;
    static constexpr float notice_line = 2, notice_slide = 16, counter_icon = 20;
    static constexpr float counter_bar_height = 4, counter_full = 64;
    OnyxHudTarget last_target{};
    float target_progress{};
    static bool usable_target(const OnyxHudTarget* target) {
        return target && target->valid && std::isfinite(target->health)
            && std::isfinite(target->max_health) && std::isfinite(target->hurt)
            && target->max_health > 0;
    }

    static constexpr float hud_inset = 1;
    static constexpr float target_width = 222, portrait_size = 40;
    static constexpr float target_padding = ui::plate_pad_x + hud_inset;

    static constexpr float target_pad_x = 9 + hud_inset;
    static constexpr float target_text_x = target_pad_x + portrait_size + ui::plate_pad_x;
    static constexpr float portrait_center_x = target_pad_x + portrait_size * .5f;
    static constexpr float target_hp_size = 14, target_row_gap = 3;
    static constexpr float target_hp_y = target_padding + 16 + target_row_gap;
    static constexpr float target_bar_y = target_hp_y + target_hp_size + target_row_gap;
    static constexpr float target_bar_height = 9;
    static constexpr float outcome_bar_gap = 4, outcome_bar_height = 4;
    static constexpr unsigned outcome_green = 0x3DDC84, outcome_red = 0xFF5252;
    static float target_height(bool outcome_bar) {
        return target_bar_y + target_bar_height
            + (outcome_bar ? outcome_bar_gap + outcome_bar_height : 0) + target_padding;
    }
    int chat_drag = -1;
    bool chat_was_down = true;
    static constexpr float header_height = 30 + 2 * hud_inset, margin = 10;
    static constexpr float watermark_pad_x = 8 + hud_inset;
    static constexpr float watermark_extra_padding_x = 2;
    static constexpr float text_size = 16, icon_width = 18, icon_left = watermark_pad_x;
    static constexpr float title_x = icon_left + icon_width + 6;
    static constexpr float command_size = 12;
    static constexpr float key_size = 18, key_text_size = 14, key_padding = 3;
    static float keycap_width(float text_width) {
        return std::max(key_size, text_width + 2 * key_padding);
    }








    static float face_size(const ui::Painter& p, ImFont* font, float design) {
        if (!font) return design;
        const float scale = std::clamp(ImGui::GetIO().DisplayFramebufferScale.x, 1.0f, 4.0f);
        return font->FontSize == ui::layout::raster_text(design, scale) ? p.native_size(font) : design;
    }





    static void gradient(const ui::Painter& p, int start, ui::Rect bounds,
                         const ui::Preferences& prefs) {
        if (bounds.width() <= 0) return;
        const auto a = ImGui::ColorConvertU32ToFloat4(p.rgb(prefs.hud_primary));
        const auto b = ImGui::ColorConvertU32ToFloat4(p.rgb(prefs.hud_secondary));
        const float phase = prefs.reduced ? 0 : float(std::fmod(ImGui::GetTime(), 4.0)) * IM_PI * .5f;
        for (int i = start; i < p.draw->VtxBuffer.Size; ++i) {
            auto& vertex = p.draw->VtxBuffer[i];
            const float t = .5f - .5f * std::cos(phase + (vertex.pos.x - bounds.min.x) / bounds.width() * IM_PI);
            const ImU32 colour = ImGui::ColorConvertFloat4ToU32(
                ImVec4(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, 1));
            vertex.col = (vertex.col & IM_COL32_A_MASK) | (colour & ~IM_COL32_A_MASK);
        }
    }









    static void font_text(const ui::Painter& p, ImFont* font, float size, ImVec2 at,
                          ImU32 color, const char* text) {
        p.face_text(font, size, at, text, color);
    }



    static void centered_font_text(const ui::Painter& p, ImFont* font, float size,
                                   ui::Rect bounds, ImU32 color, const char* text,
                                   const char* alignment_text = nullptr) {
        float top = FLT_MAX, bottom = -FLT_MAX;


        for (const char* cursor = alignment_text ? alignment_text : text; *cursor;) {
            unsigned codepoint;
            const int count = ImTextCharFromUtf8(&codepoint, cursor, nullptr);
            if (!count) break;
            cursor += count;
            const auto* glyph = font->FindGlyph(static_cast<ImWchar>(codepoint));
            if (!glyph || !glyph->Visible) continue;
            top = std::min(top, glyph->Y0);
            bottom = std::max(bottom, glyph->Y1);
        }
        if (top == FLT_MAX) return;
        const float y = (bounds.min.y + bounds.max.y) * .5f
            - (top + bottom) * .5f * size / font->FontSize;
        p.draw->PushClipRect(bounds.min, bounds.max, true);
        font_text(p, font, size, ImVec2(bounds.min.x, y), color, text);
        p.draw->PopClipRect();
    }



    static float snap_axis(float raw, float display, float size, int& anchor, bool flush = false) {



        constexpr float capture = 6, release = 10;
        const float inset = flush ? 0 : margin;
        if (display < size + 2 * inset) { anchor = -1; return inset; }
        const std::array<float, 5> positions{(display - size) * .5f, margin, display - margin - size,
                                             0, display - size};
        const int count = flush && display >= size + 2 * margin ? 5 : flush ? 0 : 3;
        if (anchor >= count) anchor = -1;
        if (anchor >= 0 && std::abs(raw - positions[anchor]) > release) anchor = -1;
        if (anchor < 0) {
            float nearest = capture;
            for (int i = 0; i < count; ++i) {
                const float distance = std::abs(raw - positions[i]);
                if (distance <= nearest) { nearest = distance; anchor = i; }
            }
        }
        if (anchor >= 0) return positions[anchor];
        return std::clamp(raw, inset, display - inset - size);
    }
    static float guide_axis(float min, float max, int anchor) {


        return anchor == 0 ? (min + max) * .5f : anchor == 1 || anchor == 3 ? min : anchor == 2 || anchor == 4 ? max : -1;
    }
    static void guides(ImVec2 at, const ui::Preferences& prefs) {


        const auto& io = ImGui::GetIO();
        ui::Painter p{ImGui::GetForegroundDrawList(), 1, nullptr, prefs.accent};
        if (at.x >= 0) {

            const float x = std::min(std::floor(at.x * io.DisplayFramebufferScale.x),
                                     std::floor(io.DisplaySize.x * io.DisplayFramebufferScale.x) - 1) / io.DisplayFramebufferScale.x;
            p.draw->AddRectFilled(ImVec2(x, 0), ImVec2(x + 1 / io.DisplayFramebufferScale.x, io.DisplaySize.y), p.accent_color(.55f));
        }
        if (at.y >= 0) {
            const float y = std::min(std::floor(at.y * io.DisplayFramebufferScale.y),
                                     std::floor(io.DisplaySize.y * io.DisplayFramebufferScale.y) - 1) / io.DisplayFramebufferScale.y;
            p.draw->AddRectFilled(ImVec2(0, y), ImVec2(io.DisplaySize.x, y + 1 / io.DisplayFramebufferScale.y), p.accent_color(.55f));
        }
    }
    static float visibility(const Module& module, const ui::Preferences& prefs) {
        return prefs.reduced ? (module.enabled() ? 1.0f : 0.0f) : module.visibility();
    }
    static std::string key_label(const KeyBind& bind) {
        auto label = bind.label();

        for (char& c : label) if (c >= 'a' && c <= 'z') c = char(c - 'a' + 'A');
        return label;
    }

    static std::string effect_label(const OnyxHudEffect& effect) {
        static constexpr std::array<const char*, 10> numerals{"I", "II", "III", "IV", "V",
                                                              "VI", "VII", "VIII", "IX", "X"};
        std::string label = effect.name;
        const int level = effect.amplifier + 1;
        label += ' ';
        label += level <= int(numerals.size()) ? numerals[level - 1] : std::to_string(level);
        return label;
    }


    static std::string effect_duration(const OnyxHudEffect& effect) {
        if (effect.infinite) return "**:**";
        const long total = long(std::max(0.0f, effect.seconds));
        char text[32];
        if (total >= 3600)
            std::snprintf(text, sizeof(text), "%ld:%02ld:%02ld", total / 3600, total / 60 % 60, total % 60);
        else
            std::snprintf(text, sizeof(text), "%ld:%02ld", total / 60, total % 60);
        return text;
    }
    static float rounding(ui::Rect r, const ui::Preferences& prefs) {

        return std::clamp(prefs.hud_rounding, 0.0f, std::max(0.0f, std::min(r.width(), r.height()) * .5f - 1));
    }
    static void plate(const ui::Painter& p, ui::Rect r, const ui::Preferences& prefs) {
        ui::plate_surface(p, r, p.glass, prefs.hud_background, prefs.hud_opacity,
                          rounding(r, prefs), prefs.hud_inherit || prefs.borders);
    }

    static void command_icon(const ui::Painter& p, ImVec2 at, unsigned color) {


        constexpr float scale = command_size / 20, k = 1.65685425f;
        for (int corner = 0; corner < 4; ++corner) {
            const auto point = [&](float x, float y) {
                for (int turn = 0; turn < corner; ++turn) {
                    const float previous_x = x;
                    x = 20 - y; y = previous_x;
                }
                return ImVec2(at.x + x * scale, at.y + y * scale);
            };
            p.draw->PathLineTo(point(16, 7));
            p.draw->PathBezierCubicCurveTo(point(16 + k, 7), point(19, 4 + k), point(19, 4));
            p.draw->PathBezierCubicCurveTo(point(19, 4 - k), point(16 + k, 1), point(16, 1));
            p.draw->PathBezierCubicCurveTo(point(16 - k, 1), point(13, 4 - k), point(13, 4));
        }
        p.draw->PathStroke(p.rgb(color), ImDrawFlags_Closed, 1.6f * scale);
    }
    static void potion_icon(const ui::Painter& p, ImVec2 at, unsigned color) {



        constexpr float scale = command_size / 20, radius = 6;
        const auto point = [&](float x, float y) { return ImVec2(at.x + x * scale, at.y + y * scale); };
        const float thickness = 1.6f * scale;
        const ImVec2 centre = point(10, 13);

        const float meet = std::asin(1.5f / radius);
        const float left = -IM_PI / 2 - meet, right = -IM_PI / 2 + meet;
        p.draw->PathLineTo(point(8.5f, 1.5f));
        p.draw->PathArcTo(centre, radius * scale, left, right - 2 * IM_PI, 24);
        p.draw->PathLineTo(point(11.5f, 1.5f));
        p.draw->PathStroke(p.rgb(color), ImDrawFlags_None, thickness);
        p.draw->AddLine(point(7, 1.5f), point(13, 1.5f), p.rgb(color), thickness);
        p.draw->AddLine(point(5, 13), point(15, 13), p.rgb(color), thickness);
    }


    static float outcome_score(int method, float self_hp, float target_hp, float dealt, float taken) {
        switch (method) {
        case 0: return self_hp + target_hp > 0 ? (self_hp - target_hp) / (self_hp + target_hp) : 0;
        case 1: return dealt + taken > 1e-3f ? (dealt - taken) / (dealt + taken) : 0;
        default: {



            constexpr float floor = .5f;
            const float mine = target_hp / std::max(dealt, floor), theirs = self_hp / std::max(taken, floor);
            return mine + theirs > 0 ? (theirs - mine) / (theirs + mine) : 0;
        }
        }
    }
    void target_card(const ui::Painter& p, ui::Rect card, const ui::Preferences& prefs,
                     const OnyxHudTarget& target, ImTextureID portrait, ImFont* label_face,
                     ImFont* name_face, Outcome outcome, CardStyle style) {
        const ImVec2 at = card.min;
        const float dt = std::clamp(ImGui::GetIO().DeltaTime, 0.0f, .05f);
        const float ratio = std::clamp(target.health / target.max_health, 0.0f, 1.0f);
        const float target_hp = target.health + std::max(0.0f, target.absorption);
        const float self_hp = std::max(0.0f, target.self_health) + std::max(0.0f, target.self_absorption);
        auto& state = target_state;
        const bool fresh = !state.valid || state.id != target.id;
        if (fresh) {


            state = {};
            state.valid = true;
            state.id = target.id;
            state.health.value = prefs.reduced ? ratio : 0;
            state.trail = state.seen = ratio;
        }
        if (combat.id != target.id) combat = {target.id};




        if (fresh) {
            combat.target_hp = target_hp;
            combat.self_hp = self_hp;
        }
        if (ratio < state.seen - 1e-4f) { state.flash = 1; state.hold = .35f; }
        if (ratio > state.trail) state.trail = ratio;
        state.seen = ratio;
        constexpr float window = 4;
        const float decay = std::exp(-dt / window);
        combat.dealt = combat.dealt * decay + std::max(0.0f, combat.target_hp - target_hp) / window;
        combat.taken = combat.taken * decay + std::max(0.0f, combat.self_hp - self_hp) / window;
        combat.target_hp = target_hp;
        combat.self_hp = self_hp;
        const float score = std::clamp(outcome_score(outcome.method, self_hp, target_hp, combat.dealt, combat.taken), -1.0f, 1.0f);
        if (prefs.reduced) {
            state.health = {ratio, 0};
            state.trail = ratio;
            state.flash = state.hold = 0;
            state.outcome = {score, 0};
            state.particles.clear();
        } else {
            state.health.update(ratio, dt, 18);
            if (state.hold > 0) state.hold = std::max(0.0f, state.hold - dt);
            else state.trail = std::max(ratio, state.trail + (ratio - state.trail) * (1 - std::exp(-6 * dt)));
            state.flash *= std::exp(-9 * dt);
            state.outcome.update(score, dt, 8);
        }
        if (!style.particles || prefs.reduced) state.particles.clear();
        else {
            for (auto& particle : state.particles) {
                particle.life -= dt;
                particle.at.x += particle.velocity.x * dt;
                particle.at.y += particle.velocity.y * dt;
                particle.velocity.x *= std::exp(-3.08f * dt);
                particle.velocity.y *= std::exp(-3.08f * dt);
            }
            std::erase_if(state.particles, [](const Particle& particle) { return particle.life <= 0; });


            if (!fresh && target.hurt > state.hurt + .5f && state.particles.size() <= 49)
                for (int i = 0; i < 7; ++i)
                    state.particles.push_back({ImVec2(portrait_center_x, card.height() * .5f),
                                               ImVec2(state.velocity(), state.velocity()), 2});
        }
        state.hurt = target.hurt;
        const float fill_ratio = std::clamp(state.health.value, 0.0f, 1.0f);
        const float text_x = at.x + target_text_x;
        const float content_right = card.max.x - target_pad_x;


        const ImVec2 name_at(text_x, at.y + target_padding);
        const int name_start = p.draw->VtxBuffer.Size;
        if (style.bold_name && name_face) {


            p.draw->PushClipRect(name_at, ImVec2(std::max(text_x, content_right), name_at.y + text_size), true);
            font_text(p, name_face, face_size(p, name_face, text_size), name_at, p.white(), target.name);
            p.draw->PopClipRect();
        } else {
            p.label(name_at, content_right, target.name, 1, text_size);
        }


        if (style.gradient_name) gradient(p, name_start, card, prefs);
        char health[48];
        std::snprintf(health, sizeof(health), "%.1f HP", double(target.health));
        const ImU32 fill_color = p.rgb(prefs.hud_primary);
        const float hp_y = at.y + target_hp_y;
        float hp_right = content_right;
        if (outcome.label) {


            const float v = state.outcome.value;
            if (v > .12f) state.verdict = 1;
            else if (v < -.12f) state.verdict = -1;
            else if (std::abs(v) < .08f) state.verdict = 0;
            const char* word = state.verdict > 0 ? "Winning" : state.verdict < 0 ? "Losing" : "Even";
            const unsigned tint = state.verdict > 0 ? outcome_green : state.verdict < 0 ? outcome_red : prefs.hud_secondary;
            const float word_size = face_size(p, label_face, target_hp_size);
            const float width = label_face->CalcTextSizeA(word_size, FLT_MAX, 0, word).x;
            const float x = std::max(text_x, content_right - width);
            p.draw->PushClipRect(ImVec2(x, at.y), ImVec2(content_right, card.max.y), true);
            font_text(p, label_face, word_size, ImVec2(x, hp_y), p.rgb(tint), word);
            p.draw->PopClipRect();
            hp_right = x - ui::plate_pad_x;
        }
        p.draw->PushClipRect(ImVec2(text_x, at.y), ImVec2(std::max(text_x, hp_right), card.max.y), true);
        p.tinted_text(ImVec2(text_x, hp_y), health, p.rgb(prefs.hud_secondary, .85f), target_hp_size);
        p.draw->PopClipRect();
        const float bar_y = at.y + target_bar_y;
        const ui::Rect bar{ImVec2(text_x, bar_y), ImVec2(content_right, bar_y + target_bar_height)};
        const float bar_radius = target_bar_height * .5f;
        p.draw->AddRectFilled(bar.min, bar.max, p.color(0, 0, 0, .45f), bar_radius);

        const float trail = bar.width() * std::clamp(state.trail, 0.0f, 1.0f);
        if (trail > fill_ratio * bar.width())
            p.draw->AddRectFilled(bar.min, ImVec2(bar.min.x + trail, bar.max.y), p.rgb(prefs.hud_primary, .35f), bar_radius);
        const float fill = bar.width() * fill_ratio;
        if (fill > 0) {
            p.draw->AddRectFilled(bar.min, ImVec2(bar.min.x + fill, bar.max.y), fill_color, bar_radius);
            if (state.flash > .01f)
                p.draw->AddRectFilled(bar.min, ImVec2(bar.min.x + fill, bar.max.y), p.white(.6f * state.flash), bar_radius);
        }
        if (outcome.bar) {


            const float y = bar.max.y + outcome_bar_gap;
            const ui::Rect track{ImVec2(text_x, y), ImVec2(content_right, y + outcome_bar_height)};
            const float radius = outcome_bar_height * .5f;
            p.draw->AddRectFilled(track.min, track.max, p.color(0, 0, 0, .45f), radius);
            const float centre = (track.min.x + track.max.x) * .5f, half = track.width() * .5f;
            const float v = std::clamp(state.outcome.value, -1.0f, 1.0f);
            const float reach = half * std::abs(v);
            if (reach > .5f) {
                const ui::Rect fill_rect = v > 0
                    ? ui::Rect{ImVec2(centre, track.min.y), ImVec2(centre + reach, track.max.y)}
                    : ui::Rect{ImVec2(centre - reach, track.min.y), ImVec2(centre, track.max.y)};
                p.draw->AddRectFilled(fill_rect.min, fill_rect.max, p.rgb(v > 0 ? outcome_green : outcome_red), radius);
            }
            p.draw->AddRectFilled(ImVec2(centre - .5f, track.min.y - 1), ImVec2(centre + .5f, track.max.y + 1), p.white(.5f));
        }
        if (!state.particles.empty()) {


            p.draw->PushClipRect(ImVec2(0, 0), ImGui::GetIO().DisplaySize, false);
            for (const auto& particle : state.particles) {
                const ImVec2 centre(at.x + particle.at.x, at.y + particle.at.y);
                const float life = particle.life * .5f;
                for (int layer = 3; layer > 0; --layer)
                    p.draw->AddCircleFilled(centre, (1.0f + layer * 1.5f) * life,
                        p.rgb(prefs.hud_primary, life * .11f), 12);
            }
            p.draw->PopClipRect();
        }
        const float hurt = prefs.reduced ? 0 : std::clamp(target.hurt / 8, 0.0f, 1.25f);
        const float size = portrait_size * (1 - hurt / 15);


        const float aspect = std::isfinite(target.face_aspect) && target.face_aspect > 0 ? target.face_aspect : 1;
        const float width = aspect >= 1 ? size : size * aspect;
        const float height = aspect >= 1 ? size / aspect : size;
        const ImVec2 inset((portrait_size - width) * .5f, (portrait_size - height) * .5f);
        const float head_y = at.y + (card.height() - portrait_size) * .5f;
        const ui::Rect head{ImVec2(at.x + target_pad_x + inset.x, head_y + inset.y),
                            ImVec2(at.x + target_pad_x + portrait_size - inset.x,
                                   head_y + portrait_size - inset.y)};
        const float radius = rounding(head, prefs);
        const auto tint = p.color(1, 1 - hurt * .5f, 1 - hurt * .5f);
        if (portrait) {
            const ImVec2 uv_min(target.face_u0, target.face_v0), uv_max(target.face_u1, target.face_v1);
            p.draw->AddImageRounded(portrait, head.min, head.max, uv_min, uv_max, tint, radius);


            if (target.player)
                p.draw->AddImageRounded(portrait, head.min, head.max, ImVec2(uv_min.x + .5f, uv_min.y),
                                        ImVec2(uv_max.x + .5f, uv_max.y), tint, radius);
        } else {

            p.draw->AddRectFilled(head.min, head.max, p.rgb(prefs.hud_primary, .1f), radius);
        }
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
    static bool bed_setting(ModuleManager& modules, const char* id) {
        const auto* module = modules.find("notifications");
        return module && module->enabled() && module->setting<BooleanSetting>(id).value;
    }
    static bool counting(ModuleManager& modules) {
        const auto* module = modules.find("notifications");
        const auto* scaffold = modules.find("scaffold");
        return module && module->enabled() && scaffold && scaffold->enabled()
            && module->setting<BooleanSetting>("scaffold_counter").value;
    }



    void follow_notices(ModuleManager& modules, const ScaffoldRun& run, const BedRun& bed_run,
                        const ui::Preferences& prefs) {
        const float dt = ImGui::GetIO().DeltaTime;
        const auto* module = modules.find("notifications");
        auto arrived = modules.take_toasts();
        if (module && module->enabled()) for (auto& toast : arrived) {
            auto same = std::find_if(notices.begin(), notices.end(),
                                     [&](const Notice& n) { return n.id == toast.id; });
            if (same == notices.end()) {
                notices.push_back({std::move(toast.id), std::move(toast.name), toast.on, toast.at, {}, toast.word});
                continue;
            }
            same->name=std::move(toast.name);same->word=toast.word;
            same->on = toast.on;
            same->at = toast.at;
        }
        if (bed_run.serial) {
            if (bed.seen && bed_run.broken > bed.broken && bed_setting(modules, "bed_broken")) {
                std::erase_if(notices, [](const Notice& n) { return n.id == "bedbreaker:bed"; });
                notices.push_back({"bedbreaker:bed", "BedBreaker", true, std::chrono::steady_clock::now(), {}, "Bed broken"});
            }
            bed.seen = true;
            bed.broken = bed_run.broken;
        } else {
            bed.seen = false;
        }
        const double lifetime = module ? module->setting<NumberSetting>("duration").value() / 1000 : 1.5;
        const size_t limit = module ? size_t(std::max(1.0, module->setting<NumberSetting>("max").value())) : 5;
        const auto now = std::chrono::steady_clock::now();
        size_t live = 0;

        for (auto it = notices.rbegin(); it != notices.rend(); ++it) {
            const bool fresh = std::chrono::duration<double>(now - it->at).count() < lifetime;
            const float goal = fresh && live < limit ? 1.0f : 0.0f;
            if (goal > 0) ++live;
            if (prefs.reduced) it->motion = {goal, 0};
            else it->motion.update(goal, dt, 16);
        }
        std::erase_if(notices, [](const Notice& n) { return n.motion.value <= 0 && n.motion.velocity == 0; });
        const bool active = counting(modules);
        if (active && !counter.on) {
            counter.since = run.serial;
            counter.reference = 0;
            counter.bps=counter.speed=0;counter.speedSerial=0;
            counter.speedCount=counter.speedNext=0;counter.speedHistory.fill(0);
            counter.icon = {};
            counter.atlas = 0;
        }
        counter.on = active;
        const bool shown = active && run.serial > counter.since;
        if (shown) {
            counter.blocks = std::max(0, int(run.blocks));
            if(run.serial!=counter.speedSerial) {
                counter.speedSerial=run.serial;
                counter.bps=std::isfinite(run.bps)?std::max(0.f,run.bps):0;
                counter.speedHistory[counter.speedNext]=counter.bps;
                counter.speedNext=(counter.speedNext+1)%counter.speedHistory.size();
                counter.speedCount=std::min(counter.speedCount+1,counter.speedHistory.size());
            }


            counter.reference = std::max(counter.reference, counter.blocks);
            counter.icon = run.icon;
            counter.atlas = run.icon.valid ? run.atlas : 0;
        }
        counter.speed+=(counter.bps-counter.speed)*(-std::expm1(-std::max(0.f,dt)/.12f));
        const float fraction = float(counter.blocks) / std::max(float(counter.reference), counter_full);
        if (prefs.reduced) {
            counter.motion = {shown ? 1.0f : 0.0f, 0};
            counter.fill = {fraction, 0};
        } else {
            counter.motion.update(shown ? 1.0f : 0.0f, dt, 16);
            counter.fill.update(fraction, dt, 14);
        }
        bed.on = bed_run.mining && bed_setting(modules, "bed_progress");
        if (bed.on) bed.progress = std::clamp(bed_run.progress, 0.0f, 1.0f);

        if (bed.on && bed.motion.value <= 0) bed.fill = {bed.progress, 0};
        if (prefs.reduced) {
            bed.motion = {bed.on ? 1.0f : 0.0f, 0};
            bed.fill = {bed.progress, 0};
        } else {
            bed.motion.update(bed.on ? 1.0f : 0.0f, dt, 16);
            bed.fill.update(bed.progress, dt, 14);
        }
    }
    bool notices_showing() const { return counter.motion.value > 0 || bed.motion.value > 0 || !notices.empty(); }


    void draw_notices(const Module& module, ui::Rect anchor, const ui::Preferences& prefs, ui::Glass glass,
                      float alpha, bool chat, ImFont* key_face) {
        const auto& io = ImGui::GetIO();
        const ImVec2 display = io.DisplaySize;
        const bool up = (anchor.min.y + anchor.max.y) * .5f > display.y * .5f;

        const float side = (anchor.min.x + anchor.max.x) * .5f > display.x * .5f ? 1.0f : -1.0f;
        const double lifetime = module.setting<NumberSetting>("duration").value() / 1000;
        const auto now = std::chrono::steady_clock::now();
        float cursor = up ? anchor.max.y : anchor.min.y;
        ImDrawList* draw = ImGui::GetWindowDrawList();
        draw->PushClipRect(ImVec2(0, 0), display, false);


        const auto place = [&](float height, float presence, ui::Rect& r) {
            const float ease = presence * presence * (3 - 2 * presence);
            const float dx = prefs.reduced ? 0 : side * notice_slide * (1 - ease);
            const float top = up ? cursor - height : cursor;
            r = {ImVec2(anchor.min.x + dx, top), ImVec2(anchor.max.x + dx, top + height)};
            cursor += (up ? -1 : 1) * (height + notice_gap) * std::clamp(presence, 0.0f, 1.0f);
            return ease;
        };
        const float pad = watermark_pad_x;
        if (counter.motion.value > 0) {
            ui::Rect r;
            const float ease = place(counter_height, counter.motion.value, r);
            const ui::Painter ink{draw, alpha * ease, nullptr, prefs.accent, glass, prefs.hud_opacity};
            plate(ink, r, prefs);
            const int low = int(module.setting<NumberSetting>("low_warning").value());

            const float danger = low > 0 && counter.blocks < low ? 1 - float(counter.blocks) / float(low)
                : counter.blocks == 0 ? 1.0f : 0.0f;
            const unsigned tint = mix(prefs.accent, outcome_red, danger);
            const float icon_y = (r.min.y + r.max.y - counter_icon) * .5f;
            const ui::Rect icon{ImVec2(r.min.x + pad, icon_y), ImVec2(r.min.x + pad + counter_icon, icon_y + counter_icon)};
            if (counter.atlas && counter.icon.valid)
                ink.draw->AddImage(counter.atlas, icon.min, icon.max, ImVec2(counter.icon.u0, counter.icon.v0),
                                   ImVec2(counter.icon.u1, counter.icon.v1), ink.rgb(counter.icon.tint ? counter.icon.tint : 0xFFFFFF));
            else
                ink.draw->AddRect(icon.min, icon.max, ink.rgb(prefs.hud_secondary, .25f), 3);
            const float text_x = icon.max.x + 8, right = r.max.x - pad;
            char text[32];
            std::snprintf(text, sizeof(text), counter.blocks == 1 ? "%d block" : "%d blocks", counter.blocks);
            const bool speedShown=module.setting<BooleanSetting>("scaffold_bps").value;
            float labelRight=right;
            if(speedShown) {
                const bool graph=module.setting<BooleanSetting>("scaffold_speed_graph").value;
                const float graphWidth=graph?34.f:0.f;
                const float speedRight=right-(graph?graphWidth+7:0);
                char speedText[32];std::snprintf(speedText,sizeof(speedText),"%.1f BPS",counter.speed);
                const float size=11, speedWidth=ink.face(size)->CalcTextSizeA(size,FLT_MAX,0,speedText).x;
                labelRight=speedRight-speedWidth-9;
                centered_font_text(ink,ink.face(size),size,{{speedRight-speedWidth,r.min.y+5},{speedRight,r.min.y+23}},
                                   ink.rgb(0x99999F),speedText);
                if(graph && counter.speedCount>1) {
                    const float gx=right-graphWidth,gy=r.min.y+9,gh=11;
                    float maximum=8;
                    for(size_t j=0;j<counter.speedCount;++j)maximum=std::max(maximum,counter.speedHistory[j]);
                    std::array<ImVec2,40> points{};
                    const size_t first=(counter.speedNext+counter.speedHistory.size()-counter.speedCount)%counter.speedHistory.size();
                    for(size_t j=0;j<counter.speedCount;++j) {
                        const float value=counter.speedHistory[(first+j)%counter.speedHistory.size()];
                        points[j]={gx+graphWidth*float(j)/float(counter.speedCount-1),gy+gh*(1-value/maximum)};
                    }
                    draw->AddLine({gx,gy+gh},{right,gy+gh},ink.rgb(0x99999F,.2f),1);
                    draw->AddPolyline(points.data(),int(counter.speedCount),ink.rgb(0x99999F,.85f),0,1.2f);
                }
            }
            centered_font_text(ink, ink.face(text_size), text_size, {{text_x, r.min.y + 5}, {labelRight, r.min.y + 23}},
                               danger > 0 ? ink.rgb(mix(0xFFFFFF, outcome_red, danger)) : ink.white(), text);
            const ui::Rect bar{ImVec2(text_x, r.min.y + 27), ImVec2(right, r.min.y + 27 + counter_bar_height)};
            const float radius = counter_bar_height * .5f;
            ink.draw->AddRectFilled(bar.min, bar.max, ink.color(0, 0, 0, .45f), radius);
            const float fill = bar.width() * std::clamp(counter.fill.value, 0.0f, 1.0f);
            if (fill > .5f)
                ink.draw->AddRectFilled(bar.min, ImVec2(bar.min.x + fill, bar.max.y), ink.rgb(tint), radius);
        }
        if (bed.motion.value > 0) {
            ui::Rect r;
            const float ease = place(counter_height, bed.motion.value, r);
            const ui::Painter ink{draw, alpha * ease, nullptr, prefs.accent, glass, prefs.hud_opacity};
            plate(ink, r, prefs);
            const float left = r.min.x + pad, right = r.max.x - pad;
            char percent[8];
            std::snprintf(percent, sizeof(percent), "%d%%", int(std::lround(std::clamp(bed.fill.value, 0.0f, 1.0f) * 100)));
            const float percent_width = key_face->CalcTextSizeA(key_text_size, FLT_MAX, 0, percent).x;
            const float percent_x = std::max(left, right - percent_width);
            centered_font_text(ink, key_face, key_text_size, {{percent_x, r.min.y + 5}, {right, r.min.y + 23}},
                               ink.accent_color(), percent);
            centered_font_text(ink, ink.face(text_size), text_size,
                {{left, r.min.y + 5}, {std::max(left, percent_x - 8), r.min.y + 23}}, ink.white(), "Breaking bed");
            const ui::Rect bar{ImVec2(left, r.min.y + 27), ImVec2(right, r.min.y + 27 + counter_bar_height)};
            const float radius = counter_bar_height * .5f;
            ink.draw->AddRectFilled(bar.min, bar.max, ink.color(0, 0, 0, .45f), radius);
            const float fill = bar.width() * std::clamp(bed.fill.value, 0.0f, 1.0f);
            if (fill > .5f)
                ink.draw->AddRectFilled(bar.min, ImVec2(bar.min.x + fill, bar.max.y), ink.accent_color(), radius);
        }

        for (auto it = notices.rbegin(); it != notices.rend(); ++it) {
            ui::Rect r;
            const float ease = place(notice_height, it->motion.value, r);
            if (ease <= 0) continue;
            const ui::Painter ink{draw, alpha * ease, nullptr, prefs.accent, glass, prefs.hud_opacity};
            plate(ink, r, prefs);
            const ImU32 state = it->on ? ink.accent_color() : ink.rgb(outcome_red);
            const char* word = it->word ? it->word : it->on ? "Enabled" : "Disabled";
            const float right = r.max.x - pad;
            const float word_width = key_face->CalcTextSizeA(key_text_size, FLT_MAX, 0, word).x;
            const float word_x = std::max(r.min.x + pad, right - word_width);
            const float text_bottom = r.max.y - notice_line;
            centered_font_text(ink, key_face, key_text_size, {{word_x, r.min.y}, {right, text_bottom}}, state, word);
            centered_font_text(ink, ink.face(text_size), text_size,
                {{r.min.x + pad, r.min.y}, {std::max(r.min.x + pad, word_x - 8), text_bottom}}, ink.white(), it->name.c_str());

            const float left = lifetime > 0 ? std::clamp(1 - float(std::chrono::duration<double>(now - it->at).count() / lifetime), 0.0f, 1.0f) : 0;
            const float inset = std::max(pad, rounding(r, prefs));
            const float y = r.max.y - hud_inset - notice_line - 1;
            const float width = (r.width() - 2 * inset) * left;
            if (width > .5f)
                ink.draw->AddRectFilled(ImVec2(r.min.x + inset, y), ImVec2(r.min.x + inset + width, y + notice_line),
                                        it->on ? ink.accent_color(.7f) : ink.rgb(outcome_red, .7f), notice_line * .5f);
        }


        if (chat && !notices_showing()) {
            const ui::Painter ink{draw, alpha * .75f, nullptr, prefs.accent, glass, prefs.hud_opacity};
            plate(ink, anchor, prefs);
            centered_font_text(ink, ink.face(text_size), text_size,
                {{anchor.min.x + pad, anchor.min.y}, {anchor.max.x - pad, anchor.max.y}},
                ink.rgb(prefs.hud_secondary), "Notifications");
        }
        draw->PopClipRect();
    }
public:

    bool chat_dragging() const { return chat_drag >= 0 || info_reorder >= 0; }
    bool target_visible(ModuleManager& modules, const OnyxHudTarget* target = nullptr) const {
        const auto* module = modules.find("targethud");
        return module && ((module->enabled() && usable_target(target))
            || (!ui::preferences(modules).reduced && last_target.valid && target_progress > 0));
    }
    bool active(ModuleManager& modules, bool target_allowed, const OnyxHudTarget* target = nullptr,
                bool chat = false) const {
        const auto prefs = ui::preferences(modules);
        for (const auto* id : {"watermark", "keybinds", "potions"})
            if (const auto* module = modules.find(id); module && visibility(*module, prefs) > 0) return true;
        if (const auto* list = dynamic_cast<const ArrayListModule*>(modules.find("arraylist"));
            list && visibility(*list, prefs) > 0) {
            if (chat || !list_reveals.empty()) return true;
            for (const auto& candidate : modules.all())
                if (candidate->enabled() && list->listed(*candidate)) return true;
        }
        if (const auto* hud = modules.find("hud"); hud && visibility(*hud, prefs) > 0
            && (hud->setting<BooleanSetting>("info").value || hud->setting<BooleanSetting>("player").value))
            return true;

        if (const auto* module = modules.find("notifications"); module && visibility(*module, prefs) > 0
            && (chat || notices_showing() || modules.toasts_waiting() || counting(modules) || bed.on)) return true;
        return target_allowed && target_visible(modules, target);
    }




    void draw(ModuleManager& modules, bool visible, bool target_allowed, float reveal, ui::Glass glass,
              ImFont* heading, ui::Sprite logo, const OnyxInput* chat = nullptr,
              const OnyxHudTarget* target = nullptr, ImTextureID portrait = 0, ImFont* key_font = nullptr,
              ImTextureID effect_atlas = 0, const OnyxHudEffect* effects = nullptr, uint32_t effect_count = 0,
              const ScaffoldRun& scaffold_run = {}, const BedRun& bed_run = {}, const Extras& extras = {}) {
        const auto& io = ImGui::GetIO();
        const ImVec2 display = io.DisplaySize;
        reveal = std::clamp(reveal, 0.0f, 1.0f);
        follow_notices(modules, scaffold_run, bed_run, ui::preferences(modules));



        if (target && combat.id && target->combat_id != combat.id) combat = {};
        if (!visible || display.x < 120 || display.y < 60) {
            chat_drag = -1;
            chat_was_down = true;
            chat_right_was_down = true;
            info_reorder = -1;
            info_menu = false;
            target_state = {};
            last_target = {};
            target_progress = 0;
            return;
        }
        if (!target_allowed) {
            target_state = {};
            last_target = {};
            target_progress = 0;
            target = nullptr;
            if (chat_drag == 2) chat_drag = -1;
        }


        bool chat_pressed = chat && chat->mouse_left && !chat_was_down;
        if (!chat || !chat->mouse_left) { chat_drag = -1; info_reorder = -1; }
        chat_was_down = !chat || chat->mouse_left;
        const bool right_pressed = chat && chat->mouse_right && !chat_right_was_down;
        chat_right_was_down = !chat || chat->mouse_right;
        if (!chat) info_menu = false;

        if (chat_pressed && menu_press(modules, ImVec2(chat->mouse_x / io.DisplayFramebufferScale.x,
                                                       chat->mouse_y / io.DisplayFramebufferScale.y)))
            chat_pressed = false;
        const ImVec2 mouse = chat ? ImVec2(chat->mouse_x / io.DisplayFramebufferScale.x,
                                          chat->mouse_y / io.DisplayFramebufferScale.y) : ImVec2{};
        const auto prefs = ui::preferences(modules);
        const auto* target_module = modules.find("targethud");
        const bool target_live = target_module && target_module->enabled() && usable_target(target);
        if (usable_target(target) && target_module && (target_module->enabled() || last_target.valid)) {
            last_target = *target;
            last_target.texture_view = 0;
            last_target.name[sizeof(last_target.name) - 1] = '\0';
        } else {
            last_target.hurt = std::max(0.0f, last_target.hurt - io.DeltaTime * 20);
        }



        const float fade_seconds = target_module
            ? static_cast<float>(target_module->setting<NumberSetting>("fade_time").value() / 1000)
            : ui::layout::target_fade_seconds;
        target_progress = prefs.reduced || fade_seconds <= 0 ? (target_live ? 1.0f : 0.0f)
            : std::clamp(target_progress + (target_live ? 1 : -1) * io.DeltaTime / fade_seconds, 0.0f, 1.0f);
        if (target_progress <= 0) { last_target = {}; target_state = {}; }
        const float target_alpha = target_progress * target_progress * (3 - 2 * target_progress);
        if (!prefs.hud_blur) glass = {};
        ImVec2 snap_guides(-1, -1);
        for (size_t index = 0; index < surfaces.size(); ++index) {
            const bool watermark = index == 0, targethud = index == 2, potions = index == 3;
            const bool notifications = index == 4;
            auto* module = modules.find(ids[index]);
            if (targethud && !target_live && chat_drag == static_cast<int>(index)) chat_drag = -1;
            if (targethud && (!module || !last_target.valid || target_alpha <= 0)) continue;
            if (!module || !module->enabled()) {
                if (chat_drag == static_cast<int>(index)) chat_drag = -1;
                if (!module) continue;
            }
            float alpha = (targethud ? target_alpha : visibility(*module, prefs)) * reveal;
            if (alpha <= 0) continue;
            auto& state = surfaces[index];

            const bool compact = watermark || targethud || notifications
                || module->setting<SelectSetting>("mode").value() == 0;
            const bool keys_right = !watermark && !targethud && !notifications
                && module->setting<SelectSetting>("key_side").value() == 1;
            const float keys_pad_x = (compact ? 10 : 12) + hud_inset, keys_pad_y = (compact ? 4 : 8) + hud_inset;
            const float keys_header_height = (compact ? 30 : 38) + 2 * hud_inset, row_height = compact ? 22 : 26;
            const float keys_icon_width = compact ? 18 : 20, key_gap = compact ? 6 : 8;
            const float keys_title_x = keys_pad_x + keys_icon_width + key_gap;
            const char* title = watermark ? "Onyx Client" : potions ? "Potions" : "Keybinds";
            const ui::Painter measure{ImGui::GetBackgroundDrawList(), 1};
            ImFont* title_face = heading ? heading : measure.face(text_size);
            ImFont* key_face = key_font ? key_font : title_face;
            const float title_face_size = face_size(measure, title_face, text_size);
            const float key_face_size = face_size(measure, key_face, key_text_size);
            const float title_width = title_face->CalcTextSizeA(title_face_size, FLT_MAX, 0, title).x;
            const float header_width = notifications ? notice_width + ((counter.motion.value>0 && module->setting<BooleanSetting>("scaffold_bps").value)?50.f:0.f) : targethud ? target_width : watermark
                ? title_x + title_width + watermark_pad_x + 2 * watermark_extra_padding_x : keys_title_x + title_width + keys_pad_x;
            const Outcome outcome = targethud ? Outcome{module->setting<BooleanSetting>("outcome_label").value,
                                                       module->setting<BooleanSetting>("outcome_bar").value,
                                                       int(module->setting<SelectSetting>("outcome_by").value())}
                                              : Outcome{};
            const CardStyle card_style = targethud
                ? CardStyle{module->setting<BooleanSetting>("bold_name").value,
                            module->setting<BooleanSetting>("particles").value,
                            module->setting<BooleanSetting>("gradient_name").value}
                : CardStyle{};
            const float fixed_height = notifications ? notice_height : targethud ? target_height(outcome.bar)
                : watermark ? header_height : keys_header_height;
            float width = header_width;
            std::vector<Row> rows;
            float body_reveal = 0;



            bool settled = true;
            if (potions) {


                for (auto& [id, row] : effect_rows) row.present = false;
                for (uint32_t i = 0; effects && i < effect_count; ++i) {
                    auto& row = effect_rows[effects[i].id];
                    row.effect = effects[i];
                    row.present = true;
                }
                std::vector<EffectRow*> ordered;
                for (auto it = effect_rows.begin(); it != effect_rows.end();) {
                    auto& row = it->second;
                    const float goal = row.present && module->enabled() ? 1.0f : 0.0f;
                    if (prefs.reduced) row.motion = {goal, 0};
                    else row.motion.update(goal, io.DeltaTime);
                    if (!row.present && row.motion.value <= 0) { it = effect_rows.erase(it); continue; }
                    ordered.push_back(&row);
                    ++it;
                }


                std::sort(ordered.begin(), ordered.end(),
                          [](const EffectRow* a, const EffectRow* b) { return a->effect.id < b->effect.id; });
                for (const auto* row : ordered) {
                    const float fade = std::clamp(row->motion.value, 0.0f, 1.0f);
                    if (fade <= 0) continue;
                    body_reveal = std::max(body_reveal, fade);
                    rows.push_back({effect_label(row->effect), effect_duration(row->effect), fade, &row->effect});
                    const float row_width = key_size + key_gap + measure.measure(rows.back().name.c_str(), text_size)
                        + key_gap + key_face->CalcTextSizeA(key_face_size, FLT_MAX, 0, rows.back().key.c_str()).x
                        + 2 * keys_pad_x;
                    width = std::max(width, header_width + (row_width - header_width) * fade);
                }
            }
            if (!watermark && !targethud && !potions && !notifications) for (const auto& candidate : modules.all()) {
                if (candidate->bind.key() == -1) {
                    key_reveals.erase(candidate->id);
                    continue;
                }
                auto& motion = key_reveals[candidate->id];
                const float goal = candidate->enabled() ? 1.0f : 0.0f;
                if (prefs.reduced) motion = {goal, 0};
                else motion.update(goal, io.DeltaTime);
                const float fade = std::clamp(motion.value, 0.0f, 1.0f);
                if (fade <= 0) continue;
                if (fade < 1) settled = false;
                body_reveal = std::max(body_reveal, fade);
                rows.push_back({candidate->name, key_label(candidate->bind), fade});
                const float row_width = measure.measure(rows.back().name.c_str(), text_size)
                    + keycap_width(key_face->CalcTextSizeA(key_face_size, FLT_MAX, 0, rows.back().key.c_str()).x) + 2 * keys_pad_x + key_gap;
                width = std::max(width, header_width + (row_width - header_width) * fade);
            }


            if (potions && module->setting<BooleanSetting>("hide_empty").value && !chat) {
                alpha *= body_reveal;
                if (alpha <= 0) {
                    if (chat_drag == static_cast<int>(index)) chat_drag = -1;
                    continue;
                }
            }
            float height = fixed_height;
            for (const auto& row : rows) height += row_height * row.fade;


            height += 2 * keys_pad_y * body_reveal;



            const ImVec2 travel(std::max(0.0f, display.x - header_width - 2 * margin),
                                std::max(0.0f, display.y - fixed_height - 2 * margin));
            auto& x = module->setting<NumberSetting>("x");
            auto& y = module->setting<NumberSetting>("y");


            ImVec2 at(margin + travel.x * float(x.value()) / 100,
                      margin + travel.y * float(y.value()) / 100);
            const float full_width = std::min(width, display.x - 2 * margin);
            const float full_height = height;


            width = std::min(full_width, display.x - at.x - margin);
            height = std::min(full_height, display.y - at.y - margin);







            const float grid_x = std::clamp(io.DisplayFramebufferScale.x, 1.0f, 4.0f);
            const float grid_y = std::clamp(io.DisplayFramebufferScale.y, 1.0f, 4.0f);
            at = measure.pixel_point(at);



            if (settled) {
                width = std::ceil(width * grid_x) / grid_x;
                height = std::ceil(height * grid_y) / grid_y;
            }
            ImGui::SetNextWindowPos(at);
            ImGui::SetNextWindowSize(ImVec2(width, height));
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
            ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0);


            ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, ImVec2(0, 0));
            const auto flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground
                | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNav
                | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoScrollWithMouse
                | ImGuiWindowFlags_NoInputs;
            ImGui::Begin(windows[index], nullptr, flags);

            ImGui::BringWindowToDisplayFront(ImGui::GetCurrentWindow());
            const auto band = [&] { return watermark || targethud ? height : fixed_height; };
            ui::Rect header{at, ImVec2(at.x + width, at.y + band())};
            bool dragging = false;
            ImVec2 pointer{};
            if (chat && (!targethud || target_live)) {

                if (chat_pressed && module->enabled() && mouse.x >= header.min.x && mouse.x < header.max.x
                    && mouse.y >= at.y && mouse.y < at.y + height) {
                    chat_drag = static_cast<int>(index);
                    state.grab = ImVec2(mouse.x - at.x, mouse.y - at.y);
                    state.snap_x = state.snap_y = -1;
                }


                if (chat_drag == static_cast<int>(index) && !chat_pressed) {
                    dragging = true;
                    pointer = mouse;
                }
            }
            if (dragging) {



                at.x = snap_axis(pointer.x - state.grab.x, display.x, full_width, state.snap_x);
                at.y = snap_axis(pointer.y - state.grab.y, display.y, fixed_height, state.snap_y);
                if (travel.x > 0) x.set((at.x - margin) * 100 / travel.x);
                if (travel.y > 0) y.set((at.y - margin) * 100 / travel.y);
                width = std::min(full_width, display.x - at.x - margin);
                height = std::min(full_height, display.y - at.y - margin);
                header = {at, ImVec2(at.x + width, at.y + band())};
                snap_guides = ImVec2(guide_axis(header.min.x, header.max.x, state.snap_x),
                                     guide_axis(header.min.y, header.max.y, state.snap_y));


                ImGui::SetWindowPos(at);
                ImGui::SetWindowSize(ImVec2(width, height));
            } else {
                state.snap_x = state.snap_y = -1;
            }
            if (notifications) {


                draw_notices(*module, header, prefs, glass, alpha, chat != nullptr, key_face);
                ImGui::End();
                ImGui::PopStyleVar(3);
                continue;
            }

            ui::Painter p{ImGui::GetWindowDrawList(), targethud ? 1.0f : alpha, nullptr, prefs.accent, glass, prefs.hud_opacity};
            const int widget_start = p.draw->VtxBuffer.Size;
            p.draw->PushClipRect(ImVec2(0, 0), display, false);





            p.draw->PushClipRect(ImVec2(at.x - 1, at.y - 1),
                                 ImVec2(at.x + width + 1, at.y + height + 1), true);

            plate(p, {at, ImVec2(at.x + width, at.y + height)}, prefs);
            if (targethud) {
                target_card(p, header, prefs, last_target,
                            target && target->id == last_target.id ? portrait : 0,
                            key_face, title_face, outcome, card_style);


                const float grow = prefs.reduced ? 1 : .94f + .06f * target_alpha;
                const ImVec2 centre(at.x + width * .5f, at.y + height * .5f);
                for (int i = widget_start; i < p.draw->VtxBuffer.Size; ++i) {
                    auto& vertex = p.draw->VtxBuffer[i];
                    vertex.pos = ImVec2(centre.x + (vertex.pos.x - centre.x) * grow,
                                        centre.y + (vertex.pos.y - centre.y) * grow);
                    const auto faded = static_cast<ImU32>(float((vertex.col & IM_COL32_A_MASK) >> IM_COL32_A_SHIFT) * alpha + .5f);
                    vertex.col = (vertex.col & ~IM_COL32_A_MASK) | (faded << IM_COL32_A_SHIFT);
                }
                p.draw->PopClipRect();
                p.draw->PopClipRect();
                ImGui::End();
                ImGui::PopStyleVar(3);
                continue;
            }
            if (watermark && logo.valid) {
                const float h = icon_width / logo.aspect;
                p.draw->AddImage(logo.id, ImVec2(at.x + icon_left + watermark_extra_padding_x, at.y + (fixed_height - h) * .5f),
                    ImVec2(at.x + icon_left + watermark_extra_padding_x + icon_width, at.y + (fixed_height + h) * .5f), logo.uv_min, logo.uv_max,
                    p.rgb(prefs.hud_primary));
            } else if (!watermark) {
                const ImVec2 icon_at(at.x + keys_pad_x + (keys_icon_width - command_size) * .5f,
                                     at.y + (fixed_height - command_size) * .5f);
                if (potions) potion_icon(p, icon_at, prefs.hud_primary);
                else command_icon(p, icon_at, prefs.hud_primary);
            }



            const int title_start = p.draw->VtxBuffer.Size;
            centered_font_text(p, title_face, title_face_size,
                {{at.x + (watermark ? title_x + watermark_extra_padding_x : keys_title_x), at.y},
                 {at.x + width, at.y + fixed_height}}, p.white(), title, "H");
            if (prefs.hud_gradient) gradient(p, title_start, header, prefs);
            if (!watermark && body_reveal > 0 && width > 2 * keys_pad_x) {


                const float pixel = 1 / io.DisplayFramebufferScale.y;
                const float y = std::floor(header.max.y * io.DisplayFramebufferScale.y)
                    / io.DisplayFramebufferScale.y - pixel;
                p.draw->AddRectFilled(ImVec2(at.x + keys_pad_x, y),
                    ImVec2(at.x + width - keys_pad_x, y + pixel), p.white(.16f * body_reveal));
            }
            float cursor = header.max.y + keys_pad_y * body_reveal;
            for (const auto& row : rows) {
                const float end = cursor + row_height * row.fade;
                const ui::Rect r{ImVec2(at.x, cursor), ImVec2(at.x + width, end)};
                if (r.min.y >= at.y + height) break;
                const ui::Painter ink{p.draw, alpha * row.fade, nullptr, prefs.accent};
                p.draw->PushClipRect(r.min, r.max, true);
                if (row.effect) {


                    const auto& effect = *row.effect;
                    const float icon_x = r.min.x + keys_pad_x;
                    const float icon_y = (r.min.y + r.max.y - key_size) * .5f;
                    const ui::Rect icon{ImVec2(icon_x, icon_y), ImVec2(icon_x + key_size, icon_y + key_size)};
                    if (effect_atlas && effect.icon)
                        ink.draw->AddImage(effect_atlas, icon.min, icon.max, ImVec2(effect.u0, effect.v0),
                                           ImVec2(effect.u1, effect.v1), ink.color(1, 1, 1));
                    else
                        ink.draw->AddRect(icon.min, icon.max, ink.rgb(prefs.hud_secondary, .25f), 3);
                    const float right = r.max.x - keys_pad_x;
                    const float time_width = key_face->CalcTextSizeA(key_face_size, FLT_MAX, 0, row.key.c_str()).x;
                    const float time_x = std::max(icon.max.x + key_gap, right - time_width);
                    const ui::Rect time{{time_x, r.min.y}, {right, r.max.y}};
                    centered_font_text(ink, key_face, key_face_size, time, ink.rgb(prefs.hud_secondary), row.key.c_str());


                    if (!effect.infinite && effect.seconds <= 10 && !prefs.reduced) {
                        const float pulse = .5f + .5f * std::sin(float(ImGui::GetTime()) * 2 * IM_PI);
                        centered_font_text(ink, key_face, key_face_size, time, ink.accent_color(pulse), row.key.c_str());
                    }
                    const float name_x = icon.max.x + key_gap;
                    ImFont* effect_face = ink.face(text_size);
                    centered_font_text(ink, effect_face, face_size(ink, effect_face, text_size),
                        {{name_x, r.min.y}, {std::max(name_x, time_x - key_gap), r.max.y}}, ink.white(), row.name.c_str());
                    p.draw->PopClipRect();
                    cursor = end;
                    continue;
                }
                const float key_width = key_face->CalcTextSizeA(key_face_size, FLT_MAX, 0, row.key.c_str()).x;


                const float cap_width = keycap_width(key_width);
                const float key_x = keys_right ? r.max.x - keys_pad_x - cap_width : r.min.x + keys_pad_x;
                const float cap_y = (r.min.y + r.max.y - key_size) * .5f;
                const ui::Rect cap{ImVec2(key_x, cap_y), ImVec2(key_x + cap_width, cap_y + key_size)};
                ink.draw->AddRectFilled(cap.min, cap.max, ink.rgb(prefs.hud_secondary, .12f), 3);
                ink.draw->AddRect(cap.min, cap.max, ink.rgb(prefs.hud_secondary, .25f), 3);



                const float name_left = keys_right ? r.min.x + keys_pad_x : cap.max.x + key_gap;
                const float name_right = keys_right ? cap.min.x - key_gap : r.max.x - keys_pad_x;
                const float name_x = keys_right ? name_left
                    : std::min(name_right, std::max(name_left,
                        name_right - ink.measure(row.name.c_str(), text_size)));
                ImFont* name_face = ink.face(text_size);
                centered_font_text(ink, name_face, face_size(ink, name_face, text_size),
                    {{name_x, r.min.y}, {std::max(name_x, name_right), r.max.y}}, ink.white(), row.name.c_str());
                centered_font_text(ink, key_face, key_face_size,
                    {{key_x + (cap_width - key_width) * .5f, r.min.y}, {cap.max.x, r.max.y}},
                    ink.rgb(prefs.hud_secondary), row.key.c_str());
                p.draw->PopClipRect();
                cursor = end;
            }
            p.draw->PopClipRect();
            p.draw->PopClipRect();
            ImGui::End();
            ImGui::PopStyleVar(3);
        }
        draw_hud_module(modules, prefs, glass, reveal, chat != nullptr, chat_pressed, right_pressed, mouse,
                        snap_guides, heading, extras);
        draw_arraylist(modules, prefs, glass, reveal, chat != nullptr, chat_pressed, mouse, snap_guides, heading);
        guides(snap_guides, prefs);
    }
private:




    ImVec2 place(Surface& state, int slot, NumberSetting& x, NumberSetting& y, ImVec2 size, bool chat,
                 bool pressed, bool grab, ImVec2 mouse, ImVec2& snap_guides) {
        const ImVec2 display = ImGui::GetIO().DisplaySize;
        const ImVec2 travel(std::max(0.0f, display.x - size.x - 2 * margin),
                            std::max(0.0f, display.y - size.y - 2 * margin));
        ImVec2 at(margin + travel.x * float(x.value()) / 100, margin + travel.y * float(y.value()) / 100);
        if (chat && pressed && grab && mouse.x >= at.x && mouse.x < at.x + size.x
            && mouse.y >= at.y && mouse.y < at.y + size.y) {
            chat_drag = slot;
            state.grab = ImVec2(mouse.x - at.x, mouse.y - at.y);
            state.snap_x = state.snap_y = -1;
        }
        if (chat && chat_drag == slot && !pressed) {
            at.x = snap_axis(mouse.x - state.grab.x, display.x, size.x, state.snap_x);
            at.y = snap_axis(mouse.y - state.grab.y, display.y, size.y, state.snap_y);
            if (travel.x > 0) x.set((at.x - margin) * 100 / travel.x);
            if (travel.y > 0) y.set((at.y - margin) * 100 / travel.y);
            snap_guides = ImVec2(guide_axis(at.x, at.x + size.x, state.snap_x),
                                 guide_axis(at.y, at.y + size.y, state.snap_y));
        } else {
            state.snap_x = state.snap_y = -1;
        }
        return ui::Painter{ImGui::GetBackgroundDrawList(), 1}.pixel_point(at);
    }
    static void begin_plate(const char* name, ImVec2 at, ImVec2 size) {
        ImGui::SetNextWindowPos(at);
        ImGui::SetNextWindowSize(size);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, ImVec2(0, 0));
        const auto flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground
            | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNav
            | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoScrollWithMouse
            | ImGuiWindowFlags_NoInputs;
        ImGui::Begin(name, nullptr, flags);
        ImGui::BringWindowToDisplayFront(ImGui::GetCurrentWindow());
    }
    static void end_plate() {
        ImGui::End();
        ImGui::PopStyleVar(3);
    }


    static std::string fit(ImFont* font, float size, const std::string& text, float width) {
        if (!font || width <= 0) return {};
        if (font->CalcTextSizeA(size, FLT_MAX, 0, text.c_str()).x <= width) return text;
        const float dots = font->CalcTextSizeA(size, FLT_MAX, 0, "...").x;
        const char* end = text.c_str();
        font->CalcTextSizeA(size, std::max(0.0f, width - dots), 0, text.c_str(), nullptr, &end);
        std::string out(text.c_str(), end);
        while (!out.empty() && out.back() == ' ') out.pop_back();
        return out + "...";
    }

    static void note_icon(const ui::Painter& p, ui::Rect box, unsigned color) {
        const float s = box.width() / 40;
        const auto at = [&](float x, float y) { return ImVec2(box.min.x + x * s, box.min.y + y * s); };
        p.draw->AddCircleFilled(at(16, 27), 4 * s, p.rgb(color), 16);
        p.draw->AddRectFilled(at(19, 12), at(20.8f, 27), p.rgb(color));
        p.draw->AddBezierCubic(at(20, 12.5f), at(24, 14), at(26, 16), at(25, 21), p.rgb(color), 1.8f * s);
    }
    void draw_hud_module(ModuleManager& modules, const ui::Preferences& prefs, ui::Glass glass, float reveal,
                         bool chat, bool pressed, bool right_pressed, ImVec2 mouse, ImVec2& snap_guides,
                         ImFont* heading, const Extras& extras) {
        auto* module = dynamic_cast<HudInfoModule*>(modules.find("hud"));
        if (!module) return;
        const float dt = ImGui::GetIO().DeltaTime;
        const bool on = module->enabled();
        const bool info_on = on && module->setting<BooleanSetting>("info").value;
        const bool player_on = on && module->setting<BooleanSetting>("player").value;
        const float base = visibility(*module, prefs) * reveal;
        if (prefs.reduced) info_presence = {info_on ? 1.0f : 0.0f, 0};
        else info_presence.update(info_on ? 1.0f : 0.0f, dt);
        const auto* track = extras.track;
        const bool present = track && track->present;
        const bool player_goal = player_on && (present || chat || !module->setting<BooleanSetting>("hide_idle").value);
        if (prefs.reduced) player_presence = {player_goal ? 1.0f : 0.0f, 0};
        else player_presence.update(player_goal ? 1.0f : 0.0f, dt);
        if (!info_on && chat_drag == info_slot) chat_drag = -1;
        if (!info_on) { info_reorder = -1; info_menu = false; }
        if (!player_goal && chat_drag == player_slot) chat_drag = -1;
        ImFont* bold = heading ? heading : ImGui::GetFont();
        const ui::Painter measure{ImGui::GetBackgroundDrawList(), 1};
        const float bold_size = face_size(measure, bold, text_size);
        ImFont* medium = measure.face(text_size);
        const float medium_size = face_size(measure, medium, text_size);
        const float info_alpha = base * std::clamp(info_presence.value, 0.0f, 1.0f);
        if (info_alpha > 0)
            draw_info(*module, prefs, glass, info_alpha, chat, pressed, right_pressed, mouse, snap_guides,
                      bold, bold_size, medium, medium_size, extras.info);
        const float player_alpha = base * std::clamp(player_presence.value, 0.0f, 1.0f);
        if (player_alpha > 0)
            draw_player(*module, prefs, glass, player_alpha, chat, pressed, mouse, snap_guides,
                        bold, bold_size, track, extras.cover);
        else if (chat_drag == player_slot) chat_drag = -1;
    }
    static constexpr std::array<const char*, 4> item_names{"FPS", "Ping", "Username", "Server"};
    static constexpr float menu_row = 24, menu_pad = 5, menu_check = 14, menu_text = 14;



    static bool inside(const ui::Rect& r, ImVec2 point) {
        return point.x >= r.min.x && point.x < r.max.x && point.y >= r.min.y && point.y < r.max.y;
    }
    bool menu_press(ModuleManager& modules, ImVec2 mouse) {
        if (!info_menu) return false;
        if (!inside(menu_rect, mouse)) { info_menu = false; return false; }
        const int row = int((mouse.y - menu_rect.min.y - menu_pad) / menu_row);
        auto* module = dynamic_cast<HudInfoModule*>(modules.find("hud"));
        if (module && row >= 0 && row < 4)
            module->setting<MultiSelectSetting>("fields").toggle(size_t(menu_order[size_t(row)]));
        return true;
    }
    void draw_info(HudInfoModule& module, const ui::Preferences& prefs, ui::Glass glass, float alpha, bool chat,
                   bool pressed, bool right_pressed, ImVec2 mouse, ImVec2& snap_guides, ImFont* bold,
                   float bold_size, ImFont* medium, float medium_size, const OnyxHudInfo* info) {
        const float dt = ImGui::GetIO().DeltaTime;
        auto& fields = module.setting<MultiSelectSetting>("fields");
        auto order = module.order();

        struct Piece { std::string value, unit; unsigned colour; float value_width{}, width{}; };
        std::array<Piece, 4> pieces;
        char number[32];
        if (info) std::snprintf(number, sizeof(number), "%d", int(info->fps));
        pieces[0] = {info ? number : "--", " FPS", 0xFFFFFF};
        const int ping = info ? int(info->ping) : -1;
        if (ping >= 0) std::snprintf(number, sizeof(number), "%d", ping);
        pieces[1] = {ping >= 0 ? number : "--", " ms",
                     ping < 0 ? prefs.hud_secondary : ping < 80 ? ping_green : ping < 150 ? ping_yellow : ping_red};
        pieces[2] = {info && info->name[0] ? info->name : "Player", "", 0xFFFFFF};
        pieces[3] = {info && info->server[0] ? info->server : "Singleplayer", "", 0xFFFFFF};
        for (auto& piece : pieces) {
            piece.value_width = bold->CalcTextSizeA(bold_size, FLT_MAX, 0, piece.value.c_str()).x;
            piece.width = piece.value_width
                + (piece.unit.empty() ? 0 : medium->CalcTextSizeA(medium_size, FLT_MAX, 0, piece.unit.c_str()).x);
        }



        if (prefs.reduced || !items_placed) info_grip = {chat ? 1.0f : 0.0f, 0};
        else info_grip.update(chat ? 1.0f : 0.0f, dt);
        const float grip = grip_width * std::clamp(info_grip.value, 0.0f, 1.0f);
        std::array<float, 4> target{};
        bool settled = info_grip.value == 0 || info_grip.value == 1;
        float cursor = grip, placed = 0;
        for (int slot = 0; slot < 4; ++slot) {
            const int item = order[slot];
            const float goal = fields.selected(size_t(item)) ? 1.0f : 0.0f;
            if (prefs.reduced || !items_placed) item_shown[item] = {goal, 0};
            else item_shown[item].update(goal, dt);
            const float shown = std::clamp(item_shown[item].value, 0.0f, 1.0f);
            const float gap = info_pad_x + (item_gap - info_pad_x) * std::min(1.0f, placed);
            target[item] = cursor + gap * shown;
            cursor += (gap + pieces[item].width) * shown;
            placed += shown;
            if (shown > 0 && shown < 1) settled = false;
        }
        const float any = std::min(1.0f, placed);


        static constexpr const char* placeholder = "Info";
        const float placeholder_width = 2 * info_pad_x
            + medium->CalcTextSizeA(medium_size, FLT_MAX, 0, placeholder).x;
        if (!chat) alpha *= any;
        if (alpha <= 0) {
            if (chat_drag == info_slot) chat_drag = -1;
            info_reorder = -1;
            info_menu = false;
            return;
        }
        const float grid = std::clamp(ImGui::GetIO().DisplayFramebufferScale.x, 1.0f, 4.0f);
        float width = cursor + info_pad_x * any;
        if (chat) width = std::max(width, grip + placeholder_width * (1 - any));
        if (settled) width = std::ceil(width * grid) / grid;
        const ImVec2 size(width, header_height);

        const ImVec2 display = ImGui::GetIO().DisplaySize;
        const ImVec2 travel(std::max(0.0f, display.x - size.x - 2 * margin), std::max(0.0f, display.y - size.y - 2 * margin));
        auto& x = module.setting<NumberSetting>("info_x");
        auto& y = module.setting<NumberSetting>("info_y");
        const ImVec2 resting(margin + travel.x * float(x.value()) / 100, margin + travel.y * float(y.value()) / 100);
        const bool over = chat && mouse.x >= resting.x && mouse.x < resting.x + size.x
            && mouse.y >= resting.y && mouse.y < resting.y + size.y;
        int hovered = -1;
        if (over)
            for (int item = 0; item < 4; ++item) {
                const float left = resting.x + item_x[item].value - item_gap * .5f;
                if (item_shown[item].value > .5f && mouse.x >= left && mouse.x < left + pieces[item].width + item_gap)
                    hovered = item;
            }

        if (chat && right_pressed) {
            info_menu = over && module.enabled();
            if (info_menu) { info_reorder = -1; menu_order = order; }
        }
        if (!chat || !module.enabled()) info_menu = false;
        if (chat && pressed && hovered >= 0 && module.enabled()) {
            info_reorder = hovered;
            reorder_grab = mouse.x - resting.x - item_x[hovered].value;


            chat_drag = -1;
        }
        const ImVec2 at = place(info_surface, info_slot, x, y, size, chat && module.enabled(), pressed,
                                hovered < 0, mouse, snap_guides);
        if (info_reorder >= 0 && !pressed) {


            const int item = info_reorder;
            const float left = std::clamp(mouse.x - at.x - reorder_grab, grip + info_pad_x,
                                          std::max(grip + info_pad_x, width - info_pad_x - pieces[item].width));
            item_x[item] = {left, 0};
            const float middle = left + pieces[item].width * .5f;
            const int slot = int(std::find(order.begin(), order.end(), item) - order.begin());
            const auto shown = [&](int s) { return fields.selected(size_t(order[s])); };
            int next = slot + 1, previous = slot - 1;
            while (next < 4 && !shown(next)) ++next;
            while (previous >= 0 && !shown(previous)) --previous;
            int swap = -1;
            if (next < 4 && middle > target[order[next]] + pieces[order[next]].width * .5f) swap = next;
            else if (previous >= 0 && middle < target[order[previous]] + pieces[order[previous]].width * .5f) swap = previous;
            if (swap >= 0) {
                std::swap(order[slot], order[swap]);
                module.set_order(order);
            }
        }
        for (int item = 0; item < 4; ++item) {
            if (item == info_reorder && !pressed) continue;
            if (prefs.reduced || !items_placed) item_x[item] = {target[item], 0};
            else item_x[item].update(target[item], dt, 18);
        }
        items_placed = true;
        begin_plate("##onyx-hud-info", at, size);
        ui::Painter p{ImGui::GetWindowDrawList(), alpha, nullptr, prefs.accent, glass, prefs.hud_opacity};
        p.draw->PushClipRect(ImVec2(0, 0), display, false);
        p.draw->PushClipRect(ImVec2(at.x - 1, at.y - 1), ImVec2(at.x + size.x + 1, at.y + size.y + 1), true);
        plate(p, {at, ImVec2(at.x + size.x, at.y + size.y)}, prefs);
        if (chat && any < 1) {
            const ui::Painter ink{p.draw, alpha * (1 - any), nullptr, prefs.accent};
            centered_font_text(ink, medium, medium_size, {{at.x + grip + info_pad_x, at.y}, {at.x + size.x, at.y + size.y}},
                               ink.rgb(prefs.hud_secondary), placeholder, "H");
        }
        if (grip > .5f) {

            const float open = std::clamp(info_grip.value, 0.0f, 1.0f);
            const bool held = chat_drag == info_slot;
            const bool hot = held || (inside({at, ImVec2(at.x + grip + 4, at.y + size.y)}, mouse));
            const ui::Painter ink{p.draw, alpha * open, nullptr, prefs.accent};
            const float cx = at.x + grip - 6, cy = at.y + header_height * .5f;
            for (int column = 0; column < 2; ++column)
                for (int row = -1; row <= 1; ++row)
                    ink.draw->AddCircleFilled(ImVec2(cx + column * 4.0f, cy + row * 4.0f), 1.25f,
                                              held ? ink.rgb(prefs.hud_primary) : ink.white(hot ? .8f : .4f), 8);
        }
        const ui::Rect inner{ImVec2(at.x + 1, at.y), ImVec2(at.x + size.x - 1, at.y + size.y)};
        p.draw->PushClipRect(inner.min, inner.max, true);

        bool first = true;
        for (int slot = 0; slot < 4; ++slot) {
            const int item = order[slot];
            const float shown = std::clamp(item_shown[item].value, 0.0f, 1.0f);
            if (shown <= .01f) continue;
            if (!first && item != info_reorder) {
                const float dot_x = at.x + item_x[item].value - item_gap * .5f;
                p.draw->AddCircleFilled(ImVec2(dot_x, at.y + header_height * .5f), 1.5f, p.white(.28f * shown), 8);
            }
            first = false;
        }
        for (int item = 0; item < 4; ++item) {
            const float shown = std::clamp(item_shown[item].value, 0.0f, 1.0f);
            if (shown <= .01f) continue;
            const ui::Painter ink{p.draw, alpha * shown, nullptr, prefs.accent};
            const auto& piece = pieces[item];
            const float left = at.x + item_x[item].value;
            if (item == info_reorder && !pressed)
                ink.draw->AddRectFilled(ImVec2(left - 5, at.y + 5), ImVec2(left + piece.width + 5, at.y + header_height - 5),
                                        ink.rgb(prefs.hud_primary, .12f), 5);
            const int start = ink.draw->VtxBuffer.Size;
            centered_font_text(ink, bold, bold_size, {{left, at.y}, {left + piece.value_width + 2, at.y + header_height}},
                               ink.rgb(piece.colour), piece.value.c_str(), "H");
            if (prefs.hud_gradient && piece.colour == 0xFFFFFF)
                gradient(ink, start, {at, ImVec2(at.x + size.x, at.y + size.y)}, prefs);
            if (!piece.unit.empty())
                centered_font_text(ink, medium, medium_size,
                    {{left + piece.value_width, at.y}, {left + piece.width + 1, at.y + header_height}},
                    ink.rgb(prefs.hud_secondary), piece.unit.c_str(), "H");
        }
        p.draw->PopClipRect();
        p.draw->PopClipRect();
        p.draw->PopClipRect();
        end_plate();
        draw_info_menu(prefs, glass, alpha, at, size, mouse, fields);
    }


    void draw_info_menu(const ui::Preferences& prefs, ui::Glass glass, float alpha, ImVec2 pill, ImVec2 pill_size,
                        ImVec2 mouse, const MultiSelectSetting& fields) {
        const float dt = ImGui::GetIO().DeltaTime;
        if (prefs.reduced) menu_presence = {info_menu ? 1.0f : 0.0f, 0};
        else menu_presence.update(info_menu ? 1.0f : 0.0f, dt, 28);
        const float presence = std::clamp(menu_presence.value, 0.0f, 1.0f);
        if (presence <= .01f) { menu_rect = {}; return; }
        const ui::Painter measure{ImGui::GetBackgroundDrawList(), 1};
        ImFont* face = measure.face(menu_text);
        const float face_px = face_size(measure, face, menu_text);
        float label_width = 0;
        for (const char* name : item_names)
            label_width = std::max(label_width, face->CalcTextSizeA(face_px, FLT_MAX, 0, name).x);
        const float pad_x = watermark_pad_x;
        const ImVec2 size(std::ceil(pad_x * 2 + menu_check + 8 + label_width), 2 * menu_pad + 4 * menu_row);
        const ImVec2 display = ImGui::GetIO().DisplaySize;
        const bool above = pill.y + pill_size.y * .5f > display.y * .5f;
        const float slide = prefs.reduced ? 0 : (1 - presence) * 6 * (above ? 1 : -1);
        ImVec2 at(std::clamp(pill.x, margin, std::max(margin, display.x - size.x - margin)),
                  (above ? pill.y - size.y - 6 : pill.y + pill_size.y + 6) + slide);
        at = measure.pixel_point(at);
        menu_rect = {at, ImVec2(at.x + size.x, at.y + size.y)};
        begin_plate("##onyx-hud-info-menu", at, size);
        ui::Painter p{ImGui::GetWindowDrawList(), alpha * presence, nullptr, prefs.accent, glass, prefs.hud_opacity};
        p.draw->PushClipRect(ImVec2(0, 0), display, false);
        plate(p, menu_rect, prefs);
        for (int row = 0; row < 4; ++row) {
            const int item = menu_order[size_t(row)];
            const bool ticked = fields.selected(size_t(item));
            const ui::Rect r{ImVec2(at.x + 3, at.y + menu_pad + row * menu_row),
                             ImVec2(at.x + size.x - 3, at.y + menu_pad + (row + 1) * menu_row)};
            if (info_menu && inside(r, mouse))
                p.draw->AddRectFilled(r.min, r.max, p.white(.07f), std::max(0.0f, rounding(r, prefs) - 2));
            const float box_y = (r.min.y + r.max.y - menu_check) * .5f;
            const ui::Rect box{ImVec2(at.x + pad_x, box_y), ImVec2(at.x + pad_x + menu_check, box_y + menu_check)};
            if (ticked) {
                p.draw->AddRectFilled(box.min, box.max, p.accent_color(), 4);

                const ImU32 mark = ui::Painter::luminance(prefs.accent) > .6f ? p.color(0, 0, 0, .85f) : p.white();
                const auto point = [&](float u, float v) { return ImVec2(box.min.x + u * menu_check, box.min.y + v * menu_check); };
                const ImVec2 tick[3]{point(.26f, .52f), point(.43f, .68f), point(.75f, .33f)};
                p.draw->AddPolyline(tick, 3, mark, ImDrawFlags_None, 1.8f);
            } else {
                p.draw->AddRect(box.min, box.max, p.white(.35f), 4, 0, 1.2f);
            }
            centered_font_text(p, face, face_px, {{box.max.x + 8, r.min.y}, {r.max.x, r.max.y}},
                               ticked ? p.white() : p.rgb(prefs.hud_secondary), item_names[size_t(item)], "H");
        }
        p.draw->PopClipRect();
        end_plate();
    }



    void draw_player(HudInfoModule& module, const ui::Preferences& prefs, ui::Glass glass, float alpha, bool chat,
                     bool pressed, ImVec2 mouse, ImVec2& snap_guides, ImFont* bold, float bold_size,
                     const now_playing::Track* track, ImTextureID cover) {
        const float dt = ImGui::GetIO().DeltaTime;
        const bool present = track && track->present;
        const bool playing = present && track->playing;
        const std::string title = present ? (track->title.empty() ? std::string("Unknown track") : track->title)
                                          : std::string("Nothing playing");
        const float title_width = std::min(player_title_max, bold->CalcTextSizeA(bold_size, FLT_MAX, 0, title.c_str()).x);
        const float goal_width = watermark_pad_x + player_cover + 7 + title_width + 10 + bars_width + watermark_pad_x;
        if (prefs.reduced || player_span.value <= 0) player_span = {goal_width, 0};
        else player_span.update(goal_width, dt, 18);
        float width = player_span.value;
        const float grid = std::clamp(ImGui::GetIO().DisplayFramebufferScale.x, 1.0f, 4.0f);
        if (player_span.value == goal_width) width = std::ceil(width * grid) / grid;
        const ImVec2 size(width, header_height);
        auto& x = module.setting<NumberSetting>("player_x");
        auto& y = module.setting<NumberSetting>("player_y");
        const ImVec2 at = place(player_surface, player_slot, x, y, size, chat && module.enabled(), pressed, true,
                                mouse, snap_guides);

        bar_clock += dt;
        if (bar_clock >= .12f) {
            bar_clock = std::fmod(bar_clock, .12f);
            for (auto& goal : bar_goals) goal = playing ? bar_goal() : .12f;
        }
        for (size_t i = 0; i < bars.size(); ++i) {
            const float goal = playing && !prefs.reduced ? bar_goals[i] : playing ? .6f : .12f;
            if (prefs.reduced) bars[i] = {goal, 0};
            else bars[i].update(goal, dt, 16);
        }
        begin_plate("##onyx-hud-player", at, size);
        const ImVec2 display = ImGui::GetIO().DisplaySize;
        ui::Painter p{ImGui::GetWindowDrawList(), alpha, nullptr, prefs.accent, glass, prefs.hud_opacity};
        p.draw->PushClipRect(ImVec2(0, 0), display, false);
        p.draw->PushClipRect(ImVec2(at.x - 1, at.y - 1), ImVec2(at.x + size.x + 1, at.y + size.y + 1), true);
        const ui::Rect card{at, ImVec2(at.x + size.x, at.y + size.y)};
        plate(p, card, prefs);
        const float art_y = at.y + (header_height - player_cover) * .5f;
        const ui::Rect art{ImVec2(at.x + watermark_pad_x, art_y),
                           ImVec2(at.x + watermark_pad_x + player_cover, art_y + player_cover)};
        const float radius = std::min(rounding(art, prefs), 5.0f);
        if (cover && present) {
            p.draw->AddImageRounded(cover, art.min, art.max, ImVec2(0, 0), ImVec2(1, 1), p.white(), radius);
        } else {
            p.draw->AddRectFilled(art.min, art.max, p.rgb(prefs.hud_primary, .1f), radius);
            note_icon(p, art, prefs.hud_secondary);
        }


        const float right = card.max.x - watermark_pad_x;
        const float bars_x = right - bars_width;
        const float bars_middle = at.y + header_height * .5f;
        const int bars_start = p.draw->VtxBuffer.Size;
        for (size_t i = 0; i < bars.size(); ++i) {
            const float h = 3 + (bars_height - 3) * std::clamp(bars[i].value, 0.0f, 1.0f);
            const float bx = bars_x + float(i) * 5;


            const float cx = bx + 1.5f, reach = h * .5f - 1.5f;
            p.draw->PathArcTo(ImVec2(cx, bars_middle - reach), 1.5f, IM_PI, 2 * IM_PI, 8);
            p.draw->PathArcTo(ImVec2(cx, bars_middle + reach), 1.5f, 0, IM_PI, 8);
            p.draw->PathFillConvex(p.rgb(prefs.hud_primary, present ? 1.0f : .35f));
        }
        if (prefs.hud_gradient) gradient(p, bars_start, {ImVec2(bars_x, at.y), ImVec2(right, card.max.y)}, prefs);
        const float text_x = art.max.x + 7;
        const float title_right = bars_x - 10;
        const int title_start = p.draw->VtxBuffer.Size;
        centered_font_text(p, bold, bold_size, {{text_x, at.y}, {title_right + 1, card.max.y}},
                           present ? p.white() : p.rgb(prefs.hud_secondary),
                           fit(bold, bold_size, title, title_right - text_x + .5f).c_str(), "H");
        if (prefs.hud_gradient && present) gradient(p, title_start, card, prefs);
        p.draw->PopClipRect();
        p.draw->PopClipRect();
        end_plate();
    }


    void draw_arraylist(ModuleManager& modules, const ui::Preferences& prefs, ui::Glass glass, float reveal,
                        bool chat, bool chat_pressed, ImVec2 mouse, ImVec2& snap_guides, ImFont* heading) {
        const auto& io = ImGui::GetIO();
        const ImVec2 display = io.DisplaySize;
        auto* list = dynamic_cast<ArrayListModule*>(modules.find("arraylist"));
        if (!list) { list_reveals.clear(); return; }
        if (!list->enabled() && chat_drag == list_slot) chat_drag = -1;
        struct Entry { const std::string* name; float width, fade; };
        std::vector<Entry> rows;
        const ui::Painter measure{ImGui::GetBackgroundDrawList(), 1};
        ImFont* font = heading ? heading : measure.face(text_size);
        const float size = face_size(measure, font, text_size);
        const bool blobs = list->style() == ArrayListModule::blobs;
        const float bar = blobs ? 0 : float(list->setting<NumberSetting>("bar_width").value());
        const float spacing = blobs ? float(list->setting<NumberSetting>("spacing").value()) : 0;

        const float pad_x = blobs ? watermark_pad_x + 2 : list_pad_x;
        const float row_height = blobs ? header_height : list_row_height;
        for (const auto& candidate : modules.all()) {
            const bool shown = candidate->enabled() && list->listed(*candidate);
            auto found = list_reveals.find(candidate->id);
            if (!shown && found == list_reveals.end()) continue;
            auto& motion = found != list_reveals.end() ? found->second : list_reveals[candidate->id];
            const float goal = shown ? 1.0f : 0.0f;
            if (prefs.reduced) motion = {goal, 0};
            else motion.update(goal, io.DeltaTime);
            if (!shown && motion.value <= 0) { list_reveals.erase(candidate->id); continue; }
            rows.push_back({&candidate->name, font->CalcTextSizeA(size, FLT_MAX, 0, candidate->name.c_str()).x + 2 * pad_x + bar,
                            std::clamp(motion.value, 0.0f, 1.0f)});
        }

        const bool by_length = list->setting<SelectSetting>("sort").value() == 0;
        std::sort(rows.begin(), rows.end(), [&](const Entry& a, const Entry& b) {
            if (by_length && a.width != b.width) return a.width > b.width;
            return *a.name < *b.name;
        });

        static const std::string placeholder = "ArrayList";
        if (rows.empty() && chat && list->enabled())
            rows.push_back({&placeholder, font->CalcTextSizeA(size, FLT_MAX, 0, placeholder.c_str()).x + 2 * pad_x + bar, 1});
        const float alpha = visibility(*list, prefs) * reveal;
        if (alpha <= 0 || rows.empty()) {
            if (chat_drag == list_slot) chat_drag = -1;
            return;
        }
        float full_width = 0, height = 0;
        for (size_t i = 0; i < rows.size(); ++i) {
            full_width = std::max(full_width, rows[i].width);
            height += (row_height + (i ? spacing : 0)) * rows[i].fade;
        }
        full_width = std::min(full_width, display.x);
        if (full_width <= 0 || height <= 0) return;
        auto& x = list->setting<NumberSetting>("x");
        auto& y = list->setting<NumberSetting>("y");


        const float span_x = display.x;
        const float travel_y = std::max(0.0f, display.y - row_height);
        bool right = x.value() >= 50;
        const float edge = span_x * float(x.value()) / 100;
        ImVec2 at(std::clamp(right ? edge - full_width : edge, 0.0f, std::max(0.0f, display.x - full_width)),
                  travel_y * float(y.value()) / 100);
        bool dragging = false;
        if (chat && list->enabled()) {
            if (chat_pressed && mouse.x >= at.x && mouse.x < at.x + full_width
                && mouse.y >= at.y && mouse.y < at.y + height) {
                chat_drag = list_slot;
                list_surface.grab = ImVec2(mouse.x - at.x, mouse.y - at.y);
                list_surface.snap_x = list_surface.snap_y = -1;
            }
            dragging = chat_drag == list_slot && !chat_pressed;
        }
        if (dragging) {
            at.x = snap_axis(mouse.x - list_surface.grab.x, display.x, full_width, list_surface.snap_x, true);
            at.y = snap_axis(mouse.y - list_surface.grab.y, display.y, height, list_surface.snap_y, true);


            right = at.x + full_width * .5f >= display.x * .5f;
            if (span_x > 0) x.set((right ? at.x + full_width : at.x) * 100 / span_x);
            if (travel_y > 0) y.set(at.y * 100 / travel_y);
            snap_guides = ImVec2(guide_axis(at.x, at.x + full_width, list_surface.snap_x),
                                 guide_axis(at.y, at.y + height, list_surface.snap_y));
        } else {
            list_surface.snap_x = list_surface.snap_y = -1;
        }
        const float visible_height = std::min(height, display.y - at.y);
        if (visible_height <= 0) return;
        ImGui::SetNextWindowPos(at);
        ImGui::SetNextWindowSize(ImVec2(full_width, visible_height));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, ImVec2(0, 0));
        const auto flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground
            | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNav
            | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoScrollWithMouse
            | ImGuiWindowFlags_NoInputs;
        ImGui::Begin("##onyx-arraylist", nullptr, flags);
        ImGui::BringWindowToDisplayFront(ImGui::GetCurrentWindow());
        ImDrawList* draw = ImGui::GetWindowDrawList();
        draw->PushClipRect(ImVec2(0, 0), display, false);

        draw->PushClipRect(ImVec2(at.x - 1, at.y - 1), ImVec2(at.x + full_width + 1, at.y + visible_height + 1), true);
        const float time = prefs.reduced ? 0 : float(ImGui::GetTime());
        const auto colour = [&](float row_y) { return list->colour_at(time, (row_y - at.y) / list_wave, prefs.accent); };
        const bool colour_bar = list->setting<BooleanSetting>("colour_bar").value;
        const bool colour_bg = list->setting<BooleanSetting>("colour_bg").value;
        const bool colour_text = list->setting<BooleanSetting>("colour_text").value;

        const float tint = std::max(prefs.hud_opacity, .35f);
        const float block_radius=list->setting<BooleanSetting>("match_hud").value
            ? prefs.hud_rounding : float(list->setting<NumberSetting>("rounding").value());


        if (!blobs) {
            std::vector<ui::Rect> bands;
            float y = at.y;
            for (const auto& row : rows) {
                const float h = row_height * row.fade;
                if (h < .01f) continue;


                const float width = row.width * row.fade;
                const float left = right ? at.x + full_width - width : at.x;
                bands.push_back({{left, y}, {left + width, y + h}});
                y += h;
            }
            std::vector<ImVec2> outline;
            if (!bands.empty()) {
                outline.push_back(bands.front().min);
                for (const auto& r : bands) {
                    outline.push_back({r.max.x, r.min.y});
                    outline.push_back(r.max);
                }
                for (auto it = bands.rbegin(); it != bands.rend(); ++it) {
                    outline.push_back({it->min.x, it->max.y});
                    outline.push_back(it->min);
                }
            }

            bool changed = true;
            while (changed && outline.size() > 3) {
                changed = false;
                for (size_t i = 0; i < outline.size(); ++i) {
                    const auto a = outline[(i + outline.size() - 1) % outline.size()];
                    const auto b = outline[i], c = outline[(i + 1) % outline.size()];
                    if (std::abs((b.x-a.x)*(c.y-b.y)-(b.y-a.y)*(c.x-b.x)) < .0001f) {
                        outline.erase(outline.begin() + i); changed = true; break;
                    }
                }
            }
            std::vector<ImVec2> shape;
            for (size_t i = 0; i < outline.size(); ++i) {
                const auto a = outline[(i + outline.size() - 1) % outline.size()];
                const auto b = outline[i], c = outline[(i + 1) % outline.size()];
                const float before = std::hypot(a.x-b.x,a.y-b.y), after = std::hypot(c.x-b.x,c.y-b.y);


                const bool against_edge = b.x <= .5f || b.y <= .5f
                    || b.x >= display.x-.5f || b.y >= display.y-.5f;
                const float radius = against_edge ? 0.f
                    : std::max(0.f, std::min({block_radius, before*.5f, after*.5f}));
                if (radius < .01f) { shape.push_back(b); continue; }
                const ImVec2 start{b.x+(a.x-b.x)*radius/before,b.y+(a.y-b.y)*radius/before};
                const ImVec2 end{b.x+(c.x-b.x)*radius/after,b.y+(c.y-b.y)*radius/after};

                constexpr float k = .55228475f;
                const ImVec2 p{start.x+(b.x-start.x)*k,start.y+(b.y-start.y)*k};
                const ImVec2 q{end.x+(b.x-end.x)*k,end.y+(b.y-end.y)*k};
                const int steps = std::max(3, int(std::ceil(radius)));
                for (int j = 0; j <= steps; ++j) {
                    const float t=float(j)/steps,u=1-t;
                    shape.push_back({u*u*u*start.x+3*u*u*t*p.x+3*u*t*t*q.x+t*t*t*end.x,
                                     u*u*u*start.y+3*u*u*t*p.y+3*u*t*t*q.y+t*t*t*end.y});
                }
            }



            for (size_t i = 0; shape.size() > 3 && i < shape.size();) {
                const auto a = shape[i], b = shape[(i + 1) % shape.size()];
                if (std::hypot(a.x-b.x, a.y-b.y) < .001f)
                    shape.erase(shape.begin() + ((i + 1) % shape.size()));
                else ++i;
            }
            auto fill = [&](bool backdrop, bool accent_bar) {
                if (shape.size() < 3) return;
                if (backdrop) draw->PushTextureID(glass.backdrop);
                const int begin = draw->VtxBuffer.Size;
                draw->AddConcavePolyFilled(shape.data(), int(shape.size()), IM_COL32_WHITE);



                if (draw->Flags & ImDrawListFlags_AntiAliasedFill) {
                    for (size_t j = 0; j < shape.size(); ++j) {
                        auto& inner = draw->VtxBuffer[begin + int(j)*2];
                        auto& outer = draw->VtxBuffer[begin + int(j)*2 + 1];
                        outer.pos = {shape[j].x + outer.pos.x - inner.pos.x,
                                     shape[j].y + outer.pos.y - inner.pos.y};
                        inner.pos = shape[j];
                    }
                }
                for (int i = begin; i < draw->VtxBuffer.Size; ++i) {
                    auto& v = draw->VtxBuffer[i];


                    const ui::Painter ink{draw, alpha};
                    const unsigned rgb = backdrop ? 0xffffff : accent_bar
                        ? (colour_bar ? colour(v.pos.y) : prefs.accent)
                        : (colour_bg ? colour(v.pos.y) : prefs.hud_background);
                    const float opacity = backdrop || accent_bar ? 1.f : colour_bg ? tint : prefs.hud_opacity;
                    const auto col = ink.rgb(rgb, opacity);
                    const unsigned fringe = (v.col >> IM_COL32_A_SHIFT) & 255;
                    v.col = (col & ~IM_COL32_A_MASK) | ((((col >> IM_COL32_A_SHIFT) & 255)*fringe/255) << IM_COL32_A_SHIFT);
                    if (backdrop) v.uv = {v.pos.x/glass.display.x, glass.flip_y ? 1-v.pos.y/glass.display.y : v.pos.y/glass.display.y};
                }
                if (backdrop) draw->PopTextureID();
            };



            if (bar > 0)
                draw->PushClipRect({right ? 0.f : at.x, 0.f},
                                   {right ? at.x+full_width : display.x, display.y}, true);
            if (glass.valid()) fill(true, false);
            if (colour_bg || prefs.hud_opacity > 0) fill(false, false);
            if (bar > 0) draw->PopClipRect();
            if (bar > 0) {
                const float bx = right ? at.x+full_width-bar : at.x;
                draw->PushClipRect({bx,at.y},{bx+bar,at.y+height},true);
                fill(false, true);
                draw->PopClipRect();
            }
        }
        float cursor = at.y;
        for (size_t i = 0; i < rows.size(); ++i) {
            const auto& row = rows[i];
            if (i) cursor += spacing * row.fade;
            const float h = row_height * row.fade;
            if (h < .01f) continue;
            const float slide = (1 - row.fade) * row.width;
            const float left = right ? at.x + full_width - row.width + slide : at.x - slide;
            const ui::Rect r{ImVec2(left, cursor), ImVec2(left + row.width, cursor + h)};
            cursor = r.max.y;
            if (r.min.y >= at.y + visible_height) break;
            const ui::Painter ink{draw, alpha * row.fade, nullptr, prefs.accent, glass, prefs.hud_opacity};
            const unsigned top = colour(r.min.y), bottom = colour(r.max.y);
            if (blobs) {
                const float radius = rounding(r, prefs);
                if (!colour_bg) plate(ink, r, prefs);
                else {
                    if (glass.valid()) ink.frosted(r, glass.backdrop, glass.display, glass.flip_y, radius);
                    ink.gradient(r, radius, [&](float, float down) { return ink.rgb(mix(top, bottom, down), tint); });
                    if (prefs.hud_inherit || prefs.borders) draw->AddRect(r.min, r.max, ink.white(.085f), radius);
                }
            }
            const float text_left = r.min.x + pad_x + (right ? 0 : bar);
            const float text_right = r.max.x - pad_x - (right ? bar : 0);
            centered_font_text(ink, font, size, {{text_left, r.min.y}, {text_right, r.max.y}},
                               colour_text ? ink.rgb(colour((r.min.y + r.max.y) * .5f)) : ink.white(), row.name->c_str());
        }
        draw->PopClipRect();
        draw->PopClipRect();
        ImGui::End();
        ImGui::PopStyleVar(3);
    }
};
}
