#pragma once
#include "imgui.h"
#include "intro_logo.hpp"
#include "intro_timing.hpp"
#include "ui/mark_layout.hpp"
#include <algorithm>
#include <cmath>

namespace onyx {
struct IntroFrame {
    float backdrop{}, text{}, settle{}, departure{};
};
inline constexpr const char (&intro_title)[sizeof(ui::mark_title)] = ui::mark_title;
inline constexpr unsigned intro_character_count = ui::mark_title_length;
inline float intro_entrance_progress(float seconds) {
    if (!std::isfinite(seconds) || seconds <= intro_entrance_start) return 0;
    if (seconds >= intro_entrance_end) return 1;
    return (seconds - intro_entrance_start) / intro_entrance_duration;
}
inline IntroFrame intro_frame(float seconds) {
    if (!std::isfinite(seconds) || seconds < 0 || seconds >= intro_duration) return {};
    const float exit = intro_ease((seconds - intro_exit_start) / intro_exit_duration);
    const float entrance = intro_ease(intro_entrance_progress(seconds));
    return {intro_ease(seconds / intro_entrance_end) * (1 - exit),
            entrance * (1 - exit), entrance, exit};
}
inline float intro_character_reveal(float seconds, unsigned index) {
    if (!std::isfinite(seconds) || seconds < 0 || seconds >= intro_duration || index >= intro_character_count) return 0;
    if (seconds <= intro_entrance_start) return 0;
    if (seconds >= intro_reveal_end) return 1;
    const float progress = (seconds - intro_entrance_start) / intro_reveal_duration;


    constexpr float fade = 0.6f;
    const float start = (1 - fade) * static_cast<float>(index) / (intro_character_count - 1);
    return intro_ease((progress - start) / fade);
}
inline constexpr float intro_logo_scale = ui::mark_logo_scale;
inline float intro_title_size(ImVec2 size) {
    return std::min({112.0f, size.x * 0.16f, size.y * 0.25f});
}



static_assert(112 * 1.025f * intro_logo_scale <= IntroLogo::title_width);
inline ui::MarkLayout intro_mark_layout(ImVec2 size, float settle, float departure) {
    const float base = intro_title_size(size);
    ui::MarkLayout mark{};
    mark.title_size = base * (0.94f + 0.06f * settle + 0.025f * departure);
    mark.centre = ImVec2(size.x * 0.5f,
        size.y * 0.5f + base * (0.22f * (1 - settle) - 0.08f * departure));
    return mark;
}




inline void draw_intro_backdrop(ImDrawList* draw, float seconds, ImTextureID backdrop,
                                ImVec2 uv_max, bool flip_y) {
    const auto frame = intro_frame(seconds);
    if (frame.backdrop <= 0) return;
    const ImVec2 size = ImGui::GetIO().DisplaySize;

    draw->AddImage(backdrop, ImVec2(0, 0), size,
        ImVec2(0, flip_y ? uv_max.y : 0), ImVec2(uv_max.x, flip_y ? 0 : uv_max.y),
        ImGui::GetColorU32(ImVec4(1, 1, 1, frame.backdrop)));
    draw->AddRectFilled(ImVec2(0, 0), size,
        ImGui::GetColorU32(ImVec4(0.025f, 0.03f, 0.045f, 0.46f * frame.backdrop)));
}





inline void draw_mark(ImDrawList* draw, const ui::MarkLayout& mark, ImFont* font,
                      ImTextureID atlas, const LogoImage& artwork, float alpha,
                      float seconds, bool staggered,
                      const LogoImage* arriving = nullptr, float blend = 0) {
    if (alpha <= 0 || !font || mark.title_size <= 0) return;
    constexpr const char* title = ui::mark_title;
    const float pixels = mark.title_size;
    const ImVec2 extent = font->CalcTextSizeA(pixels, 10000, 0, title);
    const auto block = ui::mark_block(mark, extent);
    const auto color = [&](float value) { return ImGui::GetColorU32(ImVec4(1, 1, 1, value)); };

    const ImVec2 framebuffer_scale = ImGui::GetIO().DisplayFramebufferScale;
    const auto snap_logo = [&](ImVec2 p) {
        return ImVec2((std::round(p.x * framebuffer_scale.x * 64) + 0.5f) / (framebuffer_scale.x * 64),
                      (std::round(p.y * framebuffer_scale.y * 64) + 0.5f) / (framebuffer_scale.y * 64));
    };
    draw->AddImage(atlas, snap_logo(block.logo_min), snap_logo(block.logo_max),
        artwork.uv_min, artwork.uv_max, color(alpha));




    if (arriving && blend > 0 && arriving->valid())
        draw->AddImage(atlas, snap_logo(block.logo_min), snap_logo(block.logo_max),
            arriving->uv_min, arriving->uv_max, color(alpha * std::clamp(blend, 0.0f, 1.0f)));
    const ImVec2 position = block.title_at;
    const auto character = [&](unsigned index, ImVec2 at, float value) {
        const int start = draw->VtxBuffer.Size;
        draw->AddText(font, pixels, at, color(value), title + index, title + index + 1);


        const ImVec2 fraction(at.x - std::trunc(at.x), at.y - std::trunc(at.y));
        const ImVec2 scale = ImGui::GetIO().DisplayFramebufferScale;
        for (int i = start; i < draw->VtxBuffer.Size; ++i) {
            auto& p = draw->VtxBuffer[i].pos;



            p.x = (std::round((p.x + fraction.x) * scale.x * 64) + 0.5f) / (scale.x * 64);
            p.y = (std::round((p.y + fraction.y) * scale.y * 64) + 0.5f) / (scale.y * 64);
        }
    };


    const float base = staggered ? intro_title_size(ImGui::GetIO().DisplaySize) : 0;
    float advance = 0;
    for (unsigned index = 0; title[index]; ++index) {
        const float reveal = staggered ? intro_character_reveal(seconds, index) : 1.0f;
        const ImVec2 at(position.x + advance, position.y + base * 0.14f * (1 - reveal));
        const float softness = (1 - reveal) * base * 0.035f;
        for (int i = 0; i < 8; ++i) {
            const float angle = static_cast<float>(i) * 0.785398163f;
            character(index, ImVec2(at.x + std::cos(angle) * softness, at.y + std::sin(angle) * softness),
                alpha * reveal * (1 - reveal) * 0.045f);
        }
        character(index, at, alpha * reveal);
        advance += font->GetCharAdvance(static_cast<ImWchar>(title[index])) * pixels / font->FontSize;
    }
}







inline float intro_mark_morph(float seconds) {
    if (!std::isfinite(seconds)) return 0;
    return intro_ease((seconds - intro_exit_start) / mark_morph_time);
}

inline void draw_intro_mark(float seconds, ImFont* font, const IntroLogo& logo,
                            const ui::MarkLayout* morph = nullptr, float home_scale = 1) {
    const auto frame = intro_frame(seconds);
    if (frame.backdrop <= 0) return;
    auto* draw = ImGui::GetBackgroundDrawList();
    const ImVec2 size = ImGui::GetIO().DisplaySize;
    const float scale = ImGui::GetIO().DisplayFramebufferScale.x;
    if (morph) {


        const float progress = intro_mark_morph(seconds);
        const auto mark = ui::mark_lerp(intro_mark_layout(size, frame.settle, 0), *morph, progress);


        const float blend = std::clamp((progress - 0.35f) / 0.30f, 0.0f, 1.0f);
        draw_mark(draw, mark, font, ImGui::GetIO().Fonts->TexID, logo.for_title(scale),
                  frame.settle, seconds, true, &logo.for_home(home_scale), blend);
        return;
    }
    draw_mark(draw, intro_mark_layout(size, frame.settle, frame.departure), font,
              ImGui::GetIO().Fonts->TexID, logo.for_title(scale), frame.text, seconds, true);
}

inline void draw_intro(float seconds, ImFont* font, const IntroLogo& logo,
                       ImTextureID backdrop, ImVec2 uv_max, bool flip_y,
                       const ui::MarkLayout* morph = nullptr) {
    draw_intro_backdrop(ImGui::GetBackgroundDrawList(), seconds, backdrop, uv_max, flip_y);
    draw_intro_mark(seconds, font, logo, morph);
}
}
