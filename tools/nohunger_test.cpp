#include "gameplay/nohunger.hpp"
#include "modules/config.hpp"
#include <cassert>
#include <cmath>
#include <cstddef>
#include <deque>
#include <iostream>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <vector>

using onyx::gameplay::NoHunger;


struct Obj {
    int kind{};
    bool ground{}, positioned{}, start{};
    double y{};
    bool sprinting{}, exempt{}, wet{};
};



struct Server {
    bool ground{}, known{}, sprinting{};
    double y{}, fall{}, landedFall{};
    int jumps{}, sprintStarts{}, sprintStops{};
    std::vector<int> order;
    void receive(const Obj& p) {
        order.push_back(p.kind);
        if (p.kind == 3) { (p.start ? ++sprintStarts : ++sprintStops); sprinting = p.start; return; }
        if (p.kind != 1) return;
        const double dy = p.positioned && known ? p.y - y : 0.0;
        if (ground && !p.ground && dy > 0) ++jumps;
        if (dy < 0) fall -= dy;
        if (p.ground) { if (fall > 0) landedFall = fall; fall = 0; }
        ground = p.ground;
        if (p.positioned) { y = p.y; known = true; }
    }
};

struct Game {
    NoHunger* module{};
    Server server;
    Obj player, connection, listener;
    std::deque<Obj> made;
    int sends{};
    bool scaffold{};

    void deliver(Obj* packet) {

        if (!module->outgoing(*this, &player, &connection, packet, &listener, true, scaffold)) server.receive(*packet);
    }
    template<class R = Obj*, class... Args> R call(const char* raw, Args... args) {
        const std::string_view name = raw;
        auto values = std::tuple(args...);
        if constexpr (std::is_same_v<R, void>) {
            assert(name == "scSendHeld");
            ++sends;
            deliver(std::get<1>(values));
        } else if constexpr (std::is_same_v<R, int>) {
            assert(name == "attackTarget");
            return std::get<0>(values)->kind == 2 ? 42 : -1;
        } else if constexpr (std::is_same_v<R, double>) {
            assert(name == "nhY");
            return std::get<0>(values)->y;
        } else if constexpr (std::is_same_v<R, bool>) {
            const Obj* o = std::get<0>(values);
            if (name == "movePacket") return o->kind == 1;
            if (name == "nhGround") return o->ground;
            if (name == "nhHasPosition") return o->positioned;
            if (name == "sprinting") return o->sprinting;
            if (name == "nhWet") return o->wet;
            assert(name == "nhExempt");
            return o->exempt;
        } else {
            if (name == "nhSprintCommand") {
                made.push_back({3, false, false, std::get<1>(values)});
                return &made.back();
            }
            assert(name == "nhWithGround");
            Obj copy = *std::get<0>(values);
            copy.ground = std::get<1>(values);
            made.push_back(copy);
            return &made.back();
        }
    }
};

onyx::NoHungerSnapshot on(bool sprint = true, bool hits = true, bool ground = true) {
    return {true, 1, sprint, hits, ground};
}


void move(Game& g, double y, bool ground, bool positioned = true) {
    Obj packet{1, ground, positioned, false, y};
    g.deliver(&packet);
}

int jump(Game& g, double base) {
    double y = base, v = .42;
    int ticks = 0;
    do {
        y += v;
        v = (v - .08) * .98;
        ++ticks;
        if (y <= base) { move(g, base, true); return ticks; }
        move(g, y, false);
    } while (ticks < 40);
    return ticks;
}

void policy() {
    using H = NoHunger;
    assert(H::ground(true, 0, true, true) && !H::ground(false, 1, true, true));
    assert(H::ground(true, -.5, false, false));
    assert(!H::ground(false, -.5, true, false));
    assert(H::ground(false, .3, true, false));
    assert(!H::ground(false, .3, false, false));
    assert(!H::ground(true, 0, true, false));
    assert(!H::ground(true, .5, false, false));
}

void jumps() {
    NoHunger module;
    module.configure(on());
    Game g;
    g.module = &module;
    for (int i = 0; i < 5; ++i) move(g, 64, true);
    assert(!g.server.ground);
    for (int i = 0; i < 5; ++i) jump(g, 64);
    for (int i = 0; i < 3; ++i) move(g, 64, true);
    jump(g, 64);
    assert(g.server.jumps == 0);
    assert(std::abs(g.server.landedFall - 1.2522) < .01);
    assert(g.server.fall == 0);


    Server stock;
    NoHunger off;
    Game plain;
    plain.module = &off;
    for (int i = 0; i < 5; ++i) move(plain, 64, true);
    for (int i = 0; i < 5; ++i) jump(plain, 64);
    assert(plain.server.jumps == 5 && plain.sends == 0);
}

void falls() {

    auto fallFrom = [](bool enabled) {
        NoHunger module;
        if (enabled) module.configure(on());
        Game g;
        g.module = &module;
        for (int i = 0; i < 3; ++i) move(g, 69, true);
        double y = 69, v = 0;
        while (true) {
            v = (v - .08) * .98;
            y += v;
            if (y <= 64) { move(g, 64, true); break; }
            move(g, y, false);
        }
        for (int i = 0; i < 3; ++i) move(g, 64, true);
        assert(g.server.fall == 0);
        return g.server.landedFall;
    };
    const double stock = fallFrom(false), hidden = fallFrom(true);
    assert(std::abs(stock - 5) < 1e-9 && std::abs(hidden - stock) < 1e-9);


    NoHunger module;
    module.configure(on());
    Game g;
    g.module = &module;
    for (double y = 70; y >= 60; y -= .5) move(g, y, true);
    move(g, 60, true);
    assert(g.server.fall == 0 && g.server.jumps == 0);
}

void rewrites() {
    NoHunger module;
    module.configure(on());
    Game g;
    g.module = &module;
    move(g, 64, true);
    assert(g.sends == 0 && g.server.ground);
    move(g, 64, true);
    assert(g.sends == 1 && !g.server.ground && !module.sending);
    move(g, 64, true, false);
    assert(g.sends == 2 && !g.server.ground);
    g.player.exempt = true;
    move(g, 64, true);
    assert(g.sends == 2 && g.server.ground);
    g.player.exempt = false;


    NoHunger sprintOnly;
    sprintOnly.configure(on(true, true, false));
    Game h;
    h.module = &sprintOnly;
    for (int i = 0; i < 3; ++i) move(h, 64, true);
    jump(h, 64);
    assert(h.sends == 0 && h.server.jumps == 1);
}

void sprint() {
    NoHunger module;
    module.configure(on());
    assert(module.hidesSprint(false) && !module.hidesSprint(true));
    Game g;
    g.module = &module;
    g.player.sprinting = true;
    Obj attack{2};
    g.deliver(&attack);

    assert((g.server.order == std::vector<int>{3, 2, 3}));
    assert(g.server.sprintStarts == 1 && g.server.sprintStops == 1 && !g.server.sprinting);
    assert(!module.sending);

    g.server.order.clear();
    g.player.sprinting = false;
    g.deliver(&attack);
    assert((g.server.order == std::vector<int>{2}));

    NoHunger noHits;
    noHits.configure(on(true, false));
    Game h;
    h.module = &noHits;
    h.player.sprinting = true;
    h.deliver(&attack);
    assert((h.server.order == std::vector<int>{2}));

    h.scaffold = true;
    NoHunger hits;
    hits.configure(on());
    h.module = &hits;
    h.server.order.clear();
    h.deliver(&attack);
    assert((h.server.order == std::vector<int>{2}));
}

void water() {


    NoHunger module;
    module.configure(on());
    Game g;
    g.module = &module;
    assert(module.hidesSprint(g, &g.player, false));
    g.player.wet = true;
    assert(!module.hidesSprint(g, &g.player, false));
    g.player.sprinting = true;
    Obj attack{2};
    g.deliver(&attack);
    assert((g.server.order == std::vector<int>{2}));

    g.player.exempt = true;
    for (int i = 0; i < 3; ++i) move(g, 64, true);
    assert(g.server.ground && g.sends == 0);

    g.player.wet = false;
    g.player.exempt = false;
    assert(module.hidesSprint(g, &g.player, false));
    g.server.order.clear();
    g.deliver(&attack);
    assert((g.server.order == std::vector<int>{3, 2, 3}));
}

void lifecycle() {
    NoHunger module;
    Game g;
    g.module = &module;
    move(g, 64, true);
    move(g, 64, true);
    assert(g.sends == 0);
    module.configure(on());
    move(g, 64, true);
    move(g, 64, true);
    assert(g.sends == 1);
    module.configure({false, 2, true, true, true});
    module.configure({true, 3, true, true, true});
    move(g, 64, true);
    assert(g.sends == 1);
    module.reset();
    assert(!module.config.enabled && !module.known);
}

void settings() {
    onyx::NoHungerModule module;
    auto snapshot = module.snapshot();
    assert(!snapshot.enabled && snapshot.sprint && snapshot.sprintHits && snapshot.ground);
    assert(module.category == onyx::Category::Player && module.id == "nohunger");
    module.setting<onyx::BooleanSetting>("sprint").value = false;
    assert(!module.setting_visible("sprint_hits") && module.setting_visible("ground"));
    const auto before = module.snapshot().epoch;
    module.set_enabled(true);
    assert(module.snapshot().enabled && module.snapshot().epoch != before);
}

int main() {
    policy();
    jumps();
    falls();
    rewrites();
    sprint();
    water();
    lifecycle();
    settings();
    std::cout << "NoHunger tests passed\n";
}
