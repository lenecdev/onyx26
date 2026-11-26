#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>

namespace onyx::weather {









inline constexpr int field_size = 96;
inline constexpr int field_half = field_size / 2;


inline constexpr int field_slack = 12;
inline constexpr int field_rows_per_frame = 6;


inline constexpr float field_unknown = -100000.0f;

struct FieldRequest { int x0{}, z0{}, row{}, rows{}; };

class Heightfield {
    std::array<float, field_size * field_size> heights_{};
    int origin_x_{}, origin_z_{};
    int next_row_{};
    bool placed_{};
    std::uint64_t world_{};
public:
    Heightfield() { heights_.fill(field_unknown); }
    int origin_x() const { return origin_x_; }
    int origin_z() const { return origin_z_; }
    bool placed() const { return placed_; }
    const float* data() const { return heights_.data(); }

    void forget() {
        heights_.fill(field_unknown);
        placed_ = false;
        next_row_ = 0;
        world_ = 0;
    }



    FieldRequest advance(double x, double z, std::uint64_t world) {
        const int bx = static_cast<int>(std::floor(x)), bz = static_cast<int>(std::floor(z));
        if (!placed_ || world != world_) {
            forget();
            world_ = world;
            placed_ = true;
            origin_x_ = bx - field_half;
            origin_z_ = bz - field_half;
        } else if (std::abs(bx - (origin_x_ + field_half)) > field_slack ||
                   std::abs(bz - (origin_z_ + field_half)) > field_slack) {
            shift(bx - field_half - origin_x_, bz - field_half - origin_z_);
        }
        FieldRequest request{origin_x_, origin_z_, next_row_,
                             std::min(field_rows_per_frame, field_size - next_row_)};
        next_row_ = (next_row_ + request.rows) % field_size;
        return request;
    }



    void store(const FieldRequest& request, const int* values) {
        if (request.x0 != origin_x_ || request.z0 != origin_z_) return;
        for (int r = 0; r < request.rows; ++r)
            for (int x = 0; x < field_size; ++x)
                heights_[(request.row + r) * field_size + x] =
                    std::floor(static_cast<float>(values[r * field_size + x]) / 2.0f)
                    + ((values[r * field_size + x] & 1) ? .25f : 0.0f);
    }


    float at(int x, int z) const {
        const int cx = x - origin_x_, cz = z - origin_z_;
        if (!placed_ || cx < 0 || cz < 0 || cx >= field_size || cz >= field_size) return field_unknown;
        return std::floor(heights_[cz * field_size + cx]);
    }

    bool exposed(double x, double y, double z) const {
        return y >= at(static_cast<int>(std::floor(x)), static_cast<int>(std::floor(z))) - 0.001;
    }

private:
    void shift(int dx, int dz) {
        std::array<float, field_size * field_size> moved;
        moved.fill(field_unknown);
        for (int z = 0; z < field_size; ++z)
            for (int x = 0; x < field_size; ++x) {
                const int sx = x + dx, sz = z + dz;
                if (sx >= 0 && sz >= 0 && sx < field_size && sz < field_size)
                    moved[z * field_size + x] = heights_[sz * field_size + sx];
            }
        heights_ = moved;
        origin_x_ += dx;
        origin_z_ += dz;


        next_row_ = dz > 0 ? std::max(0, field_size - dz) : 0;
        if (next_row_ >= field_size) next_row_ = 0;
    }
};
}
