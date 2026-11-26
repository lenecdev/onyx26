#include "gameplay/safewalk/predict.hpp"
#include "modules/safewalk.hpp"
#include <cassert>
#include <cmath>
#include <iostream>

using namespace onyx::gameplay::safewalk;
using onyx::gameplay::scaffold::wrap;


void floor(Terrain& t, int x0, int x1, int z0, int z1, double top) {
    for (int x = x0; x < x1; ++x)
        for (int z = z0; z < z1; ++z) t.add({{double(x), top - 1, double(z)}, {x + 1.0, top, z + 1.0}});
}
Input forward(bool jump = false) {
    Input keys;
    keys.forward = true;
    keys.jump = jump;
    keys.sprint = true;
    return keys;
}

State runner(const Terrain& t, double x, double z, double yaw, bool jump) {
    State s;
    s.body = {{x, 64, z}, {0, -.0784, 0}, true};
    s.cameraYaw = yaw;
    s.reference = 64;
    s.keys = forward(jump);
    s.sprint = true;

    Terrain flat;
    floor(flat, -200, 200, -200, 200, 64);
    Body b{{0, 64, 0}, {0, -.0784, 0}, true};
    for (int i = 0; i < 40; ++i) b = step(flat, s.physics, b, {yaw, forward(), false, true});
    s.body.motion = b.motion;
    (void)t;
    return s;
}

void physics() {
    Terrain t;
    floor(t, -50, 50, -50, 50, 64);
    Physics p;

    Body b{{.5, 64, .5}, {0, -.0784, 0}, true};
    double peak = 64;
    int ticks = 0;
    b = step(t, p, b, {0, Input{}, true, false});
    for (ticks = 1; !b.grounded && ticks < 40; ++ticks) {
        peak = std::max(peak, b.position.y);
        b = step(t, p, b, {0, Input{}, false, false});
    }
    assert(std::abs(peak - 65.2522) < .002);
    assert(ticks == 12 && b.position.y == 64);


    b = {{.5, 64, .5}, {0, -.0784, 0}, true};
    double z = b.position.z;
    for (int i = 0; i < 60; ++i) { z = b.position.z; b = step(t, p, b, {0, forward(), false, true}); }
    assert(std::abs((b.position.z - z) - .2806) < .002);
    assert(b.grounded);


    b = {{.5, 64, .5}, {0, -.0784, 0}, true};
    for (int i = 0; i < 10; ++i) b = step(t, p, b, {90, forward(), false, true});
    assert(b.position.x < -1 && std::abs(b.position.z - .5) < 1e-6);


    b = {{.5, 64, -40}, {0, -.0784, 0}, true};
    for (int i = 0; i < 40; ++i) b = step(t, p, b, {0, forward(), false, true});
    const double start = b.position.z;
    b = step(t, p, b, {0, forward(), true, true});
    while (!b.grounded) b = step(t, p, b, {0, forward(), false, true});
    assert(b.position.z - start > 3.4 && b.position.z - start < 4.8);


    Terrain slab;
    floor(slab, -10, 10, -10, 10, 64);
    for (int x = -10; x < 10; ++x) slab.add({{double(x), 64, 3}, {x + 1.0, 64.5, 10}});
    b = {{.5, 64, .5}, {0, -.0784, 0}, true};
    for (int i = 0; i < 30; ++i) b = step(slab, p, b, {0, forward(), false, true});
    assert(b.position.z > 3.5 && std::abs(b.position.y - 64.5) < 1e-9 && b.grounded);
    Terrain wall;
    floor(wall, -10, 10, -10, 10, 64);
    floor(wall, -10, 10, 3, 4, 66);
    b = {{.5, 64, .5}, {0, -.0784, 0}, true};
    for (int i = 0; i < 30; ++i) b = step(wall, p, b, {0, forward(), false, true});
    assert(std::abs(b.position.z - (3 - .3)) < 1e-6 && b.position.y == 64);
}

bool safe(const Terrain& t, const State& s, double yaw, bool jump, const Config& c = {}) {
    return !simulate(t, s, Controls{yaw, s.keys, false, s.sprint}, c, jump).danger;
}

void decisions() {
    const Config config;

    {
        Terrain t;
        floor(t, -60, 60, -60, 60, 64);
        Memory m;
        auto s = runner(t, .5, .5, 0, true);
        assert(!plan(t, s, config, m).active());
        s.keys.jump = false;
        assert(!plan(t, s, config, m).active());
    }


    {
        Terrain t;
        floor(t, -30, 30, -30, 3, 64);
        floor(t, -30, 30, 3, 6, 61);
        floor(t, -30, 30, 6, 30, 64);
        Memory m;
        auto s = runner(t, .5, .5, 0, true);
        assert(!safe(t, s, 0, true));
        const auto d = plan(t, s, config, m);
        assert(d.yaw && !d.cancelJump && !d.brake);
        assert(std::abs(wrap(*d.yaw)) >= 30);
        assert(safe(t, s, *d.yaw, true));
        assert(m.yaw == d.yaw);

        Memory far;
        auto w = runner(t, .5, -10, 0, false);
        assert(!plan(t, w, config, far).active());

        Memory near;
        auto e = runner(t, .5, 2.2, 0, false);
        const auto turn = plan(t, e, config, near);
        assert(turn.yaw && !turn.cancelJump && safe(t, e, *turn.yaw, false));
    }


    {
        for (const double drop : {.5, 1.0, 2.0, 2.5}) {
            Terrain t;
            floor(t, -30, 30, -30, 3, 64);
            floor(t, -30, 30, 3, 30, 64 - drop);
            Memory m;
            assert(!plan(t, runner(t, .5, .5, 0, true), config, m).active());
            assert(!plan(t, runner(t, .5, 2.2, 0, false), config, m).active());
        }
        Terrain step3;
        floor(step3, -30, 30, -30, 3, 64);
        floor(step3, -30, 30, 3, 30, 61);
        Memory m;
        assert(plan(step3, runner(step3, .5, .5, 0, true), config, m).active());
        Config lenient;
        lenient.fallDistance = 4;
        Memory n;
        assert(!plan(step3, runner(step3, .5, .5, 0, true), lenient, n).active());
    }

    for (const double surface : {62.0, 58.0}) {
        Terrain t;
        floor(t, -30, 30, -30, 3, 64);
        floor(t, -30, 30, 3, 30, 50);
        for (int x = -30; x < 30; ++x)
            for (int z = 3; z < 30; ++z)
                for (int y = 50; y < static_cast<int>(surface); ++y) t.addCushion({{double(x), double(y), double(z)}, {x + 1.0, y + 1.0, z + 1.0}});
        Memory m;
        assert(!plan(t, runner(t, .5, .5, 0, true), config, m).active());
        assert(!plan(t, runner(t, .5, 2.2, 0, false), config, m).active());
        assert(safe(t, runner(t, .5, .5, 0, true), 0, true));
    }

    {
        Terrain t;
        floor(t, -30, 30, -30, 3, 64);
        floor(t, -30, 30, 3, 30, 40);
        t.floor(64 - 7);
        assert(!safe(t, runner(t, .5, 2.2, 0, false), 0, false));
    }

    {
        Terrain t;
        floor(t, -30, 30, -30, 3, 64);
        floor(t, -30, 30, 3, 6, 63);
        for (int x = -30; x < 30; ++x)
            for (int z = 3; z < 6; ++z) t.addHazard({{double(x), 63, double(z)}, {x + 1.0, 63.9, z + 1.0}});
        floor(t, -30, 30, 6, 30, 64);
        auto s = runner(t, .5, .5, 0, true);
        assert(!safe(t, s, 0, true));
        Memory m;
        const auto d = plan(t, s, config, m);
        assert(d.active());
        if (d.yaw) assert(safe(t, s, *d.yaw, true));
        Memory near;
        auto e = runner(t, .5, 2.2, 0, false);
        assert(!safe(t, e, 0, false));
        const auto turn = plan(t, e, config, near);
        assert(turn.yaw && safe(t, e, *turn.yaw, false));

        State in = runner(t, .5, 4.5, 0, false);
        in.body.position.y = 63;
        assert(safe(t, in, 0, false));
    }

    {
        Terrain t;
        floor(t, 0, 1, -40, 3, 64);
        Memory m;
        auto s = runner(t, .5, .5, 0, true);
        const auto d = plan(t, s, config, m);
        assert(d.cancelJump && !d.yaw && !d.brake);
    }

    {
        Terrain t;
        floor(t, -20, 20, -20, 0, 64);
        Memory m;
        State s = runner(t, .5, -.5, 0, false);
        s.body = {{.5, 64.6, 1.5}, {0, .2, .35}, false};
        const auto d = plan(t, s, config, m);
        assert(d.brake && d.yaw && std::abs(std::abs(wrap(*d.yaw)) - 180) < 1);
    }

    {
        Terrain t;
        floor(t, 0, 1, 0, 1, 64);
        Memory m;
        State s = runner(t, .5, .5, 0, false);
        s.keys = {};
        s.body.motion = {0, -.0784, 0};
        assert(!plan(t, s, config, m).active());
    }

    {
        Terrain t;
        floor(t, -30, 30, -30, 3, 64);
        floor(t, -30, 30, 3, 30, 60);
        Memory m;
        auto s = runner(t, .5, 2.2, 0, false);
        const auto first = plan(t, s, config, m);
        assert(first.yaw);
        auto later = runner(t, .5, 1.0, 0, false);
        const auto held = plan(t, later, config, m);
        assert(held.yaw && *held.yaw == *first.yaw);
    }
}

void settings() {
    onyx::SafeWalkModule module;
    assert(module.id == "safewalk" && module.category == onyx::Category::Movement);
    auto s = module.snapshot();
    assert(!s.enabled && s.predict && s.fallDistance == 3 && s.horizon == 20);
    assert(module.setting_visible("fall_distance") && module.setting_visible("horizon"));

    auto& depth = module.setting<onyx::NumberSetting>("fall_distance");
    assert(depth.low() == 3 && depth.high() == 10);
    depth.set(1);
    assert(module.snapshot().fallDistance == 3);
    module.setting<onyx::SelectSetting>("mode").set(0);
    assert(!module.snapshot().predict);

    assert(module.setting_visible("mode") && module.setting_visible("fall_distance") && !module.setting_visible("horizon"));
    const auto epoch = module.snapshot().epoch;
    module.set_enabled(true);
    assert(module.snapshot().enabled && module.snapshot().epoch != epoch);
}

int main() {
    physics();
    decisions();
    settings();
    std::cout << "SafeWalk tests passed\n";
}
