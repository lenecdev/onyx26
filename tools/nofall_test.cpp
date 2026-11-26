#include "gameplay/nofall.hpp"
#include "modules/config.hpp"
#include <array>
#include <cassert>
#include <cmath>
#include <functional>
#include <iostream>
#include <string_view>
#include <tuple>
#include <type_traits>

using namespace onyx::gameplay;
using namespace onyx::gameplay::safewalk;


struct Obj {
    std::array<double, 3> velocity{};
    bool forward{}, backward{}, left{}, right{}, jump{}, shift{}, sprint{};
    int kind{};
};
struct Game {
    Obj player, velocity, input;
    int writes{};
    template<class R = Obj*, class... Args> R call(const char* raw, Args... args) {
        const std::string_view name = raw;
        auto values = std::tuple(args...);
        if constexpr (std::is_same_v<R, void>) {
            assert(name == "stasisVelocity");
            std::get<0>(values)->velocity = {std::get<1>(values), std::get<2>(values), std::get<3>(values)};
            ++writes;
        } else if constexpr (std::is_same_v<R, double>) {
            const auto& v = std::get<0>(values)->velocity;
            if (name == "vx") return v[0];
            if (name == "vy") return v[1];
            assert(name == "vz");
            return v[2];
        } else if constexpr (std::is_same_v<R, bool>) {
            const Obj* o = std::get<0>(values);
            if (name == "positionPacket") return o->kind == 3;
            if (name == "inputJump") return o->jump;
            if (name == "inputShift") return o->shift;
            assert(name == "inputSprint");
            return o->sprint;
        } else {
            if constexpr (sizeof...(args) == 7) {
                assert(name == "input");
                input = {{}, std::get<0>(values), std::get<1>(values), std::get<2>(values), std::get<3>(values),
                         std::get<4>(values), std::get<5>(values), std::get<6>(values)};
                return &input;
            } else {
                assert(name == "motion");
                velocity.velocity = std::get<0>(values)->velocity;
                return &velocity;
            }
        }
    }
};


void floor(Terrain& t, int x0, int x1, int z0, int z1, double top) {
    for (int x = x0; x < x1; ++x)
        for (int z = z0; z < z1; ++z) t.add({{double(x), top - 1, double(z)}, {x + 1.0, top, z + 1.0}});
}


void water(Terrain& t, int x0, int x1, int z0, int z1, double bottom, double top) {
    for (int x = x0; x < x1; ++x)
        for (int z = z0; z < z1; ++z) t.addCushion({{double(x), bottom, double(z)}, {x + 1.0, top, z + 1.0}});
}

onyx::NoFallSnapshot on(double minDamage = 2, double height = 1, int hold = 60, std::uint32_t epoch = 1) {
    return {true, epoch, 0, minDamage, height, hold};
}



struct World {
    Terrain terrain;
    Physics physics;
    Body body;
    std::function<Surface(Vec)> surface = [](Vec) { return Surface{}; };
    double fallDistance{}, landedFall = -1, health = 20, impulseY = std::nan("");
    double frozenHeight = -1;
    bool immune{}, stasis{}, landed{};
    int frozenTicks{};
    NoFall nofall;
    Game g;

    World(double from, double ground, onyx::NoFallSnapshot config = on()) {
        floor(terrain, -20, 20, -20, 20, ground);
        body = {{.5, from, .5}, {0, -.0784, 0}, false};
        nofall.configure(g, config, &g.player);
    }
    void tick() {
        g.player.velocity = {body.motion.x, body.motion.y, body.motion.z};
        const auto read = [&]() -> std::optional<FallSample> {
            FallSample s;
            s.body = body;
            s.body.motion = {g.player.velocity[0], g.player.velocity[1], g.player.velocity[2]};
            s.physics = physics;
            s.controls = {0, Input{}, false, false};
            s.fallDistance = fallDistance;
            s.health = health;
            s.immune = immune;
            s.impulseY = impulseY;
            return s;
        };
        const auto fetch = [&](Terrain& t, double, double) { t = terrain; return true; };
        const bool was = nofall.frozen;
        nofall.tick(g, &g.player, stasis, read, fetch, surface);
        if (!was && nofall.frozen) frozenHeight = body.position.y - std::floor(body.position.y - 1e-9);
        if (nofall.frozen) ++frozenTicks;
        body.motion = {g.player.velocity[0], g.player.velocity[1], g.player.velocity[2]};
        const double before = body.position.y;
        body = step(terrain, physics, body, Controls{});
        if (const double dy = body.position.y - before; dy < 0) fallDistance -= static_cast<float>(dy);
        if (body.grounded) { landed = true; landedFall = fallDistance; fallDistance = 0; }
    }

    void run(int limit = 400) { for (int i = 0; i < limit && !landed; ++i) tick(); }

    void fall(int limit = 400) { for (int i = 0; i < limit && !landed && !nofall.frozen; ++i) tick(); }
};

void damage() {
    assert(fallDamage(4.0, 3, 1, {}) == 1);
    assert(fallDamage(3.999, 3, 1, {}) == 0 && fallDamage(3.0, 3, 1, {}) == 0);
    assert(fallDamage(10, 3, 1, {}) == 7);
    assert(fallDamage(10, 3, 1, {.2, 0}) == 1);
    assert(fallDamage(10, 3, 1, {.5, 0}) == 3);
    assert(fallDamage(10, 3, 1, {0, 0}) == 0);
    assert(fallDamage(10, 3, 1, {2, 2.5}) == 19);
    assert(fallDamage(10, 3, 1, {-1, 0}) == 0);
    assert(fallDamage(10, 3, .5, {}) == 3 && fallDamage(10, 6, 1, {}) == 4);
}

void landing() {
    Terrain t;
    floor(t, -10, 10, -10, 10, 64);
    Physics p;

    Body b{{.5, 70, .5}, {0, -.0784, 0}, false};
    const auto l = land(t, p, b, {}, 40);
    assert(l.lands && !l.cushioned && l.position.y == 64 && std::abs(l.height - 6) < 1e-9);
    assert(std::abs(l.fallen - 6) < 1e-4 && l.tick > 5);

    Terrain wet = t;
    water(wet, -10, 10, -10, 10, 64, 66);
    const auto w = land(wet, p, b, {}, 40);
    assert(w.cushioned && !w.lands);

    Terrain cut = t;
    cut.floor(68);
    assert(!land(cut, p, b, {}, 40).lands);
}

void freezes() {

    {
        World w(74, 64);
        w.fall();
        assert(!w.landed && w.nofall.frozen);
        assert(w.frozenHeight > 0 && w.frozenHeight <= 1 + 1e-9);
        assert(w.nofall.damage == 7);
    }

    {
        World w(260, 64);
        w.fall();
        assert(!w.landed && w.nofall.frozen);
        assert(w.body.position.y > 64 && w.body.position.y - 64 < 4);
    }

    {
        World w(80, 64, on(2, 3));
        w.fall();
        assert(!w.landed && w.nofall.frozen && w.body.position.y - 64 > 1 && w.body.position.y - 64 <= 3 + 1e-9);
    }

    {
        World w(67, 64);
        w.run();
        assert(w.landed && w.frozenTicks == 0 && std::abs(w.landedFall - 3) < 1e-4);
    }

    {
        World four(68, 64), five(69, 64);
        four.run();
        five.fall();
        assert(four.landed && four.frozenTicks == 0);
        assert(!five.landed && five.nofall.frozen);
        World any(68, 64, on(1));
        any.fall();
        assert(!any.landed && any.nofall.frozen);
    }

    {
        World w(68, 64);
        w.health = 1;
        w.fall();
        assert(!w.landed && w.nofall.frozen);
    }

    {
        World w(80, 64);
        water(w.terrain, -20, 20, -20, 20, 64, 66);
        w.run();
        assert(w.frozenTicks == 0);
        World hay(74, 64);
        hay.surface = [](Vec) { return Surface{.2, 0}; };
        hay.run();
        assert(hay.landed && hay.frozenTicks == 0);
        World slime(90, 64);
        slime.surface = [](Vec) { return Surface{0, 0}; };
        slime.run();
        assert(slime.landed && slime.frozenTicks == 0);
    }

    {
        World w(80, 64);
        w.immune = true;
        w.run();
        assert(w.landed && w.frozenTicks == 0);
    }

    {
        World w(80, 64);
        w.impulseY = 67;
        w.run();
        assert(w.landed && w.frozenTicks == 0);
    }
}

void releases() {

    {
        World w(74, 64);
        w.fall();
        assert(w.nofall.frozen);
        const int writes = w.g.writes;
        Obj teleport{};
        teleport.kind = 3;
        Obj other{};
        w.nofall.receive(w.g, &w.g.player, &other);
        assert(w.nofall.frozen);
        w.nofall.receive(w.g, &w.g.player, &teleport);
        assert(!w.nofall.frozen && w.nofall.spent && w.g.writes == writes);

        w.body = {{.5, 74.5, .5}, {0, 0, 0}, false};
        w.fallDistance = 0;
        w.tick();
        assert(!w.nofall.frozen);
    }

    {
        World w(74, 64, on(2, 1, 10));
        w.run(400);
        assert(w.landed && w.frozenTicks == 10);
        assert(w.landedFall > 9.9);
    }

    {
        World w(74, 64, on(2, 1, 10));
        w.run(400);
        w.landed = false;
        w.body = {{.5, 74, .5}, {0, -.0784, 0}, false};
        w.fallDistance = 0;
        w.tick();
        w.body.grounded = true;
        w.tick();
        w.body = {{.5, 74, .5}, {0, -.0784, 0}, false};
        w.fallDistance = 0;
        w.frozenTicks = 0;
        w.run(200);
        assert(w.frozenTicks > 0);
    }

    {
        World w(74, 64);
        w.stasis = true;
        w.run();
        assert(w.landed && w.frozenTicks == 0);
        World v(74, 64);
        v.fall();
        assert(v.nofall.frozen);
        v.stasis = true;
        v.tick();
        assert(!v.nofall.frozen);
    }

    {
        World w(74, 64);
        w.fall();
        assert(w.nofall.frozen);
        const auto saved = w.nofall.saved;
        assert(saved[1] < -.5);
        w.nofall.configure(w.g, {false, 2, 0, 2, 1, 60}, &w.g.player);
        assert(!w.nofall.frozen && w.g.player.velocity[1] == saved[1]);
        w.nofall.configure(w.g, on(2, 1, 60, 3), &w.g.player);
        w.nofall.reset(w.g, &w.g.player);
        assert(!w.nofall.config.enabled && !w.nofall.spent);
    }
}

void input() {
    World w(74, 64);
    Obj keys{};
    keys.forward = keys.left = keys.jump = keys.sprint = true;
    assert(w.nofall.input(w.g, &keys) == &keys);
    w.fall();
    assert(w.nofall.frozen);
    Obj* held = w.nofall.input(w.g, &keys);
    assert(held != &keys && !held->forward && !held->left && held->jump && held->sprint);
    assert(w.nofall.input(w.g, static_cast<Obj*>(nullptr)) == nullptr);
}

void settings() {
    onyx::ModuleManager modules;
    auto& module = static_cast<onyx::NoFallModule&>(modules.add(std::make_unique<onyx::NoFallModule>()));
    assert(module.id == "nofall" && module.category == onyx::Category::Player);
    const auto s = module.snapshot();
    assert(!s.enabled && s.mode == 0 && s.minDamage == 2 && s.height == 1 && s.hold == 60);
    assert(module.setting<onyx::SelectSetting>("mode").options().size() == 1);
    assert(onyx::apply_config(modules, "onyx-config 1\nenabled nofall 1\nvalue nofall min_damage 2.5\nvalue nofall height 0.5\n").empty());
    assert(module.snapshot().enabled && module.snapshot().minDamage == 5 && module.snapshot().height == .5);
    const auto epoch = module.snapshot().epoch;
    module.set_enabled(false);
    assert(module.snapshot().epoch != epoch);
}

int main() {
    damage();
    landing();
    freezes();
    releases();
    input();
    settings();
    std::cout << "NoFall tests passed\n";
}
