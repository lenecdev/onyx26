#include "esp_ui.hpp"
#include "boxes/projection.hpp"
#include "boxes_ui.hpp"
#include "ui/plates.hpp"
#include <algorithm>
#include <cmath>
#include <vector>

namespace onyx {
namespace {



constexpr float panel_pad_x = ui::plate_pad_x;
constexpr float panel_pad_y = ui::plate_pad_y;
constexpr float panel_gap = 5;
constexpr float icon_gap = 3;
constexpr float bar_height = ui::plate_bar_height;
constexpr float bar_gap = ui::plate_bar_gap;



constexpr float panel_radius = ui::plate_radius;

struct Plate {
    ImVec2 min{}, max{};
};







constexpr float reference_distance = 8;
constexpr float reference_tangent = 0.7002f;
constexpr float min_scale = 0.6f, max_scale = 2.5f;

float panel_scale(const boxes::Matrix& matrix, float distance) {




    const float focal = std::sqrt(matrix.m[1] * matrix.m[1] + matrix.m[5] * matrix.m[5]
                                  + matrix.m[9] * matrix.m[9]);
    const float tangent = std::isfinite(focal) && focal > 1e-4f ? 1.0f / focal : reference_tangent;
    const float scale = (reference_tangent * reference_distance)
                      / (tangent * std::max(distance, 0.5f));


    return std::isfinite(scale) ? std::clamp(scale, min_scale, max_scale) : 1.0f;
}



struct Metrics {
    float text{}, box{}, pad_x{}, pad_y{}, gap{}, icons{}, bar{}, bar_gap{}, radius{}, outline{};
};

Metrics metrics_for(float chosen_text, float scale) {
    Metrics m{};
    m.text = chosen_text * scale;
    m.box = std::round(m.text + 2 * scale);
    m.pad_x = panel_pad_x * scale;
    m.pad_y = panel_pad_y * scale;
    m.gap = panel_gap * scale;
    m.icons = icon_gap * scale;
    m.bar = std::max(2.0f, bar_height * scale);
    m.bar_gap = bar_gap * scale;
    m.radius = panel_radius * scale;


    m.outline = std::max(1.0f, 1.6f * scale);
    return m;
}

float clamp01(float value) { return value < 0 ? 0 : value > 1 ? 1 : value; }







void plate_surface(const ui::Painter& p, Plate plate, const EspSnapshot& config,
                   ImVec2 display, ImTextureID backdrop, bool flip_y, float radius) {
    ui::plate_surface(p, {plate.min, plate.max},
                      {config.blur ? backdrop : 0, display, flip_y}, config.background,
                      static_cast<float>(config.opacity), radius);
}




unsigned item_rgb(int32_t kind) {
    switch (kind) {
        case ONYX_ESP_ITEM_WOOD: return 0xA9743F;
        case ONYX_ESP_ITEM_STONE: return 0x9EA0A0;
        case ONYX_ESP_ITEM_LEATHER: return 0xB4623A;
        case ONYX_ESP_ITEM_CHAINMAIL: return 0xB6BCC4;
        case ONYX_ESP_ITEM_COPPER: return 0xF28C4E;
        case ONYX_ESP_ITEM_IRON: return 0xE4E7EB;
        case ONYX_ESP_ITEM_GOLD: return 0xFFD24A;
        case ONYX_ESP_ITEM_DIAMOND: return 0x4AEDD9;
        case ONYX_ESP_ITEM_NETHERITE: return 0x6D5E5C;
        case ONYX_ESP_ITEM_TURTLE: return 0x89C06B;
        case ONYX_ESP_ITEM_EMERALD: return 0x3FD97A;
        case ONYX_ESP_ITEM_LAPIS: return 0x3A6BE0;
        case ONYX_ESP_ITEM_REDSTONE: return 0xE0392B;
        case ONYX_ESP_ITEM_AMETHYST: return 0xA06BE0;
        case ONYX_ESP_ITEM_QUARTZ: return 0xF0E8DC;
        case ONYX_ESP_ITEM_COAL: return 0x4A4A4A;
        case ONYX_ESP_ITEM_OBSIDIAN: return 0x6A4BA8;
        case ONYX_ESP_ITEM_MACE: return 0xFFFFFF;
        case ONYX_ESP_ITEM_TRIDENT: return 0x37C8C0;
        case ONYX_ESP_ITEM_ELYTRA: return 0xD8CFC0;
        case ONYX_ESP_ITEM_TOTEM: return 0x66E06A;
        case ONYX_ESP_ITEM_CRYSTAL: return 0xE06BE0;
        case ONYX_ESP_ITEM_STAR: return 0xF5F1D0;
        case ONYX_ESP_ITEM_WIND: return 0xBFE9F5;
        case ONYX_ESP_ITEM_APPLE: return 0xFFD95E;
        case ONYX_ESP_ITEM_ENCHANTED_APPLE: return 0xF2A0FF;
        case ONYX_ESP_ITEM_CARROT: return 0xFFA63D;
        case ONYX_ESP_ITEM_STRENGTH: return 0xE04A4A;
        default: return 0;
    }
}



unsigned glint_rgb(float phase) {
    const float wave = 0.5f + 0.5f * std::sin(phase * 6.2831853f);
    const auto mix = [&](unsigned low, unsigned high) {
        return static_cast<unsigned>(static_cast<float>(low)
                                     + (static_cast<float>(high) - static_cast<float>(low)) * wave
                                     + 0.5f);
    };
    return (mix(0x8A, 0xE0) << 16) | (mix(0x3A, 0x70) << 8) | mix(0xD8, 0xFF);
}

Plate grown(Plate plate, float by) {
    return {ImVec2(plate.min.x - by, plate.min.y - by), ImVec2(plate.max.x + by, plate.max.y + by)};
}







void glint_outline(const ui::Painter& p, Plate plate, float radius, float thickness, float phase) {
    const int first = p.draw->VtxBuffer.Size;
    p.draw->AddRect(plate.min, plate.max, IM_COL32_WHITE, radius, 0, thickness);
    const float span = std::max(1.0f, (plate.max.x - plate.min.x) + (plate.max.y - plate.min.y));
    for (int i = first; i < p.draw->VtxBuffer.Size; ++i) {
        ImDrawVert& vertex = p.draw->VtxBuffer[i];
        const float along = ((vertex.pos.x - plate.min.x) + (vertex.pos.y - plate.min.y)) / span;
        vertex.col = p.rgb(glint_rgb(along - phase));
    }
}



constexpr float glint_speed = 0.45f;




void highlight(const ui::Painter& p, Plate plate, const OnyxEspEntity& entity, const Metrics& m,
               float seconds) {
    float reach = m.outline * 0.5f;
    if (const unsigned material = item_rgb(entity.kind)) {
        const Plate ring = grown(plate, reach);
        p.draw->AddRect(ring.min, ring.max, p.rgb(material), m.radius + reach, 0, m.outline);
        reach += m.outline;
    }
    if (entity.flags & ONYX_BOX_ENCHANTED)
        glint_outline(p, grown(plate, reach), m.radius + reach, m.outline, seconds * glint_speed);
}




void icon(const ui::Painter& p, const OnyxSprite& sprite, ImVec2 at, float size,
          const ImTextureID* atlases) {
    if (!sprite.valid) return;





    if (!(sprite.u1 > sprite.u0 && sprite.v1 > sprite.v0)) return;
    const ImTextureID atlas = atlases[sprite.atlas];
    if (!atlas) return;
    const ImVec2 max(at.x + size, at.y + size);
    p.draw->AddImage(atlas, at, max, ImVec2(sprite.u0, sprite.v0), ImVec2(sprite.u1, sprite.v1),
                     p.rgb(sprite.tint));
    if (sprite.overlay)
        p.draw->AddImage(atlas, at, max, ImVec2(sprite.overlay_u0, sprite.overlay_v0),
                         ImVec2(sprite.overlay_u1, sprite.overlay_v1), p.color(1, 1, 1));
}



float digit_column(const ui::Painter& p, float size) {
    float widest = 0;
    for (char digit = '0'; digit <= '9'; ++digit) {
        const char text[2]{digit, '\0'};
        widest = std::max(widest, p.measure(text, size));
    }
    return widest;
}

int digit_places(float value) {
    int places = 1;
    for (float limit = 10; value >= limit && places < 3; limit *= 10) ++places;
    return places;
}







void reel(const ui::Painter& p, ImVec2 at, float size, float value, ImU32 colour,
          float column, int places) {
    if (places <= 0 || !(column > 0) || !std::isfinite(value)) return;
    p.draw->PushClipRect(ImVec2(at.x, at.y), ImVec2(at.x + column * places, at.y + size), true);
    for (int place = 0; place < places; ++place) {
        float divisor = 1;
        for (int step = 0; step < places - 1 - place; ++step) divisor *= 10;
        const float scaled = value / divisor;
        const float whole = std::floor(scaled);
        const float within = scaled - whole;
        const float travel = divisor <= 1 ? within : clamp01((within - 0.9f) * 10.0f);
        const int digit = static_cast<int>(std::fmod(whole, 10.0f));
        const char current[2]{static_cast<char>('0' + (digit + 10) % 10), '\0'};
        const char above[2]{static_cast<char>('0' + (digit + 11) % 10), '\0'};
        const float left = at.x + column * place;
        const float y = at.y - travel * size;
        p.tinted_text(ImVec2(left + (column - p.measure(current, size)) * 0.5f, y),
                      current, colour, size);
        p.tinted_text(ImVec2(left + (column - p.measure(above, size)) * 0.5f, y + size),
                      above, colour, size);
    }
    p.draw->PopClipRect();
}

int equipped(const OnyxEspEntity& entity, const ImTextureID* atlases) {
    int pieces = 0;
    for (int slot = 0; slot < ONYX_ESP_SLOTS; ++slot)
        pieces += entity.armour[slot].valid && atlases[entity.armour[slot].atlas] ? 1 : 0;
    return pieces;
}



constexpr int order_channels = 128;


constexpr float order_span = 160;

bool living(const OnyxEspEntity& entity) {
    return entity.health >= 0 && entity.max_health > 0;
}
}




bool book_icon(OnyxItemIcons* icons, int32_t entity, int32_t slot, ImVec2 at, float size,
               float opacity) {
    if (!icons || opacity < 0.5f) return false;
    if (icons->count >= ONYX_ESP_MODEL_ICONS) return false;
    OnyxItemIcon& request = icons->items[icons->count++];
    request.entity = entity;
    request.slot = slot;
    request.x = at.x;
    request.y = at.y;
    request.size = size;
    return true;
}

void EspOrder::begin(ImDrawList* draw) {
    if (!draw || open_) return;
    splitter_.Split(draw, order_channels);
    open_ = true;
}

void EspOrder::channel(ImDrawList* draw, float distance) {
    if (!draw || !open_) return;
    const float reach = std::isfinite(distance) ? std::clamp(distance, 0.0f, order_span) : order_span;
    const int step = static_cast<int>(reach * (order_channels - 1) / order_span);


    splitter_.SetCurrentChannel(draw, order_channels - 1 - std::clamp(step, 0, order_channels - 1));
}

void EspOrder::end(ImDrawList* draw) {
    if (!draw || !open_) return;
    splitter_.Merge(draw);
    open_ = false;
}

void draw_esp(const ui::Painter& p, const OnyxEspWorld* world, const EspSnapshot& config,
              ImVec2 display, const ImTextureID* atlases, ImTextureID backdrop, bool flip_y,
              EntityFades<EspTrail>& fades, float delta, float seconds, OnyxItemIcons* icons,
              EspOrder& layers) {
    if (!p.draw || !atlases || !config.active()) { fades.forget(); return; }
    if (!world || !world->valid || world->struct_size != sizeof(OnyxEspWorld)) return;
    if (!(display.x > 0) || !(display.y > 0)) return;
    boxes::Matrix matrix;
    for (int i = 0; i < 16; ++i) {
        if (!std::isfinite(world->view_projection[i])) return;
        matrix.m[i] = world->view_projection[i];
    }
    const auto range = static_cast<float>(config.distance);
    fades.advance(delta);




    const auto panel = [&](EntityFades<EspTrail>::Track& track) {
        EspTrail& trail = track.trail;
        const OnyxEspEntity& entity = trail.entity();
        const float opacity = fade_ease(track.alpha) * fade_ease(config.fade)
                            * distance_fade(entity.distance, config.limited() ? range : 0);
        if (!(opacity > 0)) return;


        layers.channel(p.draw, entity.distance);
        ui::Painter q = p;
        q.alpha = p.alpha * opacity;
        const auto shape = boxes::shape_of(matrix, {entity.x, entity.y, entity.z},
                                           entity.width, entity.height, {display.x, display.y});
        if (!shape.on_screen({display.x, display.y})) return;
        const Metrics m = metrics_for(config.text, panel_scale(matrix, entity.distance)
                                                   * static_cast<float>(config.scale));

        const bool shows_name = config.name && entity.name && entity.name[0];



        const auto drawable = [&](const OnyxSprite& sprite) {
            return sprite.valid && atlases[sprite.atlas];
        };
        const bool item = (entity.flags & ONYX_BOX_ITEM) != 0;
        const bool dropped = config.icon && item && drawable(entity.icon);
        const bool shows_pip = dropped || (config.material && drawable(entity.material));
        const OnyxSprite& pip = dropped ? entity.icon : entity.material;
        const bool numeric = config.health == EspHealth::Number && living(entity);
        const bool barred = config.health == EspHealth::Bar && living(entity);



        float rolling = 0, column = 0;
        int places = 0;
        if (numeric) {
            const float real = entity.health + (entity.absorption > 0 ? entity.absorption : 0);
            trail.roll(std::max(0.0f, real), delta);
            rolling = std::max(0.0f, trail.reading);
            column = digit_column(q, m.text);
            places = digit_places(rolling);
        }




        float content = 0;
        if (shows_pip) content += m.box;
        if (shows_name) content += (content > 0 ? m.icons : 0) + q.measure(entity.name, m.text);
        if (numeric) content += (content > 0 ? m.icons * 2 : 0) + column * places;
        const bool plate_drawn = shows_name || shows_pip || numeric || barred;


        const float pad_x = shows_pip && !shows_name && !numeric && !barred ? m.pad_y : m.pad_x;
        const int pieces = config.armour ? equipped(entity, atlases) : 0;
        if (!plate_drawn && !pieces) return;




        const float row_height = std::max(m.text, shows_pip ? m.box : 0.0f);
        float height = m.pad_y * 2 + row_height;
        if (barred) height += m.bar_gap + m.bar;
        const float width = std::max(content + pad_x * 2, height);





        float centre = (shape.min.x + shape.max.x) * 0.5f, above = shape.min.y;
        const boxes::Clip head =
            boxes::transform(matrix, {entity.x, entity.y + entity.height, entity.z});
        if (head.finite() && head.w >= boxes::near_w) {
            const boxes::Vec2 at = boxes::to_screen(head, {display.x, display.y});
            if (std::isfinite(at.x) && std::isfinite(at.y)) { centre = at.x; above = at.y; }
        }
        const Plate plate{ImVec2(centre - width * 0.5f, above - m.gap - height),
                          ImVec2(centre + width * 0.5f, above - m.gap)};
        if (plate_drawn) {
            plate_surface(q, plate, config, display, backdrop, flip_y, m.radius);




            if (config.highlight && item) highlight(q, plate, entity, m, seconds);
            float cursor = plate.min.x + pad_x;
            const float row = plate.min.y + m.pad_y;
            const float baseline = row + (row_height - m.text) * 0.5f;
            if (shows_pip) {
                const ImVec2 at(cursor, row + (row_height - m.box) * 0.5f);






                if (!dropped || !pip.model
                    || !book_icon(icons, entity.id, -1, at, m.box, opacity))
                    icon(q, pip, at, m.box, atlases);
                cursor += m.box;
            }
            if (shows_name) {
                if (shows_pip) cursor += m.icons;
                q.text(ImVec2(cursor, baseline), entity.name, 1, m.text);
                cursor += q.measure(entity.name, m.text);
            }
            if (numeric) {


                const float ratio = rolling / entity.max_health;
                reel(q, ImVec2(cursor + m.icons * 2, baseline), m.text, rolling,
                     q.rgb(ui::health_rgb(ratio)), column, places);
            }
            if (barred) {
                const float top = plate.max.y - m.pad_y - m.bar;
                const ImVec2 left(plate.min.x + pad_x, top);
                const ImVec2 right(plate.max.x - pad_x, top + m.bar);
                q.draw->AddRectFilled(left, right, q.color(0, 0, 0, 0.45f), m.bar * 0.5f);
                const float ratio = clamp01(entity.health / entity.max_health);
                if (ratio > 0)
                    q.draw->AddRectFilled(left, ImVec2(left.x + (right.x - left.x) * ratio, right.y),
                                          q.rgb(ui::health_rgb(ratio)), m.bar * 0.5f);


                if (entity.absorption > 0) {
                    const float extra = clamp01(entity.absorption / entity.max_health);
                    q.draw->AddRectFilled(left, ImVec2(left.x + (right.x - left.x) * extra, right.y),
                                          q.color(0.98f, 0.85f, 0.35f, 0.9f), m.bar * 0.5f);
                }
            }
        }

        if (!pieces) return;
        const bool horizontal = config.side == EspSide::Top || config.side == EspSide::Bottom;
        const float run = pieces * m.box + (pieces - 1) * m.icons;
        const float block_width = m.pad_y * 2 + (horizontal ? run : m.box);
        const float block_height = m.pad_y * 2 + (horizontal ? m.box : run);
        float edge, block_top;
        if (horizontal) {
            edge = centre - block_width * 0.5f;


            block_top = config.side == EspSide::Top
                ? (plate_drawn ? plate.min.y : above - m.gap) - m.icons - block_height
                : shape.max.y + m.icons;
        } else {
            edge = config.side == EspSide::Right
                ? shape.max.x + m.icons : shape.min.x - m.icons - block_width;
            block_top = (shape.min.y + shape.max.y - block_height) * 0.5f;


            if (plate_drawn && block_top < plate.max.y + m.icons
                && edge < plate.max.x && edge + block_width > plate.min.x)
                block_top = plate.max.y + m.icons;
        }
        Plate block{ImVec2(edge, block_top), ImVec2(edge + block_width, block_top + block_height)};
        plate_surface(q, block, config, display, backdrop, flip_y, m.radius);




        if (entity.protection > 0)
            glint_outline(q, grown(block, m.outline * 0.5f), m.radius + m.outline * 0.5f,
                          m.outline, seconds * glint_speed);
        float cursor = m.pad_y;


        for (int slot = 0; slot < ONYX_ESP_SLOTS; ++slot) {
            if (!drawable(entity.armour[slot])) continue;
            const ImVec2 at(block.min.x + (horizontal ? cursor : m.pad_y),
                            block.min.y + (horizontal ? m.pad_y : cursor));
            if (!entity.armour[slot].model
                || !book_icon(icons, entity.id, slot, at, m.box, opacity))
                icon(q, entity.armour[slot], at, m.box, atlases);
            cursor += m.box + m.icons;
        }
    };






    std::vector<uint32_t> order;
    order.reserve(world->entity_count);
    for (uint32_t i = 0; i < world->entity_count; ++i) {
        const OnyxEspEntity& entity = world->entities[i];
        if (entity.flags & ONYX_BOX_SELF) continue;
        if (!config.wants(box_kind(entity.flags))) continue;
        if (!config.wants_sight(entity.flags)) continue;
        if (!std::isfinite(entity.distance)) continue;
        if (config.limited() && entity.distance > range) continue;
        order.push_back(i);
    }
    std::sort(order.begin(), order.end(), [&](uint32_t a, uint32_t b) {
        const OnyxEspEntity& first = world->entities[a];
        const OnyxEspEntity& second = world->entities[b];


        if (first.distance != second.distance) return first.distance > second.distance;
        return first.id > second.id;
    });
    for (uint32_t index : order) {
        const OnyxEspEntity& entity = world->entities[index];
        panel(fades.see(entity.id, entity, delta));
    }



    fades.leaving([&](EntityFades<EspTrail>::Track& track) { panel(track); });
}
}
