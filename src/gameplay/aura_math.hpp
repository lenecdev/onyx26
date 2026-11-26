#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <string_view>

namespace onyx::gameplay {
struct Config {
    static constexpr std::array<std::string_view, 27> keys{
        "combat_mode", "block_mode", "distance", "targets", "through_walls", "criticals",
        "stop_sprinting", "hit_check", "hit_angle", "switch_delay", "cps_min", "cps_max",
        "rotation", "yaw_speed", "pitch_speed", "smoothing", "acceleration", "start_speed",
        "speed_variance", "yaw_speed_max", "pitch_speed_max", "yaw_jitter", "pitch_jitter",
        "aim_spread", "aim_reroll", "sensitivity_fix", "move_fix"
    };
    std::array<double, 31> values{};
    explicit Config(std::span<const double> snapshot) {
        if (snapshot.size() != values.size() || snapshot[2] != 1 || snapshot[3] != 27)
            throw std::invalid_argument("KillAura settings ABI mismatch");
        for (double value : snapshot) if (!std::isfinite(value)) throw std::invalid_argument("Non-finite setting");
        std::copy(snapshot.begin(), snapshot.end(), values.begin());
    }
    bool enabled() const { return values[0] != 0; }
    std::uint32_t epoch() const { return static_cast<std::uint32_t>(values[1]); }
    int combat() const { return static_cast<int>(values[4]); }
    int block() const { return static_cast<int>(values[5]); }
    double range() const { return values[6]; }
    bool target(int bit) const { return (static_cast<unsigned>(values[7]) & (1u << bit)) != 0; }
    bool walls() const { return values[8] != 0; }
    int criticals() const { return static_cast<int>(values[9]); }
    bool stopSprint() const { return values[10] != 0; }
    int hitCheck() const { return static_cast<int>(values[11]); }
    float hitAngle() const { return static_cast<float>(values[12]); }
    int switchDelay() const { return static_cast<int>(values[13]); }
    float cpsMin() const { return static_cast<float>(values[14]); }
    float cpsMax() const { return static_cast<float>(values[15]); }
    int rotation() const { return static_cast<int>(values[16]); }
    float yawSpeed() const { return static_cast<float>(values[17]); }
    float pitchSpeed() const { return static_cast<float>(values[18]); }
    float smoothing() const { return static_cast<float>(values[19]); }
    float acceleration() const { return static_cast<float>(values[20]); }
    float startSpeed() const { return static_cast<float>(values[21]); }
    bool variance() const { return values[22] != 0; }
    float yawMax() const { return static_cast<float>(values[23]); }
    float pitchMax() const { return static_cast<float>(values[24]); }
    float yawJitter() const { return static_cast<float>(values[25]); }
    float pitchJitter() const { return static_cast<float>(values[26]); }
    double spread() const { return values[27] / 100; }
    int reroll() const { return static_cast<int>(values[28]); }
    bool sensitivityFix() const { return values[29] != 0; }
    int moveFix() const { return static_cast<int>(values[30]); }
};
namespace math {
inline bool swingFirst(int combat, bool legacy) { return combat == 1 && legacy; }
inline bool manualBlock(int combat, int block, bool sword) { return combat == 1 && block == 1 && sword; }
inline bool manualDelay(bool blocking, std::int64_t until, std::int64_t now) { return blocking || now < until; }
inline bool targetPlayer(bool teammate, bool teammates, bool selected) { return teammate ? teammates : selected; }
inline std::int64_t delay(float min, float max, float random) {
    return static_cast<std::int64_t>(1'000'000'000.0 / (std::min(min, max) + random * (std::max(min, max) - std::min(min, max))));
}
inline std::int64_t schedule(std::int64_t previous, std::int64_t now, std::int64_t delay) {
    return previous == 0 || now - previous > 100'000'000 ? now + delay : previous + delay;
}

inline double round(double value) { return std::floor(value + 0.5); }
inline float snap(float from, float to, float gcd) {
    return gcd <= 0 ? to : static_cast<float>(from + round(static_cast<double>(to - from) / gcd) * static_cast<double>(gcd));
}
inline float snapClamped(float from, float to, float gcd, float min, float max) {
    float snapped = snap(from, to, gcd);
    if (snapped >= min && snapped <= max) return snapped;
    if (gcd <= 0) return std::clamp(snapped, min, max);
    float limit = snapped > max ? max : min;
    return static_cast<float>(from + static_cast<std::int64_t>((limit - from) / gcd) * static_cast<double>(gcd));
}
inline float step(int mode, float delta, float speed, float smoothing, float floor,
                  float acceleration, float startSpeed, float velocity) {
    if (mode == 0) return delta;
    if (mode == 1) return std::clamp(delta, -speed, speed);
    if (mode == 2) return std::copysign(std::min(std::abs(delta), std::max(
        std::abs(std::clamp(delta * (1 - smoothing / 100), -speed, speed)), floor)), delta);
    float v = std::clamp(velocity + acceleration, speed * startSpeed / 100, speed);
    float brake = std::sqrt(2 * acceleration * std::abs(delta));
    return std::copysign(std::min({v, brake, std::abs(delta)}), delta);
}
inline float wrap(float angle) {
    float result = std::fmod(angle, 360.0f);
    if (result >= 180) result -= 360;
    if (result < -180) result += 360;
    return result;
}
}
}
