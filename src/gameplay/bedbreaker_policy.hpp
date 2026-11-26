#pragma once
#include "scaffold/geometry.hpp"
#include <set>

namespace onyx::gameplay::bedbreaker {
using scaffold::Pos;
using scaffold::Vec;
using scaffold::Box;
using scaffold::Aim;
using scaffold::Face;
struct Block {
    bool loaded{}, bed{}, passable{};
    Box bounds{};
    std::optional<Pos> otherHalf;
    double speed{};
    int tool{};
};
struct World {
    virtual ~World() = default;
    virtual Block block(Pos pos) = 0;
    virtual std::vector<Pos> beds(Pos origin,int radius) = 0;
};
struct Plan { Pos bed, target; Block block; };
inline std::optional<Plan> plan(World& world, Vec eyes, Pos origin, double range,
        std::optional<Pos> currentBed, std::optional<Pos> digging, const std::set<Pos>& ignored) {
    const double reachSq=range*range;
    const auto valid=[&](Pos p, const Block& b) {
        return b.loaded && b.bed && !ignored.contains(p) && b.bounds.distanceSquared(eyes)<=reachSq;
    };
    std::optional<Pos> bed;
    if(currentBed && valid(*currentBed,world.block(*currentBed)))bed=currentBed;
    if(!bed) {
        double distance=std::numeric_limits<double>::infinity();
        const int r=static_cast<int>(std::ceil(range));
        for(Pos p:world.beds(origin,r)) {
            auto b=world.block(p);
            if(!valid(p,b))continue;
            const double d=b.bounds.distanceSquared(eyes);
            if(d<distance) {distance=d;bed=p;}
        }
    }
    if(!bed)return {};
    auto bedBlock=world.block(*bed);
    bool exposed=false,currentCover=false;
    std::optional<Pos> cover;
    double speed=-1,distance=std::numeric_limits<double>::infinity();
    std::vector<Pos> halves{*bed};
    if(bedBlock.otherHalf && world.block(*bedBlock.otherHalf).bed)halves.push_back(*bedBlock.otherHalf);
    for(Pos half:halves)for(Face face:{Face::Up,Face::North,Face::East,Face::South,Face::West}) {
        const Pos p=scaffold::adjacent(half,face);auto b=world.block(p);
        if(!b.loaded)continue;
        if(b.passable) {exposed=true;continue;}
        const double d=b.bounds.distanceSquared(eyes);
        if(b.bed || d>reachSq || b.speed<=0)continue;
        if(digging==p)currentCover=true;
        if(b.speed>speed || (b.speed==speed && d<distance)) {speed=b.speed;distance=d;cover=p;}
    }
    const auto target=exposed?bed:currentCover?digging:cover;
    if(!target)return {};
    return Plan{*bed,*target,world.block(*target)};
}


struct Priority {
    std::optional<std::int64_t> lastTarget;
    bool yield(bool prioritize, bool auraEnabled, bool hasTarget, std::int64_t now) {
        if(!prioritize || !auraEnabled) {lastTarget.reset();return false;}
        if(hasTarget)lastTarget=now;
        return lastTarget && now-*lastTarget<400'000'000;
    }
};
}
