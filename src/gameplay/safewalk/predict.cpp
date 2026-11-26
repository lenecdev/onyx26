#include "predict.hpp"
#include <algorithm>
#include <cmath>

namespace onyx::gameplay::safewalk {
namespace {
using scaffold::pi;
using scaffold::wrap;
constexpr double epsilon = 1e-7;


double clip(const std::vector<Box>& boxes, const Box& self, int axis, double delta) {
    if (std::abs(delta) < epsilon) return 0;
    const auto lo = [](const Vec& v, int a) { return a == 0 ? v.x : a == 1 ? v.y : v.z; };
    for (const Box& b : boxes) {
        bool overlaps = true;
        for (int other = 0; other < 3 && overlaps; ++other)
            if (other != axis)
                overlaps = lo(b.max, other) > lo(self.min, other) + epsilon && lo(b.min, other) < lo(self.max, other) - epsilon;
        if (!overlaps) continue;
        if (delta > 0 && lo(b.min, axis) >= lo(self.max, axis) - epsilon)
            delta = std::min(delta, lo(b.min, axis) - lo(self.max, axis));
        else if (delta < 0 && lo(b.max, axis) <= lo(self.min, axis) + epsilon)
            delta = std::max(delta, lo(b.max, axis) - lo(self.min, axis));
    }
    return std::abs(delta) < epsilon ? 0 : delta;
}
Box moved(const Box& b, int axis, double d) {
    return b.moved({axis == 0 ? d : 0, axis == 1 ? d : 0, axis == 2 ? d : 0});
}

Vec sweep(const std::vector<Box>& boxes, Box self, Vec m) {
    Vec r;
    r.y = clip(boxes, self, 1, m.y); self = moved(self, 1, r.y);
    const bool zFirst = std::abs(m.x) < std::abs(m.z);
    if (zFirst) { r.z = clip(boxes, self, 2, m.z); self = moved(self, 2, r.z); }
    r.x = clip(boxes, self, 0, m.x); self = moved(self, 0, r.x);
    if (!zFirst) r.z = clip(boxes, self, 2, m.z);
    return r;
}
Box stretch(const Box& b, Vec m) {
    Box r = b;
    (m.x < 0 ? r.min.x : r.max.x) += m.x;
    (m.y < 0 ? r.min.y : r.max.y) += m.y;
    (m.z < 0 ? r.min.z : r.max.z) += m.z;
    return r;
}

Vec collide(const Terrain& terrain, const Physics& p, const Box& self, Vec m, bool grounded, bool& landed) {
    std::vector<Box> near;
    terrain.collect(stretch(self, m), near);
    const Vec moved = sweep(near, self, m);
    const bool xHit = moved.x != m.x, zHit = moved.z != m.z;
    landed = moved.y != m.y && m.y < 0;
    if (p.stepHeight <= 0 || !(landed || grounded) || !(xHit || zHit)) return moved;
    const Box base = landed ? self.moved({0, moved.y, 0}) : self;
    Box reach = stretch(base, {m.x, p.stepHeight, m.z});
    if (!landed) reach.min.y -= 1e-5;
    std::vector<Box> step;
    terrain.collect(reach, step);
    std::vector<double> heights;
    for (const Box& b : step) {
        const double top = b.max.y - base.min.y;
        if (top > 0 && top <= p.stepHeight) heights.push_back(top);
    }
    std::sort(heights.begin(), heights.end());
    heights.erase(std::unique(heights.begin(), heights.end()), heights.end());
    for (double height : heights) {
        const Vec raised = sweep(step, base, {m.x, height, m.z});
        if (raised.horizontalSquared() > moved.horizontalSquared())
            return {raised.x, raised.y + (base.min.y - self.min.y), raised.z};
    }
    return moved;
}

double yawSin(double yaw) { return std::sin(static_cast<float>(yaw) * 0.017453292f); }
double yawCos(double yaw) { return std::cos(static_cast<float>(yaw) * 0.017453292f); }
}

std::uint64_t Terrain::key(std::int64_t x, std::int64_t z) {
    return (static_cast<std::uint64_t>(static_cast<std::uint32_t>(x)) << 32) | static_cast<std::uint32_t>(z);
}
void Terrain::put(Columns& columns, const Box& box) {
    if (!box.valid()) return;
    const auto x0 = static_cast<std::int64_t>(std::floor(box.min.x)), x1 = static_cast<std::int64_t>(std::floor(box.max.x - epsilon));
    const auto z0 = static_cast<std::int64_t>(std::floor(box.min.z)), z1 = static_cast<std::int64_t>(std::floor(box.max.z - epsilon));
    if (x1 - x0 > 8 || z1 - z0 > 8) return;
    for (auto x = x0; x <= std::max(x0, x1); ++x)
        for (auto z = z0; z <= std::max(z0, z1); ++z) columns[key(x, z)].push_back(box);
}
void Terrain::gather(const Columns& columns, const Box& region, std::vector<Box>& out) {
    const Box padded{region.min - Vec{1e-3, 1e-3, 1e-3}, region.max + Vec{1e-3, 1e-3, 1e-3}};
    if (!padded.valid()) return;
    const auto x0 = static_cast<std::int64_t>(std::floor(padded.min.x)), x1 = static_cast<std::int64_t>(std::floor(padded.max.x));
    const auto z0 = static_cast<std::int64_t>(std::floor(padded.min.z)), z1 = static_cast<std::int64_t>(std::floor(padded.max.z));
    if (x1 - x0 > 64 || z1 - z0 > 64) return;
    for (auto x = x0; x <= x1; ++x)
        for (auto z = z0; z <= z1; ++z) {
            const auto found = columns.find(key(x, z));
            if (found == columns.end()) continue;
            for (const Box& b : found->second)
                if (b.intersects(padded)) out.push_back(b);
        }
}

bool Terrain::touches(const Columns& columns, const Box& body) {
    if (columns.empty() || !body.valid()) return false;
    const auto x0 = static_cast<std::int64_t>(std::floor(body.min.x)), x1 = static_cast<std::int64_t>(std::floor(body.max.x));
    const auto z0 = static_cast<std::int64_t>(std::floor(body.min.z)), z1 = static_cast<std::int64_t>(std::floor(body.max.z));
    for (auto x = x0; x <= x1; ++x)
        for (auto z = z0; z <= z1; ++z) {
            const auto found = columns.find(key(x, z));
            if (found == columns.end()) continue;
            for (const Box& b : found->second)
                if (b.min.x < body.max.x - epsilon && b.max.x > body.min.x + epsilon && b.min.y < body.max.y - epsilon
                    && b.max.y > body.min.y + epsilon && b.min.z < body.max.z - epsilon && b.max.z > body.min.z + epsilon)
                    return true;
        }
    return false;
}

Body step(const Terrain& terrain, const Physics& p, Body b, const Controls& c, bool* jumped) {

    for (double* axis : {&b.motion.x, &b.motion.y, &b.motion.z})
        if (std::abs(*axis) < .003) *axis = 0;
    const bool jump = c.jump && b.grounded;
    if (jump) {
        b.motion.y = std::max(p.jumpPower, b.motion.y);
        if (c.sprint) { b.motion.x += -yawSin(c.yaw) * .2; b.motion.z += yawCos(c.yaw) * .2; }
    }
    if (jumped) *jumped = jump;
    const double friction = b.grounded ? p.groundFriction : 1.0;
    const double accel = b.grounded
        ? p.speed * (c.sprint ? 1.3 : 1.0) * (.21600002 / (friction * friction * friction))
        : (c.sprint ? .025999999 : .02);

    double strafe = c.keys.sideways(), forward = c.keys.frontal();
    if (const double length = std::hypot(strafe, forward); length > 0) { strafe *= .98 / length; forward *= .98 / length; }
    if (strafe * strafe + forward * forward >= 1e-7) {
        const double s = yawSin(c.yaw), co = yawCos(c.yaw);
        const double x = strafe * accel, z = forward * accel;
        b.motion.x += x * co - z * s;
        b.motion.z += z * co + x * s;
    }
    bool landed = false;
    const Box self = b.box(p);
    const Vec moved = collide(terrain, p, self, b.motion, b.grounded, landed);
    b.position = b.position + moved;
    if (moved.x != b.motion.x) b.motion.x = 0;
    if (moved.z != b.motion.z) b.motion.z = 0;
    if (moved.y != b.motion.y) b.motion.y = 0;
    b.grounded = landed;
    b.motion.y = (b.motion.y - p.gravity) * p.verticalDrag;
    b.motion.x *= friction * p.airDrag;
    b.motion.z *= friction * p.airDrag;
    return b;
}

Outcome simulate(const Terrain& terrain, const State& s, const Controls& first, const Config& config, bool jumpHeld) {
    Body b = s.body;
    double ground = s.body.grounded ? s.body.position.y : s.reference;
    int delay = s.jumpDelay, airborne = s.body.grounded ? -1 : 0;

    const bool burning = terrain.hazardous(b.box(s.physics));
    bool deep = false;
    Outcome out;
    const auto danger = [&](int t) {
        out.danger = true;
        out.dangerTick = t;
        out.leaveTick = airborne < 0 ? t : airborne;
        return out;
    };

    for (int t = 0; t < config.horizon || (deep && t < config.horizon + 40); ++t) {
        if (delay > 0) --delay;
        Controls c = first;
        c.jump = jumpHeld && b.grounded && delay == 0;
        const bool was = b.grounded;
        bool jumped = false;
        b = step(terrain, s.physics, b, c, &jumped);
        if (jumped) delay = 10;
        if (was && !b.grounded) airborne = t;
        const Box body = b.box(s.physics);
        if (!burning && terrain.hazardous(body)) return danger(t);
        if (!b.grounded && terrain.cushioned(body)) return out;
        if (b.position.y < ground - config.fallDistance + 1e-3) {
            if (b.grounded || b.position.y < terrain.floor()) return danger(t);
            deep = true;
        }
        if (b.grounded) { ground = b.position.y; airborne = -1; deep = false; }
    }
    if (deep) return danger(config.horizon + 39);
    return out;
}

Decision plan(const Terrain& terrain, const State& s, const Config& config, Memory& memory) {
    Decision d;
    const bool moving = s.keys.moving();
    if (!moving && s.body.grounded) { memory = {}; return d; }
    const bool jumpNow = s.keys.jump && s.body.grounded && s.jumpDelay <= 1;
    const auto outcome = [&](double yaw, bool jump) {
        return simulate(terrain, s, Controls{yaw, s.keys, false, s.sprint}, config, jump);
    };
    const Outcome now = outcome(s.cameraYaw, s.keys.jump);
    const bool urgent = now.danger && (!s.body.grounded || jumpNow || now.leaveTick <= config.lead);
    if (!urgent) {

        if (!now.danger || now.leaveTick > config.lead + 4) { if (++memory.calm >= 3) memory = {}; }
        else memory.calm = 0;
        if (memory.yaw && !outcome(*memory.yaw, s.keys.jump).danger) d.yaw = memory.yaw;
        else memory = {};
        return d;
    }
    memory.calm = 0;



    std::vector<double> order;
    double side = 1;
    if (memory.yaw && std::abs(wrap(*memory.yaw - s.cameraYaw)) <= 90) {
        order.push_back(*memory.yaw);
        side = wrap(*memory.yaw - s.cameraYaw) < 0 ? -1 : 1;
    }
    for (int k = 1; k <= 9; ++k) {
        order.push_back(wrap(s.cameraYaw + side * 10 * k));
        order.push_back(wrap(s.cameraYaw - side * 10 * k));
    }
    if (moving)
        for (double yaw : order)
            if (!outcome(yaw, s.keys.jump).danger) { d.yaw = yaw; memory.yaw = yaw; return d; }
    if (jumpNow) {

        d.cancelJump = true;
        if (!outcome(s.cameraYaw, false).danger) { memory = {}; return d; }
        for (double yaw : order)
            if (!outcome(yaw, false).danger) { d.yaw = yaw; memory.yaw = yaw; return d; }
        memory = {};
        return d;
    }
    if (!s.body.grounded) {

        const Vec h = s.body.motion.horizontal();
        if (h.horizontalSquared() > 1e-6) {
            d.yaw = wrap(std::atan2(-h.z, -h.x) * 180 / pi - 90);
            d.brake = true;
        }
    }
    memory = {};
    return d;
}

int fallDamage(double distance, double safe, double multiplier, Surface surface) {
    if (surface.factor < 0) return 0;
    const double factor = static_cast<float>(surface.factor);
    const double damage = std::floor((distance + surface.extra + 1e-6 - safe) * factor * multiplier);
    return damage > 0 ? static_cast<int>(std::min(damage, 1e9)) : 0;
}

Landing land(const Terrain& terrain, const Physics& p, Body b, const Controls& c, int ticks) {
    Landing out;
    const double start = b.position.y;
    Controls k = c;
    k.jump = false;
    for (int t = 0; t < ticks; ++t) {
        const double before = b.position.y;
        b = step(terrain, p, b, k);

        if (const double dy = b.position.y - before; dy < 0) out.fallen -= static_cast<float>(dy);
        if (terrain.cushioned(b.box(p))) { out.cushioned = true; out.tick = t; return out; }
        if (b.grounded) {
            out.lands = true;
            out.tick = t;
            out.position = b.position;
            out.height = start - b.position.y;
            return out;
        }
        if (b.position.y < terrain.floor()) return out;
    }
    return out;
}
}
