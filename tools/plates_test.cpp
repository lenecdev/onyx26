#include "modules/builtin_modules.hpp"
#include "modules/config.hpp"
#include "hud_ui.hpp"
#include "menu_fonts.hpp"
#include "esp_ui.hpp"
#include "block_esp_ui.hpp"
#include "bed_plates_ui.hpp"
#include "arrows_ui.hpp"
#include "jump_circles_ui.hpp"
#include "arrow_sprites.hpp"
#include "entity_label.hpp"
#include "boxes/projection.hpp"
#include "target_esp/swarm.hpp"
#include "target_esp/motion.hpp"
#include "ui/hand_preview.hpp"
#include <cassert>
#include <thread>
#include <thread>
#include <tuple>
#include <cstring>
#include <iostream>
#include <limits>

using namespace onyx;
constexpr ImTextureID backdrop = 88, portrait = 89;
static_assert(ui::plate_radius == 14);

static std::vector<ui::Rect> images(const ImDrawList& draw, ImTextureID texture) {
    std::vector<ui::Rect> result;
    for (const auto& cmd : draw.CmdBuffer) {
        if (cmd.TextureId != texture || !cmd.ElemCount) continue;
        ui::Rect r{{FLT_MAX, FLT_MAX}, {-FLT_MAX, -FLT_MAX}};
        for (unsigned i = 0; i < cmd.ElemCount; ++i) {
            const auto& v = draw.VtxBuffer[cmd.VtxOffset + draw.IdxBuffer[cmd.IdxOffset + i]];
            r.min.x = std::min(r.min.x, v.pos.x); r.min.y = std::min(r.min.y, v.pos.y);
            r.max.x = std::max(r.max.x, v.pos.x); r.max.y = std::max(r.max.y, v.pos.y);
        }
        result.push_back(r);
    }
    return result;
}
static ui::Rect text_bounds(const ImDrawList& draw, ui::Rect region) {
    ui::Rect bounds{{FLT_MAX, FLT_MAX}, {-FLT_MAX, -FLT_MAX}};
    const auto white = ImGui::GetIO().Fonts->TexUvWhitePixel;
    for (const auto& cmd : draw.CmdBuffer) {
        if (cmd.TextureId != ImGui::GetIO().Fonts->TexID) continue;
        for (unsigned i = 0; i < cmd.ElemCount; ++i) {
            const auto& v = draw.VtxBuffer[cmd.VtxOffset + draw.IdxBuffer[cmd.IdxOffset + i]];
            if (v.uv.x == white.x && v.uv.y == white.y) continue;
            if (v.pos.x < region.min.x || v.pos.x > region.max.x
                || v.pos.y < region.min.y || v.pos.y > region.max.y) continue;
            bounds.min.x = std::min(bounds.min.x, v.pos.x);
            bounds.min.y = std::min(bounds.min.y, v.pos.y);
            bounds.max.x = std::max(bounds.max.x, v.pos.x);
            bounds.max.y = std::max(bounds.max.y, v.pos.y);
        }
    }
    assert(bounds.min.y <= bounds.max.y);
    return bounds;
}
static void finite_geometry() {
    const auto* data = ImGui::GetDrawData();
    for (const auto* draw : data->CmdLists)
        for (const auto& v : draw->VtxBuffer)
            assert(std::isfinite(v.pos.x) && std::isfinite(v.pos.y));
}
static void entity_label_test() {
    assert(plain_entity_name("§8[NPC] §6wafauogf§r") == "[NPC] wafauogf");
    assert(plain_entity_name("§x§1§2§A§b§0§FPlayer§R") == "Player");
    assert(plain_entity_name("§l§o§n§m§kPlayer§r") == "Player");
    assert(plain_entity_name("§6Игрок_123§r") == "Игрок_123");
    assert(plain_entity_name("Player§") == "Player");
    assert(plain_entity_name("§zName") == "§zName");
    assert(plain_entity_name("").empty());
    const auto player = entity_label("Player_123", "§8[VIP] §6★ Player_123 §7✦", true);
    assert(player && *player == "Player_123");
    assert(!entity_label("wafauogf", "§8[NPC] §6wafauogf", true));
    assert(!entity_label("wafauogf", "§8[§6N§eP§cC§8] wafauogf", true));
    assert(!entity_label("wafauogf", "[nPc] wafauogf", true));
    assert(!entity_label("§8[NPC] §6wafauogf", "", true));
    assert(entity_label("NPCFan_8", "NPCFan_8", true) == "NPCFan_8");
    assert(entity_label("Player", "", true) == "Player");
    assert(entity_label("§6[NPC] Sword", "§6[NPC] Sword", false) == "[NPC] Sword");
    assert(entity_label("§6Zombie", "§6Zombie", true) == "Zombie");
}
static void preferences_test() {
    auto modules = make_module_manager();
    auto& appearance = *modules.find("appearance");
    auto& esp = *modules.find("esp");
    assert(ui::preferences(modules).hud_rounding == 6);
    appearance.setting<NumberSetting>("hud_rounding").set(3.5);
    assert(appearance.setting_visible("hud_rounding"));
    appearance.setting<NumberSetting>("glass_strength").set(2.5);
    appearance.setting<BooleanSetting>("glass").value = false;
    appearance.setting<ColorSetting>("accent").set(0xF08040);
    esp.setting<ColorSetting>("background").link(true);
    esp.setting<NumberSetting>("opacity").set(.35);
    const auto inherited = ui::preferences(modules);
    assert(!esp.enabled() && inherited.hud_inherit && !inherited.hud_blur);
    assert(inherited.hud_strength == 2.5f && std::abs(inherited.hud_opacity - .35f) < .001f);
    assert(inherited.hud_primary == inherited.accent);
    assert(inherited.hud_rounding == 3.5f);
    assert(inherited.hud_background == esp.setting<ColorSetting>("background").resolve(inherited.accent));
    assert(!appearance.setting_visible("hud_background") && appearance.setting_visible("hud_inherit"));
    appearance.setting<BooleanSetting>("hud_inherit").value = false;
    appearance.setting<ColorSetting>("hud_background").set(0x123456);
    assert(ui::preferences(modules).hud_background == 0x123456);
    assert(ui::preferences(modules).hud_rounding == 3.5f);
    assert(appearance.setting_visible("hud_rounding"));
    assert(ui::preferences(modules).hud_blur && appearance.setting_visible("hud_background"));


    assert(appearance.setting_visible("esp_inherit"));
    appearance.setting<BooleanSetting>("esp_inherit").value = true;
    appearance.setting<NumberSetting>("hud_opacity").set(.8);
    const auto linked = ui::preferences(modules);
    assert(linked.esp_inherit && !esp.setting_visible("background") && !esp.setting_visible("opacity"));
    const auto plates = static_cast<EspModule*>(modules.find("esp"))->snapshot(
        linked.accent, {linked.esp_inherit, linked.hud_background, linked.hud_opacity});
    assert(plates.background == 0x123456 && std::abs(plates.opacity - .8) < .001);


    appearance.setting<BooleanSetting>("hud_inherit").value = true;
    assert(!ui::preferences(modules).esp_inherit && !appearance.setting_visible("esp_inherit"));
    assert(esp.setting_visible("background") && esp.setting_visible("opacity"));
    appearance.setting<BooleanSetting>("hud_inherit").value = false;
    appearance.setting<BooleanSetting>("esp_inherit").value = false;
    assert(esp.setting_visible("opacity") && ui::preferences(modules).hud_background == 0x123456);
    for (size_t side = 0; side < 4; ++side) {
        esp.setting<SelectSetting>("armour_side").set(side);
        auto restored = make_module_manager();
        assert(apply_config(restored, serialize_config(modules)).empty());
        assert(static_cast<EspModule*>(restored.find("esp"))->snapshot(inherited.accent).side == static_cast<EspSide>(side));
        assert(!ui::preferences(restored).hud_inherit);
        assert(ui::preferences(restored).hud_rounding == 3.5f);
        assert(ui::preferences(restored).hud_background == 0x123456);
    }
    assert(apply_config(modules, "onyx-config 1\nvalue esp armour_side 1\n").empty());
    assert(static_cast<EspModule&>(esp).snapshot(inherited.accent).side == EspSide::Left);
    appearance.setting<BooleanSetting>("hud_inherit").value = true;
    auto restored = make_module_manager();
    assert(apply_config(restored, serialize_config(modules)).empty());
    assert(ui::preferences(restored).hud_inherit);
    assert(ui::preferences(restored).hud_rounding == 3.5f);
}



static boxes::Matrix perspective(float degrees, float aspect) {
    boxes::Matrix matrix{};
    const float f = 1 / std::tan(degrees * 3.14159265f / 360);
    matrix.m[0] = f / aspect;
    matrix.m[5] = f;
    matrix.m[10] = -1;
    matrix.m[11] = -1;
    matrix.m[14] = -.2f;
    return matrix;
}
static void target_esp_test() {
    using namespace onyx::target_esp;
    const boxes::Vec2 display{960, 640};
    const auto matrix = perspective(70, display.x / display.y);
    const auto player = target_from_feet({0, -1.6f, -8}, .6f, 1.8f);
    SwarmSettings settings;
    assert(blob_count == 3);



    static_assert(max_arc < two_pi / blob_count - .3f);
    const auto first = swarm(matrix, player, display, 3, settings);

    assert(first.count > 0 && first.count <= blob_count);
    float closest = 1e9f;
    for (int i = 0; i < first.count; ++i) {
        const auto& blob = first.blobs[i];
        assert(std::isfinite(blob.head.x) && std::isfinite(blob.head.y));
        assert(blob.head_radius >= min_head_pixels && blob.head_radius <= max_head_fraction * display.y);
        assert(blob.alpha > 0 && blob.alpha <= 1 && blob.distance > 0);
        assert(blob.quad_max.x > blob.quad_min.x && blob.quad_max.y > blob.quad_min.y);



        assert(blob.thickness > 0 && std::abs(blob.thickness - settings.blob_size) < .01f);
        assert(blob.tip_distance > 0);
        assert(first.occluder_from > 0);
        assert(std::min(blob.distance, blob.tip_distance) - blob.thickness > first.occluder_from);


        for (auto point : {blob.head, blob.bend, blob.tip}) {
            assert(point.x >= blob.quad_min.x - .001f && point.x <= blob.quad_max.x + .001f);
            assert(point.y >= blob.quad_min.y - .001f && point.y <= blob.quad_max.y + .001f);
        }

        assert(blob.quad_max.x - blob.quad_min.x > blob.head_radius * 2);
        assert(blob.reach > 0 && blob.tip_radius > 0 && blob.tip_radius < blob.head_radius);



        assert(blob.tip_radius > blob.head_radius * .6f);



        const float needs = blob.head_radius + blob.reach;
        if (blob.quad_min.x > 0)
            assert(blob.quad_min.x <= std::min({blob.head.x, blob.bend.x, blob.tip.x}) - needs);
        if (blob.quad_min.y > 0)
            assert(blob.quad_min.y <= std::min({blob.head.y, blob.bend.y, blob.tip.y}) - needs);
        if (blob.quad_max.x < display.x)
            assert(blob.quad_max.x >= std::max({blob.head.x, blob.bend.x, blob.tip.x}) + needs);
        if (blob.quad_max.y < display.y)
            assert(blob.quad_max.y >= std::max({blob.head.y, blob.bend.y, blob.tip.y}) + needs);




        const float spine = std::sqrt((blob.tip.x - blob.head.x) * (blob.tip.x - blob.head.x)
                                      + (blob.tip.y - blob.head.y) * (blob.tip.y - blob.head.y));
        assert(spine >= 0);
        assert(spine <= settings.tail_length * 1.4f * blob.head_radius + .01f);
        for (int k = 0; k < i; ++k) {
            const float dx = blob.head.x - first.blobs[k].head.x;
            const float dy = blob.head.y - first.blobs[k].head.y;
            closest = std::min(closest, std::sqrt(dx * dx + dy * dy));
        }
    }
    if (first.count > 1) assert(closest > 1);


    SwarmSettings stubby = settings;
    stubby.tail_length = 0;
    SwarmSettings streaming = settings;
    streaming.tail_length = 7;
    const auto beads = swarm(matrix, player, display, 3, stubby);
    const auto streamers = swarm(matrix, player, display, 3, streaming);
    assert(beads.count == first.count && streamers.count == first.count);
    const auto span = [](const Blob& blob) {
        return std::sqrt((blob.tip.x - blob.head.x) * (blob.tip.x - blob.head.x)
                         + (blob.tip.y - blob.head.y) * (blob.tip.y - blob.head.y));
    };
    float longest_bead = 0, longest_streamer = 0;
    for (int i = 0; i < beads.count; ++i) {


        assert(span(streamers.blobs[i]) >= span(beads.blobs[i]) - .01f);
        longest_bead = std::max(longest_bead, span(beads.blobs[i]));
        longest_streamer = std::max(longest_streamer, span(streamers.blobs[i]));
    }
    assert(longest_streamer > longest_bead + beads.blobs[0].head_radius);



    const auto bow = [](const Blob& blob) {
        const float dx = blob.tip.x - blob.head.x, dy = blob.tip.y - blob.head.y;
        const float span = std::sqrt(dx * dx + dy * dy);
        if (!(span > .001f)) return 0.0f;
        return std::abs((blob.bend.x - blob.head.x) * dy - (blob.bend.y - blob.head.y) * dx) / span;
    };





    float bowed = 0;
    for (int step = 0; step < 64; ++step) {
        const auto near_streamers = swarm(matrix, target_from_feet({0, -1.6f, -3}, .6f, 1.8f),
                                          display, static_cast<float>(step) * .08f, streaming);
        for (int i = 0; i < near_streamers.count; ++i)
            bowed = std::max(bowed, bow(near_streamers.blobs[i]));
    }
    assert(bowed > 2);
    for (int i = 0; i < beads.count; ++i) assert(bow(beads.blobs[i]) < .01f);

    for (int i = 1; i < first.count; ++i) {
        assert(first.blobs[i].head_radius == first.blobs[0].head_radius
               || std::abs(first.blobs[i].distance - first.blobs[0].distance) > .01f);
        assert(first.blobs[i].glow == first.blobs[0].glow);
    }

    const auto again = swarm(matrix, player, display, 3, settings);
    assert(again.count == first.count);
    for (int i = 0; i < first.count; ++i) {
        assert(again.blobs[i].head.x == first.blobs[i].head.x);
        assert(again.blobs[i].head.y == first.blobs[i].head.y);
        assert(again.blobs[i].alpha == first.blobs[i].alpha);
    }







    float orbit = 1e9f, outer = 0;
    for (int n = 0; n < 64; ++n)
        for (int i = 0; i < blob_count; ++i) {
            const float ring = ring_radius(.6f, 1.8f, settings.blob_size, i, two_pi * n / 64);
            orbit = std::min(orbit, ring);
            outer = std::max(outer, ring);
        }



    for (const auto& [box_width, box_height, droplet] :
         {std::tuple{.6f, 1.95f, .4f}, std::tuple{.6f, 1.8f, 1.5f}, std::tuple{.4f, .5f, .4f},
          std::tuple{1.95f, 2.2f, .2f}, std::tuple{0.0f, 0.0f, .05f}}) {
        const float half = box_width * .5f;
        const float up = box_height * (1 - centre_height), down = box_height * centre_height;
        for (int i = 0; i < blob_count; ++i) {
            const float ct = std::cos(ring_tilt[i]), st = std::sin(ring_tilt[i]);
            for (int n = 0; n < 48; ++n) {
                const float node = two_pi * static_cast<float>(n) / 48;
                const float cn = std::cos(node), sn = std::sin(node);
                const float fitted = ring_radius(box_width, box_height, droplet, i, node);
                const auto closest = [&](float ring) {
                    float least = 1e9f;
                    for (int k = 0; k < 720; ++k) {
                        const float at = two_pi * static_cast<float>(k) / 720;
                        const float x = ring * (std::cos(at) * cn - std::sin(at) * sn * ct);
                        const float y = ring * std::sin(at) * st;
                        const float z = ring * (std::cos(at) * sn + std::sin(at) * cn * ct);
                        const float dx = std::max(std::abs(x) - half, 0.0f);
                        const float dz = std::max(std::abs(z) - half, 0.0f);
                        const float dy = std::max({y - up, -down - y, 0.0f});
                        least = std::min(least, std::sqrt(dx * dx + dy * dy + dz * dz));
                    }
                    return least;
                };
                const float need = droplet + orbit_clearance;
                assert(closest(fitted) >= need - .005f);

                if (fitted > orbit_minimum * 1.01f) assert(closest(fitted * .97f) < need);
            }
        }
    }




    {
        const auto shaped = [](float bottom, float top, std::initializer_list<std::pair<float, float>> parts) {

            ModelProfile shape;
            shape.bottom = bottom;
            shape.top = top;
            const float slice = (top - bottom) / profile_bands;
            for (int band = 0; band < profile_bands; ++band) {
                const float middle = bottom + slice * (band + .5f);
                for (const auto& [upto, reach] : parts)
                    if (middle <= upto) { shape.reach[band] = reach; break; }
            }
            return shape;
        };

        const auto witch = shaped(0, 2.3f, {{.75f, .2f}, {.95f, .3f}, {1.35f, .52f}, {1.95f, .3f}, {2.3f, .45f}});

        const auto slim = shaped(0, 1.2f, {{1.2f, .2f}});
        for (const auto& [shape, box_width, box_height] :
             {std::tuple{witch, .6f, 1.95f}, std::tuple{slim, 1.4f, 1.2f}}) {
            const float slice = (shape.top - shape.bottom) / profile_bands;
            const float down = box_height * centre_height;
            for (int i = 0; i < blob_count; ++i) {
                const float ct = std::cos(ring_tilt[i]), st = std::sin(ring_tilt[i]);
                const float fitted = ring_radius(box_width, box_height, &shape, .4f, i, 0);
                const auto closest = [&](float ring) {
                    float least = 1e9f;
                    for (int k = 0; k < 720; ++k) {
                        const float at = two_pi * static_cast<float>(k) / 720;
                        const float out = ring * std::sqrt(std::cos(at) * std::cos(at)
                                                           + std::sin(at) * std::sin(at) * ct * ct);
                        const float above = ring * std::sin(at) * st + down;
                        for (int band = 0; band < profile_bands; ++band) {
                            if (!(shape.reach[band] > 0)) continue;
                            const float low = shape.bottom + slice * band;
                            const float dh = std::max(out - shape.reach[band], 0.0f);
                            const float dv = std::max({low - above, above - low - slice, 0.0f});
                            least = std::min(least, std::sqrt(dh * dh + dv * dv));
                        }
                    }
                    return least;
                };
                assert(closest(fitted) >= .4f + orbit_clearance - .005f);
                assert(closest(fitted * .97f) < .4f + orbit_clearance);


                if (box_width < 1) assert(fitted > ring_radius(box_width, box_height, .4f, i, 0));
                else assert(fitted < ring_radius(box_width, box_height, .4f, i, 0) * .8f);
            }
        }
    }

    const float target_range = std::sqrt(player.centre.x * player.centre.x
                                         + player.centre.y * player.centre.y
                                         + player.centre.z * player.centre.z);



    float nearest = 1e9f, furthest = 0;
    for (int frame = 0; frame < 480; ++frame) {
        const auto turning = swarm(matrix, player, display, frame * (1.0f / 60), settings);
        assert(turning.count == blob_count);
        for (int i = 0; i < turning.count; ++i) {
            assert(turning.blobs[i].alpha > .01f);

            assert(turning.blobs[i].distance <= target_range + outer + .01f);
            nearest = std::min(nearest, turning.blobs[i].distance);
            furthest = std::max(furthest, turning.blobs[i].distance);
        }
    }
    assert(nearest < target_range - orbit * .5f);
    assert(furthest > target_range + orbit * .5f);
    const SwarmSettings single = settings;










    {
        const float rate = static_cast<float>(orbit_turns) * two_pi / swarm_period;
        const float tick = 1.0f / 120;


        const float furthest_step = outer * rate * tick * 1.2f;
        float depth[max_blobs]{};
        float travelled[max_blobs]{};
        for (int frame = 0; frame <= 720; ++frame) {
            const auto moment = swarm(matrix, player, display, frame * tick, settings);
            assert(moment.count == blob_count);
            for (int i = 0; i < moment.count; ++i) {
                if (frame) {
                    const float step = std::abs(moment.blobs[i].distance - depth[i]);
                    assert(step <= furthest_step + .001f);
                    travelled[i] += step;
                }
                depth[i] = moment.blobs[i].distance;
            }
        }


        for (int i = 0; i < blob_count; ++i) assert(travelled[i] > orbit * 3);
    }





    {
        float lowest[max_blobs], highest[max_blobs];
        for (int i = 0; i < max_blobs; ++i) { lowest[i] = 1e9f; highest[i] = -1e9f; }
        for (int frame = 0; frame < 480; ++frame) {
            const auto moment = swarm(matrix, player, display, frame * (1.0f / 60), settings);
            assert(moment.count == blob_count);
            for (int i = 0; i < moment.count; ++i) {
                lowest[i] = std::min(lowest[i], moment.blobs[i].head.y);
                highest[i] = std::max(highest[i], moment.blobs[i].head.y);
            }
        }
        const float level = highest[0] - lowest[0];
        assert(level > 0);
        for (int i = 1; i < blob_count; ++i) {



            assert(highest[i] - lowest[i] > level * 2);
        }
    }


    const auto spread = swarm(matrix, player, display, 7.3f, settings);
    if (spread.count == blob_count) {
        float lowest = 1e9f, highest = 0;
        for (int i = 0; i < spread.count; ++i) {
            lowest = std::min(lowest, spread.blobs[i].distance);
            highest = std::max(highest, spread.blobs[i].distance);
        }
        assert(highest - lowest > .05f);
    }











    {
        const struct { float wide, tall; } shapes[]{{.4f, .5f}, {.6f, 1.8f}, {.9f, 2.9f},
                                                    {2.04f, 2.04f}, {2.0f, 2.2f}};
        float smallest = 1e9f, largest = 0;
        for (const auto& shape : shapes)
            for (float range : {9.0f, 20.0f})
                for (int step = 0; step < 24; ++step) {
                    const auto at = target_from_feet({0, -1.5f, -range}, shape.wide, shape.tall);
                    const auto out = swarm(matrix, at, display, static_cast<float>(step) * .21f, settings);
                    for (int i = 0; i < out.count; ++i) {
                        const float constant = out.blobs[i].head_radius * out.blobs[i].distance;
                        smallest = std::min(smallest, constant);
                        largest = std::max(largest, constant);
                    }
                }
        assert(largest > 0 && largest / smallest < 1.12f);
    }


    const auto rabbit = swarm(matrix, target_from_feet({0, -1.6f, -8}, .4f, .5f), display, 3, single);
    const auto ravager = swarm(matrix, target_from_feet({0, -1.6f, -8}, 2.0f, 2.2f), display, 3, single);
    if (rabbit.count && ravager.count) {
        const auto centre = [&](const Swarm& s, const SwarmTarget& at) {
            const auto point = boxes::transform(matrix, at.centre);
            const auto screen = boxes::to_screen(point, display);
            return std::sqrt((s.blobs[0].head.x - screen.x) * (s.blobs[0].head.x - screen.x)
                             + (s.blobs[0].head.y - screen.y) * (s.blobs[0].head.y - screen.y));
        };
        assert(centre(ravager, target_from_feet({0, -1.6f, -8}, 2.0f, 2.2f))
               > centre(rabbit, target_from_feet({0, -1.6f, -8}, .4f, .5f)) * 1.5f);
    }

    const auto near_one = swarm(matrix, player, display, 3, single);
    const auto far_one = swarm(matrix, target_from_feet({0, -1.6f, -16}, .6f, 1.8f), display, 3, single);
    if (near_one.count && far_one.count)
        assert(std::abs(near_one.blobs[0].head_radius / far_one.blobs[0].head_radius - 2) < .15f);

    assert(swarm(matrix, target_from_feet({0, -1.6f, 8}, .6f, 1.8f), display, 3, settings).count == 0);
    assert(swarm(matrix, player, {0, 0}, 3, settings).count == 0);
    auto broken = matrix;
    broken.m[5] = std::numeric_limits<float>::quiet_NaN();
    assert(swarm(broken, player, display, 3, settings).count == 0);
    auto invisible = settings;
    invisible.fade = 0;
    assert(swarm(matrix, player, display, 3, invisible).count == 0);


    const float step = 1.0f / 60;
    const auto before = swarm(matrix, player, display, swarm_period - step, single);
    const auto after = swarm(matrix, player, display,
                             swarm_phase(swarm_period - step, step, 1), single);
    const auto middle = swarm(matrix, player, display, 30, single);
    const auto next = swarm(matrix, player, display, 30 + step, single);
    if (before.count && after.count && middle.count && next.count) {
        const float wrapped = std::abs(before.blobs[0].head.x - after.blobs[0].head.x);
        const float ordinary = std::abs(middle.blobs[0].head.x - next.blobs[0].head.x);
        assert(wrapped < ordinary * 1.5f + .001f);
    }
    assert(swarm_phase(swarm_period - step, step, 1) < step);


    SwarmMotion motion;


    const float frame = 1.0f / 60;
    auto step_motion = [&](bool valid, int32_t id, const SwarmTarget& at) {
        return motion.update(frame, valid, id, at, 1);
    };
    auto arrival = step_motion(true, 7, player);
    assert(motion.entity_id == 7 && arrival.draws && arrival.fade > 0 && arrival.fade < 1);
    for (int i = 0; i < 30; ++i) arrival = step_motion(true, 7, player);
    assert(arrival.fade > .98f && motion.seconds > 0);
    const float clock = motion.seconds;


    const auto other = target_from_feet({3, -1.6f, -9}, .6f, 1.8f);
    float lowest = 1;
    for (int i = 0; i < 40; ++i) {
        const auto swap = step_motion(true, 9, other);
        lowest = std::min(lowest, swap.fade);
    }
    assert(motion.entity_id == 9 && lowest < .05f);
    assert(step_motion(true, 9, other).fade > 0 && motion.seconds > clock);

    const auto held = motion.target.centre;
    SwarmMotion::Step gone{};
    for (int i = 0; i < 60; ++i) gone = step_motion(false, 0, player);
    assert(!gone.draws && motion.entity_id == -1);
    assert(held.x == other.centre.x);

    SwarmMotion stalled;
    stalled.update(frame, true, 4, player, 1);
    const auto resumed = stalled.update(5, true, 4, player, 1);
    assert(resumed.delta <= swarm_stall && resumed.fade < 1 && stalled.seconds <= swarm_period);

    SwarmMotion measured;
    assert(measured.measure() == 1.0f / 60 && measured.measure() < swarm_stall);


    auto modules = make_module_manager();
    auto& module = *static_cast<TargetEspModule*>(modules.find("targetesp"));
    assert(!module.enabled() && module.category == Category::Visual);
    assert(!module.snapshot(0x30D163).active());
    module.set_enabled(true);

    std::this_thread::sleep_for(std::chrono::milliseconds(5));
    const auto snapshot = module.snapshot(0x30D163);
    assert(snapshot.active() && snapshot.fade > 0);
    assert(std::abs(snapshot.swarm.tail_length - 2.1f) < .001f);
    assert(std::abs(snapshot.swarm.blue - 1) < .01f && snapshot.swarm.red < snapshot.swarm.green);
    assert(module.speed() == 1);
    module.setting<NumberSetting>("glow").set(0);
    assert(!module.snapshot(0x30D163).active() && !module.setting_visible("size"));
    module.setting<NumberSetting>("glow").set(2);
    module.setting<ColorSetting>("color").link(true);
    module.setting<NumberSetting>("tail").set(4);
    auto restored = make_module_manager();
    assert(apply_config(restored, serialize_config(modules)).empty());
    const auto copy = static_cast<TargetEspModule*>(restored.find("targetesp"))->snapshot(0xFF0000);
    assert(copy.swarm.tail_length == 4 && copy.swarm.glow == 2);
    assert(copy.swarm.red == 1 && copy.swarm.green == 0 && copy.swarm.blue == 0);

    restored.find("targetesp")->set_enabled(false);
    assert(static_cast<TargetEspModule*>(restored.find("targetesp"))->snapshot(0).active());
}
static void equipment_test() {
    OnyxEspEntity entity{};
    entity.id = 1; entity.name = "A long player name";
    entity.y = -.5f; entity.width = .4f; entity.height = 1;
    entity.distance = 8; entity.flags = ONYX_BOX_PLAYER;
    entity.health = 12; entity.max_health = 20;
    for (auto& item : entity.armour) {
        item.valid = item.model = 1; item.u1 = item.v1 = 1; item.tint = 0xFFFFFF;
    }
    OnyxEspWorld world{};
    world.valid = 1; world.struct_size = sizeof(world);
    world.entities = &entity; world.entity_count = 1;
    boxes::Matrix matrix{};
    for (int i : {0, 5, 10, 15}) world.view_projection[i] = matrix.m[i] = 1;
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    const auto shape = boxes::shape_of(matrix, {entity.x, entity.y, entity.z}, entity.width, entity.height, {display.x, display.y});
    const ImTextureID atlases[]{90, 91};
    for (auto side : {EspSide::Right, EspSide::Left, EspSide::Top, EspSide::Bottom})
    for (double scale : {.5, 1., 3.})
    for (bool name : {false, true})
    for (int pieces : {0, 1, 3, 6}) {
        for (int slot = 0; slot < ONYX_ESP_SLOTS; ++slot)
            entity.armour[slot].valid = pieces == 6 || (slot % 2 == 0 && slot / 2 < pieces);
        EspSnapshot config{};
        config.fade = 1; config.side = side; config.scale = scale;
        config.name = name; config.health = name ? EspHealth::Bar : EspHealth::Off;
        EntityFades<EspTrail> fades;
        EspOrder order;
        OnyxItemIcons icons{};
        std::vector<ui::Rect> plates;
        for (int frame = 0; frame < 30; ++frame) {
            ImGui::NewFrame();
            auto* draw = ImGui::GetBackgroundDrawList();
            ui::Painter p{draw, 1};
            icons.count = 0;
            order.begin(draw);
            draw_esp(p, &world, config, display, atlases, backdrop, false, fades, 1.f / 60, 0, &icons, order);
            order.end(draw);
            plates = images(*draw, backdrop);
            ImGui::Render();
            finite_geometry();
        }
        assert(icons.count == unsigned(pieces));
        assert(plates.size() == unsigned(name) + unsigned(pieces > 0));
        if (!pieces) continue;
        const auto& block = plates.back();
        const bool horizontal = side == EspSide::Top || side == EspSide::Bottom;
        if (pieces == 1) assert(std::abs(block.width() - block.height()) < .001f);
        else assert(horizontal ? block.width() > block.height() : block.height() > block.width());
        if (side == EspSide::Top) assert(block.max.y < (name ? plates.front().min.y : shape.min.y));
        if (side == EspSide::Bottom) assert(block.min.y > shape.max.y);
        if (side == EspSide::Left) assert(block.max.x < shape.min.x);
        if (side == EspSide::Right) assert(block.min.x > shape.max.x);
        for (unsigned i = 0; i < icons.count; ++i) {
            const auto& icon = icons.items[i];
            assert(icon.slot == int(pieces == 6 ? i : i * 2));
            assert(icon.x >= block.min.x && icon.y >= block.min.y);
            assert(icon.x + icon.size <= block.max.x && icon.y + icon.size <= block.max.y);
            if (i) {
                const auto& previous = icons.items[i - 1];
                assert(horizontal ? icon.x > previous.x && icon.y == previous.y
                                  : icon.y > previous.y && icon.x == previous.x);
            }
        }
    }
}
static void zombie_test() {
    auto modules = make_module_manager();
    auto& esp = static_cast<EspModule&>(*modules.find("esp"));
    OnyxEspEntity entity{};
    entity.id = 42; entity.name = "Zombie";
    entity.y = -.5f; entity.width = .3f; entity.height = .8f;
    entity.distance = 8;
    entity.flags = ONYX_BOX_LIVING | ONYX_BOX_HOSTILE | ONYX_BOX_VISIBLE;
    entity.health = entity.max_health = 20;
    OnyxEspWorld world{};
    world.valid = 1; world.struct_size = sizeof(world);
    world.entities = &entity; world.entity_count = 1;
    for (int i : {0, 5, 10, 15}) world.view_projection[i] = 1;
    const ImTextureID atlases[]{90, 91};
    for (bool hostile : {false, true}) {
        esp.setting<MultiSelectSetting>("targets").set(1, hostile);
        auto config = esp.snapshot(0xFFFFFF);
        config.fade = 1;
        EntityFades<EspTrail> fades;
        EspOrder order;
        ImGui::NewFrame();
        auto* draw = ImGui::GetBackgroundDrawList();
        order.begin(draw);
        draw_esp({draw, 1}, &world, config, ImGui::GetIO().DisplaySize,
                 atlases, backdrop, false, fades, 1.f / 60, 0, nullptr, order);
        order.end(draw);
        assert(images(*draw, backdrop).size() == (hostile ? 1u : 0u));
        ImGui::Render();
        finite_geometry();
    }
}
static void crowded_zombie_test() {
    const ImTextureID atlases[]{90, 91};
    for (int count : {129, 1025}) for (bool sword : {false, true}) {
        std::vector<OnyxEspEntity> entities(count);
        for (int i = 0; i < count; ++i) {
            auto& entity = entities[i];
            entity.id = i + 1; entity.name = "Item";
            entity.flags = ONYX_BOX_ITEM;
            entity.y = -.5f; entity.width = .3f; entity.height = .8f;
            entity.distance = 8;
        }
        auto& zombie = entities.back();
        zombie.name = "Zombie";
        zombie.flags = ONYX_BOX_LIVING | ONYX_BOX_HOSTILE | ONYX_BOX_VISIBLE;
        zombie.health = zombie.max_health = 20;
        auto& held = zombie.armour[4];
        held.valid = sword; held.u1 = held.v1 = 1; held.tint = 0xFFFFFF;
        OnyxEspWorld world{};
        world.valid = 1; world.struct_size = sizeof(world);
        world.entities = entities.data(); world.entity_count = entities.size();
        for (int i : {0, 5, 10, 15}) world.view_projection[i] = 1;
        EspSnapshot config{};
        config.fade = 1; config.targets = 1u << static_cast<unsigned>(BoxKind::Hostile);
        EntityFades<EspTrail> fades;
        EspOrder order;
        ImGui::NewFrame();
        auto* draw = ImGui::GetBackgroundDrawList();
        order.begin(draw);
        draw_esp({draw, 1}, &world, config, ImGui::GetIO().DisplaySize,
                 atlases, backdrop, false, fades, 1.f / 60, 0, nullptr, order);
        order.end(draw);


        assert(images(*draw, backdrop).size() == (sword ? 2u : 1u));
        assert(images(*draw, atlases[0]).size() == (sword ? 1u : 0u));
        ImGui::Render();
        finite_geometry();
    }
}
static void hud_test(const MenuFonts& fonts, float scale, bool compact) {
    ImGui::GetIO().DisplaySize = {960, 640};
    ImGui::GetIO().DisplayFramebufferScale = {scale, scale};
    fonts.select(ImGui::GetIO(), scale);
    auto* heading = fonts.hud_headings[MenuFonts::index(scale)];
    auto* key_font = fonts.hud_keys[MenuFonts::index(scale)];
    auto modules = make_module_manager();
    auto& appearance = *modules.find("appearance");
    appearance.setting<SelectSetting>("motion").set(1);
    auto& mode = modules.find("keybinds")->setting<SelectSetting>("mode");
    assert(mode.value() == 0);
    assert(modules.find("keybinds")->setting_visible("mode"));
    mode.set(compact ? 0 : 1);

    const float header_height = compact ? 32 : 40, row_height = compact ? 22 : 26;



    const float text_slack = .5f / scale + .001f;



    const float plate_slack = 1.0f / scale + .001f;
    const float pad_x = compact ? 11 : 13, pad_y = compact ? 5 : 9;
    const float title_x = compact ? 35 : 41, gap = compact ? 6 : 8;
    const float body_top = header_height + pad_y;
    HudUi hud;
    OnyxHudTarget target{};
    target.valid = target.player = 1; target.id = 2; target.max_health = 20; target.health = 15;
    target.face_u0 = target.face_v0 = .125f; target.face_u1 = target.face_v1 = .25f;
    target.face_aspect = 1;

    target.combat_id = target.id;
    std::memset(target.name, 'W', sizeof(target.name) - 1);
    const auto frame = [&](const OnyxHudTarget* current, float reveal = 1, const OnyxInput* chat = nullptr) {
        ImGui::NewFrame();
        hud.draw(modules, true, true, reveal, {backdrop, ImGui::GetIO().DisplaySize, false}, heading, {90, {0, 0}, {1, 1}, 2, true}, chat, current, portrait, key_font);
        ImGui::Render();
        finite_geometry();
    };

    const auto backdrop_vertices = [](const ImDrawList& draw) {
        std::vector<ImVec2> points;
        for (const auto& cmd : draw.CmdBuffer) {
            if (cmd.TextureId != backdrop) continue;
            for (unsigned i = 0; i < cmd.ElemCount; ++i)
                points.push_back(draw.VtxBuffer[cmd.VtxOffset + draw.IdxBuffer[cmd.IdxOffset + i]].pos);
        }
        return points;
    };
    for (bool inherit : {true, false}) for (double radius : {0., 3., 6., 15.}) {
        appearance.setting<BooleanSetting>("hud_inherit").value = inherit;
        appearance.setting<NumberSetting>("hud_rounding").set(radius);
        frame(&target);
        for (const char* name : {"##onyx-watermark", "##onyx-keybinds", "##onyx-targethud", "##onyx-potions"}) {
            const auto* window = ImGui::FindWindowByName(name);
            assert(window);
            const auto panels = images(*window->DrawList, backdrop);
            assert(panels.size() == 1);

            const float fringe = radius > 0 ? .5f : 0;
            const ui::Rect rect{{panels[0].min.x + fringe, panels[0].min.y + fringe},
                                {panels[0].max.x - fringe, panels[0].max.y - fringe}};
            const float expected_radius = std::min(float(radius),
                std::max(0.f, std::min(rect.width(), rect.height()) * .5f - 1));



            assert(std::abs(expected_radius - float(radius)) < .01f);
            ImDrawList expected(ImGui::GetDrawListSharedData());
            expected._ResetForNewFrame();
            expected.PushClipRectFullScreen();
            const ui::Painter ink{&expected, 1};
            ui::plate_surface(ink, rect, {backdrop, ImGui::GetIO().DisplaySize, false},
                              0, 0, expected_radius, false);
            const auto actual_points = backdrop_vertices(*window->DrawList);
            const auto expected_points = backdrop_vertices(expected);
            assert(!actual_points.empty() && actual_points.size() == expected_points.size());
            for (size_t i = 0; i < actual_points.size(); ++i) {
                assert(std::abs(actual_points[i].x - expected_points[i].x) < .001f);
                assert(std::abs(actual_points[i].y - expected_points[i].y) < .001f);
            }
        }
    }
    appearance.setting<BooleanSetting>("hud_inherit").value = true;
    appearance.setting<NumberSetting>("hud_rounding").set(6);
    frame(&target);
    auto* keys = ImGui::FindWindowByName("##onyx-keybinds");

    const ui::Painter measure{keys ? keys->DrawList : nullptr, 1};
    const float header_width = title_x + heading->CalcTextSizeA(16, FLT_MAX, 0, "Keybinds").x + pad_x;
    assert(keys && std::abs(keys->Size.x - header_width) < 1 && keys->Size.x < 180 && keys->Size.y == header_height);
    assert(images(*keys->DrawList, backdrop).size() == 1);
    const auto check_divider = [&](bool visible) {
        const ui::Painter ink{keys->DrawList, 1};
        const auto color = ink.white(.16f);
        ui::Rect bounds{{FLT_MAX, FLT_MAX}, {-FLT_MAX, -FLT_MAX}};
        int vertices = 0;
        for (const auto& vertex : keys->DrawList->VtxBuffer) {
            if (vertex.col != color) continue;
            ++vertices;
            bounds.min.x = std::min(bounds.min.x, vertex.pos.x);
            bounds.min.y = std::min(bounds.min.y, vertex.pos.y);
            bounds.max.x = std::max(bounds.max.x, vertex.pos.x);
            bounds.max.y = std::max(bounds.max.y, vertex.pos.y);
        }
        assert(vertices == (visible ? 4 : 0));
        if (!visible) return;
        const auto panel = images(*keys->DrawList, backdrop).front();
        assert(std::abs(bounds.min.x - (panel.min.x + .5f + pad_x)) < .001f);
        assert(std::abs(bounds.max.x - (panel.max.x - .5f - pad_x)) < .001f);
        assert(std::abs(bounds.min.y - (std::floor((panel.min.y + .5f + header_height) * scale) / scale - 1 / scale)) < .001f);
        assert(std::abs(bounds.height() * scale - 1) < .001f);
    };
    check_divider(false);


    const auto panel = images(*keys->DrawList, backdrop).front();
    const ImVec2 icon_at(panel.min.x + .5f + (compact ? 14 : 17),
                         panel.min.y + .5f + (header_height - 12) * .5f);
    const auto icon_ink = measure.rgb(ui::preferences(modules).hud_primary);
    const auto icon_covers = [&](float x, float y) {

        const ImVec2 point(icon_at.x + x * .6f, icon_at.y + y * .6f);
        const auto cross = [](ImVec2 a, ImVec2 b, ImVec2 c) {
            return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
        };
        for (const auto& cmd : keys->DrawList->CmdBuffer) {
            for (unsigned i = 0; i + 2 < cmd.ElemCount; i += 3) {
                const auto& a = keys->DrawList->VtxBuffer[cmd.VtxOffset + keys->DrawList->IdxBuffer[cmd.IdxOffset + i]];
                const auto& b = keys->DrawList->VtxBuffer[cmd.VtxOffset + keys->DrawList->IdxBuffer[cmd.IdxOffset + i + 1]];
                const auto& c = keys->DrawList->VtxBuffer[cmd.VtxOffset + keys->DrawList->IdxBuffer[cmd.IdxOffset + i + 2]];
                if (a.col != icon_ink && b.col != icon_ink && c.col != icon_ink) continue;
                if (std::abs(cross(a.pos, b.pos, c.pos)) < .0001f) continue;
                const float ab = cross(a.pos, b.pos, point), bc = cross(b.pos, c.pos, point), ca = cross(c.pos, a.pos, point);
                if ((ab >= 0 && bc >= 0 && ca >= 0) || (ab <= 0 && bc <= 0 && ca <= 0)) return true;
            }
        }
        return false;
    };
    for (ImVec2 point : {ImVec2(10, 7), ImVec2(13, 10), ImVec2(10, 13), ImVec2(7, 10),
                         ImVec2(1, 4), ImVec2(19, 4), ImVec2(1, 16), ImVec2(19, 16)})
        assert(icon_covers(point.x, point.y));
    for (ImVec2 point : {ImVec2(4, 4), ImVec2(16, 4), ImVec2(4, 16), ImVec2(16, 16), ImVec2(10, 10)})
        assert(!icon_covers(point.x, point.y));
    const auto uses_glyph = [&](ImFont* font, char letter, float top, float bottom) {
        const auto* glyph = font->FindGlyph(letter);
        for (const auto& v : keys->DrawList->VtxBuffer)
            if (v.pos.y >= top && v.pos.y < bottom && v.uv.x == glyph->U0 && v.uv.y == glyph->V0) return true;
        return false;
    };
    assert(uses_glyph(heading, 'K', keys->Pos.y, keys->Pos.y + header_height));
    assert(!uses_glyph(measure.face(16), 'K', keys->Pos.y, keys->Pos.y + header_height));
    const auto header_text = text_bounds(*keys->DrawList,
        {{panel.min.x + .5f + title_x, panel.min.y + .5f}, {panel.max.x, panel.min.y + .5f + header_height}});


    ui::Rect icon_bounds{{FLT_MAX, FLT_MAX}, {-FLT_MAX, -FLT_MAX}};


    for (const auto& v : keys->DrawList->VtxBuffer) {
        if (v.col != icon_ink
            || v.pos.x < icon_at.x - 1 || v.pos.x > icon_at.x + 13
            || v.pos.y < icon_at.y - 1 || v.pos.y > icon_at.y + 13) continue;
        icon_bounds.min.y = std::min(icon_bounds.min.y, v.pos.y);
        icon_bounds.max.y = std::max(icon_bounds.max.y, v.pos.y);
    }
    assert(icon_bounds.min.y < icon_bounds.max.y);
    ui::Rect capital{{FLT_MAX, FLT_MAX}, {-FLT_MAX, -FLT_MAX}};
    const auto* glyph = heading->FindGlyph('K');
    for (const auto& v : keys->DrawList->VtxBuffer) {
        if ((v.uv.x != glyph->U0 && v.uv.x != glyph->U1)
            || (v.uv.y != glyph->V0 && v.uv.y != glyph->V1)
            || v.pos.y < panel.min.y || v.pos.y >= panel.min.y + .5f + header_height) continue;
        capital.min.y = std::min(capital.min.y, v.pos.y);
        capital.max.y = std::max(capital.max.y, v.pos.y);
    }
    assert(capital.min.y < capital.max.y);
    const float icon_center = (icon_bounds.min.y + icon_bounds.max.y) * .5f;
    assert(std::abs(icon_center - (panel.min.y + .5f + header_height * .5f)) < .001f);
    assert(std::abs((capital.min.y + capital.max.y) * .5f - icon_center) < text_slack);
    assert(header_text.min.y >= panel.min.y + .5f);
    assert(header_text.max.y < panel.min.y + .5f + header_height);
    const auto* watermark = ImGui::FindWindowByName("##onyx-watermark");
    assert(watermark && watermark->Size.y == 32);
    const auto watermark_panel = images(*watermark->DrawList, backdrop).front();
    const auto logos = images(*watermark->DrawList, 90);
    assert(logos.size() == 1 && logos[0].width() == 18 && logos[0].height() == 9);
    assert(std::abs(logos[0].min.x - (watermark_panel.min.x + .5f + 11)) < .001f);
    const float watermark_center = (watermark_panel.min.y + watermark_panel.max.y) * .5f;
    assert(std::abs((logos[0].min.y + logos[0].max.y) * .5f - watermark_center) < .001f);



    const auto title_ink = [&](ImU32 colour) {
        ui::Rect bounds{{FLT_MAX, FLT_MAX}, {-FLT_MAX, -FLT_MAX}};
        for (const auto& cmd : watermark->DrawList->CmdBuffer) {
            if (cmd.TextureId != ImGui::GetIO().Fonts->TexID) continue;
            for (unsigned i = 0; i < cmd.ElemCount; ++i) {
                const auto& v = watermark->DrawList->VtxBuffer[cmd.VtxOffset + watermark->DrawList->IdxBuffer[cmd.IdxOffset + i]];
                if (v.col != colour) continue;
                bounds.min.y = std::min(bounds.min.y, v.pos.y);
                bounds.max.y = std::max(bounds.max.y, v.pos.y);
            }
        }
        return bounds;
    };
    const ImU32 title_colour = ui::Painter{watermark->DrawList, 1}.white();
    const auto watermark_text = title_ink(title_colour);
    assert(watermark_text.min.y < watermark_text.max.y);



    const float title_scale = 16 / heading->FontSize;
    const auto* cap = heading->FindGlyph('H');
    float ink_top = FLT_MAX;
    for (const char* c = "Onyx Client"; *c; ++c)
        if (const auto* g = heading->FindGlyph(*c); g && g->Visible) ink_top = std::min(ink_top, g->Y0);
    assert(ink_top != FLT_MAX);
    assert(std::abs(watermark_text.min.y
        - (watermark_center + (ink_top - (cap->Y0 + cap->Y1) * .5f) * title_scale)) < text_slack);


    assert(std::abs(watermark_panel.width() - 1
        - (11 + 18 + 6 + heading->CalcTextSizeA(16, FLT_MAX, 0, "Onyx Client").x + 11)) < plate_slack);


    appearance.setting<BooleanSetting>("hud_gradient").value = true;
    frame(&target);
    assert(title_ink(title_colour).min.y > title_ink(title_colour).max.y);
    appearance.setting<BooleanSetting>("hud_gradient").value = false;
    frame(&target);
    assert(title_ink(title_colour).min.y < title_ink(title_colour).max.y);
    auto& sprint = *modules.find("autosprint");
    sprint.bind.set(65); sprint.set_enabled(true);
    const auto check_keycap = [&](float expected_width) {
        const auto prefs = ui::preferences(modules);
        const ui::Painter ink{keys->DrawList, 1};
        const auto fill = ink.rgb(prefs.hud_secondary, .12f);
        ui::Rect bounds{{FLT_MAX, FLT_MAX}, {-FLT_MAX, -FLT_MAX}};
        int vertices = 0;
        for (const auto& v : keys->DrawList->VtxBuffer) {
            if (v.col != fill) continue;
            ++vertices;
            bounds.min.x = std::min(bounds.min.x, v.pos.x);
            bounds.min.y = std::min(bounds.min.y, v.pos.y);
            bounds.max.x = std::max(bounds.max.x, v.pos.x);
            bounds.max.y = std::max(bounds.max.y, v.pos.y);
        }
        assert(vertices > 0);

        assert(std::abs(bounds.width() - (expected_width - 1)) < .001f);
        assert(std::abs(bounds.height() - 17) < .001f);
        assert(std::abs(bounds.min.x - (keys->Pos.x + pad_x + .5f)) < .001f);
        const auto panel = images(*keys->DrawList, backdrop).front();
        assert(std::abs((bounds.min.y + bounds.max.y) * .5f - (panel.min.y + .5f + body_top + row_height * .5f)) < .001f);
        const float center = (bounds.min.y + bounds.max.y) * .5f;
        const float row_top = panel.min.y + .5f + body_top;
        const auto name_text = text_bounds(*keys->DrawList,
            {{bounds.max.x + .5f + gap, row_top}, {panel.max.x - .5f - pad_x, row_top + row_height}});
        const auto key_text = text_bounds(*keys->DrawList,
            {{bounds.min.x - .5f, row_top}, {bounds.max.x + .5f, row_top + row_height}});
        assert(key_text.max.x < name_text.min.x);
        assert(name_text.min.x >= bounds.max.x + .5f + gap);
        assert(std::abs((name_text.min.y + name_text.max.y) * .5f - center) < text_slack);
        assert(std::abs((key_text.min.y + key_text.max.y) * .5f - center) < text_slack);


        assert(std::abs((bounds.min.y - (panel.min.y + .5f + header_height))
                        - (panel.max.y - .5f - bounds.max.y)) < .001f);
    };
    frame(&target);
    const float compact_width = std::max(header_width, measure.measure(sprint.name.c_str(), 16) + 18 + 2 * pad_x + gap);
    assert(std::abs(keys->Size.x - compact_width) < 1 && keys->Size.x < 180);
    assert(keys->Size.y == header_height + row_height + 2 * pad_y);
    check_keycap(18);
    check_divider(true);





    if (heading->FontSize == std::floor(16 * scale + .5f)) {
        const auto white = ImGui::GetIO().Fonts->TexUvWhitePixel;
        const ImU32 ink = ui::Painter{keys->DrawList, 1}.white();
        int glyphs = 0;
        for (const auto* window : {keys, ImGui::FindWindowByName("##onyx-watermark")}) {
            for (const auto& cmd : window->DrawList->CmdBuffer) {
                if (cmd.TextureId != ImGui::GetIO().Fonts->TexID) continue;
                for (unsigned i = 0; i < cmd.ElemCount; ++i) {
                    const auto& v = window->DrawList->VtxBuffer[cmd.VtxOffset + window->DrawList->IdxBuffer[cmd.IdxOffset + i]];


                    if (v.col != ink || (v.uv.x == white.x && v.uv.y == white.y)) continue;
                    ++glyphs;




                    assert(std::abs(v.pos.y * scale - std::round(v.pos.y * scale)) < .01f);
                }
            }
        }
        assert(glyphs > 0);
    }




    for (const char* name : {"##onyx-keybinds", "##onyx-watermark", "##onyx-targethud"}) {
        const auto* window = ImGui::FindWindowByName(name);
        assert(window);
        const auto hairline = ui::Painter{window->DrawList, 1}.white(.085f);
        bool seen = false;
        for (const auto& cmd : window->DrawList->CmdBuffer) {
            ui::Rect b{{FLT_MAX, FLT_MAX}, {-FLT_MAX, -FLT_MAX}};
            for (unsigned i = 0; i < cmd.ElemCount; ++i) {
                const auto& v = window->DrawList->VtxBuffer[cmd.VtxOffset + window->DrawList->IdxBuffer[cmd.IdxOffset + i]];
                if (v.col != hairline) continue;
                b.min.x = std::min(b.min.x, v.pos.x); b.max.x = std::max(b.max.x, v.pos.x);
                b.min.y = std::min(b.min.y, v.pos.y); b.max.y = std::max(b.max.y, v.pos.y);
            }
            if (b.min.x > b.max.x) continue;
            seen = true;
            assert(b.min.x >= cmd.ClipRect.x - .001f && b.max.x <= cmd.ClipRect.z + .001f);
            assert(b.min.y >= cmd.ClipRect.y - .001f && b.max.y <= cmd.ClipRect.w + .001f);
        }
        assert(seen);
        const auto edges = images(*window->DrawList, backdrop).front();

        for (float edge : {edges.min.y + .5f, edges.max.y - .5f, edges.min.x + .5f, edges.max.x - .5f})
            assert(std::abs(edge * scale - std::round(edge * scale)) < .01f);
    }
    assert(uses_glyph(key_font, 'A', keys->Pos.y + body_top, keys->Pos.y + body_top + row_height));
    assert(uses_glyph(measure.face(16), 'A', keys->Pos.y + body_top, keys->Pos.y + body_top + row_height));



    auto& keybinds = *modules.find("keybinds");
    const float left_width = keys->Size.x;
    keybinds.setting<SelectSetting>("key_side").set(1);
    frame(&target);
    {
        const auto prefs = ui::preferences(modules);
        const ui::Painter ink{keys->DrawList, 1};
        const auto fill = ink.rgb(prefs.hud_secondary, .12f);
        ui::Rect cap{{FLT_MAX, FLT_MAX}, {-FLT_MAX, -FLT_MAX}};
        for (const auto& v : keys->DrawList->VtxBuffer) {
            if (v.col != fill) continue;
            cap.min.x = std::min(cap.min.x, v.pos.x); cap.max.x = std::max(cap.max.x, v.pos.x);
            cap.min.y = std::min(cap.min.y, v.pos.y); cap.max.y = std::max(cap.max.y, v.pos.y);
        }
        assert(cap.min.x < cap.max.x);
        const auto panel = images(*keys->DrawList, backdrop).front();
        assert(std::abs(cap.width() - 17) < .001f && std::abs(cap.height() - 17) < .001f);



        assert(std::abs(cap.max.x - (panel.max.x - 1 - pad_x)) < .001f);
        const float row_top = panel.min.y + .5f + body_top;



        const auto ink_bounds = [&](ImU32 colour, ui::Rect region) {
            const auto white = ImGui::GetIO().Fonts->TexUvWhitePixel;
            ui::Rect b{{FLT_MAX, FLT_MAX}, {-FLT_MAX, -FLT_MAX}};
            for (const auto& cmd : keys->DrawList->CmdBuffer) {
                if (cmd.TextureId != ImGui::GetIO().Fonts->TexID) continue;
                for (unsigned i = 0; i < cmd.ElemCount; ++i) {
                    const auto& v = keys->DrawList->VtxBuffer[cmd.VtxOffset + keys->DrawList->IdxBuffer[cmd.IdxOffset + i]];
                    if (v.col != colour || (v.uv.x == white.x && v.uv.y == white.y)) continue;
                    if (v.pos.x < region.min.x || v.pos.x > region.max.x
                        || v.pos.y < region.min.y || v.pos.y > region.max.y) continue;
                    b.min.x = std::min(b.min.x, v.pos.x); b.max.x = std::max(b.max.x, v.pos.x);
                    b.min.y = std::min(b.min.y, v.pos.y); b.max.y = std::max(b.max.y, v.pos.y);
                }
            }
            return b;
        };
        const auto name_text = ink_bounds(ink.white(),
            {{panel.min.x, row_top}, {cap.min.x - .5f, row_top + row_height}});
        const auto key_text = ink_bounds(ink.rgb(prefs.hud_secondary),
            {{cap.min.x - .5f, row_top}, {cap.max.x + .5f, row_top + row_height}});
        assert(name_text.min.x < name_text.max.x && key_text.min.x < key_text.max.x);



        assert(name_text.min.x >= panel.min.x + .5f + pad_x - text_slack);
        assert(name_text.min.x < panel.min.x + .5f + pad_x + 3);
        const float centre = (cap.min.y + cap.max.y) * .5f;
        assert(std::abs((name_text.min.y + name_text.max.y) * .5f - centre) < text_slack);
        assert(std::abs((key_text.min.y + key_text.max.y) * .5f - centre) < text_slack);
        assert(keys->Size.x == left_width);
    }
    keybinds.setting<SelectSetting>("key_side").set(0);
    frame(&target);
    check_keycap(18);
    sprint.bind.set(345);
    frame(&target);
    const float named_width = key_font->CalcTextSizeA(14, FLT_MAX, 0, "RIGHT CONTROL").x + 6;
    check_keycap(named_width);
    assert(std::abs(keys->Size.x - std::max(header_width,
        measure.measure(sprint.name.c_str(), 16) + named_width + 2 * pad_x + gap)) < 1);
    sprint.bind.set(65);
    auto long_name = std::make_unique<Module>("long", std::string(80, 'W'), Category::Visual);
    long_name->bind.set(345); long_name->set_enabled(true);
    modules.add(std::move(long_name));
    frame(&target);
    assert(keys->Size.y == header_height + 2 * row_height + 2 * pad_y && keys->Size.x > 180);
    const auto key_plates = images(*keys->DrawList, backdrop);

    assert(key_plates.size() == 1);
    assert(std::abs(key_plates.front().height() - (keys->Size.y + 1)) < .001f);
    for (const char* name : {"##onyx-watermark", "##onyx-targethud"}) {
        const auto* window = ImGui::FindWindowByName(name);
        assert(window && images(*window->DrawList, backdrop).size() == 1);
    }

    OnyxInput chat{};
    chat.mouse_x = (keys->Pos.x + 20) * scale; chat.mouse_y = (keys->Pos.y + 50) * scale;
    frame(&target, 1, &chat);
    chat.mouse_left = 1;
    frame(&target, 1, &chat);
    chat.mouse_y += 80 * scale;
    frame(&target, 1, &chat);
    const auto moved_y = modules.find("keybinds")->setting<NumberSetting>("y").value();
    assert(moved_y > 10);
    auto restored = make_module_manager();
    assert(apply_config(restored, serialize_config(modules)).empty());
    assert(restored.find("keybinds")->setting<NumberSetting>("y").value() == moved_y);
    assert(restored.find("keybinds")->setting<SelectSetting>("mode").value() == mode.value());

    {
        auto* potions = modules.find("potions");
        assert(potions && potions->enabled() && potions->setting_visible("mode") && !potions->setting_visible("x"));
        potions->setting<SelectSetting>("mode").set(compact ? 0 : 1);
        OnyxHudEffect effects[2]{};
        effects[0].id = 1; effects[0].amplifier = 1; effects[0].seconds = 83; effects[0].icon = 1;
        effects[0].u0 = effects[0].v0 = 0; effects[0].u1 = effects[0].v1 = .1f;
        std::strcpy(effects[0].name, "Speed");
        effects[1].id = 16; effects[1].infinite = 1;
        std::strcpy(effects[1].name, "Night Vision");
        const auto potions_frame = [&](uint32_t count) {
            ImGui::NewFrame();
            hud.draw(modules, true, true, 1, {backdrop, ImGui::GetIO().DisplaySize, false}, heading,
                     {90, {0, 0}, {1, 1}, 2, true}, nullptr, &target, portrait, key_font,
                     portrait, effects, count);
            ImGui::Render();
            finite_geometry();
        };
        potions_frame(0);
        auto* potions_window = ImGui::FindWindowByName("##onyx-potions");
        assert(potions_window && potions_window->Size.y == header_height);
        potions_frame(2);
        const auto full = potions_window->Size;
        assert(std::abs(full.y - (header_height + 2 * pad_y + 2 * row_height)) < .01f);
        assert(full.x > header_width);

        assert(images(*potions_window->DrawList, portrait).size() == 1);
        potions_frame(1);
        assert(std::abs(potions_window->Size.y - (header_height + 2 * pad_y + row_height)) < .01f);
        potions_frame(0);
        assert(potions_window->Size.y == header_height);

        auto& hide_empty = potions->setting<BooleanSetting>("hide_empty");
        assert(!hide_empty.value && potions->setting_visible("hide_empty"));
        for (const auto& setting : modules.find("keybinds")->settings) assert(setting.id != "hide_empty");
        hide_empty.value = true;
        potions_frame(0);
        assert(!potions_window->Active);
        potions_frame(1);
        assert(potions_window->Active && potions_window->Size.y > header_height);
        potions_frame(0);
        OnyxInput typing{};
        ImGui::NewFrame();
        hud.draw(modules, true, true, 1, {backdrop, ImGui::GetIO().DisplaySize, false}, heading,
                 {90, {0, 0}, {1, 1}, 2, true}, &typing, &target, portrait, key_font, portrait, effects, 0);
        ImGui::Render();
        assert(potions_window->Active && potions_window->Size.y == header_height);
        hide_empty.value = false;
        potions->setting<NumberSetting>("y").set(55);
        potions->setting<SelectSetting>("mode").set(1);
        auto reloaded = make_module_manager();
        assert(apply_config(reloaded, serialize_config(modules)).empty());
        assert(reloaded.find("potions")->setting<NumberSetting>("y").value() == 55);
        assert(reloaded.find("potions")->setting<SelectSetting>("mode").value() == 1);
        potions->setting<NumberSetting>("y").set(40);
        potions->setting<SelectSetting>("mode").set(0);
    }
    for (float hp : {0.f, -1.f, 200.f}) { target.health = hp; frame(&target); }
    target.health = std::numeric_limits<float>::quiet_NaN();
    frame(&target);
    assert(!ImGui::FindWindowByName("##onyx-targethud")->Active);
    target.health = 10;
    appearance.setting<BooleanSetting>("glass").value = false;
    frame(&target);
    assert(images(*keys->DrawList, backdrop).empty());

    appearance.setting<BooleanSetting>("hud_inherit").value = false;
    frame(&target);
    assert(images(*keys->DrawList, backdrop).size() == 1);
    appearance.setting<SelectSetting>("motion").set(0);
    for (int i = 0; i < 60; ++i) frame(&target);
    frame(nullptr);
    assert(hud.target_visible(modules));
    assert(images(*ImGui::FindWindowByName("##onyx-targethud")->DrawList, portrait).empty());
    for (int i = 0; i < 60; ++i) frame(nullptr);
    assert(!hud.target_visible(modules));
    frame(&target, 0);
    assert(!keys->Active);


    appearance.setting<SelectSetting>("motion").set(1);
    auto& targethud = *modules.find("targethud");
    assert(targethud.setting<BooleanSetting>("outcome_label").value && !targethud.setting<BooleanSetting>("outcome_bar").value);
    assert(targethud.setting_visible("outcome_by") && !targethud.setting_visible("x"));
    const auto card = [&] { return ImGui::FindWindowByName("##onyx-targethud"); };
    const auto tinted = [&](unsigned rgb, float below = -FLT_MAX) {
        const ui::Painter ink{card()->DrawList, 1};
        const auto colour = ink.rgb(rgb);
        ui::Rect bounds{{FLT_MAX, FLT_MAX}, {-FLT_MAX, -FLT_MAX}};
        int vertices = 0;
        for (const auto& v : card()->DrawList->VtxBuffer) {
            if (v.col != colour || v.pos.y < below) continue;
            ++vertices;
            bounds.min.x = std::min(bounds.min.x, v.pos.x); bounds.max.x = std::max(bounds.max.x, v.pos.x);
            bounds.min.y = std::min(bounds.min.y, v.pos.y); bounds.max.y = std::max(bounds.max.y, v.pos.y);
        }
        return std::pair{vertices, bounds};
    };
    constexpr unsigned green = 0x3DDC84, red = 0xFF5252;
    target.health = 15; target.self_health = target.self_max_health = 20;
    frame(&target);
    assert(card()->Active && card()->Size.x == 222 && card()->Size.y == 59);
    assert(tinted(green).first > 0 && tinted(red).first == 0);

    const auto prefs = ui::preferences(modules);
    for (float hp : {19.f, 10.f, 2.f}) {
        target.health = hp;
        frame(&target);
        assert(tinted(prefs.hud_primary).first > 0);
        assert(tinted(ui::health_rgb(hp / 20)).first == 0 || ui::health_rgb(hp / 20) == prefs.hud_primary);
    }
    target.health = 15; target.self_health = 4;
    frame(&target);
    assert(tinted(red).first > 0 && tinted(green).first == 0);
    targethud.setting<BooleanSetting>("outcome_bar").value = true;
    frame(&target);
    assert(card()->Size.y == 67);
    const float bar_top = card()->Pos.y + 43 + 9 + 4;
    {
        const auto [count, bounds] = tinted(red, bar_top);
        const float centre = card()->Pos.x + (58 + 222 - 10) * .5f;
        assert(count > 0 && bounds.max.x <= centre + .5f && bounds.min.x < centre - 10);
    }
    target.self_health = 20;
    frame(&target);
    {
        const auto [count, bounds] = tinted(green, bar_top);
        const float centre = card()->Pos.x + (58 + 222 - 10) * .5f;
        assert(count > 0 && bounds.min.x >= centre - .5f && bounds.max.x > centre + 10);
    }

    targethud.setting<SelectSetting>("outcome_by").set(1);
    target.id = target.combat_id = 3;
    frame(&target);
    assert(tinted(green).first == 0 && tinted(red).first == 0);
    target.health = 10;
    frame(&target);
    assert(tinted(green).first > 0 && tinted(red).first == 0);

    targethud.setting<SelectSetting>("outcome_by").set(2);
    target.health = 5;
    frame(&target);
    assert(tinted(green).first > 0 && tinted(red).first == 0);
    target.self_health = 2;
    frame(&target);
    assert(tinted(red).first > 0 && tinted(green).first == 0);
    targethud.setting<BooleanSetting>("outcome_label").value = false;
    targethud.setting<BooleanSetting>("outcome_bar").value = false;
    assert(!targethud.setting_visible("outcome_by"));
    frame(&target);
    assert(card()->Size.y == 59 && tinted(green).first == 0);
    targethud.setting<BooleanSetting>("outcome_bar").value = true;
    {
        auto again = make_module_manager();
        assert(apply_config(again, serialize_config(modules)).empty());
        const auto& saved = *again.find("targethud");
        assert(!saved.setting<BooleanSetting>("outcome_label").value && saved.setting<BooleanSetting>("outcome_bar").value);
        assert(saved.setting<SelectSetting>("outcome_by").value() == 2);
    }



    targethud.setting<BooleanSetting>("outcome_label").value = true;
    targethud.setting<SelectSetting>("outcome_by").set(1);
    target.player = 1; target.id = target.combat_id = 6;
    target.health = 20; target.self_health = 20;
    frame(&target);
    assert(tinted(green).first == 0 && tinted(red).first == 0);
    target.health = 8;
    frame(&target);
    assert(tinted(green).first > 0);

    OnyxHudTarget away{};
    away.combat_id = 6;
    for (int i = 0; i < 90; ++i) frame(&away);
    assert(!hud.target_visible(modules));


    target.health = 20;
    frame(&target);
    assert(tinted(green).first > 0 && tinted(red).first == 0);

    away.combat_id = 0;
    frame(&away);
    target.id = target.combat_id = 7;
    frame(&target);
    assert(tinted(green).first == 0 && tinted(red).first == 0);

    target.id = target.combat_id = 8;
    frame(&target);
    target.health = 4;
    frame(&target);
    assert(tinted(green).first > 0);
    away.combat_id = 0;
    hud.draw(modules, false, true, 1, {backdrop, ImGui::GetIO().DisplaySize, false},
             heading, {}, nullptr, &away, 0, key_font);
    target.id = target.combat_id = 9;
    target.health = 20;
    frame(&target);
    assert(tinted(green).first == 0 && tinted(red).first == 0);
    targethud.setting<SelectSetting>("outcome_by").set(2);
    targethud.setting<BooleanSetting>("outcome_label").value = false;




    const auto portrait_face = [&] {
        ui::Rect uv{{FLT_MAX, FLT_MAX}, {-FLT_MAX, -FLT_MAX}}, box{{FLT_MAX, FLT_MAX}, {-FLT_MAX, -FLT_MAX}};
        for (const auto& cmd : card()->DrawList->CmdBuffer) {
            if (cmd.TextureId != portrait) continue;
            for (unsigned i = 0; i < cmd.ElemCount; ++i) {
                const auto& v = card()->DrawList->VtxBuffer[cmd.VtxOffset + card()->DrawList->IdxBuffer[cmd.IdxOffset + i]];
                uv.min.x = std::min(uv.min.x, v.uv.x); uv.max.x = std::max(uv.max.x, v.uv.x);
                uv.min.y = std::min(uv.min.y, v.uv.y); uv.max.y = std::max(uv.max.y, v.uv.y);
                box.min.x = std::min(box.min.x, v.pos.x); box.max.x = std::max(box.max.x, v.pos.x);
                box.min.y = std::min(box.min.y, v.pos.y); box.max.y = std::max(box.max.y, v.pos.y);
            }
        }
        return std::pair{uv, box};
    };
    ImGui::GetIO().DisplaySize = {960, 640};
    targethud.setting<BooleanSetting>("outcome_bar").value = false;
    target.player = 0; target.id = target.combat_id = 4;
    target.face_u0 = .3125f; target.face_v0 = .25f; target.face_u1 = .4375f; target.face_v1 = .5f;
    target.face_aspect = 1;
    frame(&target);
    {
        const auto [uv, box] = portrait_face();
        assert(std::abs(uv.min.x - .3125f) < .001f && std::abs(uv.max.x - .4375f) < .001f);
        assert(std::abs(uv.min.y - .25f) < .001f && std::abs(uv.max.y - .5f) < .001f);

        assert(std::abs(box.width() - box.height()) < .001f);
    }
    target.face_aspect = .5f;
    frame(&target);
    {
        const auto [uv, box] = portrait_face();


        assert(std::abs(box.height() - 41) < .001f && std::abs(box.width() - 21) < .001f);

        const auto plate = images(*card()->DrawList, backdrop).front();
        assert(std::abs((box.min.x + box.max.x) * .5f - (plate.min.x + .5f + 10 + 20)) < .001f);
        assert(std::abs((box.min.y + box.max.y) * .5f - (plate.min.y + plate.max.y) * .5f) < .001f);
        assert(std::abs(uv.min.x - .3125f) < .001f && std::abs(uv.max.x - .4375f) < .001f);
    }

    target.player = 1; target.id = target.combat_id = 5;
    target.face_u0 = target.face_v0 = .125f; target.face_u1 = target.face_v1 = .25f;
    target.face_aspect = 1;
    frame(&target);
    {
        const auto [uv, box] = portrait_face();
        assert(std::abs(uv.min.x - .125f) < .001f && std::abs(uv.max.x - .75f) < .001f);
        assert(std::abs(uv.min.y - .125f) < .001f && std::abs(uv.max.y - .25f) < .001f);
        assert(std::abs(box.width() - 41) < .001f && std::abs(box.height() - 41) < .001f);
    }



    const auto name_uses = [&](ImFont* font) {
        const auto* glyph = font->FindGlyph('W');
        for (const auto& v : card()->DrawList->VtxBuffer)
            if (v.uv.x == glyph->U0 && v.uv.y == glyph->V0) return true;
        return false;
    };
    assert(name_uses(measure.face(16)) && !name_uses(heading));
    targethud.setting<BooleanSetting>("bold_name").value = true;
    frame(&target);
    assert(name_uses(heading) && !name_uses(measure.face(16)));
    targethud.setting<BooleanSetting>("bold_name").value = false;
    frame(&target);
    assert(name_uses(measure.face(16)) && !name_uses(heading));


    const auto plain_name_glyphs = [&] {
        const auto white = ImGui::GetIO().Fonts->TexUvWhitePixel;
        const ImU32 ink = ui::Painter{card()->DrawList, 1}.white();
        int count = 0;
        for (const auto& cmd : card()->DrawList->CmdBuffer) {
            if (cmd.TextureId != ImGui::GetIO().Fonts->TexID) continue;
            for (unsigned i = 0; i < cmd.ElemCount; ++i) {
                const auto& v = card()->DrawList->VtxBuffer[cmd.VtxOffset + card()->DrawList->IdxBuffer[cmd.IdxOffset + i]];
                if (v.col == ink && !(v.uv.x == white.x && v.uv.y == white.y)) ++count;
            }
        }
        return count;
    };
    assert(plain_name_glyphs() > 0);
    for (bool bold : {false, true}) {
        targethud.setting<BooleanSetting>("bold_name").value = bold;
        targethud.setting<BooleanSetting>("gradient_name").value = true;
        frame(&target);
        assert(plain_name_glyphs() == 0);
        targethud.setting<BooleanSetting>("gradient_name").value = false;
        frame(&target);
        assert(plain_name_glyphs() > 0);
    }
    targethud.setting<BooleanSetting>("bold_name").value = false;
    frame(&target);


    const auto card_vertices = [&] { return card()->DrawList->VtxBuffer.Size; };
    const auto sparks_on_hit = [&](bool enabled) {
        targethud.setting<BooleanSetting>("particles").value = enabled;
        target.hurt = 0;
        for (int i = 0; i < 40; ++i) frame(&target);
        const int quiet = card_vertices();
        frame(&target);
        assert(card_vertices() == quiet);
        target.hurt = 9;
        frame(&target);
        return card_vertices() - quiet;
    };
    assert(ui::preferences(modules).reduced && sparks_on_hit(true) == 0);
    appearance.setting<SelectSetting>("motion").set(0);
    assert(sparks_on_hit(false) == 0);
    assert(sparks_on_hit(true) > 0);
    targethud.setting<BooleanSetting>("particles").value = false;
    appearance.setting<SelectSetting>("motion").set(1);
    target.hurt = 0;
    frame(&target);
    ImGui::GetIO().DisplaySize = {140, 70};
    frame(&target);
}
static void keybind_motion_test(const MenuFonts& fonts, float scale, bool compact) {
    auto& io = ImGui::GetIO();
    io.DisplaySize = {960, 640};
    io.DisplayFramebufferScale = {scale, scale};
    fonts.select(io, scale);
    for (int fps : {30, 60, 120}) {
        auto modules = make_module_manager();
        auto& appearance = *modules.find("appearance");
        appearance.setting<SelectSetting>("motion").set(1);
        auto& row = modules.add(std::make_unique<Module>("animated", std::string(20, 'W'), Category::Visual));
        row.bind.set(65);
        auto& mode = modules.find("keybinds")->setting<SelectSetting>("mode");
        mode.set(compact ? 0 : 1);
        const float header_height = compact ? 32 : 40;
        const float body_height = compact ? 32 : 44;
        const float row_height = compact ? 22 : 26;
        HudUi hud;
        const auto frame = [&] {
            io.DeltaTime = 1.f / fps;
            ImGui::NewFrame();
            hud.draw(modules, true, false, 1, {backdrop, io.DisplaySize, false},
                     fonts.hud_headings[MenuFonts::index(scale)], {}, nullptr, nullptr, 0,
                     fonts.hud_keys[MenuFonts::index(scale)]);
            ImGui::Render();
            finite_geometry();
            auto* window = ImGui::FindWindowByName("##onyx-keybinds");
            assert(window && window->Active);
            return window->Size;
        };
        const auto empty = frame();
        assert(empty.y == header_height);
        row.set_enabled(true);
        const auto full = frame();
        assert(full.y == header_height + body_height && full.x > empty.x);
        row.set_enabled(false);
        assert(frame().y == empty.y);
        appearance.setting<SelectSetting>("motion").set(0);
        row.set_enabled(true);
        auto at = empty;
        float first_step = 0;
        for (int i = 1; i <= fps / 5; ++i) {
            const auto next = frame();
            assert(next.x >= at.x && next.y >= at.y);
            assert(next.x <= full.x && next.y <= full.y);
            if (i == 1) first_step = next.y - at.y;
            if (i == 2) assert(next.y - at.y > first_step);
            at = next;
        }

        const float reveal = 1 - (1 + 22 * .2f) * std::exp(-22 * .2f);
        assert(std::abs(at.y - (header_height + body_height * reveal)) < 1);



        assert(std::abs(at.x - (empty.x + (full.x - empty.x) * reveal)) < 1.1f + 1.0f / scale);
        for (int i = 0; i < fps; ++i) at = frame();
        assert(at.x == full.x && at.y == full.y);
        row.set_enabled(false);
        const auto leaving = frame();
        assert(leaving.y > empty.y && leaving.y <= full.y);
        row.set_enabled(true);
        at = frame();
        assert(at.y > empty.y && std::abs(at.y - leaving.y) < 8);
        for (int i = 0; i < fps; ++i) at = frame();
        assert(at.y == full.y);
        row.set_enabled(false);
        for (int i = 0; i < fps; ++i) {
            const auto next = frame();
            assert(next.y <= at.y && next.y >= empty.y);
            at = next;
        }
        assert(at.x == empty.x && at.y == empty.y);
        auto& second = modules.add(std::make_unique<Module>("second", "Second", Category::Visual));
        second.bind.set(66); second.set_enabled(true); row.set_enabled(true);
        appearance.setting<SelectSetting>("motion").set(1);
        assert(frame().y == header_height + body_height + row_height);
        row.bind.clear();
        assert(frame().y == header_height + body_height);
        second.set_enabled(false);
        assert(frame().y == header_height);

        row.bind.set(65);
        row.set_enabled(true);
        assert(frame().y == header_height + body_height);
        mode.set(compact ? 1 : 0);
        assert(frame().y == (compact ? 84 : 64));
        mode.set(compact ? 0 : 1);
        assert(frame().y == header_height + body_height);
    }
    io.DeltaTime = 1.f / 60;
}


static void notifications_test(const MenuFonts& fonts, float scale) {
    auto& io = ImGui::GetIO();
    io.DisplaySize = {960, 640};
    io.DisplayFramebufferScale = {scale, scale};
    io.DeltaTime = 1.f / 60;
    fonts.select(io, scale);
    auto modules = make_module_manager();
    auto& aura = *modules.find("killaura");
    auto& notifications = *modules.find("notifications");
    assert(notifications.enabled() && !notifications.setting_visible("x"));

    modules.find("appearance")->setting<SelectSetting>("motion").set(1);
    for (const char* id : {"keybinds", "potions", "targethud", "hud", "arraylist"}) modules.find(id)->set_enabled(false);
    notifications.setting<NumberSetting>("duration").set(500);
    modules.user_toggle(aura);
    modules.user_toggle(*modules.find("watermark"));
    aura.set_enabled(false);
    HudUi hud;
    OnyxInput chat{};
    HudUi::ScaffoldRun run{};
    const auto frame = [&](const OnyxInput* input) {
        ImGui::NewFrame();
        hud.draw(modules, true, false, 1, {backdrop, io.DisplaySize, false},
                 fonts.hud_headings[MenuFonts::index(scale)], {}, input, nullptr, 0,
                 fonts.hud_keys[MenuFonts::index(scale)], 0, nullptr, 0, run);
        ImGui::Render();
        finite_geometry();
    };
    assert(hud.active(modules, false));
    frame(nullptr);
    auto* window = ImGui::FindWindowByName("##onyx-notifications");
    assert(window && window->Active);

    assert(std::abs(window->Pos.x - (960 - 10 - 200)) < .01f && std::abs(window->Pos.y - (640 - 10 - 30)) < .01f);

    run.serial = 7; run.blocks = 40;
    modules.find("scaffold")->set_enabled(true);
    frame(nullptr);
    run.serial = 8; run.blocks = 12;
    for (int i = 0; i < 30; ++i) frame(nullptr);

    notifications.setting<BooleanSetting>("scaffold_bps").value=true;
    assert(notifications.setting_visible("scaffold_speed_graph"));
    for(int i=0;i<45;++i) {++run.serial;run.bps=float(i%9);frame(nullptr);}
    assert(std::abs(window->Size.x-250)<.01f);
    bool gray=false;
    for(const auto& v:window->DrawList->VtxBuffer)
        gray |= (v.col & ~IM_COL32_A_MASK)==(IM_COL32(153,153,159,0) & ~IM_COL32_A_MASK);
    assert(gray);
    notifications.setting<BooleanSetting>("scaffold_speed_graph").value=false;frame(nullptr);
    notifications.setting<BooleanSetting>("scaffold_bps").value=false;frame(nullptr);
    assert(!notifications.setting_visible("scaffold_speed_graph") && std::abs(window->Size.x-200)<.01f);

    modules.find("scaffold")->set_enabled(false);
    std::this_thread::sleep_for(std::chrono::milliseconds(550));
    frame(nullptr);
    assert(!hud.active(modules, false));

    assert(hud.active(modules, false, nullptr, true));
    chat.mouse_left = 0;
    frame(&chat);
    chat.mouse_x = (window->Pos.x + 20) * scale; chat.mouse_y = (window->Pos.y + 10) * scale;
    chat.mouse_left = 1;
    frame(&chat);
    chat.mouse_x = 300 * scale; chat.mouse_y = 200 * scale;
    frame(&chat);
    assert(notifications.setting<NumberSetting>("x").value() < 100);
    assert(notifications.setting<NumberSetting>("y").value() < 100);
    io.DisplayFramebufferScale = {1, 1};
}


static void arraylist_test(const MenuFonts& fonts, float scale) {
    auto& io = ImGui::GetIO();
    io.DisplaySize = {960, 640};
    io.DisplayFramebufferScale = {scale, scale};
    io.DeltaTime = 1.f / 60;
    fonts.select(io, scale);
    auto modules = make_module_manager();
    auto* list = dynamic_cast<ArrayListModule*>(modules.find("arraylist"));
    assert(list && list->enabled() && !list->announces() && !list->setting_visible("x"));
    auto& aura = *modules.find("killaura");
    assert(list->listed(aura) && !list->listed(*modules.find("appearance")) && !list->listed(*list));
    assert(!list->listed(*modules.find("watermark")));
    list->setting<BooleanSetting>("hide_hud").value = false;
    assert(list->listed(*modules.find("watermark")));
    list->setting<MultiSelectSetting>("categories").set(size_t(aura.category), false);
    assert(!list->listed(aura));
    list->setting<MultiSelectSetting>("categories").set(size_t(aura.category), true);

    assert(list->setting_visible("colour_bar") && !list->setting_visible("spacing"));
    list->setting<SelectSetting>("style").set(ArrayListModule::blobs);
    assert(!list->setting_visible("colour_bar") && list->setting_visible("spacing"));
    assert(list->colour_at(3, .4f, 0x123456) == 0x123456);
    list->setting<SelectSetting>("colour_mode").set(ArrayListModule::rainbow);
    assert(list->colour_at(0, 0, 0) == ArrayListModule::hsv(0, .55f, 1));
    assert(list->colour_at(0, .999f, 0) != list->colour_at(0, .5f, 0));
    auto restored = make_module_manager();
    assert(apply_config(restored, serialize_config(modules)).empty());
    auto* back = dynamic_cast<ArrayListModule*>(restored.find("arraylist"));
    assert(back->style() == ArrayListModule::blobs && back->mode() == ArrayListModule::rainbow);
    list->setting<SelectSetting>("style").set(ArrayListModule::blocks);

    modules.find("appearance")->setting<SelectSetting>("motion").set(1);
    for (const char* id : {"watermark", "keybinds", "potions", "targethud", "notifications"}) modules.find(id)->set_enabled(false);
    modules.find("hud")->set_enabled(false);
    HudUi hud;
    OnyxInput chat{};
    const auto frame = [&](const OnyxInput* input) {
        ImGui::NewFrame();
        hud.draw(modules, true, false, 1, {backdrop, io.DisplaySize, false},
                 fonts.hud_headings[MenuFonts::index(scale)], {}, input, nullptr, 0,
                 fonts.hud_keys[MenuFonts::index(scale)]);
        ImGui::Render();
        finite_geometry();
    };
    assert(!hud.active(modules, false) && hud.active(modules, false, nullptr, true));
    aura.set_enabled(true);
    assert(hud.active(modules, false));
    frame(nullptr);
    auto* window = ImGui::FindWindowByName("##onyx-arraylist");
    assert(window && window->Active);

    assert(std::abs(window->Pos.x + window->Size.x - 960) <= 1 && std::abs(window->Pos.y) < .01f);

    modules.find("bedbreaker")->set_enabled(true);
    frame(nullptr);
    assert(window->Size.y > 22 && std::abs(window->Pos.x + window->Size.x - 960) <= 1);

    chat.mouse_left = 0;
    frame(&chat);
    chat.mouse_x = (window->Pos.x + 5) * scale; chat.mouse_y = (window->Pos.y + 5) * scale;
    chat.mouse_left = 1;
    frame(&chat);
    chat.mouse_x = 205 * scale; chat.mouse_y = 205 * scale;
    frame(&chat);
    frame(&chat);
    assert(list->setting<NumberSetting>("x").value() < 50);
    assert(std::abs(window->Pos.x - 200) <= 1 && std::abs(window->Pos.y - 200) <= 1);

    chat.mouse_x = 16 * scale; chat.mouse_y = 11 * scale;
    frame(&chat);
    assert(std::abs(window->Pos.x - 10) <= 1 && std::abs(window->Pos.y - 10) <= 1);
    chat.mouse_x = 3 * scale; chat.mouse_y = 3 * scale;
    frame(&chat);
    assert(std::abs(window->Pos.x) < .01f && std::abs(window->Pos.y) < .01f);
    assert(list->setting<NumberSetting>("x").value() == 0 && list->setting<NumberSetting>("y").value() == 0);
    chat.mouse_left = 0;
    frame(&chat);

    for (size_t style : {0, 1}) for (size_t mode : {0, 1, 2}) for (bool on : {false, true}) {
        list->setting<SelectSetting>("style").set(style);
        list->setting<SelectSetting>("colour_mode").set(mode);
        for (const char* id : {"colour_bar", "colour_bg", "colour_text"}) list->setting<BooleanSetting>(id).value = on;
        frame(nullptr);
    }


    list->setting<SelectSetting>("style").set(ArrayListModule::blocks);
    list->setting<NumberSetting>("rounding").set(6);
    for (auto& module : modules.all())
        if (list->listed(*module)) module->set_enabled(true);
    frame(nullptr);
    for (const auto& cmd : window->DrawList->CmdBuffer) {
        if (cmd.GetTexID() != backdrop) continue;
        for (unsigned n = 0; n + 2 < cmd.ElemCount; n += 3) {
            const auto& va = window->DrawList->VtxBuffer[cmd.VtxOffset + window->DrawList->IdxBuffer[cmd.IdxOffset+n]];
            const auto& vb = window->DrawList->VtxBuffer[cmd.VtxOffset + window->DrawList->IdxBuffer[cmd.IdxOffset+n+1]];
            const auto& vc = window->DrawList->VtxBuffer[cmd.VtxOffset + window->DrawList->IdxBuffer[cmd.IdxOffset+n+2]];
            if (!(va.col & IM_COL32_A_MASK) || !(vb.col & IM_COL32_A_MASK) || !(vc.col & IM_COL32_A_MASK)) continue;
            const float cross = (vb.pos.x-va.pos.x)*(vc.pos.y-va.pos.y)-(vb.pos.y-va.pos.y)*(vc.pos.x-va.pos.x);
            assert(cross >= -.01f);
        }
    }
    for (auto& module : modules.all())
        if (list->listed(*module)) module->set_enabled(false);

    aura.set_enabled(false);
    modules.find("bedbreaker")->set_enabled(false);
    frame(nullptr);
    frame(nullptr);
    assert(!hud.active(modules, false));
    io.DisplayFramebufferScale = {1, 1};
}


static void block_esp_test() {
    auto modules = make_module_manager();
    auto* storage = dynamic_cast<StorageEspModule*>(modules.find("storageesp"));
    auto* beds = dynamic_cast<BedEspModule*>(modules.find("bedesp"));
    assert(storage && beds);
    auto& types = storage->setting<MultiSelectSetting>("types");
    assert(types.options().size() == storage_kinds);

    types.set(ONYX_BLOCK_HOPPER, false);
    assert(!storage->setting_visible("hopper_color"));
    types.set(ONYX_BLOCK_HOPPER, true);
    assert(storage->setting_visible("hopper_color"));
    storage->setting<ColorSetting>("barrel_color").set(0x123456);
    const auto stored = storage->snapshot(0xFFFFFF);
    assert(stored.wants(ONYX_BLOCK_HOPPER) && !stored.wants(ONYX_BLOCK_BED));
    assert(stored.colors[ONYX_BLOCK_BARREL] == 0x123456);
    assert(!stored.active());

    auto& own = beds->setting<SelectSetting>("own_bed");
    assert(beds->setting_visible("own_color"));
    own.set(1);
    assert(!beds->setting_visible("own_color"));
    auto bed = beds->snapshot(0xFFFFFF);
    assert(bed.hide_own && bed.kinds == (1u << ONYX_BLOCK_BED));

    assert(!bed.beds_anywhere && bed.request() == bed.kinds);
    beds->setting<BooleanSetting>("bedwars_only").value = false;
    assert(beds->snapshot(0).request() == ((1u << ONYX_BLOCK_BED) | ONYX_BLOCK_BEDS_ANYWHERE));
    beds->setting<BooleanSetting>("bedwars_only").value = true;

    beds->setting<ColorSetting>("color").set(0xABCDEF);
    bed = beds->snapshot(0xFFFFFF);
    auto restored = make_module_manager();
    assert(apply_config(restored, serialize_config(modules)).empty());
    auto* back = dynamic_cast<BedEspModule*>(restored.find("bedesp"));
    auto* back_storage = dynamic_cast<StorageEspModule*>(restored.find("storageesp"));
    assert(back->snapshot(0).colors[ONYX_BLOCK_BED] == 0xABCDEF && back->snapshot(0).hide_own);
    assert(back_storage->snapshot(0).colors[ONYX_BLOCK_BARREL] == 0x123456);



    OnyxBlockBox red{}, blue{};
    red.kind = blue.kind = ONYX_BLOCK_BED;
    red.extra = 14; blue.extra = 11;
    unsigned rgb = 0;
    assert(!block_esp_color(red, 14, bed, rgb));
    assert(block_esp_color(blue, 14, bed, rgb) && rgb == 0xABCDEF);
    assert(block_esp_color(red, -1, bed, rgb) && rgb == 0xABCDEF);
    bed.hide_own = false; bed.own_rgb = 0x00FF00;
    assert(block_esp_color(red, 14, bed, rgb) && rgb == 0x00FF00);
    OnyxBlockBox chest{};
    chest.kind = ONYX_BLOCK_CHEST;
    assert(!block_esp_color(chest, -1, bed, rgb));


    boxes::Matrix matrix{};
    for (int i : {0, 5, 10, 15}) matrix.m[i] = 1;
    const boxes::Vec2 display{960, 640};
    const auto a = boxes::shape_of(matrix, {0.1f, -0.2f, 0}, 0.4f, 0.3f, display);
    const auto b = boxes::shape_of_box(matrix, {-0.1f, -0.2f, -0.2f}, {0.4f, 0.3f, 0.4f}, display);
    assert(a.visible && b.visible && a.edge_total == b.edge_total);
    assert(std::abs(a.min.x - b.min.x) < .01f && std::abs(a.max.y - b.max.y) < .01f);

    const auto long_box = boxes::shape_of_box(matrix, {-0.4f, -0.1f, 0}, {0.8f, 0.1f, 0.4f}, display);
    assert(long_box.visible && long_box.width() > long_box.height());


    OnyxBlockBox pair[2]{red, blue};
    for (auto& box : pair) { box.y = -0.1f; box.sx = 0.3f; box.sy = 0.1f; box.sz = 0.3f; box.distance = 4; }
    pair[0].x = -0.6f; pair[0].id = 1; pair[1].x = 0.2f; pair[1].id = 2;
    OnyxBlockWorld world{};
    world.struct_size = sizeof(world); world.valid = 1;
    for (int i : {0, 5, 10, 15}) world.view_projection[i] = 1;
    world.own_bed_color = 14; world.boxes = pair; world.count = 2;
    const auto drawn = [&](const BlockEspSnapshot& config) {
        EntityFades<BlockTrail> fades;
        int vertices = 0;
        for (int frame = 0; frame < 20; ++frame) {
            ImGui::NewFrame();
            auto* draw = ImGui::GetBackgroundDrawList();
            draw_block_boxes(draw, &world, config, ImGui::GetIO().DisplaySize, fades, 1.f / 60);
            vertices = draw->VtxBuffer.Size;
            ImGui::Render();
            finite_geometry();
        }
        return vertices;
    };
    bed.fade = 1; bed.mode = 1;
    bed.hide_own = true;
    const int one = drawn(bed);
    bed.hide_own = false;
    const int both = drawn(bed);
    assert(one > 0 && both > one);
    bed.fade = 0;
    assert(drawn(bed) == 0);
}


static void bed_plates_test() {
    auto modules = make_module_manager();
    auto* module = dynamic_cast<BedPlatesModule*>(modules.find("bedplates"));
    assert(module);
    auto config = module->snapshot(0xFFFFFF);
    assert(config.own && config.enemy && config.bedwars_only && config.radius == 3);
    assert(config.refresh_ms == 500 && !config.limited());
    assert(!config.active());

    for (const auto& setting : module->settings)
        assert(setting.id != "background" && setting.id != "opacity");
    module->setting<NumberSetting>("radius").set(5);
    module->setting<BooleanSetting>("own").value = false;
    auto restored = make_module_manager();
    assert(apply_config(restored, serialize_config(modules)).empty());
    const auto back = dynamic_cast<BedPlatesModule*>(restored.find("bedplates"))->snapshot(0);
    assert(back.radius == 5 && !back.own && back.enemy);
    module->setting<BooleanSetting>("own").value = true;
    config = module->snapshot(0xFFFFFF);
    config.own = config.enemy = false;
    assert(!config.draws());


    assert(std::abs(bed_plate_scale(12, 1, 1) - 1) < 1e-5f);
    assert(std::abs(bed_plate_scale(1, 1, 1) - 1.4f) < 1e-5f);
    assert(std::abs(bed_plate_scale(100, 1, 1) - 0.45f) < 1e-5f);
    assert(std::abs(bed_plate_scale(3, 1, 0) - 1) < 1e-5f);
    assert(std::abs(bed_plate_scale(12, 2, 1) - 2) < 1e-5f);
    assert(bed_plate_scale(20, 1, 2) < bed_plate_scale(20, 1, 1));

    OnyxBedPlate plates[2]{};
    plates[0].id = 1; plates[0].own = 1; plates[0].distance = 12; plates[0].total = 60;
    plates[0].rows = 5; plates[0].overflow = 2;
    for (int i = 0; i < 5; ++i) plates[0].entries[i] = {100 + i, 20 - i * 3};
    plates[1].id = 2; plates[1].distance = 30; plates[1].x = 0.4f; plates[1].total = 9;
    plates[1].rows = 3;
    for (int i = 0; i < 3; ++i) plates[1].entries[i] = {200 + i, 3};
    OnyxBedPlates world{};
    world.struct_size = sizeof(world); world.valid = 1;
    for (int i : {0, 5, 10, 15}) world.view_projection[i] = 1;
    world.plates = plates; world.count = 2;
    config = module->snapshot(0xFFFFFF);
    config.fade = 1;
    EntityFades<BedPlateTrail> fades;
    EspOrder order;
    OnyxItemIcons icons{};
    int vertices = 0;
    for (int frame = 0; frame < 20; ++frame) {
        icons.count = 0;
        ImGui::NewFrame();
        auto* draw = ImGui::GetBackgroundDrawList();
        const ui::Painter painter{draw, 1};
        order.begin(draw);
        draw_bed_plates(painter, &world, config, ImGui::GetIO().DisplaySize, backdrop, false, fades,
                        1.f / 60, &icons, order);
        order.end(draw);
        vertices = draw->VtxBuffer.Size;
        ImGui::Render();
        finite_geometry();
    }
    assert(vertices > 0);


    assert(icons.count == 8);
    for (uint32_t i = 0; i < icons.count; ++i) {
        assert(icons.items[i].slot == ONYX_ICON_ITEM);
        assert(icons.items[i].entity >= 100 && icons.items[i].y < 320);
    }


    config.blur = true;
    config.rounding = 4;
    ImGui::NewFrame();
    {
        auto* draw = ImGui::GetBackgroundDrawList();
        const ui::Painter painter{draw, 1};
        order.begin(draw);
        draw_bed_plates(painter, &world, config, ImGui::GetIO().DisplaySize, backdrop, false, fades,
                        1.f / 60, nullptr, order);
        order.end(draw);
        const auto glass = images(*draw, backdrop);
        assert(glass.size() == 2);
        for (const auto& plate : glass) assert(plate.max.y <= 320.5f && plate.width() > 0);
    }
    ImGui::Render();


    {
        const auto plate_width = [&](float focal) {
            OnyxBedPlates zoomed = world;
            zoomed.count = 1;
            zoomed.view_projection[5] = focal;
            EntityFades<BedPlateTrail> own;
            ImGui::NewFrame();
            auto* draw = ImGui::GetBackgroundDrawList();
            const ui::Painter painter{draw, 1};
            order.begin(draw);
            draw_bed_plates(painter, &zoomed, config, ImGui::GetIO().DisplaySize, backdrop, false, own,
                            1.f / 60, nullptr, order);
            order.end(draw);
            const auto glass = images(*draw, backdrop);
            ImGui::Render();
            assert(glass.size() == 1);
            return glass[0].width();
        };
        const float normal = plate_width(1 / 0.7002f), zoomed = plate_width(4 / 0.7002f);
        assert(std::abs(zoomed / normal - 2) < 0.15f);
    }

    config.fade = 0;
    ImGui::NewFrame();
    {
        auto* draw = ImGui::GetBackgroundDrawList();
        const ui::Painter painter{draw, 1};
        draw_bed_plates(painter, &world, config, ImGui::GetIO().DisplaySize, backdrop, false, fades,
                        1.f / 60, &icons, order);
        assert(draw->VtxBuffer.Size == 0 && fades.empty());
    }
    ImGui::Render();
}

static void arrows_test() {
    constexpr float pi = 3.14159265f;
    auto modules = make_module_manager();
    auto* module = dynamic_cast<ArrowsModule*>(modules.find("arrows"));
    assert(module);
    auto config = module->snapshot(0x30D163);

    assert(config.design == ArrowDesign::Outline && config.distance == 60 && config.size == 18);
    assert(std::abs(config.opacity - 0.49f) < 1e-6f && config.glow == 1 && config.range == 128);
    assert(config.first == 0x30D163 && config.second == hue_shift(0x30D163, 60));
    assert(hue_shift(0xFF0000, 120) == 0x00FF00 && hue_shift(0x808080, 60) == 0x808080);
    module->setting<ColorSetting>("second").link(false);
    assert(module->snapshot(0x30D163).second == 0xB58CFF);
    module->setting<SelectSetting>("design").set(2);
    auto restored = make_module_manager();
    assert(apply_config(restored, serialize_config(modules)).empty());
    const auto back = dynamic_cast<ArrowsModule*>(restored.find("arrows"))->snapshot(0x30D163);
    assert(back.design == ArrowDesign::Chevron && back.second == 0xB58CFF && back.first == 0x30D163);


    assert(std::abs(arrow_bearing(0, 10, 0) + pi / 2) < 1e-5f);
    assert(std::abs(arrow_bearing(0, -10, 0) - pi / 2) < 1e-5f);
    assert(std::abs(arrow_bearing(-10, 0, 0)) < 1e-5f);

    assert(std::abs(arrow_bearing(-10, 0, 90) + pi / 2) < 1e-5f);

    assert(arrow_mix(0xFF000000u, 0x00FFFFFFu, 0.5f) == 0x80808080u);
    assert(arrow_with_alpha(0xFF123456u, 0.49f) == 0x7D123456u);

    assert(std::abs(arrow_ring_step(0, 60, 90) - 60 * (1 - std::exp(-1.0f))) < 1e-3f);



    {
        ImFontAtlas atlas;
        atlas.AddFontDefault();
        ArrowSprites sprites;
        ArrowArt packed{};
        sprites.reserve(atlas);
        assert(sprites.fill(atlas, packed));
        const int largest[3]{256, 256, 120};
        for (size_t d = 0; d < 3; ++d) {
            const auto& levels = packed.designs[d];
            assert(levels.size() >= 5 && levels.front().size == largest[d] && levels.back().size <= 8);
            for (size_t i = 1; i < levels.size(); ++i) assert(levels[i].size == (levels[i - 1].size + 1) / 2);
            for (const auto& level : levels)
                assert(level.uv_min.x >= 0 && level.uv_max.x <= 1 && level.uv_max.y <= 1
                       && level.uv_max.x > level.uv_min.x && level.uv_max.y > level.uv_min.y);
        }
    }
    ArrowArt art{};
    art.texture = 7;
    for (auto& design : art.designs) design = {{{0, 0}, {1, 1}, 256}, {{0, 0}, {0.5f, 0.5f}, 128}};
    assert(art.level(ArrowDesign::Outline, 100)->size == 128);
    assert(art.level(ArrowDesign::Outline, 300)->size == 256);
    OnyxArrowPlayer players[1]{{0, 10}};
    OnyxArrows world{};
    world.struct_size = sizeof(world); world.valid = 1; world.first_person = 1;
    world.gui_scale = 2; world.players = players; world.count = 1;
    config = module->snapshot(0x30D163);
    config.fade = 1;
    config.glow = 0;
    ArrowRing ring;
    const ImDrawCallback hook = [](const ImDrawList*, const ImDrawCmd*) {};
    const auto frame = [&](float delta, AdditiveHook additive) {
        ImGui::NewFrame();
        auto* draw = ImGui::GetBackgroundDrawList();
        const int drawn = draw_arrows(draw, &world, config, ImGui::GetIO().DisplaySize, 2, art, ring,
                                      delta, additive);
        const auto quads = images(*draw, art.texture);
        int callbacks = 0, resets = 0;
        for (const auto& cmd : draw->CmdBuffer) {
            callbacks += cmd.UserCallback == hook;
            resets += cmd.UserCallback == ImDrawCallback_ResetRenderState;
        }
        ImGui::Render();
        finite_geometry();
        return std::make_tuple(drawn, quads, callbacks, resets);
    };
    for (int i = 0; i < 120; ++i) frame(1.f / 60, {});
    assert(std::abs(ring.step - 60) < 0.01f);


    auto [drawn, quads, callbacks, resets] = frame(1.f / 60, {hook, nullptr});
    assert(drawn == 1 && quads.size() == 1 && callbacks == 1 && resets == 1);
    const ImVec2 middle((quads[0].min.x + quads[0].max.x) / 2, (quads[0].min.y + quads[0].max.y) / 2);
    assert(std::abs(middle.x - 480) < 0.01f && std::abs(middle.y - (320 - 60 - 1)) < 0.01f);
    assert(std::abs(quads[0].width() - 18) < 0.01f);

    world.inventory = 1;
    for (int i = 0; i < 120; ++i) frame(1.f / 60, {});
    assert(std::abs(ring.step - 160) < 0.01f);
    world.inventory = 0;

    config.glow = 1;
    std::tie(drawn, quads, callbacks, resets) = frame(1.f / 60, {});
    assert(drawn == 1 && quads.size() == 1 && std::abs(quads[0].width() - 27) < 0.05f);

    world.first_person = 0;
    const float held = ring.step;
    std::tie(drawn, quads, callbacks, resets) = frame(1.f / 60, {hook, nullptr});
    assert(drawn == 0 && quads.empty() && callbacks == 0 && ring.step == held);

    config.fade = 0;
    frame(1.f / 60, {});
    assert(ring.step == 0 && !ring.started);
}
static void jump_circles_test() {
    auto modules = make_module_manager();
    auto* module = dynamic_cast<JumpCirclesModule*>(modules.find("jumpcircles"));
    assert(module && module->category == Category::Visual);
    auto config = module->snapshot(0x30D163);

    assert(config.mode == JumpCircleMode::Ring && config.radius == 1.5f && config.lifetime == 2);
    assert(std::abs(config.opacity - 0.7f) < 1e-6f);
    assert(config.color == 0x30D163 && !config.others);

    for (const auto& setting : module->settings) assert(setting.id != "text_size" && setting.id != "spin");
    module->setting<SelectSetting>("mode").set(2);
    module->setting<BooleanSetting>("others").value = true;
    auto restored = make_module_manager();
    assert(apply_config(restored, serialize_config(modules)).empty());
    const auto back = dynamic_cast<JumpCirclesModule*>(restored.find("jumpcircles"))->snapshot(0x30D163);
    assert(back.mode == JumpCircleMode::Branded && back.others);


    assert(jump_circle_radius(1.5f, 0) == 0 && jump_circle_radius(1.5f, 1) == 1.5f);
    assert(std::abs(jump_circle_radius(1.5f, 0.5f) - 1.5f * (1 - 1.0f / 16)) < 1e-6f);

    OnyxJumpPlayer players[2]{};
    OnyxJumpCircles world{};
    world.struct_size = sizeof(world); world.valid = 1; world.level = 7;
    world.players = players; world.count = 1;
    const auto stand = [&](int i, int32_t id, bool ground, double y, float rise) {
        players[i] = {id, ground ? 1 : 0, 10.5, y, -3.5, rise};
    };
    JumpTracker tracker;
    stand(0, 1, true, 64, 0);
    tracker.update(world, 1.f / 60, 2);
    assert(tracker.circles().empty());

    stand(0, 1, false, 64.42, 0.42f);
    tracker.update(world, 1.f / 60, 2);
    assert(tracker.circles().size() == 1 && tracker.circles()[0].y == 64 && tracker.circles()[0].x == 10.5);

    stand(0, 1, false, 65, 0.3f);
    tracker.update(world, 1.f / 60, 2);
    assert(tracker.circles().size() == 1);

    stand(0, 1, true, 64, 0);
    tracker.update(world, 1.f / 60, 2);
    stand(0, 1, false, 63.9, -0.08f);
    tracker.update(world, 1.f / 60, 2);
    assert(tracker.circles().size() == 1);

    world.count = 2;
    stand(0, 1, false, 63, -0.2f);
    stand(1, 2, true, 70, 0);
    tracker.update(world, 1.f / 60, 2);
    stand(1, 2, false, 70.3, 0);
    tracker.update(world, 1.f / 60, 2);
    assert(tracker.circles().size() == 2 && tracker.circles()[1].y == 70);

    tracker.update(world, 2.5f, 2);
    assert(tracker.circles().empty());

    stand(1, 2, true, 70, 0);
    tracker.update(world, 1.f / 60, 2);
    world.level = 8;
    stand(1, 2, false, 70.4, 0);
    tracker.update(world, 1.f / 60, 2);
    assert(tracker.circles().empty());

    world.count = 1;
    for (int i = 0; i < 60; ++i) {
        stand(0, 1, true, 64 + i, 0);
        tracker.update(world, 0, 100);
        stand(0, 1, false, 64.4 + i, 0.4f);
        tracker.update(world, 0, 100);
    }
    assert(tracker.circles().size() == JumpTracker::circle_limit && tracker.circles().back().y == 64 + 59);




    tracker.forget();
    stand(0, 1, true, 64, 0);
    tracker.update(world, 0, 2);
    stand(0, 1, false, 64.42, 0.42f);
    tracker.update(world, 0, 2);
    tracker.update(world, 1.0f, 2);
    const float aspect = 960.f / 640.f;
    world.view_projection[0] = 1 / aspect; world.view_projection[9] = -1; world.view_projection[7] = -1;
    world.camera[0] = 10.5; world.camera[1] = 65.62; world.camera[2] = -3.5;
    config = module->snapshot(0x30D163);
    config.mode = JumpCircleMode::Ring;
    config.fade = 1;
    const ImDrawCallback hook = [](const ImDrawList*, const ImDrawCmd*) {};
    ImFont* letters = ImGui::GetIO().Fonts->Fonts.back();
    const auto frame = [&](const JumpCirclesSnapshot& look, ImFont* font) {
        ImGui::NewFrame();
        auto* draw = ImGui::GetBackgroundDrawList();
        const int drawn = draw_jump_circles(draw, &world, look, tracker, ImGui::GetIO().DisplaySize, font, {hook, nullptr});
        int callbacks = 0, resets = 0;
        for (const auto& cmd : draw->CmdBuffer) {
            callbacks += cmd.UserCallback == hook;
            resets += cmd.UserCallback == ImDrawCallback_ResetRenderState;
        }
        float brightest = 0, near = 1e9f, far = 0;
        const ImVec2 white = ImGui::GetIO().Fonts->TexUvWhitePixel;
        int lettered = 0;
        for (int i = 0; i < draw->IdxBuffer.Size; ++i) {
            const auto& v = draw->VtxBuffer[draw->IdxBuffer[i]];
            if (v.uv.x != white.x || v.uv.y != white.y) { ++lettered; continue; }
            brightest = std::max(brightest, float(v.col >> IM_COL32_A_SHIFT));
        }
        for (int i = 0; i < draw->IdxBuffer.Size; ++i) {
            const auto& v = draw->VtxBuffer[draw->IdxBuffer[i]];
            if (float(v.col >> IM_COL32_A_SHIFT) < brightest || v.uv.x != white.x) continue;
            const float d = std::hypot(v.pos.x - 480, v.pos.y - 320);
            near = std::min(near, d); far = std::max(far, d);
        }
        ImGui::Render();
        finite_geometry();
        return std::make_tuple(drawn, callbacks, resets, brightest, near, far, lettered);
    };
    auto [drawn, callbacks, resets, brightest, near, far, lettered] = frame(config, letters);

    const float expected = jump_circle_radius(1.5f, 0.5f) * 1.0085f / (1.62f - 0.015f) * 320;
    assert(drawn == 1 && callbacks == 1 && resets == 1 && lettered == 0);

    assert(std::abs(brightest - 0.35f * 0.9963f * 255) < 1.5f);
    assert(std::abs(near - expected) < 1 && std::abs(far - expected) < 1);

    config.mode = JumpCircleMode::Text;
    std::tie(drawn, callbacks, resets, brightest, near, far, lettered) = frame(config, letters);
    assert(drawn == 1 && lettered > 0);
    const int filled = lettered;


    config.mode = JumpCircleMode::Branded;
    std::tie(drawn, callbacks, resets, brightest, near, far, lettered) = frame(config, letters);
    assert(drawn == 1 && lettered == 4 * 4 * 6 && lettered < filled);
    config.mode = JumpCircleMode::Text;

    std::tie(drawn, callbacks, resets, brightest, near, far, lettered) = frame(config, nullptr);
    assert(drawn == 1 && lettered == 0);


    std::fill(std::begin(world.view_projection), std::end(world.view_projection), 0.0f);
    world.view_projection[0] = 1 / aspect; world.view_projection[5] = 1; world.view_projection[11] = 1;
    std::tie(drawn, callbacks, resets, brightest, near, far, lettered) = frame(config, letters);
    assert(drawn == 1);

    config.fade = 0;
    std::tie(drawn, callbacks, resets, brightest, near, far, lettered) = frame(config, letters);
    assert(drawn == 0 && callbacks == 0);


    auto lens_config = make_module_manager();
    auto* lens_module = dynamic_cast<JumpCirclesModule*>(lens_config.find("jumpcircles"));
    auto look = lens_module->snapshot(0x30D163);
    assert(look.distortion && std::abs(look.blur - 0.6f) < 1e-6f && std::abs(look.warp - 0.45f) < 1e-6f);
    assert(lens_module->setting_visible("blur") && lens_module->setting_visible("warp"));
    lens_module->setting<BooleanSetting>("distortion").value = false;
    assert(!lens_module->setting_visible("blur") && !lens_module->setting_visible("warp"));


    std::fill(std::begin(world.view_projection), std::end(world.view_projection), 0.0f);
    world.view_projection[0] = 1 / aspect; world.view_projection[9] = -1; world.view_projection[7] = -1;
    look = JumpCirclesSnapshot{};
    look.fade = 1;
    JumpLensFrame lenses;
    assert(jump_lenses(world, look, tracker, lenses) && lenses.count == 1);
    assert(lenses.forward[1] == -1 && lenses.right[0] == 1 && lenses.up[2] == -1);
    assert(std::abs(lenses.tan_half[0] - aspect) < 1e-5f && std::abs(lenses.tan_half[1] - 1) < 1e-6f);
    const float opened = jump_circle_radius(1.5f, 0.5f);
    assert(std::abs(lenses.lenses[0].centre[1] + 1.62f) < 1e-4f && std::abs(lenses.lenses[0].radius - opened) < 1e-6f);
    assert(std::abs(lenses.lenses[0].fade - 0.5f) < 1e-6f);
    assert(std::abs(lenses.lenses[0].size - std::min(opened * 0.5f / 1.62f, 0.3f)) < 1e-4f);

    look.distortion = false;
    assert(!jump_lenses(world, look, tracker, lenses) && lenses.count == 0);
    look.distortion = true;
    look.blur = look.warp = 0;
    assert(!jump_lenses(world, look, tracker, lenses));
    look = JumpCirclesSnapshot{};
    look.fade = 1;


    std::fill(std::begin(world.view_projection), std::end(world.view_projection), 0.0f);
    world.view_projection[0] = 1 / aspect; world.view_projection[5] = 1; world.view_projection[11] = 1;
    world.camera[2] = 10;
    assert(!jump_lenses(world, look, tracker, lenses));
    world.camera[2] = -10;
    assert(jump_lenses(world, look, tracker, lenses) && lenses.count == 1);

    tracker.forget();
    for (int i = 0; i < 9; ++i) {
        stand(0, 1, true, 64 + i * 0.01, 0);
        tracker.update(world, 0.01f, 2);
        stand(0, 1, false, 64.4 + i * 0.01, 0.4f);
        tracker.update(world, 0.01f, 2);
    }
    assert(jump_lenses(world, look, tracker, lenses) && lenses.count == JumpLensFrame::limit);
    assert(lenses.lenses[0].fade > lenses.lenses[5].fade);
}





static void hand_drag_test() {
    using namespace onyx::hand;
    for (const Viewport view : {Viewport{1920, 1080}, Viewport{800, 600}, Viewport{1080, 1920}})
        for (const Vec3 point : {Vec3{0.56f, -0.52f, -0.72f}, Vec3{-0.3f, 0.2f, -1.1f}, Vec3{0, 0, -0.4f}}) {
            const auto back = unproject(view, project(view, point), point.z);
            assert(std::abs(back.x - point.x) < 1e-4f && std::abs(back.y - point.y) < 1e-4f && back.z == point.z);
        }
    const Viewport view{1600, 900};
    auto settle = [&](HandModule& hand, Pointer pointer) {
        for (int i = 0; i < 400; ++i) hand.chat_frame(pointer, 1.0f / 60, view, false);
    };
    auto modules = make_module_manager();
    auto& hand = *static_cast<HandModule*>(modules.find("hand"));
    hand.set_enabled(true);
    Poll game;
    game.drawn[0] = true;
    hand.polled(game);
    const auto rest = project(view, centre(1, 0, 0, 0));

    settle(hand, {false, rest.x, rest.y, true});
    assert(hand.drag().grabbed < 0 && !hand.snapshot().capture);
    assert(hand.snapshot().main == HandSnapshot::vanilla && hand.snapshot().off == HandSnapshot::vanilla);

    const auto empty = project(view, centre(-1, 0, 0, 0));
    hand.chat_frame({true, empty.x, empty.y, false}, 1.0f / 60, view, false);
    hand.chat_frame({true, empty.x, empty.y, true}, 1.0f / 60, view, false);
    assert(hand.drag().grabbed < 0);
    hand.chat_frame({true, empty.x, empty.y, false}, 1.0f / 60, view, false);

    hand.chat_frame({false, rest.x + 3, rest.y + 2, true}, 1.0f / 60, view, false);
    hand.chat_frame({true, rest.x + 3, rest.y + 2, true}, 1.0f / 60, view, false);
    assert(hand.drag().grabbed < 0);
    hand.chat_frame({true, rest.x + 3, rest.y + 2, false}, 1.0f / 60, view, false);
    assert(hand.drag().hovered == 0 && hand.snapshot().capture);

    settle(hand, {true, rest.x + 3, rest.y + 2, false});
    assert(hand.drag().outline[0].value == 0.6f && hand.drag().outline[1].value == 0.0f);

    hand.chat_frame({true, rest.x + 3, rest.y + 2, true}, 1.0f / 60, view, false, false);
    assert(hand.drag().grabbed < 0);
    hand.chat_frame({true, rest.x + 3, rest.y + 2, false}, 1.0f / 60, view, false);

    hand.chat_frame({true, rest.x + 3, rest.y + 2, true}, 1.0f / 60, view, false);
    assert(hand.drag().grabbed == 0);
    assert(hand.target().main == HandSnapshot::vanilla);
    const Pixel to{rest.x - 200, rest.y - 120};
    settle(hand, {true, to.x + 3, to.y + 2, true});
    const auto moved = hand.target().main;
    const auto landed = project(view, centre(1, moved[0], moved[1], moved[2]));

    assert(std::abs(landed.x - to.x) < 6 && std::abs(landed.y - to.y) < 6);
    assert(moved[0] < 0 && moved[1] > 0 && moved[2] == 0.0f);
    assert(hand.target().off == HandSnapshot::vanilla);

    const auto carried = hand.snapshot().main;
    assert(carried[6] > moved[6] && carried[2] > moved[2] && carried[3] > moved[3]);
    assert(hand.drag().outline[0].value == 1.0f);

    game.wheel = 3;
    hand.polled(game);
    hand.chat_frame({true, to.x + 3, to.y + 2, true}, 1.0f / 60, view, false);
    assert(std::abs(hand.target().main[6] - 1.33f) < 0.011f);
    game.wheel = 200;
    hand.polled(game);
    hand.chat_frame({true, to.x + 3, to.y + 2, true}, 1.0f / 60, view, false);
    assert(hand.target().main[6] == 2.0f);
    game.wheel = -400;
    hand.polled(game);
    hand.chat_frame({true, to.x + 3, to.y + 2, true}, 1.0f / 60, view, false);
    assert(std::abs(hand.target().main[6] - 0.1f) < 1e-6f);

    settle(hand, {true, to.x + 3, to.y + 2, false});
    settle(hand, {false, 0, 0, false});
    assert(hand.drag().grabbed < 0 && hand.snapshot().main == hand.target().main);
    assert(hand.drag().outline[0].value == 0.0f);

    hand.on_action("reset");
    settle(hand, {false, 0, 0, false});
    assert(hand.snapshot().main == HandSnapshot::vanilla && hand.snapshot().off == HandSnapshot::vanilla);


    {
        auto boxed = make_module_manager();
        auto& other = *static_cast<HandModule*>(boxed.find("hand"));
        other.set_enabled(true);
        Poll drawn;
        drawn.drawn[0] = true;

        const float box[4]{0.55f, -0.2f, 0.85f, 0.35f};
        std::copy(box, box + 4, drawn.box[0]);
        other.polled(drawn);
        const Pixel blade{(0.8f + 1) * 0.5f * view.width, (1 - 0.3f) * 0.5f * view.height};
        other.chat_frame({true, blade.x, blade.y, false}, 1.0f / 60, view, false);
        assert(other.drag().hovered == 0);
        const auto anchor = project(view, centre(1, 0, 0, 0));
        other.chat_frame({true, anchor.x, anchor.y, false}, 1.0f / 60, view, false);
        assert(anchor.y > (1 - box[1]) * 0.5f * view.height + box_margin * view.height
               ? other.drag().hovered < 0 : true);
        other.chat_frame({true, blade.x, blade.y, true}, 1.0f / 60, view, false);
        assert(other.drag().grabbed == 0);
    }

    hand.setting<NumberSetting>("off_y").set(0.4);
    hand.chat_frame({false, 0, 0, false}, 1.0f / 60, view, true);
    assert(hand.snapshot().off == hand.target().off);
}



static void hand_animation_test() {
    auto modules = make_module_manager();
    auto& hand = *static_cast<HandModule*>(modules.find("hand"));

    assert(hand.snapshot().animation == HandSnapshot::Animation{});
    hand.set_enabled(true);
    const auto fresh = hand.snapshot().animation;
    assert(fresh[0] == 0.0f && fresh[10] == 0.0f);

    for (const size_t i : {1u, 2u, 3u, 4u, 5u, 6u, 11u, 12u, 13u, 16u, 17u, 18u, 19u}) assert(fresh[i] == 0.0f);
    assert(fresh[20] == 1.0f);
    assert(fresh[7] == 0.0f && fresh[8] == 1.0f && fresh[14] == 1.0f);
    for (const auto& setting : hand.settings) assert(setting.id != "block_scale");

    assert(hand.setting_visible("page") && hand.setting_visible("side") && hand.setting_visible("main_x"));
    assert(!hand.setting_visible("animation") && !hand.setting_visible("block") && !hand.setting_visible("reset_animations"));
    hand.setting<SelectSetting>("page").set(1);
    assert(!hand.setting_visible("side") && !hand.setting_visible("main_x") && !hand.setting_visible("off_x"));
    assert(!hand.setting_visible("reset"));
    assert(hand.setting_visible("animation") && hand.setting_visible("reset_animations"));

    assert(hand.setting_visible("block") && !hand.setting_visible("block_x") && !hand.setting_visible("attack"));
    assert(!hand.setting_visible("preview"));
    hand.setting<BooleanSetting>("block").value = true;
    assert(hand.setting_visible("preview"));
    assert(hand.setting_visible("block_x") && hand.setting_visible("block_type") && !hand.setting_visible("attack_rx"));
    hand.setting<SelectSetting>("animation").set(1);
    assert(!hand.setting_visible("block") && !hand.setting_visible("block_x") && hand.setting_visible("attack"));
    assert(!hand.setting_visible("attack_rx") && !hand.setting_visible("preview"));
    hand.setting<BooleanSetting>("attack").value = true;
    assert(hand.setting_visible("preview"));

    hand.setting<SelectSetting>("animation").set(2);
    assert(hand.setting_visible("combo") && !hand.setting_visible("combo_rx") && !hand.setting_visible("preview"));
    assert(!hand.setting_visible("attack") && !hand.setting_visible("block") && !hand.setting_visible("attack_rx"));
    hand.setting<BooleanSetting>("combo").value = true;
    assert(hand.setting_visible("combo_rx") && hand.setting_visible("combo_type") && hand.setting_visible("preview"));
    hand.setting<NumberSetting>("combo_ry").set(-50);
    hand.setting<NumberSetting>("combo_speed").set(1.5);
    hand.setting<SelectSetting>("combo_type").set(3);
    assert(hand.snapshot().animation[16] == 1.0f && hand.snapshot().animation[18] == -50.0f);
    assert(hand.snapshot().animation[20] == 1.5f && hand.snapshot().animation[21] == 3.0f);
    hand.setting<SelectSetting>("animation").set(1);
    assert(hand.setting_visible("attack_rx") && hand.setting_visible("attack_speed") && hand.setting_visible("attack_type"));

    hand.setting<NumberSetting>("block_x").set(0.3);
    hand.setting<NumberSetting>("block_rz").set(80);
    hand.setting<NumberSetting>("block_speed").set(2);
    hand.setting<SelectSetting>("block_type").set(3);
    hand.setting<NumberSetting>("attack_ry").set(25);
    hand.setting<NumberSetting>("attack_speed").set(0.5);
    hand.setting<SelectSetting>("attack_type").set(2);
    const auto sent = hand.snapshot().animation;
    assert(sent[0] == 1.0f && sent[1] == 0.3f && sent[6] == 80.0f && sent[8] == 2.0f && sent[9] == 3.0f);
    assert(sent[10] == 1.0f && sent[12] == 25.0f && sent[14] == 0.5f && sent[15] == 2.0f);

    assert(hand.snapshot().main == HandSnapshot::vanilla && hand.snapshot().off == HandSnapshot::vanilla);

    auto restored = make_module_manager();
    assert(apply_config(restored, serialize_config(modules)).empty());
    assert(static_cast<HandModule*>(restored.find("hand"))->snapshot().animation == sent);

    hand.setting<NumberSetting>("main_x").set(0.5);
    hand.on_action("reset_animations");
    assert(hand.snapshot().animation == fresh);
    assert(hand.target().main[0] == 0.5f);
    assert(hand.setting<SelectSetting>("page").value() == 1 && hand.setting<SelectSetting>("animation").value() == 1);
}



static void hand_effect_test() {
    auto modules = make_module_manager();
    auto& hand = *static_cast<HandModule*>(modules.find("hand"));
    hand.set_enabled(true);
    hand.setting<SelectSetting>("page").set(2);
    assert(hand.setting_visible("effect"));
    assert(!hand.setting_visible("aura_color") && !hand.setting_visible("glass_frost"));
    hand.setting<SelectSetting>("effect").set(1);
    assert(hand.setting_visible("aura_color") && !hand.setting_visible("glass_tint"));
    assert(hand.snapshot().outline_arm);
    hand.set_enabled(false);assert(!hand.snapshot().outline_arm);hand.set_enabled(true);
    hand.setting<SelectSetting>("effect").set(2);
    assert(hand.setting<SelectSetting>("effect").value() == 2);
    for (const char* id : {"glass_tint", "glass_frost", "glass_reflect", "glass_thickness"})
        assert(hand.setting_visible(id));
    assert(!hand.setting_visible("aura_color") && !hand.setting_visible("aura_size"));
    hand.setting<SelectSetting>("page").set(0);
    assert(!hand.setting_visible("glass_frost") && !hand.setting_visible("effect"));
    hand.setting<SelectSetting>("page").set(2);

    auto sent = hand.snapshot();
    assert(sent.effect == 2 && sent.glass_rgb == 0xE8F4FF && sent.outline_arm);

    assert(sent.glass_frost == 0.6f && sent.glass_reflect == 0.5f);
    assert(sent.glass_thickness == 0.5f);
    auto& tint=hand.setting<ColorSetting>("glass_tint");
    tint.link(true);
    assert(hand.snapshot(0xFF3040).glass_rgb==0xFF3040);
    assert(hand.snapshot(0x2040FF).glass_rgb==0x2040FF);
    tint.link(false);
    assert(hand.snapshot(0xFF3040).glass_rgb==0xE8F4FF);
    assert(std::none_of(hand.settings.begin(),hand.settings.end(),[](const auto& setting){return setting.id=="glass_detail";}));
    hand.setting<NumberSetting>("glass_frost").set(0.9);
    hand.setting<NumberSetting>("glass_reflect").set(1);
    hand.setting<NumberSetting>("glass_thickness").set(1);
    sent = hand.snapshot();
    assert(std::abs(sent.glass_frost - 0.9f) < 1e-5f && sent.glass_reflect == 1.0f);
    assert(sent.glass_thickness == 1.0f);

    hand.set_enabled(false);
    assert(hand.snapshot().effect == 0 && !hand.snapshot().outline_arm);
    hand.set_enabled(true);

    auto restored = make_module_manager();
    assert(apply_config(restored, serialize_config(modules)).empty());
    auto& loaded = *static_cast<HandModule*>(restored.find("hand"));
    const auto back = loaded.snapshot();
    assert(back.effect == 2 && std::abs(back.glass_frost - 0.9f) < 1e-5f);
    assert(back.glass_reflect == 1.0f);
    assert(back.glass_thickness == 1.0f);
}



static void hand_preview_test() {
    using namespace onyx::ui::hand_preview;
    const Vec3 centre{0.5f, 0.5f, 0.5f}, tip{14.5f / 16, 14.5f / 16, 0.5f}, pommel{2.1f / 16, 2.1f / 16, 0.5f};


    const HandSnapshot::Animation none{};
    const auto rest = chain(HandSnapshot::vanilla, none, Showing::blocking);
    const Vec3 at = rest.apply(centre), low = rest.apply(pommel), high = rest.apply(tip);
    assert(at.x > 0 && at.y < 0 && at.z < 0 && high.y > low.y);
    const Vec3 attack_rest = chain(HandSnapshot::vanilla, none, Showing::attack).apply(centre);
    assert(std::abs(attack_rest.x - at.x) + std::abs(attack_rest.y - at.y) + std::abs(attack_rest.z - at.z) < 1e-5f);

    const Vec3 corner{1.5f / 16, 1.5f / 16, 0.5f};
    const Vec3 base = rest.apply(corner), pivot = grip();
    assert(std::abs(base.x - pivot.x) + std::abs(base.y - pivot.y) + std::abs(base.z - pivot.z) < 1e-4f);


    HandSnapshot::Animation turned{};
    turned[4] = -80; turned[5] = 15; turned[6] = 80;
    turned[11] = -40; turned[13] = 30;
    turned[17] = 20; turned[19] = -35;
    for (const auto showing : {Showing::blocking, Showing::attack, Showing::combo}) {
        const auto model = chain(HandSnapshot::vanilla, turned, showing);
        const Vec3 held = model.apply(corner), swung = model.apply(tip);
        assert(std::abs(held.x - base.x) + std::abs(held.y - base.y) + std::abs(held.z - base.z) < 1e-4f);
        assert(std::abs(swung.x - high.x) + std::abs(swung.y - high.y) + std::abs(swung.z - high.z) > 0.05f);
    }

    const Vec3 blocked = chain(HandSnapshot::vanilla, turned, Showing::blocking).apply(tip);
    const Vec3 combined = chain(HandSnapshot::vanilla, turned, Showing::combo).apply(tip);
    assert(std::abs(combined.x - blocked.x) + std::abs(combined.y - blocked.y) > 0.01f);
    HandSnapshot::Animation lean_only = turned;
    lean_only[17] = lean_only[18] = lean_only[19] = 0;
    const Vec3 still_blocked = chain(HandSnapshot::vanilla, lean_only, Showing::combo).apply(tip);
    assert(std::abs(still_blocked.x - blocked.x) + std::abs(still_blocked.y - blocked.y) < 1e-5f);

    HandSnapshot::Animation offset{};
    offset[1] = 0.2f; offset[2] = 0.1f;
    const Vec3 shifted = chain(HandSnapshot::vanilla, offset, Showing::blocking).apply(centre);
    assert(std::abs(shifted.x - at.x - 0.2f) < 1e-4f && std::abs(shifted.y - at.y - 0.1f) < 1e-4f);
    const Vec3 unshifted = chain(HandSnapshot::vanilla, offset, Showing::attack).apply(centre);
    assert(std::abs(unshifted.x - at.x) < 1e-5f && std::abs(unshifted.y - at.y) < 1e-5f);

    onyx::hand::Sprite sprite;
    sprite.side = 16;
    sprite.argb.assign(256, 0);
    for (int i = 2; i < 15; ++i) sprite.argb[static_cast<size_t>(15 - i) * 16 + i] = 0xFF8899AAu;
    std::vector<Face> drawn;
    faces(sprite, rest, drawn);
    assert(!drawn.empty() && drawn.size() <= 13u * 6u);
    for (size_t i = 1; i < drawn.size(); ++i) assert(drawn[i - 1].depth <= drawn[i].depth);


    const Camera view = camera(sprite, ImVec2(10, 20), ImVec2(290, 170));
    assert(view.scale > 0);
    faces(sprite, chain(HandSnapshot::vanilla, none, Showing::attack), drawn);
    place(drawn, view);
    float reach = 0;
    for (const auto& face : drawn)
        for (const auto& corner : face.corners) reach = std::max(reach, std::hypot(corner.x - 150, corner.y - 95));
    assert(std::abs(reach - reach_fill * 75) < 0.01f);
    const Camera same = camera(sprite, ImVec2(10, 20), ImVec2(290, 170));
    assert(same.scale == view.scale && same.from.x == view.from.x && same.from.y == view.from.y);
    faces(onyx::hand::Sprite{}, rest, drawn);
    assert(drawn.empty());


    const Vec3 right_hand = chain(HandSnapshot::vanilla, none, Showing::position, 1).apply(centre);
    const Vec3 left_hand = chain(HandSnapshot::vanilla, none, Showing::position, -1).apply(centre);
    assert(right_hand.x > 0 && left_hand.x < 0 && std::abs(right_hand.x + left_hand.x) < 1e-4f);
    assert(std::abs(right_hand.y - left_hand.y) < 1e-4f && std::abs(right_hand.z - left_hand.z) < 1e-4f);
    HandSnapshot::Pose moved = HandSnapshot::vanilla;
    moved[0] = -0.3f; moved[1] = 0.2f;
    const Vec3 shifted_hand = chain(moved, none, Showing::position, 1).apply(centre);
    assert(std::abs(shifted_hand.x - right_hand.x + 0.3f) < 1e-4f && std::abs(shifted_hand.y - right_hand.y - 0.2f) < 1e-4f);

    assert(std::abs(chain(HandSnapshot::vanilla, turned, Showing::position, 1).apply(tip).x - high.x) < 1e-5f);

    const onyx::ui::Rect shown = screen(onyx::ui::Rect{ImVec2(0, 0), ImVec2(184, 180)}, 10);
    assert(std::abs(shown.width() / shown.height() - 16.0f / 9) < 1e-4f && std::abs(shown.width() - 164) < 1e-3f);
    assert(std::abs((shown.min.y + shown.max.y) * 0.5f - 90) < 1e-3f);
}



static void gui_scale_test() {
    auto modules = make_module_manager();
    assert(onyx::ui::preferences(modules).gui_scale == 1.0f);
    auto& scale = modules.find("appearance")->setting<NumberSetting>("gui_scale");
    scale.set(1.25);
    assert(std::abs(onyx::ui::preferences(modules).gui_scale - 1.25f) < 1e-6f);
    scale.set(9);
    assert(onyx::ui::preferences(modules).gui_scale == 1.5f);
    scale.set(0.1);
    assert(onyx::ui::preferences(modules).gui_scale == 0.75f);
}



static void unblock_grace_test() {
    auto modules = make_module_manager();
    auto& aura = *static_cast<KillAuraModule*>(modules.find("killaura"));
    const auto snapshot = aura.snapshot();
    assert(snapshot[3] == static_cast<double>(KillAuraModule::gameplay_settings));
    assert(snapshot[KillAuraModule::snapshot_size - 1] == 2);
    assert(aura.setting<NumberSetting>("unblock_grace").value() == 150);
    aura.setting<SelectSetting>("block_mode").set(0);
    assert(!aura.setting_visible("unblock_grace"));
    aura.setting<SelectSetting>("block_mode").set(2);
    assert(aura.setting_visible("unblock_grace"));
    aura.setting<NumberSetting>("unblock_grace").set(300);
    assert(aura.snapshot() == [&] { auto again = snapshot; again[4 + 1] = 2; return again; }());
    auto& hand = *static_cast<HandModule*>(modules.find("hand"));
    hand.set_enabled(true);
    assert(std::abs(hand.snapshot().animation[22] - 0.3f) < 1e-6f);


    assert(!aura.enabled() && hand.snapshot().animation[23] == 0.0f);
    aura.set_enabled(true);
    assert(aura.setting<SelectSetting>("combat_mode").value() == 0);
    assert(hand.snapshot().animation[23] == 0.0f);
    aura.setting<SelectSetting>("combat_mode").set(1);
    assert(hand.snapshot().animation[23] == 1.0f);
    aura.set_enabled(false);
    assert(hand.snapshot().animation[23] == 0.0f);
    aura.setting<SelectSetting>("combat_mode").set(0);
    auto restored = make_module_manager();
    assert(apply_config(restored, serialize_config(modules)).empty());
    assert(restored.find("killaura")->setting<NumberSetting>("unblock_grace").value() == 300);
}

static void hand_test() {
    auto modules = make_module_manager();
    auto& hand = *static_cast<HandModule*>(modules.find("hand"));
    auto fresh = hand.snapshot();
    assert(!fresh.enabled && fresh.main == HandSnapshot::vanilla && fresh.off == HandSnapshot::vanilla);
    assert(hand.setting_visible("main_x") && !hand.setting_visible("off_x") && hand.setting_visible("reset"));
    hand.setting<SelectSetting>("side").set(1);
    assert(!hand.setting_visible("main_scale") && hand.setting_visible("off_scale"));
    hand.set_enabled(true);
    hand.setting<NumberSetting>("main_x").set(0.25);
    hand.setting<NumberSetting>("main_ry").set(-45);
    hand.setting<NumberSetting>("main_scale").set(0.5);
    hand.setting<NumberSetting>("off_z").set(-0.3);
    hand.setting<NumberSetting>("off_rz").set(90);
    auto restored = make_module_manager();
    assert(apply_config(restored, serialize_config(modules)).empty());
    auto& copy = *static_cast<HandModule*>(restored.find("hand"));
    const auto a = hand.snapshot(), b = copy.snapshot();
    assert(b.enabled && a.main == b.main && a.off == b.off);
    assert(b.main[0] == 0.25f && b.main[4] == -45.0f && b.main[6] == 0.5f);
    assert(b.off[2] == -0.3f && b.off[5] == 90.0f && b.off[0] == 0.0f && b.off[6] == 1.0f);
    copy.on_action("elsewhere");
    assert(copy.snapshot().main == b.main);
    copy.on_action("reset");
    const auto reset = copy.snapshot();
    assert(reset.enabled && reset.main == HandSnapshot::vanilla && reset.off == HandSnapshot::vanilla);
}

int main(int argc,char** argv) {
    if(argc==2 && std::string_view(argv[1])=="--norender") {
        auto modules=make_module_manager();
        assert(!modules.find("test") && !modules.find("timing"));
        auto* no=dynamic_cast<NoRenderModule*>(modules.find("norender"));
        assert(no && no->flags()==0);
        no->set_enabled(true);
        assert((no->flags() & (1|2|4|8|64|128|256))==(1|2|4|8|64|128|256));
        assert(!(no->flags() & 16) && !no->setting_visible("fire_color"));
        no->setting<SelectSetting>("fire_mode").set(2);
        no->setting<ColorSetting>("fire_color").set(0x123456);
        no->setting<BooleanSetting>("particles").value=true;
        assert(((no->flags()>>20)&3)==3 && no->setting_visible("fire_color"));
        auto restored=make_module_manager();
        assert(apply_config(restored,serialize_config(modules)).empty());
        auto* copy=dynamic_cast<NoRenderModule*>(restored.find("norender"));
        assert(copy && copy->flags()==no->flags() && copy->setting<ColorSetting>("fire_color").rgb()==0x123456);
        assert(no->setting_visible("hurt_mode") && !no->setting_visible("hurt_color"));
        no->setting<SelectSetting>("hurt_mode").set(1);no->setting<ColorSetting>("hurt_color").set(0xD04060);
        assert(no->setting_visible("hurt_color") && (no->flags()&1));
        no->observe_hurt(0,7);no->observe_hurt(10,7);assert(no->hurt_visible() && no->hurt_strength()==0);
        no->tick_hurt(.045f);assert(no->hurt_strength()>.99f);
        no->observe_hurt(9,7);no->tick_hurt(.09f);float fading=no->hurt_strength();
        assert(fading>0 && fading<1);no->observe_hurt(10,7);
        assert(std::abs(no->hurt_strength()-fading)<.001f);
        for(int i=0;i<10;++i)no->tick_hurt(.1f);assert(!no->hurt_visible() && no->hurt_strength()==0);
        no->observe_hurt(0,7);no->observe_hurt(10,7);no->observe_hurt(10,8);assert(!no->hurt_visible());
        assert(apply_config(restored,serialize_config(modules)).empty());
        assert(copy->setting<SelectSetting>("hurt_mode").value()==1 && copy->setting<ColorSetting>("hurt_color").rgb()==0xD04060);
        no->setting<BooleanSetting>("hurtcam").value=false;assert(!no->setting_visible("hurt_mode") && !no->hurt_visible());
        no->set_enabled(false);assert(no->flags()==0);
        auto* aura=modules.find("killaura");auto* scaffold=modules.find("scaffold");auto* sprint=modules.find("autosprint");
        aura->bind.set(82);scaffold->bind.set(67);scaffold->bind.set_mode(BindMode::Hold);
        aura->set_enabled(false);scaffold->set_enabled(false);sprint->set_enabled(true);
        aura->setting<NumberSetting>("distance").set(4);
        modules.key_event(82,1,true,true,false);modules.key_event(67,1,true,true,false);
        assert(aura->enabled() && scaffold->enabled());
        modules.reset_activity_binds();
        assert(!aura->enabled() && !scaffold->enabled() && sprint->enabled());
        assert(aura->bind.key()==82 && scaffold->bind.key()==67 && scaffold->bind.holds() && aura->setting<NumberSetting>("distance").value()==4);
        modules.key_event(82,2,true,true,false);modules.key_event(67,1,true,true,false);
        assert(!aura->enabled() && !scaffold->enabled());
        modules.key_event(82,0,true,true,false);modules.key_event(67,0,true,true,false);
        modules.key_event(82,1,true,true,false);modules.key_event(67,1,true,true,false);
        assert(aura->enabled() && scaffold->enabled());
        std::cout << "PASS: NoRender modes, damage pulse/decay, persistence, lifecycle bind reset and held-key fence\n";
        return 0;
    }
    if(argc==2 && std::string_view(argv[1])=="--hand") {
        hand_test();hand_drag_test();hand_animation_test();hand_effect_test();hand_preview_test();
        std::cout << "PASS: Hand configuration, drag, animation, effects, accent tint and preview\n";
        return 0;
    }
    entity_label_test();
    preferences_test();
    gui_scale_test();
    unblock_grace_test();
    hand_test();
    hand_drag_test();
    hand_animation_test();
    hand_effect_test();
    hand_preview_test();
    target_esp_test();
    ImGui::CreateContext();
    auto& io = ImGui::GetIO();
    io.IniFilename = nullptr; io.DisplaySize = {960, 640}; io.DeltaTime = 1.f / 60;
    MenuFonts fonts;
    fonts.init(io);
    unsigned char* pixels; int width, height;
    io.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height);
    io.Fonts->SetTexID(1);
    if(argc==2 && std::string_view(argv[1])=="--arraylist") {
        for(float scale : {1.f,2.f}) arraylist_test(fonts,scale);
        ImGui::DestroyContext();
        std::cout << "PASS: ArrayList rendering and placement at 1x and 2x\n";
        return 0;
    }
    equipment_test();
    zombie_test();
    crowded_zombie_test();
    block_esp_test();
    bed_plates_test();
    arrows_test();
    jump_circles_test();
    for (float scale : {1.f, 1.5f, 2.f}) for (bool compact : {true, false}) {
        hud_test(fonts, scale, compact);
        keybind_motion_test(fonts, scale, compact);
    }
    for (float scale : {1.f, 2.f}) notifications_test(fonts, scale);
    for (float scale : {1.f, 2.f}) arraylist_test(fonts, scale);
    ImGui::DestroyContext();
    std::cout << "PASS: entity labels/NPC filtering, crowded zombie rendering, equipment placement, style inheritance, config round trips, HUD dividers, TargetHUD outcome, portrait faces, the Target ESP swarm, StorageESP/BedESP boxes, BedPlates, Arrows, JumpCircles, smooth Keybinds motion, Notifications, ArrayList and Hand\n";
}
