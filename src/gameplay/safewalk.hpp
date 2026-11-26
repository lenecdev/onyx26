#pragma once
#include "safewalk/predict.hpp"
#include "game_api.hpp"
#include "modules/safewalk.hpp"
#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>

namespace onyx::gameplay {









struct SafeWalk {
    SafeWalkSnapshot config;
    safewalk::Memory memory;
    safewalk::Decision decision;
    bool owner{};
    bool edge{};
    double heading{};
    float pitch{};
    double reference{};
    bool referenced{};
    safewalk::Terrain terrain;

    void configure(SafeWalkSnapshot next) {
        if (next.epoch != config.epoch) clear();
        config = next;
    }
    void clear() { memory = {}; decision = {}; owner = false; edge = false; referenced = false; }
    void reset() { config = {}; clear(); terrain.clear(); }
    bool clamps() const { return config.enabled; }
    std::optional<scaffold::Aim> rotation() const {
        if (owner && decision.yaw) return scaffold::Aim{*decision.yaw, pitch};
        return std::nullopt;
    }

    static std::vector<double> doubles(Api& g, jobject array) {
        if (!array) return {};
        const auto values = static_cast<jdoubleArray>(array);
        const jsize size = g.env->GetArrayLength(values);
        check(g.env);
        std::vector<double> out(static_cast<size_t>(std::max<jsize>(size, 0)));
        if (size > 0) g.env->GetDoubleArrayRegion(values, 0, size, out.data());
        check(g.env);
        return out;
    }



    static bool load(Api& g, jobject player, safewalk::Terrain& terrain, double radius, double down, double up) {
        const auto region = g.call("swBoxes", player, radius, down, up);
        if (!region) return false;
        const auto cells = g.call("swCells", player, radius, down, up);
        if (!cells) return false;
        const auto boxes = doubles(g, region), marks = doubles(g, cells);
        terrain.clear();
        for (size_t i = 0; i + 5 < boxes.size(); i += 6)
            terrain.add({{boxes[i], boxes[i + 1], boxes[i + 2]}, {boxes[i + 3], boxes[i + 4], boxes[i + 5]}});
        for (size_t i = 0; i + 6 < marks.size(); i += 7) {
            const safewalk::Box box{{marks[i], marks[i + 1], marks[i + 2]}, {marks[i + 3], marks[i + 4], marks[i + 5]}};
            if (marks[i + 6] == 2) terrain.addHazard(box); else terrain.addCushion(box);
        }
        return true;
    }

    static void body(const std::vector<double>& v, safewalk::Body& b, safewalk::Physics& p) {
        b.position = {v[0], v[1], v[2]};
        b.motion = {v[3], v[4], v[5]};
        b.grounded = v[6] != 0;
        p = {v[7], v[8], v[9], v[10], v[11], v[12], v[14], v[15], v[16]};
    }
    static scaffold::Input keys(Api& g, jobject v) {
        return {g.call<bool>("inputForward", v), g.call<bool>("inputBackward", v), g.call<bool>("inputLeft", v),
            g.call<bool>("inputRight", v), g.call<bool>("inputJump", v), g.call<bool>("inputShift", v),
            g.call<bool>("inputSprint", v)};
    }



    void tick(Api& g, jobject player, bool blocked, bool owns) {
        decision = {};
        owner = false;
        if (!config.enabled || !config.predict || blocked || !player) { memory = {}; return; }
        const auto v = doubles(g, g.call("swState", player));
        if (v.size() < 21) return;
        if (v[18] != 0) { memory = {}; referenced = false; return; }
        safewalk::State s;
        body(v, s.body, s.physics);
        s.jumpDelay = static_cast<int>(v[13]);
        s.cameraYaw = v[19];
        pitch = static_cast<float>(v[20]);
        if (s.body.grounded || !referenced) { reference = s.body.position.y; referenced = true; }
        s.reference = reference;
        s.keys = keys(g, g.call("scRawInput"));
        s.sprint = v[17] != 0 || (s.keys.sprint && s.keys.forward);

        const double speed = std::hypot(v[3], v[5]);
        const double radius = std::clamp(1.5 + config.horizon * std::max(.35, speed + .1), 2.0, 14.0);

        const double down = config.fallDistance + 4;
        if (!load(g, player, terrain, radius, down, 3.0)) return;
        terrain.floor(s.body.position.y - down);
        if (terrain.empty() && s.body.grounded) return;
        decision = safewalk::plan(terrain, s, {config.fallDistance, config.horizon, safewalk::Config{}.lead}, memory);
        if (decision.yaw) heading = decision.brake ? *decision.yaw : s.keys.movementYaw(*decision.yaw);
        owner = owns && decision.yaw.has_value();
    }



    jobject input(Api& g, jobject value, double basis) const {
        if (!decision.active() || !value) return value;
        auto k = keys(g, value);
        if (decision.cancelJump) k.jump = false;
        if (decision.yaw) {
            if (decision.brake) { k.forward = true; k.backward = k.left = k.right = false; }
            if (!owner) k = scaffold::nearestInput(heading, basis, k);
        }
        return g.call("input", k.forward, k.backward, k.left, k.right, k.jump, k.sneak, k.sprint);
    }
};
}
