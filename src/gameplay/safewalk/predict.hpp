#pragma once
#include "../scaffold/geometry.hpp"
#include <cstdint>
#include <optional>
#include <unordered_map>
#include <vector>




namespace onyx::gameplay::safewalk {
using scaffold::Box;
using scaffold::Input;
using scaffold::Vec;




class Terrain {
    using Columns = std::unordered_map<std::uint64_t, std::vector<Box>>;
    Columns columns_, cushions_, hazards_;
    double floor_ = -1e300;
    static std::uint64_t key(std::int64_t x, std::int64_t z);
    static void put(Columns&, const Box&);
    static void gather(const Columns&, const Box& region, std::vector<Box>& out);
    static bool touches(const Columns&, const Box& body);
public:
    void clear() { columns_.clear(); cushions_.clear(); hazards_.clear(); floor_ = -1e300; }
    void add(const Box& box) { put(columns_, box); }
    void addCushion(const Box& box) { put(cushions_, box); }
    void addHazard(const Box& box) { put(hazards_, box); }
    bool empty() const { return columns_.empty(); }

    void floor(double y) { floor_ = y; }
    double floor() const { return floor_; }

    void collect(const Box& region, std::vector<Box>& out) const { gather(columns_, region, out); }
    bool cushioned(const Box& body) const { return touches(cushions_, body); }
    bool hazardous(const Box& body) const { return touches(hazards_, body); }
};


struct Physics {
    double speed = .1;
    double jumpPower = .42;
    double groundFriction = .6;
    double airDrag = .91;
    double verticalDrag = .98;
    double gravity = .08;
    double halfWidth = .3, height = 1.8, stepHeight = .6;
};
struct Body {
    Vec position;
    Vec motion;
    bool grounded{};
    Box box(const Physics& p) const {
        return {{position.x - p.halfWidth, position.y, position.z - p.halfWidth},
                {position.x + p.halfWidth, position.y + p.height, position.z + p.halfWidth}};
    }
};
struct Controls {
    double yaw{};
    Input keys;
    bool jump{}, sprint{};
};



Body step(const Terrain&, const Physics&, Body, const Controls&, bool* jumped = nullptr);

struct Config {
    double fallDistance = 3;
    int horizon = 20;
    int lead = 4;
};
struct State {
    Body body;
    Physics physics;
    double cameraYaw{};
    double reference{};
    Input keys;
    bool sprint{};
    int jumpDelay{};
};
struct Outcome {
    bool danger{};
    int leaveTick = -1;
    int dangerTick = -1;
};
Outcome simulate(const Terrain&, const State&, const Controls& first, const Config&, bool jumpHeld);

struct Decision {
    std::optional<double> yaw;
    bool cancelJump{};
    bool brake{};
    bool active() const { return yaw.has_value() || cancelJump; }
};

struct Memory {
    std::optional<double> yaw;
    int calm{};
};
Decision plan(const Terrain&, const State&, const Config&, Memory&);



struct Surface {
    double factor = 1;
    double extra = 0;
};

int fallDamage(double distance, double safe, double multiplier, Surface surface);
struct Landing {
    bool lands{};
    bool cushioned{};
    int tick = -1;
    double fallen{};
    double height{};
    Vec position;
};

Landing land(const Terrain&, const Physics&, Body, const Controls&, int ticks);
}
