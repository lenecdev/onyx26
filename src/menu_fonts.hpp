#pragma once
#include "imgui.h"
#include "client_font_bytes.hpp"
#include "client_bold_font_bytes.hpp"
#include "ui/layout.hpp"
#include <array>
#include <algorithm>
#include <cmath>

namespace onyx {



struct MenuFonts {
    static constexpr std::array<float, 5> scales{1, 2, 3, 4, ui::layout::menu_scale};
    std::array<ImFont*, scales.size()> fonts{}, headings{}, hud_headings{}, hud_keys{};
    std::array<std::array<ImFont*, 3>, scales.size()> details{};




    static const ImWchar* text_ranges() {
        static const ImWchar ranges[]{
            0x0020, 0x00FF,
            0x0400, 0x045F,
            0x0490, 0x0491,
            0x2013, 0x2014,
            0x2018, 0x201E,
            0x2026, 0x2026,
            0,
        };
        return ranges;
    }
    static size_t index(float scale) {
        size_t nearest = 0;
        for (size_t i = 1; i < scales.size(); ++i)
            if (std::abs(scales[i] - scale) < std::abs(scales[nearest] - scale)) nearest = i;
        return nearest;
    }



    void init(ImGuiIO& io, bool with_headings = true) {
        for (size_t i = 0; i < scales.size(); ++i) {
            const float scale = scales[i];
            ImFontConfig config{};
            config.FontDataOwnedByAtlas = false;












            const auto raster = [scale](float size) { return ui::layout::raster_text(size, scale); };
            ImFontConfig text = config;
            text.GlyphRanges = text_ranges();
            fonts[i] = io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(client_font_bytes),
                sizeof(client_font_bytes), raster(14.0f), &text);
            fonts[i]->Scale = 1.0f / scale;
            constexpr float sizes[]{10, 11, 16};
            for (int role = 0; role < 3; ++role) {
                details[i][role] = io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(client_font_bytes),
                    sizeof(client_font_bytes), raster(sizes[role]), &text);
                details[i][role]->Scale = 1.0f / scale;
            }





            if (with_headings) {
                headings[i] = io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(client_bold_font_bytes),
                    sizeof(client_bold_font_bytes), raster(ui::layout::brand_text), &config);
                headings[i]->Scale = 1.0f / scale;
                hud_headings[i] = io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(client_bold_font_bytes),
                    sizeof(client_bold_font_bytes), raster(16.0f), &text);
                hud_headings[i]->Scale = 1.0f / scale;
                hud_keys[i] = io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(client_bold_font_bytes),
                    sizeof(client_bold_font_bytes), raster(14.0f), &text);
                hud_keys[i]->Scale = 1.0f / scale;
            }
        }
        io.FontDefault = fonts[0];
    }


    ImFont* heading(float scale) const {
        return headings[index(scale)];
    }
    void select(ImGuiIO& io, float scale) const {
        io.FontDefault = fonts[index(scale)];
    }
};
}
