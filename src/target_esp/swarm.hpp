#pragma once
#include "boxes/projection.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>























namespace onyx::target_esp {
using boxes::Clip;
using boxes::Matrix;
using boxes::Vec2;
using boxes::Vec3;




inline constexpr int blob_count = 3;
inline constexpr int max_blobs = blob_count;
inline constexpr float two_pi = 6.283185307179586f;





inline constexpr float swarm_period = 64;
inline constexpr float swarm_stall = .25f;
inline float swarm_phase(float previous, float delta, float speed) {
    float phase = std::isfinite(previous) && previous >= 0 && previous <= swarm_period ? previous : 0;
    if (!std::isfinite(delta) || delta <= 0) return phase;
    if (!std::isfinite(speed) || speed <= 0) return phase;
    phase += std::min(delta, swarm_stall) * std::min(speed, 4.0f);
    if (phase >= swarm_period) phase = std::fmod(phase, swarm_period);
    return std::isfinite(phase) ? phase : 0;
}








inline constexpr int orbit_turns = 12;



inline constexpr int precession_turns = 1;













inline constexpr float ring_tilt[blob_count] = {0.f, .52359878f, -.52359878f};






inline constexpr float centre_height = .55f;









inline constexpr float orbit_clearance = .02f;








inline constexpr float max_arc = 1.7f;
inline constexpr float orbit_minimum = .25f;







inline constexpr int profile_bands = 16;
struct ModelProfile {
    float bottom{}, top{};
    float reach[profile_bands]{};
    bool valid() const {
        if (!(top > bottom) || !std::isfinite(bottom) || !std::isfinite(top)) return false;
        for (float r : reach) if (!std::isfinite(r) || r < 0) return false;
        return true;
    }
};


















inline float ring_radius(float width, float height, const ModelProfile* shape, float size,
                         int ring, float node) {
    const float half = std::clamp(width, 0.0f, 16.0f) * .5f;
    const float tall = std::clamp(height, 0.0f, 32.0f);
    const float up = tall * (1 - centre_height), down = tall * centre_height;
    const float need = std::clamp(size, .05f, 1.5f) + orbit_clearance;
    const float ct = std::cos(ring_tilt[ring]), st = std::sin(ring_tilt[ring]);
    const float cn = std::cos(node), sn = std::sin(node);
    const bool modelled = shape && shape->valid();
    const float slice = modelled ? (shape->top - shape->bottom) / profile_bands : 0;


    const auto nearness = [&](float across_x, float across_z, float rise) {
        if (!modelled) {
            const float dx = std::max(std::abs(across_x) - half, 0.0f);
            const float dz = std::max(std::abs(across_z) - half, 0.0f);
            const float dy = std::max({rise - up, -down - rise, 0.0f});
            return dx * dx + dy * dy + dz * dz;
        }
        const float out = std::sqrt(across_x * across_x + across_z * across_z);
        const float above = rise + down;
        float least = 1e9f;
        for (int band = 0; band < profile_bands; ++band) {
            if (!(shape->reach[band] > 0)) continue;
            const float low = shape->bottom + slice * static_cast<float>(band);
            const float dh = std::max(out - shape->reach[band], 0.0f);
            const float dv = std::max({low - above, above - (low + slice), 0.0f});
            least = std::min(least, dh * dh + dv * dv);
        }
        return least;
    };
    constexpr int samples = 144;
    const auto clears = [&](float rho) {
        for (int k = 0; k < samples; ++k) {
            const float at = two_pi * static_cast<float>(k) / samples;
            const float c = std::cos(at) * rho, s = std::sin(at) * rho;
            if (nearness(c * cn - s * sn * ct, c * sn + s * cn * ct, s * st) < need * need) return false;
        }
        return true;
    };


    float widest_at_centre = half;
    if (modelled) {
        const int band = static_cast<int>(std::floor((down - shape->bottom) / std::max(slice, 1e-4f)));
        widest_at_centre = band >= 0 && band < profile_bands ? shape->reach[band] : 0.0f;
    }
    float low = std::max(widest_at_centre + need - .01f, orbit_minimum * .5f);
    float high = low;
    constexpr float stride = .03f;
    constexpr float furthest = 40;
    while (!clears(high)) {
        low = high;
        high += stride;
        if (high > furthest) return furthest;
    }
    if (high > low) {
        for (int step = 0; step < 8; ++step) {
            const float middle = .5f * (low + high);
            (clears(middle) ? high : low) = middle;
        }
    }

    return std::max(high * 1.004f + .005f, orbit_minimum);
}
inline float ring_radius(float width, float height, float size, int ring, float node) {
    return ring_radius(width, height, nullptr, size, ring, node);
}









inline constexpr float halo_reach = .85f;




inline constexpr float tip_fraction = .72f;




inline constexpr float max_bow = .35f;



inline constexpr float bend_margin = 1.15f;


inline constexpr float min_head_pixels = 1;





inline constexpr float max_head_fraction = .15f;













inline constexpr float near_guard = .2f;
inline constexpr float far_fade_from = 40, far_fade_to = 56;








struct SwarmSettings {





    float blob_size = .4f;



    float tail_length = 2.1f;
    float glow = 1;
    float red = .31f, green = .91f, blue = 1;
    float fade = 1;


    float orbit_scale = 1;
};


struct SwarmTarget {
    Vec3 centre{};
    float width{}, height{};
    ModelProfile shape{};
};
inline SwarmTarget target_from_feet(Vec3 feet, float width, float height,
                                    const ModelProfile& shape = {}) {
    return {{feet.x, feet.y + height * centre_height, feet.z}, width, height, shape};
}




struct Blob {
    Vec2 quad_min{}, quad_max{};



    Vec2 head{}, bend{}, tip{};
    float head_radius{};
    float tip_radius{};
    float reach{};
    float distance{};
    float tip_distance{};




    float waist_distance{};
    float thickness{};
    float alpha{};
    float rgb[3]{};
    float glow{};
};

struct Swarm {
    Blob blobs[max_blobs]{};
    int count{};




    float occluder_from = -1;


    Vec3 heads[max_blobs]{};
    int head_count{};
};


namespace detail {
inline Vec3 add(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3 scale(Vec3 a, float k) { return {a.x * k, a.y * k, a.z * k}; }
inline float dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float length(Vec3 a) { return std::sqrt(dot(a, a)); }
inline float length(Vec2 a) { return std::sqrt(a.x * a.x + a.y * a.y); }
inline float smooth_step(float a, float b, float x) {
    if (!(b > a)) return x >= b ? 1.0f : 0.0f;
    const float t = std::clamp((x - a) / (b - a), 0.0f, 1.0f);
    return t * t * (3 - 2 * t);
}






inline float pixels_per_block(const Matrix& matrix, const Clip& clip, Vec2 display) {
    const float inverse = 1 / clip.w;
    float xx = 0, xy = 0, yy = 0;
    for (int k = 0; k < 3; ++k) {
        const float cx = matrix.m[k * 4 + 0], cy = matrix.m[k * 4 + 1], cw = matrix.m[k * 4 + 3];
        const float jx = .5f * display.x * (cx - clip.x * cw * inverse) * inverse;
        const float jy = -.5f * display.y * (cy - clip.y * cw * inverse) * inverse;
        xx += jx * jx; xy += jx * jy; yy += jy * jy;
    }
    const float trace = xx + yy, determinant = xx * yy - xy * xy;
    const float root = std::sqrt(std::max(trace * trace - 4 * determinant, 0.0f));
    const float largest = .5f * (trace + root);
    return largest > 0 && std::isfinite(largest) ? std::sqrt(largest) : 0;
}



inline bool project_from(const Matrix& matrix, const Clip& head, Vec3 point, Vec2 display,
                         Vec2& out) {
    Clip a{}, b{};
    if (!boxes::clip_segment(head, boxes::transform(matrix, point), a, b)) return false;
    out = boxes::to_screen(b, display);
    return std::isfinite(out.x) && std::isfinite(out.y);
}
}




inline Swarm swarm(const Matrix& matrix, const SwarmTarget& target, Vec2 display,
                   float seconds, const SwarmSettings& settings) {
    using namespace detail;
    Swarm out;
    for (float value : matrix.m) if (!std::isfinite(value)) return out;
    if (!(display.x > 0) || !(display.y > 0)) return out;
    if (!std::isfinite(target.centre.x) || !std::isfinite(target.centre.y) ||
        !std::isfinite(target.centre.z) || !std::isfinite(target.width) ||
        !std::isfinite(target.height)) return out;
    const float fade = std::isfinite(settings.fade) ? std::clamp(settings.fade, 0.0f, 1.0f) : 0;
    if (!(fade > 0)) return out;

    const float width = std::clamp(target.width, 0.0f, 16.0f);
    const float height = std::clamp(target.height, 0.0f, 32.0f);


    const float size = std::clamp(settings.blob_size, .05f, 1.5f);
    const float tail = std::clamp(settings.tail_length, 0.0f, 6.0f) * size;
    const float glow = std::clamp(settings.glow, 0.0f, 4.0f);
    const float head_cap = max_head_fraction * display.y;
    const float clock = std::isfinite(seconds) ? std::fmod(std::max(seconds, 0.0f), swarm_period) : 0;
    const float turn = clock * (two_pi / swarm_period);


    const float node = static_cast<float>(precession_turns) * turn;


    const float orbit_scale = std::isfinite(settings.orbit_scale)
        ? std::clamp(settings.orbit_scale, .3f, 1.0f) : 1.0f;
    float rings[blob_count]{};
    float widest = 0;
    for (int i = 0; i < blob_count; ++i) {
        rings[i] = std::max(ring_radius(width, height, &target.shape, size, i, node) * orbit_scale,
                            orbit_minimum);
        widest = std::max(widest, rings[i]);
    }
    const float outermost = widest + size * (1 + halo_reach) + .25f;
    const Clip centre_clip = boxes::transform(matrix, target.centre);
    if (centre_clip.finite() && std::isfinite(centre_clip.w))
        out.occluder_from = std::max(centre_clip.w - outermost, .05f);




    const float cn = std::cos(node), sn = std::sin(node);
    for (int i = 0; i < blob_count; ++i) {
        const float spoke = two_pi * static_cast<float>(i) / static_cast<float>(blob_count);



        const float ct = std::cos(ring_tilt[i]), st = std::sin(ring_tilt[i]);
        const Vec3 e1{cn, 0, sn};
        const Vec3 e2{-sn * ct, st, cn * ct};
        const float ring = rings[i];


        const float angle = static_cast<float>(orbit_turns) * turn + spoke;
        const auto around = [&](float at) {
            return add(target.centre, add(scale(e1, ring * std::cos(at)),
                                          scale(e2, ring * std::sin(at))));
        };
        const Vec3 head = around(angle);
        out.heads[out.head_count++] = head;



        const float arc = std::min(ring > 0 ? tail / ring : 0, max_arc);
        const Vec3 waist = around(angle - arc * .5f);
        const Vec3 back = around(angle - arc);

        const Clip head_clip = boxes::transform(matrix, head);


        if (!head_clip.finite() || head_clip.w < near_guard) continue;
        const Vec2 head_screen = boxes::to_screen(head_clip, display);
        if (!std::isfinite(head_screen.x) || !std::isfinite(head_screen.y)) continue;




        const float range = head_clip.w;
        float tip_range = range, waist_range = range;




        Vec2 waist_screen = head_screen, tip_screen = head_screen;
        if (tail > 0) {
            const Clip waist_clip = boxes::transform(matrix, waist);
            const Clip back_clip = boxes::transform(matrix, back);
            if (waist_clip.finite() && back_clip.finite()
                && waist_clip.w >= near_guard && back_clip.w >= near_guard) {
                waist_screen = boxes::to_screen(waist_clip, display);
                tip_screen = boxes::to_screen(back_clip, display);
                tip_range = back_clip.w;
                waist_range = waist_clip.w;
                if (!std::isfinite(waist_screen.x) || !std::isfinite(waist_screen.y) ||
                    !std::isfinite(tip_screen.x) || !std::isfinite(tip_screen.y)) {
                    waist_screen = tip_screen = head_screen;
                    tip_range = waist_range = range;
                }
            }
        }
        const float scale_px = pixels_per_block(matrix, head_clip, display);
        const float wanted = size * scale_px;
        if (!(wanted > 0) || !std::isfinite(wanted)) continue;



        const float ceiling = std::max(head_cap, min_head_pixels);
        const float head_px = std::clamp(wanted, min_head_pixels, ceiling);



        const float keep = wanted < min_head_pixels
            ? (wanted / min_head_pixels) * (wanted / min_head_pixels) : 1.0f;
        const float tip_px = head_px * tip_fraction;






        const float shortest = .5f;






        const float longest = std::max(std::clamp(settings.tail_length, 0.0f, 6.0f), 1.0f)
            * head_px * 1.4f;
        Vec2 spine{tip_screen.x - head_screen.x, tip_screen.y - head_screen.y};
        float span = length(spine);
        if (span > longest) {
            const float k = longest / span;
            tip_screen = {head_screen.x + spine.x * k, head_screen.y + spine.y * k};
            waist_screen = {head_screen.x + (waist_screen.x - head_screen.x) * k,
                            head_screen.y + (waist_screen.y - head_screen.y) * k};
            spine = {tip_screen.x - head_screen.x, tip_screen.y - head_screen.y};
            span = longest;
            tip_range = range + (tip_range - range) * k;
            waist_range = range + (waist_range - range) * k;
        }
        const float reach = head_px * halo_reach;



        const float lit = head_px + reach;
        Vec2 bend_screen;
        float bow = 0;
        if (span > shortest) {


            bend_screen = {2 * waist_screen.x - .5f * (head_screen.x + tip_screen.x),
                           2 * waist_screen.y - .5f * (head_screen.y + tip_screen.y)};













            const Vec2 middle{(head_screen.x + tip_screen.x) * .5f, (head_screen.y + tip_screen.y) * .5f};
            const Vec2 lean{bend_screen.x - middle.x, bend_screen.y - middle.y};
            const float bowed = length(lean);
            const float allowed = std::min(span * max_bow,
                                           span * span / (4 * std::max(lit, .001f) * bend_margin));
            if (bowed > allowed && bowed > .001f) {
                const float k = allowed / bowed;
                bend_screen = {middle.x + lean.x * k, middle.y + lean.y * k};
                bow = allowed;
            } else {
                bow = bowed;
            }
        } else {
            bend_screen = {(head_screen.x + tip_screen.x) * .5f, (head_screen.y + tip_screen.y) * .5f};
        }
        const float alpha = fade * keep * (1 - smooth_step(far_fade_from, far_fade_to, range));


        if (!(alpha > .01f)) continue;













        const float pad = lit + head_px * .35f + bow;
        Vec2 low{std::max(std::min({head_screen.x, bend_screen.x, tip_screen.x}) - pad, 0.0f),
                 std::max(std::min({head_screen.y, bend_screen.y, tip_screen.y}) - pad, 0.0f)};
        Vec2 high{std::min(std::max({head_screen.x, bend_screen.x, tip_screen.x}) + pad, display.x),
                  std::min(std::max({head_screen.y, bend_screen.y, tip_screen.y}) + pad, display.y)};
        if (!(high.x > low.x) || !(high.y > low.y)) continue;

        Blob& blob = out.blobs[out.count++];
        blob.quad_min = low; blob.quad_max = high;
        blob.head = head_screen; blob.head_radius = head_px;
        blob.bend = bend_screen;
        blob.tip = tip_screen; blob.tip_radius = tip_px;
        blob.reach = reach;
        blob.distance = range;
        blob.tip_distance = tip_range;
        blob.waist_distance = waist_range;


        blob.thickness = scale_px > 0 ? head_px / scale_px : size;
        blob.alpha = std::min(alpha, 1.0f);
        blob.rgb[0] = std::clamp(settings.red, 0.0f, 1.0f);
        blob.rgb[1] = std::clamp(settings.green, 0.0f, 1.0f);
        blob.rgb[2] = std::clamp(settings.blue, 0.0f, 1.0f);
        blob.glow = glow;
    }
    return out;
}
}
