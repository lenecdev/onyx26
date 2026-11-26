#include "gameplay/scaffold/session.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
#include <vector>

using namespace onyx::gameplay::scaffold;

namespace {
bool same(double actual,double expected) {
    return std::abs(actual-expected)<1e-9;
}

Aim rotate(HypixelState& state,Player& player,Aim target,double random,
           const Config::HypixelSprintGroup& config) {
    state.reset(player.camera);
    state.begin(player);
    return state.step(target,random,config);
}

constexpr Pos support{3,4,5};
constexpr Placement target{support,{3,5,5},Face::Up,{3.5,5,5.5},5,{}};

class ProbeWorld final:public World {
public:
    std::vector<Aim> outline;
    std::optional<Aim> matching;
    int collisionCalls{};

    Block block(Pos) override { return {}; }
    std::optional<Hit> trace(Vec,Aim aim,double reach) override {
        assert(same(reach,4.5));
        outline.push_back(aim);
        if(matching && same(aim.yaw,matching->yaw) && same(aim.pitch,matching->pitch))
            return Hit{support,Face::Up,{3.5,5,5.5}};
        return {};
    }
    std::optional<Hit> traceCollision(Vec,Aim,double) override {
        ++collisionCalls;
        return {};
    }
    bool canPlace(const Stack&,const Hit&,Pos) override { return true; }
};

constexpr Pos keepYSupport{0,7,0};
constexpr Pos keepYDestination{0,8,0};

class KeepYWorld final:public World {
public:
    int outlineCalls{};
    int collisionCalls{};

    Block block(Pos pos) override {
        if(pos!=keepYSupport)return {};
        Block result;
        result.replaceable=false;
        result.air=false;
        result.collision={{{0,0,0},{1,1,1}}};
        result.outline=result.collision;
        return result;
    }
    std::optional<Hit> trace(Vec,Aim,double reach) override {
        assert(same(reach,4.5));
        ++outlineCalls;
        return Hit{keepYSupport,Face::Up,{.5,8,.5}};
    }
    std::optional<Hit> traceCollision(Vec,Aim,double) override {
        ++collisionCalls;
        return {};
    }
    bool canPlace(const Stack&,const Hit& hit,Pos destination) override {
        return hit.block==keepYSupport && hit.face==Face::Up && destination==keepYDestination;
    }
};




class RaycastGateWorld final:public World {
public:
    int missesBeforeHit{};
    int outlineCalls{};

    Block block(Pos pos) override {
        if(pos!=keepYSupport)return {};
        Block result;
        result.replaceable=false;
        result.air=false;
        result.collision={{{0,0,0},{1,1,1}}};
        result.outline=result.collision;
        return result;
    }
    std::optional<Hit> trace(Vec,Aim,double reach) override {
        assert(same(reach,4.5));
        ++outlineCalls;
        if(missesBeforeHit>0) {--missesBeforeHit;return {};}
        return Hit{keepYSupport,Face::Up,{.5,8,.5}};
    }
    bool canPlace(const Stack&,const Hit& hit,Pos destination) override {
        return hit.block==keepYSupport && hit.face==Face::Up && destination==keepYDestination;
    }
};

Stack bridgeStack() {
    Stack stack;
    stack.slot=0;
    stack.count=64;
    stack.blockId="minecraft:stone";
    stack.blockItem=stack.standable=stack.solid=stack.fullCube=stack.walkable=true;
    return stack;
}

Player keepYPlayer(double y,std::uint64_t tick) {
    Player player;
    player.position={.5,y,.5};


    player.eyes={.5,y+1.4,.5};
    player.bounds={{.2,y,.2},{.8,y+1.8,.8}};
    player.camera={90,0};
    player.server={90,0};
    player.reach=4.5;
    player.tick=tick;
    return player;
}

Player raycastPlayer() {
    Player player;
    player.camera={90,0};
    player.input.forward=true;
    player.eyes={0,1.62,0};
    player.reach=4.5;
    return player;
}

void assertAim(Aim actual,double yaw,double pitch) {
    assert(same(actual.yaw,yaw));
    assert(same(actual.pitch,pitch));
}
}

int main() {
    {
        Config::Blocks rules;
        Stack stone;stone.slot=1;stone.count=64;stone.blockId="minecraft:stone";
        stone.blockItem=stone.standable=stone.solid=stone.fullCube=stone.walkable=true;stone.hardness=1.5;
        for(const char* id:{"minecraft:ice","minecraft:packed_ice","minecraft:blue_ice"}) {
            auto ice=stone;ice.slot=4;ice.blockId=id;ice.count=16;ice.friction=.98;ice.walkable=false;ice.hardness=.5;
            std::array stacks{stone,ice};
            assert(selectStack(stacks,rules,10,false,stone.slot)->slot==ice.slot);
            assert(selectStack(stacks,rules,0,true)->slot==ice.slot);
            stacks[1].count=10;assert(selectStack(stacks,rules,10)->slot==stone.slot);
            stacks[1]=ice;rules.disallowed.push_back(id);assert(selectStack(stacks,rules,0)->slot==stone.slot);rules.disallowed.clear();
            rules.unfavorable.push_back(id);assert(selectStack(stacks,rules,0)->slot==stone.slot);rules.unfavorable.pop_back();
            stacks[1].count=0;assert(selectStack(stacks,rules,0)->slot==stone.slot);
            stacks[0]=ice;stacks[0].slot=1;stacks[0].count=64;stacks[1]=ice;
            assert(selectStack(stacks,rules,10,false,ice.slot)->slot==ice.slot);
        }
    }

    Config profile;
    assert(same(profile.hypixel.rotationSpeed,10));
    assert(profile.hypixel.keepY);
    assert(profile.hypixel.silentSwing);
    assert(profile.hypixel.sneak);
    assert(profile.hypixel.sneakDelay==15);
    assert(!profile.attempts.enabled);


    Player player;
    player.camera={0,0};
    Config::HypixelSprintGroup rotationConfig=profile.hypixel;
    rotationConfig.rotationSpeed=2;
    HypixelState state;
    auto sent=rotate(state,player,{150,50},.5,rotationConfig);
    assert(same(sent.yaw,150));
    assert(same(sent.pitch,50));
    assert(state.ready());

    rotationConfig.rotationSpeed=.5;
    sent=rotate(state,player,{150,50},.5,rotationConfig);
    assert(same(sent.yaw,150));
    assert(same(sent.pitch,73.5));
    assert(state.ready());


    player.camera={179,0};
    sent=rotate(state,player,{-179,83},.5,rotationConfig);
    assert(same(sent.yaw,-179));
    assert(same(sent.pitch,83));


    rotationConfig.rotationSpeed=10;
    sent=rotate(state,player,{42,100},0,rotationConfig);
    assert(same(sent.yaw,42));
    assert(same(sent.pitch,100));


    const auto repeated=state.step({10,10},.25,rotationConfig);
    assert(same(repeated.yaw,sent.yaw));
    assert(same(repeated.pitch,sent.pitch));



    ProbeWorld grid;
    const auto none=searchHypixel(grid,raycastPlayer(),target,.25);
    assert(!none.aim);
    assert(none.exhausted);
    assert(grid.collisionCalls==0);
    assert(grid.outline.size()==121*19);
    assertAim(grid.outline[0],90.25,50);
    assertAim(grid.outline[18],90.25,86);
    assertAim(grid.outline[19],93.25,50);
    assertAim(grid.outline[37],93.25,86);
    assertAim(grid.outline[38],87.25,50);



    ProbeWorld accepted;
    accepted.matching=Aim{135.25,50};
    const auto found=searchHypixel(accepted,raycastPlayer(),target,.25);
    assert(found.aim);
    assertAim(*found.aim,135.25,50);
    assert(accepted.outline.size()==552);
    assert(accepted.collisionCalls==0);




    HypixelState noHitState;
    rotationConfig.rotationSpeed=.5;
    noHitState.reset(raycastPlayer().camera);
    auto noHitPlayer=raycastPlayer();
    noHitState.begin(noHitPlayer);
    const auto beforeMiss=noHitState.step({135.25,50},.5,rotationConfig);
    noHitState.finish(noHitPlayer);
    noHitState.begin(noHitPlayer);
    noHitState.missed();
    assertAim(noHitState.sent(),beforeMiss.yaw,beforeMiss.pitch);
    assert(!noHitState.ready());



    ProbeWorld fallback;
    fallback.matching=Aim{90.25,50};
    const auto recovered=searchHypixel(fallback,raycastPlayer(),target,.25);
    assert(recovered.aim);
    assertAim(*recovered.aim,90.25,50);
    assert(recovered.exhausted);
    assert(fallback.outline.size()==121*19);



    HotbarLease lease;
    lease.select(5,0);
    assert(lease.held());
    for(int tick=0;tick<100;++tick) {
        assert(!lease.observe(0));
        assert(lease.serverSlot(0)==5);
    }
    assert(lease.observe(1));
    assert(!lease.held());
    assert(lease.serverSlot(1)==1);
    lease.select(1,1);
    assert(!lease.held());





    Config keepYConfig;
    keepYConfig.enabled=true;
    keepYConfig.technique=Technique::HypixelSprint;
    keepYConfig.edgeSafety=false;
    keepYConfig.hypixel.keepY=true;
    Frame keepYFrame;
    keepYFrame.generation=77;
    keepYFrame.selectedSlot=0;
    keepYFrame.inventory={bridgeStack()};
    KeepYWorld keepYWorld;
    Session keepYSession;
    keepYSession.seed(7);

    keepYFrame.player=keepYPlayer(10,1);
    const auto& firstKeepY=keepYSession.prepare(keepYWorld,keepYFrame,keepYConfig,true);
    assert(firstKeepY.target);
    assert(firstKeepY.target->destination==keepYDestination);

    keepYFrame.player=keepYPlayer(11,2);
    const auto& secondKeepY=keepYSession.prepare(keepYWorld,keepYFrame,keepYConfig,true);
    assert(secondKeepY.target);
    assert(secondKeepY.target->destination==keepYDestination);
    assert(keepYWorld.outlineCalls>0);
    assert(keepYWorld.collisionCalls==0);



    Config followPlayerY=keepYConfig;
    followPlayerY.hypixel.keepY=false;
    Session followPlayerYSession;
    followPlayerYSession.seed(7);
    keepYFrame.player=keepYPlayer(11,1);
    const auto& followingY=followPlayerYSession.prepare(keepYWorld,keepYFrame,followPlayerY,true);
    assert(!followingY.target);





    Config raycastGateConfig=keepYConfig;
    raycastGateConfig.hypixel.keepY=false;
    RaycastGateWorld raycastGateWorld;
    Session raycastGateSession;
    raycastGateSession.seed(11);
    Frame raycastGateFrame;
    raycastGateFrame.generation=91;
    raycastGateFrame.selectedSlot=0;
    raycastGateFrame.inventory={bridgeStack()};
    raycastGateFrame.player=keepYPlayer(9,1);
    const auto& validRaycast=raycastGateSession.prepare(raycastGateWorld,raycastGateFrame,raycastGateConfig,true);
    assert(validRaycast.target);
    assert(validRaycast.canAttempt);
    raycastGateSession.finishTick();

    raycastGateWorld.missesBeforeHit=121*19;
    raycastGateWorld.outlineCalls=0;
    raycastGateFrame.player=keepYPlayer(9,2);
    const auto& staleRaycast=raycastGateSession.prepare(raycastGateWorld,raycastGateFrame,raycastGateConfig,true);
    assert(staleRaycast.target);
    assert(raycastGateWorld.outlineCalls==121*19+1);
    assert(!staleRaycast.canAttempt);

    std::cout << "scaffold Watchdog3 profile checks passed\n";
}
