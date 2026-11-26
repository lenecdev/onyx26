#include "lag.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <optional>
#include <utility>

namespace onyx::gameplay::lag {
namespace {

std::int64_t nowMs(Api& g) { return g.call<jlong>("nanoTime") / 1'000'000; }

std::optional<std::array<double, 3>> array3(Api& g, jobject value) {
    if (!value) return std::nullopt;
    jdouble out[3];
    g.env->GetDoubleArrayRegion(static_cast<jdoubleArray>(value), 0, 3, out);
    check(g.env);
    return std::array<double, 3>{out[0], out[1], out[2]};
}
struct Vec { double x{}, y{}, z{}; };
struct Box { double minX{}, minY{}, minZ{}, maxX{}, maxY{}, maxZ{}; };
Vec vec(Api& g, jobject v) { return {g.call<double>("vx", v), g.call<double>("vy", v), g.call<double>("vz", v)}; }
Box boxOf(Api& g, jobject b) {
    return {g.call<double>("minX", b), g.call<double>("minY", b), g.call<double>("minZ", b),
        g.call<double>("maxX", b), g.call<double>("maxY", b), g.call<double>("maxZ", b)};
}
Box offset(Box b, double x, double y, double z) {
    return {b.minX + x, b.minY + y, b.minZ + z, b.maxX + x, b.maxY + y, b.maxZ + z};
}
Box inflate(Box b, double by) {
    return {b.minX - by, b.minY - by, b.minZ - by, b.maxX + by, b.maxY + by, b.maxZ + by};
}
bool contains(Box b, Vec v) {
    return v.x >= b.minX && v.x <= b.maxX && v.y >= b.minY && v.y <= b.maxY && v.z >= b.minZ && v.z <= b.maxZ;
}
double wrap180(double angle) {
    angle = std::fmod(angle, 360.0);
    if (angle >= 180.0) angle -= 360.0;
    if (angle < -180.0) angle += 360.0;
    return angle;
}


std::pair<float, float> fromDelta(double dx, double dy, double dz, float curYaw, float curPitch) {
    const double h = std::sqrt(dx * dx + dz * dz);
    const float yaw = static_cast<float>(std::atan2(dz, dx) * 57.29578) - 90.0f;
    const float pitch = static_cast<float>(-(std::atan2(dy, h) * 57.29578));
    const float outYaw = curYaw + static_cast<float>(wrap180(yaw - curYaw));
    const float outPitch = std::clamp(curPitch + static_cast<float>(wrap180(pitch - curPitch)), -90.0f, 90.0f);
    return {outYaw, outPitch};
}

Vec aimPoint(Vec eyes, Box b) {
    const double cx = (b.minX + b.maxX) / 2.0, cy = b.minY + (b.maxY - b.minY) * 0.825,
        cz = (b.minZ + b.maxZ) / 2.0;
    constexpr double margin = 0.03;
    const double px = std::clamp(eyes.x, b.minX + margin, b.maxX - margin),
        py = std::clamp(eyes.y, b.minY + margin, b.maxY - margin),
        pz = std::clamp(eyes.z, b.minZ + margin, b.maxZ - margin);
    constexpr double t = 0.9;
    return {cx + (px - cx) * t, cy + (py - cy) * t, cz + (pz - cz) * t};
}

std::pair<float, float> toBox(Vec eyes, Box box, float curYaw, float curPitch) {
    if (contains(box, eyes)) return {curYaw, curPitch};
    const Vec point = aimPoint(eyes, box);
    return fromDelta(point.x - eyes.x, point.y - eyes.y, point.z - eyes.z, curYaw, curPitch);
}


std::optional<double> rayDistanceSq(Vec eyes, Box box, float yaw, float pitch, double range) {
    const double yawR = -yaw * 0.017453292 - 3.141592653589793,
        pitchR = -pitch * 0.017453292;
    const double cx = std::cos(yawR), sx = std::sin(yawR), cp = -std::cos(pitchR), sp = std::sin(pitchR);
    const Vec dir{sx * cp, sp, cx * cp};
    const Vec to{eyes.x + dir.x * range, eyes.y + dir.y * range, eyes.z + dir.z * range};

    const double deltaX = to.x - eyes.x, deltaY = to.y - eyes.y, deltaZ = to.z - eyes.z;
    const double len = std::sqrt(deltaX * deltaX + deltaY * deltaY + deltaZ * deltaZ);
    if (len < 1e-7) return std::nullopt;
    const double nx = deltaX / len, ny = deltaY / len, nz = deltaZ / len;
    double tMin = 0.0, tMax = len;
    auto slab = [&](double start, double dir, double lo, double hi) -> bool {
        if (std::abs(dir) < 1e-9) return start >= lo && start <= hi;
        double t0 = (lo - start) / dir, t1 = (hi - start) / dir;
        if (t0 > t1) std::swap(t0, t1);
        tMin = std::max(tMin, t0); tMax = std::min(tMax, t1);
        return tMin <= tMax;
    };
    const double e = 1e-7;
    if (!slab(eyes.x, nx, box.minX - e, box.maxX + e) || !slab(eyes.y, ny, box.minY - e, box.maxY + e)
        || !slab(eyes.z, nz, box.minZ - e, box.maxZ + e)) return std::nullopt;
    const double hx = eyes.x + nx * tMin, hy = eyes.y + ny * tMin, hz = eyes.z + nz * tMin;
    const double dx = hx - eyes.x, dy = hy - eyes.y, dz = hz - eyes.z;
    return dx * dx + dy * dy + dz * dz;
}
}


void Backtrack::configure(Api& g, BacktrackSnapshot next) {
    if (next.epoch != config.epoch) {
        if (!next.enabled && config.enabled) flush(g);
        else if (next.enabled && !config.enabled) resetState(g);
    } else if (config.enabled && next.onlyMovement != config.onlyMovement) flush(g);
    config = next;
}
void Backtrack::resetState(Api& g) {
    ready = false;
    holding = false;
    ticks_ = 0;
    lastFlush = nowMs(g);
}
bool Backtrack::canStart(Api& g) {
    return config.cooldown == 0
        || std::abs(nowMs(g) - lastFlush) > config.cooldown * 1000.0 - 20.0;
}
bool Backtrack::targetValid(Api& g, const Deps& d) {
    if (!d.player || g.call<bool>("lgSingleplayer")) return false;
    if (!target.value || !g.call<bool>("alive", target.value)) return false;
    if (g.call<bool>("screenOpen") && !g.call<bool>("lgOwnScreen")) return false;
    if (g.call<bool>("lgMayfly", d.player)) return false;
    if (config.disableAdventure && g.call<bool>("lgAdventure", d.player)) return false;
    return !config.weaponOnly || (g.call<int>("lgItemKind", d.player) & 1) != 0;
}
jobject Backtrack::findTarget(Api& g, const Deps& d) {
    if (d.killauraTarget && g.call<bool>("alive", d.killauraTarget)) {


        if (!(config.onlyHittable && g.call<int>("hurtTime", d.killauraTarget) > 3)
            && !(config.disableWhileChasing && [&] {
                const auto tp = vec(g, g.call("position", d.killauraTarget));
                const auto pp = vec(g, g.call("position", d.player));
                const double dx = pp.x - tp.x, dy = pp.y - tp.y, dz = pp.z - tp.z;
                if (dx * dx + dy * dy + dz * dz <= 1.0) return false;
                const float entityYaw = g.call<float>("yaw", d.killauraTarget);
                const float facing = static_cast<float>(-std::atan2(pp.x - tp.x, pp.z - tp.z) * 57.29578);
                return std::abs(wrap180(facing - entityYaw)) > 90.0;
            }()))
            return d.killauraTarget;
    }
    const double half = config.fov / 2.0;
    double best = 999.0;
    jobject found = nullptr;
    const auto players = g.call("iterator", g.call("entities"));
    const float playerYaw = g.call<float>("yaw", d.player);
    const auto pp = vec(g, g.call("position", d.player));
    const double scanSq = (config.distanceMax + 2.5) * (config.distanceMax + 2.5);
    while (g.call<bool>("hasNext", players)) {
        jobject e = g.call("next", players);
        if (!e || g.same(e, d.player) || !g.call<bool>("isPlayer", e) || !g.call<bool>("alive", e)) continue;
        if (config.onlyHittable && g.call<int>("hurtTime", e) > 3) continue;
        if (config.disableWhileChasing) {
            const auto tp = vec(g, g.call("position", e));
            const double dx = pp.x - tp.x, dy = pp.y - tp.y, dz = pp.z - tp.z;
            if (dx * dx + dy * dy + dz * dz > 1.0) {
                const float facing = static_cast<float>(-std::atan2(pp.x - tp.x, pp.z - tp.z) * 57.29578);
                if (std::abs(wrap180(facing - g.call<float>("yaw", e))) > 90.0) continue;
            }
        }
        const auto tp = vec(g, g.call("position", e));
        const double dx = tp.x - pp.x, dy = tp.y - pp.y, dz = tp.z - pp.z;
        const double distSq = dx * dx + dy * dy + dz * dz;
        if (distSq > scanSq) continue;
        const double yawDiff = std::abs(wrap180(static_cast<float>(-std::atan2(dx, dz) * 57.29578) - playerYaw));
        if (yawDiff > half) continue;
        if (d.isFriend && d.isFriend(g, e)) continue;
        if (config.ignoreTeammates && d.isTeammate && d.isTeammate(g, e)) continue;
        if (best != 999.0 && yawDiff >= best) continue;
        best = yawDiff;
        found = e;
    }
    return found;
}
void Backtrack::tick(Api& g, const Deps& d) {
    if (!config.enabled) return;
    jobject found = findTarget(g, d);
    if (holding) {
        if (!found || (target.value && !g.same(found, target.value)) || !targetValid(g, d)) {
            flush(g);
            return;
        }
        releaseDue(g);
        return;
    }
    if (found) {
        target.reset(g.env, found);
        const auto tp = vec(g, g.call("position", found));
        serverX = tp.x; serverY = tp.y; serverZ = tp.z;
    }
    ready = target.value && targetValid(g, d);
}
void Backtrack::holdPacket(Api& g, jobject packet, jobject listener) {
    HeldIn item;
    item.packet.reset(g.env, packet);
    try { item.listener.reset(g.env, listener); } catch (...) { item.packet.reset(g.env); throw; }
    try { held[ticks_ + delayTicks].push_back(std::move(item)); }
    catch (...) { item.packet.reset(g.env); item.listener.reset(g.env); throw; }
}
void Backtrack::releaseDue(Api& g) {
    while (!held.empty() && held.begin()->first <= ticks_) {
        auto batch = std::move(held.begin()->second);
        held.erase(held.begin());
        for (auto& item : batch) {
            LocalFrame frame(g.env, 16);
            if (!frame) { check(g.env); throw std::runtime_error("JNI local frame failed"); }
            g.call<void>("replayPacket", item.packet.value, item.listener.value);
            item.packet.reset(g.env);
            item.listener.reset(g.env);
        }
    }
    ++ticks_;
}
void Backtrack::flush(Api& g) {
    for (auto& [releaseTick, batch] : held) {
        for (auto& item : batch) {
            LocalFrame frame(g.env, 16);
            if (!frame) { check(g.env); throw std::runtime_error("JNI local frame failed"); }
            g.call<void>("replayPacket", item.packet.value, item.listener.value);
            item.packet.reset(g.env);
            item.listener.reset(g.env);
        }
    }
    held.clear();
    target.reset(g.env);
    resetState(g);
}
void Backtrack::drop(JNIEnv* env) {
    for (auto& [releaseTick, batch] : held)
        for (auto& item : batch) { item.packet.reset(env); item.listener.reset(env); }
    held.clear();
    target.reset(env);
    ready = holding = false;
    ticks_ = 0;
}
bool Backtrack::receive(Api& g, jobject packet, jobject listener, const Deps& d) {
    if (!config.enabled) return false;
    if (holding) {
        bool doFlush = g.call<bool>("positionPacket", packet) || g.call<bool>("terminalPacket", packet);
        if (!doFlush && config.flushOnDamage && g.call<bool>("motionPacket", packet)
            && g.call<int>("motionId", packet) == d.playerId) doFlush = true;
        if (doFlush) {
            flush(g);
            return false;
        }
    }
    if (!ready || !target.value) return false;


    bool moves = false, teleport = false;
    double x = serverX, y = serverY, z = serverZ;
    const int moveId = g.call<int>("lgMoveId", packet);
    if (moveId >= 0 && moveId == g.call<int>("id", target.value)) {
        if (auto pos = array3(g, g.call("lgMovePos", packet))) {
            moves = true;
            teleport = g.call<bool>("lgMoveAbsolute", packet);
            if (teleport) { x = (*pos)[0]; y = (*pos)[1]; z = (*pos)[2]; }
            else { x += (*pos)[0]; y += (*pos)[1]; z += (*pos)[2]; }
        }
    }
    if (moves) {
        bool doFlush = true;
        const auto pp = vec(g, g.call("position", d.player));
        const auto eyes = vec(g, g.call("eyes", d.player));
        const double distSq = (x - pp.x) * (x - pp.x) + (y - pp.y) * (y - pp.y) + (z - pp.z) * (z - pp.z);
        const double maxSq = (config.distanceMax + 1.2) * (config.distanceMax + 1.2);
        const float pick = g.call<float>("lgPickRadius", target.value);
        const auto tp = vec(g, g.call("position", target.value));
        const Box targetBox = boxOf(g, g.call("box", target.value));
        const float yaw = g.call<float>("yaw", d.player), pitch = g.call<float>("pitch", d.player);
        const Box newBox = inflate(offset(targetBox, x - tp.x, y - tp.y, z - tp.z), pick);
        const auto rot = toBox(eyes, newBox, yaw, pitch);
        if (distSq <= maxSq && !rayDistanceSq(eyes, newBox, rot.first, rot.second, config.distanceMin)) {
            if (rayDistanceSq(eyes, newBox, rot.first, rot.second, config.distanceMax)) {
                const Box oldBox = inflate(offset(targetBox, serverX - tp.x, serverY - tp.y, serverZ - tp.z), pick);
                const auto oldRot = toBox(eyes, oldBox, yaw, pitch);
                const double newDist = rayDistanceSq(eyes, newBox, rot.first, rot.second, config.distanceMax).value_or(-1);
                const double oldDist = rayDistanceSq(eyes, oldBox, oldRot.first, oldRot.second, config.distanceMax + 2.0).value_or(-1);
                if (oldDist >= 0.0 && newDist > oldDist && (!teleport || newDist - oldDist < 64.0)) {
                    if (!holding && canStart(g)) {
                        delayTicks = std::max(1, static_cast<int>(config.delay) / 50);
                        holding = true;
                    }
                    serverX = x; serverY = y; serverZ = z;
                    doFlush = false;
                }
            }
        }
        if (holding && doFlush) {
            flush(g);
            return false;
        }
    }
    if (holding) {
        bool pass = false;
        if (config.onlyMovement) pass = !moves;
        else pass = g.call<bool>("lgChat", packet) || g.call<bool>("lgHealth", packet)
            || g.call<bool>("lgEntityLook", packet) || g.call<bool>("lgEntityStatus", packet)
            || g.call<bool>("lgBlockChange", packet) || g.call<bool>("lgSound", packet)
            || g.call<bool>("lgParticle", packet) || g.call<bool>("lgScoreboard", packet);
        if (!pass) {
            std::size_t total = 0;
            for (auto& [k, v] : held) total += v.size();
            if (total >= maxHeld) { flush(g); return false; }
            holdPacket(g, packet, listener);
            return true;
        }
    }
    return false;
}


void Runtime::configure(Api& g, const BacktrackSnapshot& bt) {
    backtrack.configure(g, bt);
}
void Runtime::tick(Api& g) {
    backtrack.tick(g, deps);
}
bool Runtime::receive(Api& g, jobject packet, jobject listener) {
    return backtrack.receive(g, packet, listener, deps);
}
void Runtime::detach(Api& g, bool deliver) {
    if (deliver) backtrack.flush(g);
    else drop(g.env);
}
void Runtime::drop(JNIEnv* env) {
    backtrack.drop(env);
    player.reset(env);
    deps.player = nullptr;
    deps.killauraTarget = nullptr;
}
}
