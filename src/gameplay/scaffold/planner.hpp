#pragma once
#include "config.hpp"
#include "geometry.hpp"
#include <deque>
#include <span>
#include <string>

namespace onyx::gameplay::scaffold {
struct Block {
    bool loaded=true, replaceable=true, air=true, fluid{}, supportsCenter{};


    std::vector<Box> collision, outline;
};
struct Stack {
    int slot=-1, count{};
    std::string blockId;
    bool blockItem{}, standable{}, falling{}, entityBlock{}, solid{}, fullCube{}, walkable{};
    double friction=.6, speedFactor=1, jumpFactor=1, hardness{};
};
struct Hit {
    Pos block;
    Face face=Face::Up;
    Vec point;
    bool blockHit=true;
};
struct Placement {
    Pos support, destination;
    Face face=Face::Up;
    Vec point;
    double minY{};
    Aim aim;
    bool matches(const Hit& hit, double minDistance, Vec eyes) const {
        if(!hit.blockHit || hit.block!=support || hit.face!=face || !hit.point.finite() || hit.point.y+1e-7<minY) return false;
        const Vec delta=hit.point-eyes;
        if(face==Face::North || face==Face::South) return std::abs(delta.z)>=minDistance;
        if(face==Face::West || face==Face::East) return std::abs(delta.x)>=minDistance;
        return true;
    }
};



class World {
public:
    virtual ~World()=default;
    virtual Block block(Pos)=0;
    virtual std::optional<Hit> trace(Vec eyes, Aim, double reach)=0;
    virtual std::optional<Hit> traceCollision(Vec eyes,Aim aim,double reach) {return trace(eyes,aim,reach);}
    virtual bool canPlace(const Stack&, const Hit&, Pos destination)=0;
};
struct Player {
    Vec position, eyes, motion;
    Box bounds;
    Aim camera, server;
    Input input;
    bool grounded{}, flying{}, horizontalCollision{}, speedEffect{};
    std::uint64_t tick{};
    double reach=4.5, jumpPower=.42;
};
struct Support {
    Pos block;
    double surfaceDelta{}, overlap{}, distance{};
};
struct PlanRequest {
    Pos base;
    Vec predicted;
    std::optional<Line> line;
    FaceAim aim=FaceAim::Center;
    bool down{}, exactPosition{}, facingAway{}, requiresSight{};
    double randomX=.5, randomY=.5, randomZ=.5;
};
class Planner {
    std::deque<Pos> placed_;
    std::optional<Pos> previousSupport_;
    std::optional<double> direction_;
    std::deque<Vec> placementOffsets_;
public:
    void reset();
    void placed(Pos, Vec playerPosition, const std::optional<Line>&, const std::optional<Vec>& fallOff);
    size_t historySize() const { return placed_.size(); }
    size_t predictionSize() const { return placementOffsets_.size(); }
    std::optional<Support> support(World&, const Player&);
    std::optional<Line> movementLine(World&, const Player&);
    std::optional<Vec> edge(World&, const Player&, const Line&);
    Vec predict(World&, const Player&, const Line&, const Config::Prediction&);
    static bool supported(World&, Box bounds, double maxDrop=.6);
    static bool closeToEdge(World&, const Player&, Input, double distance);
    static std::vector<Pos> offsets(bool down);
    static Vec facePoint(Box, Face, Pos, const Player&, const PlanRequest&);
    static std::optional<Placement> find(World&, const Player&, const Stack&, const PlanRequest&);
};
bool validStack(const Stack&, const Config::Blocks&);
bool unfavorable(const Stack&, const Config::Blocks&);


std::optional<Stack> selectStack(std::span<const Stack>, const Config::Blocks&, int reserve, bool inventory=false, int preferred=-1);
}
