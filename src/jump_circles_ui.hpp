#pragma once
#include "imgui.h"
#include "arrows_ui.hpp"
#include "modules/jump_circles.hpp"
#include "onyx/api.h"
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace onyx {


struct JumpCircle {
    double x{}, y{}, z{};
    float age{};
};










class JumpTracker {
    std::unordered_map<int32_t, JumpCircle> ground_;
    std::vector<JumpCircle> circles_;
    int32_t level_{};
    bool has_level_{};
public:


    static constexpr double min_climb = 0.01;

    static constexpr size_t circle_limit = 48;
    void forget();
    void update(const OnyxJumpCircles& world, float delta, float lifetime);
    const std::vector<JumpCircle>& circles() const { return circles_; }
};



float jump_circle_radius(float radius, float age);





struct JumpLens {
    float centre[3]{};
    float radius{};
    float fade{};
    float size{};
};
struct JumpLensFrame {
    static constexpr int limit = 6;
    float forward[3]{}, right[3]{}, up[3]{};
    float tan_half[2]{};
    int count{};
    JumpLens lenses[limit]{};
};



bool jump_lenses(const OnyxJumpCircles& world, const JumpCirclesSnapshot& config, const JumpTracker& tracker,
                 JumpLensFrame& out);





int draw_jump_circles(ImDrawList* draw, const OnyxJumpCircles* world, const JumpCirclesSnapshot& config,
                      const JumpTracker& tracker, ImVec2 display, ImFont* font, AdditiveHook additive);
}
