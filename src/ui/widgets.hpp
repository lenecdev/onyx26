#pragma once
#include "imgui.h"
#include "imgui_internal.h"
#include "motion.hpp"
#include "layout.hpp"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <string>
#include <vector>

namespace onyx::ui {
struct Rect {
    ImVec2 min, max;
    float width() const { return max.x - min.x; }
    float height() const { return max.y - min.y; }
};
inline bool hit(const char* label, Rect rect) {


    auto* window = ImGui::GetCurrentWindow();
    if (window->SkipItems) return false;
    ImGui::SetCursorScreenPos(rect.min);
    const ImGuiID id = window->GetID(label);
    const ImRect bounds(rect.min, rect.max);
    ImGui::ItemSize(bounds);
    if (!ImGui::ItemAdd(bounds, id)) return false;
    bool hovered, held;
    const bool pressed = ImGui::ButtonBehavior(bounds, id, &hovered, &held, ImGuiButtonFlags_MouseButtonLeft);
    const bool focused = ImGui::IsItemFocused() && !(GImGui->LastItemData.ItemFlags & ImGuiItemFlags_Disabled);


    return pressed || (focused && (ImGui::IsKeyPressed(ImGuiKey_Space, false) || ImGui::IsKeyPressed(ImGuiKey_Enter, false)));
}


struct Sprite {
    ImTextureID id{};
    ImVec2 uv_min{}, uv_max{};
    float aspect = 1;
    bool valid = false;
};



struct Glass {
    ImTextureID backdrop{};
    ImVec2 display{};
    bool flip_y{};
    bool valid() const { return backdrop && display.x > 0 && display.y > 0; }
};
struct Painter {
    ImDrawList* draw;
    float alpha;
    ImFont* heading{};


    unsigned accent = 0x30D163;
    ImU32 color(float r, float g, float b, float a = 1) const {
        return ImGui::ColorConvertFloat4ToU32(ImVec4(r, g, b, a * alpha));
    }
    ImU32 white(float a = 1) const { return color(0.96f, 0.96f, 0.97f, a); }
    ImU32 rgb(unsigned value, float a = 1) const {
        return color(((value >> 16) & 0xFFu) / 255.0f, ((value >> 8) & 0xFFu) / 255.0f, (value & 0xFFu) / 255.0f, a);
    }
    ImU32 accent_color(float a = 1) const { return rgb(accent, a); }


    Glass glass{};
    float surface_opacity = layout::panel_glass;
    ImU32 hsv(float h, float s, float v, float a = 1) const {
        float r = 0, g = 0, b = 0;
        ImGui::ColorConvertHSVtoRGB(h, s, v, r, g, b);
        return color(r, g, b, a);
    }


    static float luminance(unsigned value) {
        return (0.2126f * ((value >> 16) & 0xFFu) + 0.7152f * ((value >> 8) & 0xFFu) + 0.0722f * (value & 0xFFu)) / 255.0f;
    }






    struct Fitted { ImFont* font; float size; };
    Fitted fitted(float size) const {
        const float scale = std::clamp(ImGui::GetIO().DisplayFramebufferScale.x, 1.0f, 4.0f);
        const float raster = layout::raster_text(size, scale);


        const float fitted_size = raster / scale;
        ImFont* font = size == layout::brand_text && heading ? heading : ImGui::GetFont();
        if (font->FontSize == raster) return {font, fitted_size};




        ImFont* nearest = font;
        float best = std::abs(font->FontSize - raster);
        for (auto* candidate : ImGui::GetIO().Fonts->Fonts) {
            if (candidate->FontSize == raster) return {candidate, fitted_size};
            const float error = std::abs(candidate->FontSize - raster);
            if (error < best) { best = error; nearest = candidate; }
        }
        return {nearest, size};
    }
    ImFont* face(float size) const { return fitted(size).font; }
    float measure(const char* label, float size = 14) const {
        const auto fit = fitted(size);
        return fit.font->CalcTextSizeA(fit.size, FLT_MAX, 0, label).x;
    }









    float native_size(const ImFont* font) const {
        return font ? font->FontSize / std::clamp(ImGui::GetIO().DisplayFramebufferScale.x, 1.0f, 4.0f) : 0;
    }


    void face_text(ImFont* font, float size, ImVec2 at, const char* label, ImU32 colour,
                   float wrap = 0) const {
        if (!font) return;
        const int start = draw->VtxBuffer.Size;
        draw->AddText(font, size, at, colour, label, nullptr, wrap);





        const float grid = std::clamp(ImGui::GetIO().DisplayFramebufferScale.x, 1.0f, 4.0f);
        const ImVec2 shift(std::floor(at.x * grid + 0.5f) / grid - std::trunc(at.x),
                           std::floor(at.y * grid + 0.5f) / grid - std::trunc(at.y));
        for (int i = start; i < draw->VtxBuffer.Size; ++i) {
            draw->VtxBuffer[i].pos.x += shift.x;
            draw->VtxBuffer[i].pos.y += shift.y;
        }
    }










    ImVec2 pixel_point(ImVec2 p) const {
        const ImVec2 fb = ImGui::GetIO().DisplayFramebufferScale;
        const float gx = std::clamp(fb.x, 1.0f, 4.0f), gy = std::clamp(fb.y, 1.0f, 4.0f);
        return ImVec2(std::floor(p.x * gx + 0.5f) / gx, std::floor(p.y * gy + 0.5f) / gy);
    }
    void pixel_image(ImTextureID id, ImVec2 min, ImVec2 max, ImVec2 uv0, ImVec2 uv1,
                     ImU32 tint) const {
        if (!id) return;
        const ImVec2 fb = ImGui::GetIO().DisplayFramebufferScale;
        const float gx = std::clamp(fb.x, 1.0f, 4.0f), gy = std::clamp(fb.y, 1.0f, 4.0f);
        const ImVec2 at = pixel_point(min);
        const ImVec2 to(at.x + std::max(1.0f, std::floor((max.x - min.x) * gx + 0.5f)) / gx,
                        at.y + std::max(1.0f, std::floor((max.y - min.y) * gy + 0.5f)) / gy);
        draw->AddImage(id, at, to, uv0, uv1, tint);
    }
    void tinted_text(ImVec2 at, const char* label, ImU32 colour, float size = 14) const {
        const auto fit = fitted(size);
        face_text(fit.font, fit.size, at, label, colour);
    }
    void text(ImVec2 at, const char* label, float opacity = 1, float size = 14) const {
        tinted_text(at, label, white(opacity), size);
    }
    void label(ImVec2 at, float right, const char* value, float opacity = 1, float size = 14) const {


        draw->PushClipRect(at, ImVec2(std::max(at.x, right), at.y + size), true);
        text(at, value, opacity, size);
        draw->PopClipRect();
    }


    void centered_label(Rect box, const char* value, float opacity = 1, float size = 14) const {
        const ImVec2 at((box.min.x + box.max.x - measure(value, size)) * 0.5f,
                        (box.min.y + box.max.y - size) * 0.5f);
        draw->PushClipRect(box.min, box.max, true);
        text(at, value, opacity, size);
        draw->PopClipRect();
    }
    void right_text(ImVec2 at, const char* label, float opacity = 1) const {
        at.x -= ImGui::CalcTextSize(label).x;
        text(at, label, opacity);
    }



    void frosted(Rect r, ImTextureID backdrop, ImVec2 display, bool flip_y, float radius, ImDrawFlags corners = ImDrawFlags_RoundCornersAll) const {
        if (!backdrop || !(display.x > 0) || !(display.y > 0)) return;
        const float u0 = r.min.x / display.x, u1 = r.max.x / display.x;
        float v0 = r.min.y / display.y, v1 = r.max.y / display.y;
        if (flip_y) { v0 = 1.0f - v0; v1 = 1.0f - v1; }
        draw->AddImageRounded(backdrop, r.min, r.max, ImVec2(u0, v0), ImVec2(u1, v1),
                              color(1, 1, 1), radius, corners);
    }
    void surface(Rect r, float rounding = layout::panel_radius) const {



        if (glass.valid()) frosted(r, glass.backdrop, glass.display, glass.flip_y, rounding);
        draw->AddRectFilled(r.min, r.max,
            color(0.065f, 0.065f, 0.07f, std::clamp(surface_opacity, 0.0f, 1.0f)), rounding);


        draw->AddRectFilled(ImVec2(r.min.x + 1, r.min.y + 1), ImVec2(r.max.x - 1, r.min.y + layout::header_height),
            white(0.025f), rounding, ImDrawFlags_RoundCornersTop);
    }












    struct ShadowCaster {
        Rect panel;
        float fade = 1;
        float rounding = layout::panel_radius;
    };


    struct ShadowCache {
        struct Vertex { ImVec2 position; float level; };
        std::vector<ShadowCaster> casters;
        std::vector<Vertex> vertices;
    };
    void shadows(const ShadowCaster* casters, int count, ShadowCache& cache) const {
        if (count <= 0) return;
        const auto paint = [&] {
            if (cache.vertices.empty()) return;
            const int cells = static_cast<int>(cache.vertices.size() / 5);
            draw->PrimReserve(cells * 12, cells * 5);
            const unsigned int base = draw->_VtxCurrentIdx;
            const ImVec2 uv = draw->_Data->TexUvWhitePixel;
            for (const auto& vertex : cache.vertices)
                draw->PrimWriteVtx(vertex.position, uv,
                    color(0, 0, 0, layout::shadow_opacity * vertex.level));
            for (int i = 0; i < cells; ++i) {
                const unsigned int v = base + static_cast<unsigned int>(i) * 5;
                for (unsigned int corner = 0; corner < 4; ++corner) {
                    draw->PrimWriteIdx(static_cast<ImDrawIdx>(v + 4));
                    draw->PrimWriteIdx(static_cast<ImDrawIdx>(v + corner));
                    draw->PrimWriteIdx(static_cast<ImDrawIdx>(v + (corner + 1) % 4));
                }
            }
        };
        bool unchanged = cache.casters.size() == static_cast<size_t>(count);
        for (int i = 0; unchanged && i < count; ++i) {
            const auto& old = cache.casters[i];
            const auto& next = casters[i];
            unchanged = old.panel.min.x == next.panel.min.x && old.panel.min.y == next.panel.min.y &&
                old.panel.max.x == next.panel.max.x && old.panel.max.y == next.panel.max.y &&
                old.fade == next.fade && old.rounding == next.rounding;
        }
        if (unchanged) { paint(); return; }
        cache.casters.assign(casters, casters + count);
        cache.vertices.clear();
        const float blur = std::max(0.0f, layout::shadow_blur), spread = std::max(0.0f, layout::shadow_spread);
        const float reach = spread + blur;
        if (count <= 0 || reach <= 0 || layout::shadow_opacity <= 0) return;

        const auto distance = [&](const Rect& panel, float radius, float px, float py) {
            const float cx = (panel.min.x + panel.max.x) * 0.5f;
            const float cy = (panel.min.y + panel.max.y) * 0.5f + layout::shadow_drop;
            const float hx = std::max(0.0f, (panel.max.x - panel.min.x) * 0.5f - radius);
            const float hy = std::max(0.0f, (panel.max.y - panel.min.y) * 0.5f - radius);
            const float qx = std::abs(px - cx) - hx, qy = std::abs(py - cy) - hy;
            const float ox = std::max(qx, 0.0f), oy = std::max(qy, 0.0f);
            return std::sqrt(ox * ox + oy * oy) + std::min(std::max(qx, qy), 0.0f) - radius;
        };


        const auto level = [&](float d) {
            if (d <= spread) return 1.0f;
            if (d >= reach) return 0.0f;
            const float t = (d - spread) / blur;
            return 1 - t * t * (3 - 2 * t);
        };
        const auto strongest = [&](float px, float py) {
            float best = 0;
            for (int i = 0; i < count; ++i)
                if (casters[i].fade > 0) best = std::max(best, casters[i].fade * level(distance(casters[i].panel, casters[i].rounding, px, py)));
            return best;
        };


        float min_x = FLT_MAX, min_y = FLT_MAX, max_x = -FLT_MAX, max_y = -FLT_MAX;
        for (int i = 0; i < count; ++i) {
            min_x = std::min(min_x, casters[i].panel.min.x - reach);
            max_x = std::max(max_x, casters[i].panel.max.x + reach);
            min_y = std::min(min_y, casters[i].panel.min.y + layout::shadow_drop - reach);
            max_y = std::max(max_y, casters[i].panel.max.y + layout::shadow_drop + reach);
        }




        constexpr int budget = 9000;
        float step = std::max(2.0f, reach / 6);
        int nx = 0, ny = 0;
        for (int attempt = 0; attempt < 8; ++attempt) {
            nx = static_cast<int>(std::ceil((max_x - min_x) / step)) + 1;
            ny = static_cast<int>(std::ceil((max_y - min_y) / step)) + 1;
            if (static_cast<long long>(nx) * ny <= budget) break;
            step *= 1.5f;
        }
        if (nx <= 1 || ny <= 1 || static_cast<long long>(nx) * ny > budget) return;
        const auto at = [&](int ix, int iy) { return ImVec2(min_x + ix * step, min_y + iy * step); };



        const auto covered = [&](int ix, int iy) {
            const ImVec2 lo = at(ix, iy), hi = at(ix + 1, iy + 1);
            for (int i = 0; i < count; ++i) {
                const Rect& r = casters[i].panel;
                const float radius = casters[i].rounding;
                if (lo.x >= r.min.x + radius && hi.x <= r.max.x - radius &&
                    lo.y >= r.min.y + radius && hi.y <= r.max.y - radius)
                    return true;
            }
            return false;
        };
        std::vector<float> alpha(static_cast<size_t>(nx) * ny);
        for (int iy = 0; iy < ny; ++iy)
            for (int ix = 0; ix < nx; ++ix) {
                const ImVec2 point = at(ix, iy);
                alpha[static_cast<size_t>(iy) * nx + ix] = strongest(point.x, point.y);
            }
        std::vector<int> cells;
        for (int iy = 0; iy + 1 < ny; ++iy)
            for (int ix = 0; ix + 1 < nx; ++ix) {
                const float a = alpha[static_cast<size_t>(iy) * nx + ix];
                const float b = alpha[static_cast<size_t>(iy) * nx + ix + 1];
                const float c = alpha[static_cast<size_t>(iy + 1) * nx + ix + 1];
                const float d = alpha[static_cast<size_t>(iy + 1) * nx + ix];
                if (a <= 0 && b <= 0 && c <= 0 && d <= 0) continue;
                if (covered(ix, iy)) continue;
                cells.push_back(iy * nx + ix);
            }
        if (cells.empty()) return;




        cache.vertices.reserve(cells.size() * 5);
        for (int cell : cells) {
            const int ix = cell % nx, iy = cell / nx;
            const int corners[4][2]{{ix, iy}, {ix + 1, iy}, {ix + 1, iy + 1}, {ix, iy + 1}};
            for (const auto& corner : corners)
                cache.vertices.push_back({at(corner[0], corner[1]),
                    alpha[static_cast<size_t>(corner[1]) * nx + corner[0]]});
            const ImVec2 middle(at(ix, iy).x + step * 0.5f, at(ix, iy).y + step * 0.5f);
            cache.vertices.push_back({middle, strongest(middle.x, middle.y)});
        }
        paint();
    }
    void focus(Rect r) const { focus(r, ImGui::IsItemFocused() && ImGui::GetIO().NavVisible); }


    void focus(Rect r, bool focused) const {
        if (focused)
            draw->AddRect(ImVec2(r.min.x + 2, r.min.y + 2), ImVec2(r.max.x - 2, r.max.y - 2), white(0.65f), 7);
    }
    void chevron(ImVec2 center, float open, float opacity = 0.4f) const {
        const float angle = open * 1.570796327f;
        const auto point = [&](float x, float y) {
            return ImVec2(center.x + x * std::cos(angle) - y * std::sin(angle),
                          center.y + x * std::sin(angle) + y * std::cos(angle));
        };
        const ImVec2 points[]{point(-2, -4), point(2, 0), point(-2, 4)};
        draw->AddPolyline(points, 3, white(opacity), ImDrawFlags_None, 1.4f);
    }
    void toggle(ImVec2 at, float on) const {
        const float r = ((accent >> 16) & 0xFFu) / 255.0f, g = ((accent >> 8) & 0xFFu) / 255.0f, b = (accent & 0xFFu) / 255.0f;
        const auto track = color(0.22f + (r - 0.22f) * on,
                                 0.22f + (g - 0.22f) * on,
                                 0.24f + (b - 0.24f) * on);



        const auto framebuffer_scale = ImGui::GetIO().DisplayFramebufferScale;
        const float scale = std::clamp(std::max(framebuffer_scale.x, framebuffer_scale.y), 1.0f, 4.0f);
        const float radius = layout::toggle_height * 0.5f;
        const int required = static_cast<int>(std::ceil(IM_PI / std::acos(1 - 0.15f / (radius * scale))));
        const int segments = std::max(24, (required + 3) / 4 * 4);


        const float fringe = draw->_FringeScale;
        draw->_FringeScale = 1 / scale;
        const float left = at.x + radius, right = at.x + layout::toggle_width - radius;
        const float y = at.y + radius;
        draw->PathArcTo(ImVec2(right, y), radius, -IM_PI * 0.5f, IM_PI * 0.5f, segments / 2);
        draw->PathArcTo(ImVec2(left, y), radius, IM_PI * 0.5f, IM_PI * 1.5f, segments / 2);
        draw->PathFillConvex(track);
        const float x = left + on * (right - left);
        draw->AddCircleFilled(ImVec2(x, y + 1), 6.5f, color(0, 0, 0, 0.18f), segments);
        draw->AddCircleFilled(ImVec2(x, y), 6.5f, white(), segments);
        draw->_FringeScale = fringe;
    }


    void tab_track(Rect strip, float position, float span) const {
        draw->AddRectFilled(strip.min, strip.max, white(0.055f), layout::tab_radius);
        const float inset = layout::tab_inset;
        const ImVec2 min(strip.min.x + inset + position, strip.min.y + inset);
        const ImVec2 max(min.x + span - 2 * inset, strip.max.y - inset);
        if (max.x > min.x) draw->AddRectFilled(min, max, white(0.14f), layout::tab_radius - inset);
    }


    void sv_square(Rect r, float hue) const {
        float hr, hg, hb;
        ImGui::ColorConvertHSVtoRGB(hue, 1, 1, hr, hg, hb);
        draw->AddRectFilledMultiColor(r.min, r.max, white(), color(hr, hg, hb), color(hr, hg, hb), white());
        draw->AddRectFilledMultiColor(r.min, r.max, color(0, 0, 0, 0), color(0, 0, 0, 0),
                                      color(0, 0, 0, 1), color(0, 0, 0, 1));
    }
    void hue_strip(Rect r) const {


        const ImU32 stops[]{color(1, 0, 0), color(1, 1, 0), color(0, 1, 0),
                            color(0, 1, 1), color(0, 0, 1), color(1, 0, 1), color(1, 0, 0)};
        const float step = r.height() / 6;
        for (int i = 0; i < 6; ++i) {
            const ImVec2 min(r.min.x, r.min.y + i * step);
            const ImVec2 max(r.max.x, r.min.y + (i + 1) * step);
            draw->AddRectFilledMultiColor(min, max, stops[i], stops[i], stops[i + 1], stops[i + 1]);
        }
    }

    void picker_cursor(ImVec2 at, float radius = 5) const {
        draw->AddCircle(at, radius + 1, color(0, 0, 0, 0.55f), 0, 2);
        draw->AddCircle(at, radius, white(), 0, 1.6f);
    }
    void check(ImVec2 at, bool selected) const {
        draw->AddRectFilled(at, ImVec2(at.x + 16, at.y + 16), selected ? accent_color(0.95f) : white(0.07f), 5);
        if (selected) {
            const ImVec2 points[]{ImVec2(at.x + 4, at.y + 8), ImVec2(at.x + 7, at.y + 11), ImVec2(at.x + 12, at.y + 5)};
            const ImU32 ink = luminance(accent) > 0.6f ? color(0.04f, 0.04f, 0.04f) : white();
            draw->AddPolyline(points, 3, ink, ImDrawFlags_None, 1.6f);
        }
    }



    void swatch(Rect r, unsigned value, float rounding = 6) const {
        draw->AddRectFilled(r.min, r.max, rgb(value), rounding);
        draw->AddRect(r.min, r.max, white(0.18f), rounding);
    }








    template <class Fn>
    void gradient(Rect r, float radius, Fn&& colour_at) const {


        const ImVec2 clip_min = draw->GetClipRectMin(), clip_max = draw->GetClipRectMax();
        if (alpha <= 0 || clip_min.x >= clip_max.x || clip_min.y >= clip_max.y ||
            r.max.x <= clip_min.x || r.min.x >= clip_max.x ||
            r.max.y <= clip_min.y || r.min.y >= clip_max.y) return;
        const float w = r.width(), h = r.height();
        if (!(w > 1) || !(h > 1)) return;
        radius = std::clamp(radius, 0.0f, std::min(w, h) * 0.5f);
        const auto framebuffer = ImGui::GetIO().DisplayFramebufferScale;
        const float scale = std::clamp(std::max(framebuffer.x, framebuffer.y), 1.0f, 4.0f);
        const float fine = 1 / scale;
        const float coarse = std::max(fine, 4.0f);
        std::vector<float> rows;
        const auto row = [&](float y) {
            if (rows.empty() || y - rows.back() > 0.01f) rows.push_back(y);
        };
        for (float y = 0; y < radius; y += fine) row(y);
        for (float y = radius; y < h - radius; y += coarse) row(y);
        for (float y = std::max(radius, h - radius); y < h; y += fine) row(y);
        row(h);
        if (rows.size() < 2) return;
        const int cols = std::clamp(static_cast<int>(std::ceil(w / 12)), 2, 64);

        const auto inset = [&](float y) {
            float dy = y < radius ? radius - y : (y > h - radius ? y - (h - radius) : 0.0f);
            if (dy <= 0) return 0.0f;
            dy = std::min(dy, radius);
            return radius - std::sqrt(std::max(0.0f, radius * radius - dy * dy));
        };
        const ImVec2 uv = draw->_Data->TexUvWhitePixel;
        draw->PrimReserve((static_cast<int>(rows.size()) - 1) * cols * 6, static_cast<int>(rows.size()) * (cols + 1));
        const unsigned int base = draw->_VtxCurrentIdx;
        for (float y : rows) {
            const float in = inset(y), left = r.min.x + in, right = r.max.x - in;
            for (int c = 0; c <= cols; ++c) {
                const float x = left + (right - left) * static_cast<float>(c) / static_cast<float>(cols);
                draw->PrimWriteVtx(ImVec2(x, r.min.y + y), uv, colour_at((x - r.min.x) / w, y / h));
            }
        }
        for (size_t i = 0; i + 1 < rows.size(); ++i) {
            const unsigned int a = base + static_cast<unsigned int>(i) * (cols + 1), b = a + cols + 1;
            for (unsigned int c = 0; c < static_cast<unsigned int>(cols); ++c) {
                draw->PrimWriteIdx(static_cast<ImDrawIdx>(a + c));
                draw->PrimWriteIdx(static_cast<ImDrawIdx>(a + c + 1));
                draw->PrimWriteIdx(static_cast<ImDrawIdx>(b + c + 1));
                draw->PrimWriteIdx(static_cast<ImDrawIdx>(a + c));
                draw->PrimWriteIdx(static_cast<ImDrawIdx>(b + c + 1));
                draw->PrimWriteIdx(static_cast<ImDrawIdx>(b + c));
            }
        }
    }


    void marker(ImVec2 centre, float radius, unsigned value) const {
        draw->AddCircleFilled(ImVec2(centre.x, centre.y + 1), radius + 1.5f, color(0, 0, 0, 0.28f));
        draw->AddCircleFilled(centre, radius, white());
        draw->AddCircleFilled(centre, radius - 2.5f, rgb(value));
    }
};
}
