#pragma once
#include "imgui.h"
#include "intro_logo_bytes.hpp"
#include "ui/layout.hpp"
#include "ui/mark_layout.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <vector>

namespace onyx {

struct LogoImage {
    ImVec2 uv_min{}, uv_max{};
    int width = 0, height = 0;
    bool valid() const { return width > 0 && height > 0; }
};










struct IntroLogo {
    static constexpr int width = ui::mark_logo_source_width, height = ui::mark_logo_source_height;
    static constexpr float aspect = ui::mark_logo_aspect;

    static constexpr float menu_height = ui::layout::brand_logo_height;
    static constexpr float title_width = 190;
    static constexpr float home_width = ui::mark_home_logo_width;
    std::array<LogoImage, 4> menu{}, title{}, home{};
    LogoImage menu_mid;
    std::array<LogoImage, 5> hud{};
    const LogoImage& for_hud(float scale) const {
        return hud[scale == ui::layout::menu_scale ? 4 : index(scale)];
    }

    static int index(float scale) {
        return std::clamp(static_cast<int>(std::lround(scale)), 1, 4) - 1;
    }
    const LogoImage& for_menu(float scale) const { return scale == ui::layout::menu_scale ? menu_mid : menu[index(scale)]; }
    const LogoImage& for_title(float scale) const { return title[index(scale)]; }
    const LogoImage& for_home(float scale) const { return home[index(scale)]; }




    void reserve(ImFontAtlas& atlas) {
        static_assert(sizeof(intro_logo_bytes) == width * height * 4);
        for (int i = 0; i < 4; ++i) {
            sizes[i] = fit(menu_height * aspect * (i + 1));
            sizes[i + 4] = fit(title_width * (i + 1));
            sizes[i + 8] = fit(home_width * (i + 1));
        }
        sizes[12] = fit(menu_height * aspect * ui::layout::menu_scale);
        for (int i = 0; i < 5; ++i)
            sizes[13 + i] = fit(ui::layout::hud_icon_width * (i == 4 ? ui::layout::menu_scale : float(i + 1)));
        for (size_t i = 0; i < rects.size(); ++i)
            rects[i] = atlas.AddCustomRectRegular(int(sizes[i].x) + 2, int(sizes[i].y) + 2);
    }

    bool fill(ImFontAtlas& atlas) {
        const auto field = distance_field();
        unsigned char* pixels = nullptr;
        int atlas_width = 0, atlas_height = 0;
        atlas.GetTexDataAsRGBA32(&pixels, &atlas_width, &atlas_height);
        if (!pixels) return false;
        for (size_t i = 0; i < rects.size(); ++i) {
            const auto* rect = atlas.GetCustomRectByIndex(rects[i]);
            if (!rect->IsPacked()) return false;
            LogoImage image{};
            image.width = int(sizes[i].x);
            image.height = int(sizes[i].y);


            for (int y = 0; y < image.height + 2; ++y)
                std::memset(pixels + ((rect->Y + y) * atlas_width + rect->X) * 4, 0, (image.width + 2) * 4);
            resample(field, pixels, atlas_width, rect->X + 1, rect->Y + 1, image.width, image.height);
            image.uv_min = ImVec2(float(rect->X + 1) / atlas_width, float(rect->Y + 1) / atlas_height);
            image.uv_max = ImVec2(float(rect->X + 1 + image.width) / atlas_width,
                                  float(rect->Y + 1 + image.height) / atlas_height);
            (i < 4 ? menu[i] : i < 8 ? title[i - 4] : i < 12 ? home[i - 8]
                : i == 12 ? menu_mid : hud[i - 13]) = image;
        }
        return true;
    }


    bool init(ImFontAtlas& atlas) { reserve(atlas); return fill(atlas); }

private:
    std::array<int, 18> rects{};
    std::array<ImVec2, 18> sizes{};


    static ImVec2 fit(float target_width) {
        const int w = std::max(1, static_cast<int>(std::lround(target_width)));
        return ImVec2(float(w), float(std::max(1, static_cast<int>(std::lround(w / aspect)))));
    }




    static std::vector<float> distance_field() {
        struct Cell { int dx, dy; };
        constexpr int far = 1 << 13;
        std::vector<Cell> inside(width * height, Cell{far, far}), outside(width * height, Cell{far, far});
        for (int i = 0; i < width * height; ++i)
            (intro_logo_bytes[i * 4 + 3] >= 128 ? inside : outside)[i] = Cell{0, 0};
        const auto square = [](Cell c) { return double(c.dx) * c.dx + double(c.dy) * c.dy; };
        const auto sweep = [&](std::vector<Cell>& grid) {
            const auto compare = [&](Cell& best, int x, int y, int ox, int oy) {
                const int nx = x + ox, ny = y + oy;
                if (nx < 0 || ny < 0 || nx >= width || ny >= height) return;
                Cell other = grid[ny * width + nx];
                other.dx += ox; other.dy += oy;
                if (square(other) < square(best)) best = other;
            };
            for (int y = 0; y < height; ++y) {
                for (int x = 0; x < width; ++x) {
                    Cell best = grid[y * width + x];
                    compare(best, x, y, -1, 0); compare(best, x, y, 0, -1);
                    compare(best, x, y, -1, -1); compare(best, x, y, 1, -1);
                    grid[y * width + x] = best;
                }
                for (int x = width - 1; x >= 0; --x) {
                    Cell best = grid[y * width + x];
                    compare(best, x, y, 1, 0);
                    grid[y * width + x] = best;
                }
            }
            for (int y = height - 1; y >= 0; --y) {
                for (int x = width - 1; x >= 0; --x) {
                    Cell best = grid[y * width + x];
                    compare(best, x, y, 1, 0); compare(best, x, y, 0, 1);
                    compare(best, x, y, -1, 1); compare(best, x, y, 1, 1);
                    grid[y * width + x] = best;
                }
                for (int x = 0; x < width; ++x) {
                    Cell best = grid[y * width + x];
                    compare(best, x, y, -1, 0);
                    grid[y * width + x] = best;
                }
            }
        };
        sweep(inside); sweep(outside);
        std::vector<float> field(width * height);
        for (int i = 0; i < width * height; ++i) {
            const float alpha = intro_logo_bytes[i * 4 + 3] / 255.0f;
            if (alpha > 0 && alpha < 1) { field[i] = 0.5f - alpha; continue; }
            const float signed_distance = float(std::sqrt(square(inside[i])) - std::sqrt(square(outside[i])));


            field[i] = signed_distance - (signed_distance < 0 ? -0.5f : 0.5f);
        }
        return field;
    }

    static void resample(const std::vector<float>& field, unsigned char* pixels, int atlas_width,
                         int at_x, int at_y, int out_width, int out_height) {
        const float step_x = float(width) / out_width, step_y = float(height) / out_height;


        const float footprint = std::max({step_x, step_y, 0.85f});
        const auto sample = [&](const float* plane, int stride, float x, float y) {
            const int x0 = std::clamp(int(std::floor(x)), 0, width - 1);
            const int y0 = std::clamp(int(std::floor(y)), 0, height - 1);
            const int x1 = std::min(x0 + 1, width - 1), y1 = std::min(y0 + 1, height - 1);
            const float fx = std::clamp(x - x0, 0.0f, 1.0f), fy = std::clamp(y - y0, 0.0f, 1.0f);
            return (plane[(y0 * width + x0) * stride] * (1 - fx) + plane[(y0 * width + x1) * stride] * fx) * (1 - fy)
                 + (plane[(y1 * width + x0) * stride] * (1 - fx) + plane[(y1 * width + x1) * stride] * fx) * fy;
        };


        std::vector<float> premultiplied(width * height * 4);
        for (int i = 0; i < width * height; ++i) {
            const float alpha = intro_logo_bytes[i * 4 + 3] / 255.0f;
            for (int c = 0; c < 3; ++c) premultiplied[i * 4 + c] = intro_logo_bytes[i * 4 + c] * alpha;
            premultiplied[i * 4 + 3] = alpha;
        }
        for (int y = 0; y < out_height; ++y)
            for (int x = 0; x < out_width; ++x) {
                const float sx = (x + 0.5f) * step_x - 0.5f, sy = (y + 0.5f) * step_y - 0.5f;
                const float distance = sample(field.data(), 1, sx, sy);
                const float coverage = std::clamp(0.5f - distance / footprint, 0.0f, 1.0f);
                const float weight = sample(premultiplied.data() + 3, 4, sx, sy);
                unsigned char* out = pixels + ((at_y + y) * atlas_width + at_x + x) * 4;
                for (int c = 0; c < 3; ++c) {
                    const float value = weight > 1e-4f ? sample(premultiplied.data() + c, 4, sx, sy) / weight : 255.0f;
                    out[c] = static_cast<unsigned char>(std::clamp(value, 0.0f, 255.0f) + 0.5f);
                }
                out[3] = static_cast<unsigned char>(coverage * 255.0f + 0.5f);
            }
    }
};
}
