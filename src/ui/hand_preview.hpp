#pragma once









#include "../hand_animation.hpp"
#include "../modules/hand.hpp"
#include "widgets.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <vector>

namespace onyx::ui {
namespace hand_preview {
struct Vec3 { float x{}, y{}, z{}; };
inline Vec3 operator+(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3 operator-(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec3 operator*(Vec3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
inline float dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 cross(Vec3 a, Vec3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline Vec3 normalized(Vec3 a) {
    const float length = std::sqrt(dot(a, a));
    return length > 1e-6f ? a * (1 / length) : Vec3{};
}


struct Quat {
    float x{}, y{}, z{}, w = 1;
    Quat operator*(const Quat& b) const {
        return {w * b.x + x * b.w + y * b.z - z * b.y,
                w * b.y - x * b.z + y * b.w + z * b.x,
                w * b.z + x * b.y - y * b.x + z * b.w,
                w * b.w - x * b.x - y * b.y - z * b.z};
    }
};
inline Quat axis(float degrees, float ax, float ay, float az) {
    const float half = degrees * std::numbers::pi_v<float> / 360;
    const float s = std::sin(half);
    return {ax * s, ay * s, az * s, std::cos(half)};
}

inline Quat euler(float pitch, float yaw, float roll) {
    return axis(pitch, 1, 0, 0) * axis(yaw, 0, 1, 0) * axis(roll, 0, 0, 1);
}

inline Quat slerp(const Quat& a, const Quat& b, float alpha) {
    const float cosom = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
    const float abs_cosom = std::abs(cosom);
    float scale0, scale1;
    if (1 - abs_cosom > 1e-6f) {
        const float sin_sqr = 1 - abs_cosom * abs_cosom;
        const float sinom = 1 / std::sqrt(sin_sqr);
        const float omega = std::atan2(sin_sqr * sinom, abs_cosom);
        scale0 = std::sin((1 - alpha) * omega) * sinom;
        scale1 = std::sin(alpha * omega) * sinom;
    } else {
        scale0 = 1 - alpha;
        scale1 = alpha;
    }
    if (cosom < 0) scale1 = -scale1;
    return {scale0 * a.x + scale1 * b.x, scale0 * a.y + scale1 * b.y,
            scale0 * a.z + scale1 * b.z, scale0 * a.w + scale1 * b.w};
}


struct Affine {
    float m[3][4]{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}};
    Vec3 apply(Vec3 p) const {
        return {m[0][0] * p.x + m[0][1] * p.y + m[0][2] * p.z + m[0][3],
                m[1][0] * p.x + m[1][1] * p.y + m[1][2] * p.z + m[1][3],
                m[2][0] * p.x + m[2][1] * p.y + m[2][2] * p.z + m[2][3]};
    }

    Affine& multiply(const float (&b)[3][4]) {
        Affine out;
        for (int r = 0; r < 3; ++r)
            for (int c = 0; c < 4; ++c)
                out.m[r][c] = m[r][0] * b[0][c] + m[r][1] * b[1][c] + m[r][2] * b[2][c] + (c == 3 ? m[r][3] : 0);
        *this = out;
        return *this;
    }
    Affine& translate(float x, float y, float z) {
        const float b[3][4]{{1, 0, 0, x}, {0, 1, 0, y}, {0, 0, 1, z}};
        return multiply(b);
    }
    Affine& rotate(const Quat& q) {
        const float xx = q.x * q.x, yy = q.y * q.y, zz = q.z * q.z, ww = q.w * q.w;
        const float xy = q.x * q.y, xz = q.x * q.z, yz = q.y * q.z;
        const float xw = q.x * q.w, yw = q.y * q.w, zw = q.z * q.w;

        const float b[3][4]{{ww + xx - zz - yy, 2 * (xy - zw), 2 * (xz + yw), 0},
                            {2 * (xy + zw), yy - zz + ww - xx, 2 * (yz - xw), 0},
                            {2 * (xz - yw), 2 * (yz + xw), zz - yy - xx + ww, 0}};
        return multiply(b);
    }
    Affine& scale(float s) {
        const float b[3][4]{{s, 0, 0, 0}, {0, s, 0, 0}, {0, 0, s, 0}};
        return multiply(b);
    }
};



enum class Showing { blocking, attack, combo, position };





inline Vec3 grip(float side = 1) {
    constexpr float corner = (1.5f / 16 - 0.5f) * 0.68f;
    Affine turn;
    turn.rotate(euler(0, -90 * side, 25 * side));
    return turn.apply({corner, corner, 0}) + Vec3{side * (hand::anchor_x + 1.13f / 16), hand::anchor_y + 3.2f / 16,
                                                  hand::anchor_z + 1.13f / 16};
}






inline Affine chain(const HandSnapshot::Pose& pose, const HandSnapshot::Animation& animation, Showing showing,
                    float side = 1) {
    const float ax = side * hand::anchor_x, ay = hand::anchor_y, az = hand::anchor_z;
    const float item_x = side * 1.13f / 16, item_y = 3.2f / 16, item_z = 1.13f / 16;
    const float block = showing == Showing::blocking || showing == Showing::combo ? 1.0f : 0.0f;
    Affine m;
    m.translate(pose[0] + animation[1] * block + ax, pose[1] + animation[2] * block + ay,
                pose[2] + animation[3] * block + az);
    m.rotate(euler(pose[3], pose[4], pose[5])).scale(pose[6]).translate(-ax, -ay, -az);


    Quat turn;
    if (block != 0) turn = euler(animation[4], animation[5], animation[6]);
    if (showing == Showing::attack) turn = turn * euler(animation[11], animation[12], animation[13]);
    if (showing == Showing::combo) turn = turn * euler(animation[17], animation[18], animation[19]);
    const Vec3 pivot = grip(side);
    m.translate(pivot.x, pivot.y, pivot.z).rotate(turn).translate(-pivot.x, -pivot.y, -pivot.z);
    m.translate(ax, ay, az);
    m.translate(item_x, item_y, item_z);
    m.rotate(euler(0, -90 * side, 25 * side)).scale(0.68f);
    m.translate(-0.5f, -0.5f, -0.5f);
    return m;
}



struct Face { std::array<ImVec2, 4> corners; float depth{}; float r{}, g{}, b{}; };



inline void faces(const hand::Sprite& sprite, const Affine& model, std::vector<Face>& out) {
    out.clear();
    if (!sprite.valid()) return;
    const Vec3 light = normalized({-0.35f, 0.8f, 0.5f});
    const float focal = 1.0f / std::tan(hand::fov_degrees * 0.5f * std::numbers::pi_v<float> / 180);
    const auto project = [focal](Vec3 eye) {
        const float depth = std::max(-eye.z, 0.01f);
        return ImVec2(focal * eye.x / depth, -focal * eye.y / depth);
    };
    const float n = static_cast<float>(sprite.side);
    constexpr float back = 7.5f / 16, front = 8.5f / 16;
    const auto face = [&](Vec3 a, Vec3 b, Vec3 c, Vec3 d, Vec3 outward, std::uint32_t argb, float shade) {
        const Vec3 ea = model.apply(a), eb = model.apply(b), ec = model.apply(c), ed = model.apply(d);
        if (ea.z > -0.01f || eb.z > -0.01f || ec.z > -0.01f || ed.z > -0.01f) return;
        const Vec3 mid = (ea + eb + ec + ed) * 0.25f;
        const Vec3 centre = (a + b + c + d) * 0.25f;
        const Vec3 normal = normalized(model.apply(centre + outward) - model.apply(centre));
        if (dot(normal, mid) >= 0) return;
        const float lit = (0.78f + 0.22f * std::max(0.0f, dot(normal, light))) * shade;

        out.push_back({{project(ea), project(eb), project(ec), project(ed)}, mid.z,
                       ((argb >> 16) & 0xFF) / 255.0f * lit, ((argb >> 8) & 0xFF) / 255.0f * lit,
                       (argb & 0xFF) / 255.0f * lit});
    };
    for (int y = 0; y < sprite.side; ++y) {
        for (int x = 0; x < sprite.side; ++x) {
            if (!sprite.opaque(x, y)) continue;
            const std::uint32_t argb = sprite.at(x, y);

            const float x0 = x / n, x1 = (x + 1) / n, y0 = 1 - (y + 1) / n, y1 = 1 - y / n;
            face({x0, y0, front}, {x1, y0, front}, {x1, y1, front}, {x0, y1, front}, {0, 0, 1}, argb, 1);
            face({x0, y0, back}, {x0, y1, back}, {x1, y1, back}, {x1, y0, back}, {0, 0, -1}, argb, 1);
            if (!sprite.opaque(x - 1, y))
                face({x0, y0, back}, {x0, y0, front}, {x0, y1, front}, {x0, y1, back}, {-1, 0, 0}, argb, 0.8f);
            if (!sprite.opaque(x + 1, y))
                face({x1, y0, back}, {x1, y1, back}, {x1, y1, front}, {x1, y0, front}, {1, 0, 0}, argb, 0.8f);
            if (!sprite.opaque(x, y - 1))
                face({x0, y1, back}, {x0, y1, front}, {x1, y1, front}, {x1, y1, back}, {0, 1, 0}, argb, 0.9f);
            if (!sprite.opaque(x, y + 1))
                face({x0, y0, back}, {x1, y0, back}, {x1, y0, front}, {x0, y0, front}, {0, -1, 0}, argb, 0.7f);
        }
    }

    std::sort(out.begin(), out.end(), [](const Face& a, const Face& b) { return a.depth < b.depth; });
}




struct Camera {
    ImVec2 from;
    float scale{};
    ImVec2 to;
    ImVec2 place(ImVec2 point) const {
        return ImVec2(to.x + (point.x - from.x) * scale, to.y + (point.y - from.y) * scale);
    }
};
inline constexpr float reach_fill = 0.85f;
inline Camera camera(const hand::Sprite& sprite, ImVec2 min, ImVec2 max) {
    Camera out;
    out.to = ImVec2((min.x + max.x) * 0.5f, (min.y + max.y) * 0.5f);
    const float focal = 1.0f / std::tan(hand::fov_degrees * 0.5f * std::numbers::pi_v<float> / 180);
    const Vec3 pivot = grip();
    out.from = ImVec2(focal * pivot.x / -pivot.z, -focal * pivot.y / -pivot.z);
    std::vector<Face> rest;
    faces(sprite, chain(HandSnapshot::vanilla, HandSnapshot::Animation{}, Showing::attack), rest);
    float reach = 0;
    for (const auto& face : rest)
        for (const auto& corner : face.corners)
            reach = std::max(reach, std::hypot(corner.x - out.from.x, corner.y - out.from.y));
    out.scale = reach_fill * std::min(max.x - min.x, max.y - min.y) * 0.5f / std::max(reach, 1e-6f);
    return out;
}
inline void place(std::vector<Face>& faces, const Camera& camera) {
    for (auto& face : faces)
        for (auto& corner : face.corners) corner = camera.place(corner);
}




inline Rect screen(Rect box, float margin) {
    const float width = std::min(box.width() - 2 * margin, (box.height() - 2 * margin) * 16 / 9);
    const ImVec2 centre((box.min.x + box.max.x) * 0.5f, (box.min.y + box.max.y) * 0.5f);
    return {ImVec2(centre.x - width * 0.5f, centre.y - width * 9 / 32), ImVec2(centre.x + width * 0.5f, centre.y + width * 9 / 32)};
}


inline Camera screen_camera(Rect view) {
    Camera out;
    out.to = ImVec2((view.min.x + view.max.x) * 0.5f, (view.min.y + view.max.y) * 0.5f);
    out.scale = view.height() * 0.5f;
    return out;
}
}


inline void draw_hand_preview(const Painter& p, Rect box, const hand::Sprite& sprite, const HandSnapshot::Pose& pose,
                              const HandSnapshot::Animation& animation, hand_preview::Showing showing,
                              float side = 1) {
    using namespace hand_preview;
    ImDrawList* draw = p.draw;
    draw->AddRectFilled(box.min, box.max, p.white(0.04f), layout::tab_radius);
    if (!sprite.valid()) {
        p.label(ImVec2(box.min.x + 8, box.min.y + box.height() * 0.5f - 7), box.max.x - 8,
                "Preview appears in game", 0.45f, 12);
        return;
    }
    static thread_local std::vector<Face> visible;
    Rect clip = box;
    if (showing == Showing::position) {

        clip = screen(box, 10);
        draw->AddRectFilled(clip.min, clip.max, p.white(0.035f), 4);
        faces(sprite, chain(pose, HandSnapshot::Animation{}, showing, side), visible);
        place(visible, screen_camera(clip));
    } else {


        faces(sprite, chain(HandSnapshot::vanilla, animation, showing), visible);
        place(visible, camera(sprite, box.min, box.max));
    }
    draw->PushClipRect(clip.min, clip.max, true);



    const ImDrawListFlags smooth = draw->Flags;
    draw->Flags &= ~(ImDrawListFlags_AntiAliasedFill | ImDrawListFlags_AntiAliasedLines);
    for (const auto& face : visible)
        draw->AddConvexPolyFilled(face.corners.data(), 4, p.color(face.r, face.g, face.b, 1));
    draw->Flags = smooth;
    draw->PopClipRect();
}
}
