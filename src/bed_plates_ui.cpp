#include "bed_plates_ui.hpp"
#include "boxes/projection.hpp"
#include "ui/plates.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

namespace onyx {
namespace {



constexpr float text_size = 10;
constexpr float icon_size = 12;
constexpr float row_gap = 2;
constexpr float count_gap = 8;


constexpr float base_scale = 3;

constexpr float pad_x = 7, pad_y = 5;


constexpr float density = 0.6f;


constexpr float zoom_response = 0.5f;

struct Layout {
    float s{}, text{}, icon{}, pad_x{}, pad_y{}, row{}, gap{};
    float width{}, height{}, radius{};
};





float view_zoom(const boxes::Matrix& matrix) {
    constexpr float reference_tangent = 0.7002f;


    const float focal = std::sqrt(matrix.m[1] * matrix.m[1] + matrix.m[5] * matrix.m[5]
                                  + matrix.m[9] * matrix.m[9]);
    if (!std::isfinite(focal) || focal <= 1e-4f) return 1;
    return std::clamp(reference_tangent * focal, 0.5f, 16.0f);
}

void count_text(char (&out)[16], int value) { std::snprintf(out, sizeof out, "%d", value); }
}

void draw_bed_plates(const ui::Painter& p, const OnyxBedPlates* world, const BedPlatesSnapshot& config,
                     ImVec2 display, ImTextureID backdrop, bool flip_y,
                     EntityFades<BedPlateTrail>& fades, float delta, OnyxItemIcons* icons,
                     EspOrder& layers) {
    if (!p.draw || !config.active()) { fades.forget(); return; }
    if (!world || !world->valid || world->struct_size != sizeof(OnyxBedPlates)) return;
    if (!(display.x > 0) || !(display.y > 0)) return;
    boxes::Matrix matrix;
    for (int i = 0; i < 16; ++i) {
        if (!std::isfinite(world->view_projection[i])) return;
        matrix.m[i] = world->view_projection[i];
    }
    const auto range = static_cast<float>(config.distance);
    const float zoom = std::pow(view_zoom(matrix), zoom_response);
    fades.advance(delta);

    const auto plate = [&](EntityFades<BedPlateTrail>::Track& track) {
        const OnyxBedPlate& bed = track.trail.entity();
        const float opacity = fade_ease(track.alpha) * fade_ease(config.fade)
                            * distance_fade(bed.distance, config.limited() ? range : 0);
        if (!(opacity > 0)) return;
        const boxes::Clip anchor = boxes::transform(matrix, {bed.x, bed.y, bed.z});
        if (!anchor.finite() || anchor.w < boxes::near_w) return;
        const boxes::Vec2 foot = boxes::to_screen(anchor, {display.x, display.y});
        if (!std::isfinite(foot.x) || !std::isfinite(foot.y)) return;
        layers.channel(p.draw, bed.distance);
        ui::Painter q = p;
        q.alpha = p.alpha * opacity;

        Layout m{};


        m.s = base_scale * bed_plate_scale(bed.distance, config.scale, config.falloff) * zoom;
        m.text = text_size * m.s;
        m.icon = std::round(icon_size * m.s);
        m.pad_x = pad_x * m.s;
        m.pad_y = pad_y * m.s;
        m.row = std::max(m.icon, m.text);
        m.gap = row_gap * m.s;
        const uint32_t rows = std::min<uint32_t>(bed.rows, ONYX_BED_PLATE_ROWS);
        const bool overflow = bed.overflow > 0;

        float content = 0;
        char counts[ONYX_BED_PLATE_ROWS][16]{};
        for (uint32_t i = 0; i < rows; ++i) {
            count_text(counts[i], bed.entries[i].count);
            content = std::max(content, m.icon + count_gap * m.s + q.measure(counts[i], m.text));
        }
        char more[16]{};
        if (overflow) {
            std::snprintf(more, sizeof more, "+%d", bed.overflow);
            content = std::max(content, q.measure(more, m.text));
        }
        if (!rows && !overflow) return;
        const float body = rows * m.row + (overflow ? m.text + (rows ? m.gap : 0) : 0)
                         + (rows > 1 ? (rows - 1) * m.gap : 0);


        m.height = m.pad_y * 2 + body;
        m.width = std::max(content + m.pad_x * 2, m.row + m.pad_y * 2);


        m.radius = std::clamp(config.rounding * m.s, 0.0f,
                              std::max(0.0f, std::min(m.width, m.height) * 0.5f - 1));


        const ui::Rect r{ImVec2(foot.x - m.width * 0.5f, foot.y - m.height),
                         ImVec2(foot.x + m.width * 0.5f, foot.y)};
        ui::plate_surface(q, r, {config.frosted() ? backdrop : 0, display, flip_y}, config.background,
                          config.opacity + (1 - config.opacity) * density, m.radius, config.border);

        const float left = r.min.x + m.pad_x, right = r.max.x - m.pad_x;
        float y = r.min.y + m.pad_y;
        for (uint32_t i = 0; i < rows; ++i) {
            const OnyxBedPlateRow& entry = bed.entries[i];
            const ImVec2 at(left, y + (m.row - m.icon) * 0.5f);
            if (entry.item > 0) book_icon(icons, entry.item, ONYX_ICON_ITEM, at, m.icon, opacity);
            q.text(ImVec2(right - q.measure(counts[i], m.text), y + (m.row - m.text) * 0.5f),
                   counts[i], 1, m.text);
            y += m.row + m.gap;
        }
        if (overflow)
            q.text(ImVec2((r.min.x + r.max.x - q.measure(more, m.text)) * 0.5f, y), more, 0.6f, m.text);
    };



    std::vector<uint32_t> order;
    order.reserve(world->count);
    for (uint32_t i = 0; i < world->count; ++i) {
        const OnyxBedPlate& bed = world->plates[i];
        if (!std::isfinite(bed.distance)) continue;
        if (config.limited() && bed.distance > range) continue;
        order.push_back(i);
    }
    std::sort(order.begin(), order.end(), [&](uint32_t a, uint32_t b) {
        const OnyxBedPlate& first = world->plates[a];
        const OnyxBedPlate& second = world->plates[b];
        if (first.distance != second.distance) return first.distance > second.distance;
        return first.id > second.id;
    });
    for (uint32_t index : order) {
        const OnyxBedPlate& bed = world->plates[index];
        plate(fades.see(bed.id, bed, delta));
    }
    fades.leaving([&](EntityFades<BedPlateTrail>::Track& track) { plate(track); });
}
}
