#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>



namespace onyx::boxes {
struct Vec2 { float x{}, y{}; };
struct Vec3 { float x{}, y{}, z{}; };



struct Matrix {
    float m[16]{};
    float column(int c, int r) const { return m[c * 4 + r]; }
};



struct Clip {
    float x{}, y{}, w{};
    bool finite() const { return std::isfinite(x) && std::isfinite(y) && std::isfinite(w); }
};
inline Clip transform(const Matrix& matrix, Vec3 point) {
    const auto& m = matrix.m;
    return {m[0] * point.x + m[4] * point.y + m[8] * point.z + m[12],
            m[1] * point.x + m[5] * point.y + m[9] * point.z + m[13],
            m[3] * point.x + m[7] * point.y + m[11] * point.z + m[15]};
}



inline constexpr float near_w = 0.05f;



inline Vec2 to_screen(const Clip& clip, Vec2 display) {
    const float inverse = 1.0f / clip.w;
    return {(clip.x * inverse * 0.5f + 0.5f) * display.x,
            (0.5f - clip.y * inverse * 0.5f) * display.y};
}
inline Clip mix(const Clip& a, const Clip& b, float t) {
    return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.w + (b.w - a.w) * t};
}


inline bool clip_segment(Clip a, Clip b, Clip& out_a, Clip& out_b) {
    if (!a.finite() || !b.finite()) return false;
    const bool front_a = a.w >= near_w, front_b = b.w >= near_w;
    if (!front_a && !front_b) return false;
    if (!front_a) a = mix(a, b, (near_w - a.w) / (b.w - a.w));
    else if (!front_b) b = mix(a, b, (near_w - a.w) / (b.w - a.w));
    if (!(a.w >= near_w * 0.5f) || !(b.w >= near_w * 0.5f)) return false;
    out_a = a; out_b = b;
    return true;
}



inline void corners(Vec3 feet, float width, float height, Vec3 out[8]) {
    const float half = width * 0.5f;
    for (int i = 0; i < 8; ++i)
        out[i] = {feet.x + ((i & 1) ? half : -half),
                  feet.y + ((i & 2) ? height : 0.0f),
                  feet.z + ((i & 4) ? half : -half)};
}



inline void corners(Vec3 low, Vec3 size, Vec3 out[8]) {
    for (int i = 0; i < 8; ++i)
        out[i] = {low.x + ((i & 1) ? size.x : 0.0f),
                  low.y + ((i & 2) ? size.y : 0.0f),
                  low.z + ((i & 4) ? size.z : 0.0f)};
}
inline constexpr int edge_count = 12;
inline constexpr int edge_indices[edge_count][2] = {
    {0, 1}, {2, 3}, {4, 5}, {6, 7},
    {0, 2}, {1, 3}, {4, 6}, {5, 7},
    {0, 4}, {1, 5}, {2, 6}, {3, 7}};





inline constexpr int face_count = 6;
inline constexpr int face_indices[face_count][4] = {
    {1, 3, 7, 5}, {0, 4, 6, 2},
    {2, 6, 7, 3}, {0, 1, 5, 4},
    {4, 5, 7, 6}, {0, 2, 3, 1}};

struct Edge { Vec2 a, b; };
struct Face { Vec2 points[4]; };


inline float signed_area(const Vec2 points[4]) {
    float sum = 0;
    for (int i = 0; i < 4; ++i) {
        const Vec2& a = points[i];
        const Vec2& b = points[(i + 1) % 4];
        sum += a.x * b.y - b.x * a.y;
    }
    return sum * 0.5f;
}
struct Shape {
    Edge edges[edge_count]{};
    int edge_total{};
    Face faces[face_count]{};
    int face_total{};
    Vec2 min{}, max{};
    bool visible{};
    float width() const { return max.x - min.x; }
    float height() const { return max.y - min.y; }

    bool on_screen(Vec2 display) const {
        return visible && max.x > 0 && max.y > 0 && min.x < display.x && min.y < display.y;
    }
};


inline Shape shape_of(const Matrix& matrix, const Vec3 (&points)[8], Vec2 display);
inline Shape shape_of(const Matrix& matrix, Vec3 feet, float width, float height, Vec2 display) {
    if (!(display.x > 0) || !(display.y > 0) || !std::isfinite(width) || !std::isfinite(height) ||
        !std::isfinite(feet.x) || !std::isfinite(feet.y) || !std::isfinite(feet.z)) return {};
    Vec3 points[8];
    corners(feet, std::max(width, 0.0f), std::max(height, 0.0f), points);
    return shape_of(matrix, points, display);
}

inline Shape shape_of_box(const Matrix& matrix, Vec3 low, Vec3 size, Vec2 display) {
    if (!(display.x > 0) || !(display.y > 0) || !std::isfinite(low.x) || !std::isfinite(low.y) ||
        !std::isfinite(low.z) || !std::isfinite(size.x) || !std::isfinite(size.y) ||
        !std::isfinite(size.z)) return {};
    Vec3 points[8];
    corners(low, {std::max(size.x, 0.0f), std::max(size.y, 0.0f), std::max(size.z, 0.0f)}, points);
    return shape_of(matrix, points, display);
}
inline Shape shape_of(const Matrix& matrix, const Vec3 (&points)[8], Vec2 display) {
    Shape out;
    Clip clipped[8];
    for (int i = 0; i < 8; ++i) clipped[i] = transform(matrix, points[i]);
    for (const auto& edge : edge_indices) {
        Clip a, b;
        if (!clip_segment(clipped[edge[0]], clipped[edge[1]], a, b)) continue;
        const Edge line{to_screen(a, display), to_screen(b, display)};
        if (!std::isfinite(line.a.x) || !std::isfinite(line.a.y) ||
            !std::isfinite(line.b.x) || !std::isfinite(line.b.y)) continue;
        for (Vec2 point : {line.a, line.b}) {
            if (!out.visible) { out.min = out.max = point; out.visible = true; continue; }
            out.min.x = std::min(out.min.x, point.x); out.min.y = std::min(out.min.y, point.y);
            out.max.x = std::max(out.max.x, point.x); out.max.y = std::max(out.max.y, point.y);
        }
        out.edges[out.edge_total++] = line;
    }



    for (const auto& face : face_indices) {
        Face quad;
        bool usable = true;
        for (int i = 0; i < 4 && usable; ++i) {
            const Clip& corner = clipped[face[i]];
            usable = corner.finite() && corner.w >= near_w;
            if (usable) quad.points[i] = to_screen(corner, display);
            usable = usable && std::isfinite(quad.points[i].x) && std::isfinite(quad.points[i].y);
        }
        if (!usable || signed_area(quad.points) >= 0) continue;
        out.faces[out.face_total++] = quad;
    }
    return out;
}
}
