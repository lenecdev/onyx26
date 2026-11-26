#pragma once
#include "imgui.h"
#include "icon_singleplayer_bytes.hpp"
#include "icon_multiplayer_bytes.hpp"
#include "icon_options_bytes.hpp"
#include "icon_quit_bytes.hpp"
#include "ui/layout.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

namespace onyx {





class HomeIcons {
public:
    static constexpr int count = 4;
    static constexpr int source = 128;

    struct Image {
        ImVec2 uv_min{}, uv_max{};
        int size = 0;
        bool valid() const { return size > 0; }
    };



    void reserve(ImFontAtlas& atlas) {
        static_assert(sizeof(icon_singleplayer_bytes) == source * source);
        static_assert(sizeof(icon_multiplayer_bytes) == source * source);
        static_assert(sizeof(icon_options_bytes) == source * source);
        static_assert(sizeof(icon_quit_bytes) == source * source);
        for (int icon = 0; icon < count; ++icon)
            for (int scale = 1; scale <= 4; ++scale)
                rects[icon * 4 + scale - 1] =
                    atlas.AddCustomRectRegular(edge(scale) + 2, edge(scale) + 2);
    }

    bool fill(ImFontAtlas& atlas) {
        const unsigned char* masks[count]{icon_singleplayer_bytes, icon_multiplayer_bytes,
                                          icon_options_bytes, icon_quit_bytes};
        unsigned char* pixels = nullptr;
        int width = 0, height = 0;
        atlas.GetTexDataAsRGBA32(&pixels, &width, &height);
        if (!pixels) return false;
        for (int icon = 0; icon < count; ++icon)
            for (int scale = 1; scale <= 4; ++scale) {
                const auto* rect = atlas.GetCustomRectByIndex(rects[icon * 4 + scale - 1]);
                if (!rect->IsPacked()) return false;
                const int side = edge(scale);


                for (int y = 0; y < side + 2; ++y)
                    std::memset(pixels + ((rect->Y + y) * width + rect->X) * 4, 0, (side + 2) * 4);
                resample(masks[icon], pixels, width, rect->X + 1, rect->Y + 1, side);
                images[icon][scale - 1] = {
                    ImVec2(float(rect->X + 1) / width, float(rect->Y + 1) / height),
                    ImVec2(float(rect->X + 1 + side) / width, float(rect->Y + 1 + side) / height),
                    side};
            }
        return true;
    }


    bool init(ImFontAtlas& atlas) { reserve(atlas); return fill(atlas); }

    const Image& get(int icon, float scale) const {
        const int index = std::clamp(static_cast<int>(std::lround(scale)), 1, 4) - 1;
        return images[std::clamp(icon, 0, count - 1)][index];
    }

private:
    std::array<int, count * 4> rects{};

    static int edge(int scale) {
        return std::max(1, static_cast<int>(std::lround(ui::layout::home_icon_box * scale)));
    }



    static void resample(const unsigned char* mask, unsigned char* pixels, int atlas_width,
                         int at_x, int at_y, int side) {
        const float step = float(source) / side;
        for (int y = 0; y < side; ++y)
            for (int x = 0; x < side; ++x) {
                const float x0 = x * step, x1 = (x + 1) * step;
                const float y0 = y * step, y1 = (y + 1) * step;
                double sum = 0, weight = 0;
                for (int sy = int(y0); sy < std::min(source, int(std::ceil(y1))); ++sy) {
                    const double cover_y = std::min<double>(y1, sy + 1) - std::max<double>(y0, sy);
                    if (cover_y <= 0) continue;
                    for (int sx = int(x0); sx < std::min(source, int(std::ceil(x1))); ++sx) {
                        const double cover_x = std::min<double>(x1, sx + 1) - std::max<double>(x0, sx);
                        if (cover_x <= 0) continue;
                        const double area = cover_x * cover_y;
                        sum += mask[sy * source + sx] * area;
                        weight += area;
                    }
                }
                unsigned char* out = pixels + ((at_y + y) * atlas_width + at_x + x) * 4;
                out[0] = out[1] = out[2] = 255;
                out[3] = static_cast<unsigned char>(
                    std::clamp(weight > 0 ? sum / weight : 0.0, 0.0, 255.0) + 0.5);
            }
    }

    std::array<std::array<Image, 4>, count> images{};
};
}
