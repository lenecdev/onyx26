#include "runtime.hpp"
#include "onyx/jni.hpp"
#include <mutex>

namespace onyx::gameplay::scaffold {
namespace {

struct FrameScope {
    LocalFrame frame;
    explicit FrameScope(Api& g):frame(g.env,96) {if(!frame) {check(g.env);throw std::runtime_error("Scaffold JNI frame allocation failed");}}
};
Vec vector(Api& g,jobject v) {return {g.call<double>("vx",v),g.call<double>("vy",v),g.call<double>("vz",v)};}
Box box(Api& g,jobject b) {return {{g.call<double>("minX",b),g.call<double>("minY",b),g.call<double>("minZ",b)},
    {g.call<double>("maxX",b),g.call<double>("maxY",b),g.call<double>("maxZ",b)}};}
Pos position(Api& g,jobject p) {return {g.call<int>("scX",p),g.call<int>("scY",p),g.call<int>("scZ",p)};}
jobject object(Api& g,Vec v) {return g.call("vec",v.x,v.y,v.z);}
jobject object(Api& g,Pos p) {return g.call("scPos",p.x,p.y,p.z);}
Input readInput(Api& g,jobject v) {
    if(!v)return {};
    return {g.call<bool>("inputForward",v),g.call<bool>("inputBackward",v),g.call<bool>("inputLeft",v),
        g.call<bool>("inputRight",v),g.call<bool>("inputJump",v),g.call<bool>("inputShift",v),g.call<bool>("inputSprint",v)};
}
jobject object(Api& g,Input v) {return g.call("input",v.forward,v.backward,v.left,v.right,v.jump,v.sneak,v.sprint);}



std::mutex readoutLock;
Readout published;
void publish(int blocks,const std::optional<Stack>& stack,float bps) {
    std::lock_guard lock(readoutLock);
    ++published.serial;published.blocks=blocks;published.bps=bps;
    if(stack && !stack->blockId.empty())published.block=stack->blockId;
}
std::string identifier(Api& g,jobject text) {


    std::string result;
    for(char16_t c:g.string(text)) {if(c>127)throw std::runtime_error("Invalid block identifier");result.push_back(static_cast<char>(c));}
    return result;
}
}
Readout readout() {std::lock_guard lock(readoutLock);return published;}
Block NativeWorld::block(Pos p) {
    if(auto it=cache_.find(p);it!=cache_.end())return it->second;
    FrameScope frame(g_);auto pos=object(g_,p);Block result;
    result.loaded=g_.call<bool>("scLoaded",pos);
    if(result.loaded) {
        auto state=g_.call("scState",pos);
        result.air=g_.call<bool>("scAir",state);result.replaceable=g_.call<bool>("scReplaceable",state);
        result.fluid=!g_.call<bool>("scFluidEmpty",state);result.supportsCenter=g_.call<bool>("scSupport",state,pos);
        const auto shapes=[&](const char* name) {
            std::vector<Box> out;auto iterator=g_.call("iterator",g_.call(name,state,pos,player_));
            while(g_.call<bool>("hasNext",iterator)) {
                FrameScope local(g_);auto shape=box(g_,g_.call("next",iterator));
                if(!shape.valid())throw std::runtime_error("Invalid Minecraft voxel shape");
                out.push_back(shape);
            }
            return out;
        };
        result.collision=shapes("scCollision");result.outline=shapes("scOutline");
    }
    cache_.emplace(p,result);return result;
}
std::optional<Hit> NativeWorld::trace(Vec eyes,Aim aim,double reach) {return traceImpl(eyes,aim,reach,false);}
std::optional<Hit> NativeWorld::traceCollision(Vec eyes,Aim aim,double reach) {return traceImpl(eyes,aim,reach,true);}
std::optional<Hit> NativeWorld::traceImpl(Vec eyes,Aim aim,double reach,bool collision) {
    if(!eyes.finite() || !std::isfinite(aim.yaw) || !std::isfinite(aim.pitch) || !std::isfinite(reach) || reach<=0 || reach>64)return {};
    FrameScope frame(g_);
    auto hit=g_.call("blockHit",object(g_,eyes),object(g_,eyes+aim.direction()*reach),g_.call(collision?"scCollider":"outline"),g_.call("noFluid"),player_);
    if(!hit || !g_.call<bool>("isBlockHit",hit))return {};
    const int face=g_.call<int>("scHitFace",hit);
    if(face<0 || face>=static_cast<int>(faces.size()))return {};
    Hit result{position(g_,g_.call("scHitPos",hit)),static_cast<Face>(face),vector(g_,g_.call("scHitPoint",hit))};
    return result.point.finite()?std::optional<Hit>{result}:std::nullopt;
}
jobject NativeWorld::stackObject(const Stack& stack) {
    return stack.slot<0?g_.call("itemInHand",player_,g_.call("offHand"))
        :g_.call("scStack",g_.call("scInventory",player_),stack.slot);
}
jobject NativeWorld::hitObject(const Hit& hit) {return g_.call("scHit",object(g_,hit.point),static_cast<int>(hit.face),object(g_,hit.block));}
bool NativeWorld::canPlace(const Stack& stack,const Hit& hit,Pos destination) {
    if(!hit.blockHit || !hit.point.finite() || static_cast<unsigned>(hit.face)>=faces.size()
       || stack.count<=0 || stack.slot < -1 || stack.slot>=36)return false;
    FrameScope frame(g_);
    if(!g_.call<bool>("scLoaded",object(g_,destination)) || !g_.call<bool>("scLoaded",object(g_,hit.block)))return false;
    auto current=stackObject(stack),item=g_.call("scItem",current);
    if(g_.call<int>("scCount",current)<=0 || !g_.call<bool>("scBlockItem",item)
       || identifier(g_,g_.call("scBlockName",g_.call("scItemBlock",item)))!=stack.blockId)return false;
    auto hand=g_.call(stack.slot<0?"offHand":"mainHand");
    auto context=g_.call("scContext",player_,hand,current,hitObject(hit));
    if(position(g_,g_.call("scContextPos",context))!=destination || !g_.call<bool>("scContextCanPlace",context))return false;
    if(!placementMethod_.value)placementMethod_.reset(g_.env,g_.call("scPlacementMethod"));
    if(!canPlaceMethod_.value)canPlaceMethod_.reset(g_.env,g_.call("scCanPlaceMethod"));
    auto state=g_.invoke(placementMethod_,item,{context});
    return state && g_.call<bool>("booleanValue",g_.invoke(canPlaceMethod_,item,{context,state}));
}
Stack NativeWorld::stack(jobject value,int slot) {
    FrameScope frame(g_);Stack result;result.slot=slot;result.count=g_.call<int>("scCount",value);
    if(result.count<=0)return result;
    auto item=g_.call("scItem",value);result.blockItem=g_.call<bool>("scBlockItem",item);
    if(!result.blockItem)return result;
    auto block=g_.call("scItemBlock",item),state=g_.call("scDefaultState",block);
    result.blockId=identifier(g_,g_.call("scBlockName",block));
    result.standable=g_.call<bool>("scStandable",state,player_);
    result.falling=g_.call<bool>("scFalling",block);result.entityBlock=g_.call<bool>("scEntityBlock",block);
    result.solid=g_.call<bool>("scSolid",state);result.fullCube=g_.call<bool>("scFull",state);
    result.friction=g_.call<float>("scFriction",block);result.speedFactor=g_.call<float>("scSpeed",block);
    result.jumpFactor=g_.call<float>("scJumpFactor",block);result.hardness=g_.call<float>("scHardness",state);
    result.walkable=result.friction<=.6+1e-6 && result.speedFactor>=1 && result.jumpFactor>=1;
    return result;
}
Player NativeWorld::player(jobject input,Aim server) {
    FrameScope frame(g_);Player result;
    result.position=vector(g_,g_.call("position",player_));result.eyes=vector(g_,g_.call("eyes",player_));
    result.motion=vector(g_,g_.call("motion",player_));result.bounds=box(g_,g_.call("box",player_));
    result.camera={g_.call<float>("yaw",player_),g_.call<float>("pitch",player_)};result.server=server;
    result.input=readInput(g_,input);result.grounded=g_.call<bool>("ground",player_);result.flying=g_.call<bool>("flying",player_);
    result.horizontalCollision=g_.call<bool>("scHorizontalCollision",player_);result.speedEffect=g_.call<bool>("scSpeedEffect",player_);
    result.reach=g_.call<double>("scReach",player_);result.jumpPower=g_.call<float>("scJumpPower",player_);
    result.tick=static_cast<std::uint64_t>(std::max(0,g_.call<int>("tickCount",player_)));return result;
}
void Controller::configure(Api& g,Config next,jobject player) {
    if(config!=next)reset(g,player);
    config=std::move(next);
}
void Controller::reset(Api& g,jobject player,bool sync) {
    const bool held=session.holdsSlot();
    const bool stopMotion=wasActive_ && config.strafe.enabled && config.strafe.hypixel;
    ready_=wasActive_=hasRaw_=false;session.reset();++generation_;
    speedPosition_.reset();speedTime_={};
    hide(g);
    placementMethod_.reset(g.env);canPlaceMethod_.reset(g.env);



    if(player)hold_.flush(g);else hold_.drop(g.env);
    if(player && stopMotion) {
        auto motion=vector(g,g.call("motion",player));motion.x=motion.z=0;g.call<void>("setMotion",player,object(g,motion));
    }
    if(held && player && sync && g.call("mode") && g.call("connection"))g.call<void>("scSyncSlot");
}
void Controller::show(Api& g,const Pos& block) {
    g.call<void>("scShow",block.x,block.y,block.z);showing_=true;
}
void Controller::hide(Api& g) {
    if(showing_)g.call<void>("scHide");
    showing_=false;
}
void Controller::tick(Api& g,jobject player,Aim server) {
    if(!config.enabled) {if(hold_.holding())hold_.flush(g);hide(g);return;}
    if(hold_.expired())hold_.flush(g);


    if(!player || !g.call("world") || !g.call("mode")
       || (g.call<bool>("screenOpen") && (config.rotations.considerInventory || !g.call<bool>("scContainerScreen")))) {
        reset(g,player);return;
    }
    NativeWorld world(g,player,placementMethod_,canPlaceMethod_);
    Frame frame;frame.generation=generation_;frame.player=world.player(g.call("scInput",player),server);
    if(config.technique==Technique::HypixelSprint) {
        raw_=readInput(g,g.call("scRawInput"));hasRaw_=true;
        frame.player.input=raw_;
    } else if(hasRaw_)frame.player.input=raw_;
    frame.player.tick=++tick_;frame.inventoryMenu=g.call<bool>("scInventoryMenu",player) && !g.call<bool>("screenOpen");
    auto inventory=g.call("scInventory",player);frame.selectedSlot=g.call<int>("scRealSelected",inventory);
    for(int slot=0;slot<36;++slot) {FrameScope local(g);frame.inventory.push_back(world.stack(g.call("scStack",inventory,slot),slot));}
    frame.offhand=world.stack(g.call("itemInHand",player,g.call("offHand")),-1);
    const double sensitivity=g.call<double>("sensitivity")*.6+.2;
    frame.sensitivityGrid=sensitivity*sensitivity*sensitivity*(g.call<bool>("scoping",player) && g.call<bool>("firstPerson")?.15:1.2);
    session.prepare(world,frame,config,true);ready_=wasActive_=session.active();
    if(!ready_) {g.call<void>("scSyncSlot");hide(g);return;}
    const auto speedNow=std::chrono::steady_clock::now();
    float bps=0;
    if(speedPosition_) {
        const double seconds=std::chrono::duration<double>(speedNow-speedTime_).count();
        const double distance=std::hypot(frame.player.position.x-speedPosition_->x,frame.player.position.z-speedPosition_->z);


        if(seconds>.005 && seconds<.5 && distance<4 && std::isfinite(distance))bps=float(distance/seconds);
    }
    speedPosition_=frame.player.position;speedTime_=speedNow;
    publish(session.blockCount(),session.decision().stack,bps);



    if(const auto& target=session.decision().target)show(g,target->destination);
    const auto applyLook=[&] {
        if(config.rotations.correction==Correction::ChangeLook)if(auto aim=rotation()) {
            g.call<void>("yaw",player,static_cast<float>(aim->yaw));g.call<void>("pitch",player,static_cast<float>(aim->pitch));
        }
    };
    if(config.technique!=Technique::HypixelSprint)applyLook();
    execute(g,player,world);
    session.finishTick();
    if(config.technique==Technique::HypixelSprint)applyLook();


    if(config.technique==Technique::HypixelSprint && config.hypixel.blink
       && session.snapDegrees()>config.hypixel.minSnap) hold_.arm(g);
}
void Controller::swing(Api& g,jobject player,jobject hand) {


    if(config.technique==Technique::HypixelSprint && config.hypixel.silentSwing)return;
    if(config.swing==Swing::Neither)return;
    if(config.swing==Swing::Server) {g.call<void>("scSwingPacket",hand);return;}


    hideSwingPacket_=config.swing==Swing::Client;
    try {g.call<void>("swing",player,hand);} catch(...) {hideSwingPacket_=false;throw;}
    hideSwingPacket_=false;
}
void Controller::execute(Api& g,jobject player,NativeWorld& world) {
    const auto decision=session.decision();



    g.call<void>("scSyncSlot");
    if(decision.refill) {g.call<void>("scRefill",player,decision.refillFrom,decision.refillTo);return;}
    if(!decision.stack)return;
    const auto perform=[&](const Hit& hit,Pos destination,bool planned) {
        FrameScope local(g);
        auto hand=g.call(decision.offhand?"offHand":"mainHand"),stack=world.stackObject(*decision.stack);
        const int before=g.call<int>("scCount",stack);
        auto result=g.call("useOn",player,world.hitObject(hit),hand);
        bool placed=false;
        if(g.call<bool>("success",result)) {
            placed=g.call<int>("scCount",stack)!=before || (g.call<bool>("scInfinite",player) && !g.call<bool>("scReplaceable",g.call("scState",object(g,destination))));
            if(g.call<bool>("clientSwing",result))swing(g,player,hand);
            if(placed)g.call<void>("itemUsed",hand);
        } else if(!g.call<bool>("fail",result) && before>0) {
            auto used=g.call("use",player,hand);
            if(g.call<bool>("success",used)) {if(g.call<bool>("clientSwing",used))swing(g,player,hand);g.call<void>("itemUsed",hand);}
        }
        if(planned)session.placed(placed);else session.simulated(true,placed,destination);
        world.invalidate();
    };
    if(decision.canAttempt && decision.target && decision.placementRotation) {
        const auto& target=*decision.target;Hit hit{target.support,target.face,target.point};
        if(world.canPlace(*decision.stack,hit,target.destination)) {
            if(config.technique==Technique::HypixelSprint || config.rotations.timing==Timing::Normal) {



                perform(hit,target.destination,true);
            } else {
                const Aim camera{g.call<float>("yaw",player),g.call<float>("pitch",player)};
                const auto aim=*decision.placementRotation;
                const auto restore=[&] {g.call<void>("yaw",player,static_cast<float>(camera.yaw));g.call<void>("pitch",player,static_cast<float>(camera.pitch));};
                try {
                    g.call<void>("yaw",player,static_cast<float>(aim.yaw));g.call<void>("pitch",player,static_cast<float>(aim.pitch));
                    g.call<void>("scSendRotation",player,static_cast<float>(aim.yaw),static_cast<float>(aim.pitch));
                    perform(hit,target.destination,true);
                } catch(...) {auto error=std::current_exception();restore();std::rethrow_exception(error);}
                restore();
                if(config.rotations.timing==Timing::OnTick)g.call<void>("scSendRotation",player,static_cast<float>(camera.yaw),static_cast<float>(camera.pitch));
            }
        } else session.placed(false);
    }


    for(int i=0;config.technique!=Technique::HypixelSprint && i<decision.simulatedClicks;++i) {
        FrameScope local(g);
        const auto p=world.player(g.call("scInput",player),{});
        auto hit=world.trace(p.eyes,p.camera,p.reach);if(!hit)break;
        const Pos destination=adjacent(hit->block,hit->face);
        if(!session.simulationAllowed(*hit,world.canPlace(*decision.stack,*hit,destination)))break;
        if(!decision.offhand) {
            if(!session.leaseAttempt(decision.stack->slot)) {g.call<void>("scSyncSlot");break;}
            g.call<void>("scSyncSlot");
        }
        perform(*hit,destination,false);
    }
}
jobject Controller::input(Api& g,jobject player,jobject original) {
    raw_=readInput(g,original);hasRaw_=true;
    if(!ready_)return original;
    NativeWorld world(g,player,placementMethod_,canPlaceMethod_);auto p=world.player(original,{});p.tick=tick_;
    const auto result=session.input(world,p,raw_);
    if(result.motion!=p.motion)g.call<void>("setMotion",player,object(g,result.motion));
    return object(g,result.input);
}
void Controller::afterJump(Api& g,jobject player) {
    if(!ready_)return;
    NativeWorld world(g,player,placementMethod_,canPlaceMethod_);auto p=world.player(g.call("scInput",player),{});
    if(hasRaw_)p.input=raw_;
    const auto motion=session.afterJump(p);if(motion!=p.motion)g.call<void>("setMotion",player,object(g,motion));
}
bool Controller::sprint(Api& g,jobject player,bool original,bool network) {
    if(!ready_)return original;
    NativeWorld world(g,player,placementMethod_,canPlaceMethod_);auto p=world.player(g.call("scInput",player),{});
    if(hasRaw_)p.input=raw_;
    return session.sprint(original,p,network);
}
bool Controller::safeWalk(Api& g,jobject player,bool original) {
    if(!ready_)return original;
    NativeWorld world(g,player,placementMethod_,canPlaceMethod_);auto p=world.player(g.call("scInput",player),{});
    if(hasRaw_)p.input=raw_;
    return original || session.safe(world,p);
}
bool Controller::omni(Api& g,jobject player,bool original) {
    if(!ready_ || !config.sprint.enabled || config.sprint.client!=SprintMode::Force)return original;
    return original || std::abs(g.call<float>("scSideways",player))>.8f || std::abs(g.call<float>("scForward",player))>.8f;
}
}
