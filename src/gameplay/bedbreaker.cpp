#include "bedbreaker.hpp"
#include "onyx/jni.hpp"
#include <algorithm>
#include <map>
#include <mutex>

namespace onyx::gameplay::bedbreaker {
namespace {
std::mutex readoutLock;
Readout published;
void publish(bool mining,float progress) {
    std::lock_guard lock(readoutLock);
    ++published.serial;published.mining=mining;published.progress=mining?progress:0;
}
void announceBroken() {std::lock_guard lock(readoutLock);++published.serial;++published.broken;}


double weight(const Block& b) {
    return b.speed>0 && b.speed<std::numeric_limits<double>::max() ? 1/b.speed : 0;
}
struct Frame {
    LocalFrame frame;
    explicit Frame(Api& g):frame(g.env,96) { if(!frame) {check(g.env);throw std::runtime_error("BedBreaker JNI frame allocation failed");} }
};
Vec vector(Api& g,jobject v) {return {g.call<double>("vx",v),g.call<double>("vy",v),g.call<double>("vz",v)};}
Pos position(Api& g,jobject p) {return {g.call<int>("scX",p),g.call<int>("scY",p),g.call<int>("scZ",p)};}
jobject object(Api& g,Pos p) {return g.call("scPos",p.x,p.y,p.z);}
struct NativeWorld final : World {
    Api& g;
    jobject player;
    std::map<Pos,Block> cache;
    NativeWorld(Api& api,jobject p):g(api),player(p) {}
    std::vector<Pos> beds(Pos origin,int radius) override {
        Frame frame(g);std::vector<Pos> result;
        auto iterator=g.call("iterator",g.call("bbBeds",object(g,origin),radius,radius));
        while(g.call<bool>("hasNext",iterator)) {Frame local(g);result.push_back(position(g,g.call("next",iterator)));}
        return result;
    }
    Block block(Pos p) override {
        if(auto it=cache.find(p);it!=cache.end())return it->second;
        Frame frame(g);Block b;auto pos=object(g,p);
        b.loaded=g.call<bool>("scLoaded",pos);
        b.bounds={p.origin(),p.origin()+Vec{1,1,1}};
        if(b.loaded) {
            auto state=g.call("scState",pos);
            b.bed=g.call<bool>("bbBed",state);
            b.passable=g.call<bool>("scAir",state) || g.call<bool>("scReplaceable",state);
            if(b.bed)b.otherHalf=position(g,g.call("bbOtherHalf",state,pos));
            if(!b.passable) {
                auto box=g.call("bbBounds",state,pos,player);
                b.bounds={{g.call<double>("minX",box),g.call<double>("minY",box),g.call<double>("minZ",box)},
                          {g.call<double>("maxX",box),g.call<double>("maxY",box),g.call<double>("maxZ",box)}};
                auto inventory=g.call("scInventory",player);
                const int selected=g.call<int>("scRealSelected",inventory);
                b.tool=selected;
                const auto score=[&](int slot) {
                    Frame local(g);auto stack=g.call("scStack",inventory,slot);

                    double strength=g.call<bool>("bbPickaxe",stack) && !g.call<bool>("bbCanHarvest",stack,state)
                        ? 1.0 : g.call<float>("bbStrength",stack,state);
                    if(strength>1) {int efficiency=g.call<int>("bbEfficiency",stack);if(efficiency>0)strength+=efficiency*efficiency+1;}
                    return strength;
                };
                double strength=score(selected);
                for(int slot=0;slot<9;++slot) {double s=score(slot);if(s>strength) {strength=s;b.tool=slot;}}
                const double hardness=g.call<float>("bbHardness",state,pos);
                b.speed=hardness<0?-1:hardness==0?std::numeric_limits<double>::max():strength/hardness;
            }
        }
        cache.emplace(p,b);return b;
    }
};
}
Readout readout() {std::lock_guard lock(readoutLock);return published;}
void Controller::configure(Api& g,BedBreakerSnapshot value,jobject player) {
    if(config!=value) {stop(g,player);priority={};}
    config=value;
}
void Controller::stop(Api& g,jobject player) {
    const bool mining=digging.has_value();
    next.reset();bed.reset();digging.reset();lastTarget.reset();aim.reset();hideSwingPacket=false;
    if(player && g.call("mode")) {
        if(mining)g.call<void>("bbStop");
        if(previousSlot>=0) {
            g.call<void>("bbSelect",player,previousSlot);

            if(g.call("connection"))g.call<void>("scSyncSlot");
        }
    }
    previousSlot=-1;
    publish(false,0);
}
void Controller::reset(Api& g,jobject player) {
    stop(g,player);priority={};ownBeds.clear();gameStarted=false;scanCenter.reset();scanAt=0;
    runBed.reset();runTarget.reset();runDone=runTargetWeight=runRemaining=0;
}
void Controller::prepare(Api& g,jobject player,bool blocked,bool auraEnabled,bool auraTarget) {
    if(!config.enabled || blocked || !player || !g.call("world") || !g.call("mode")
       || g.call<bool>("screenOpen") || !g.call<bool>("alive",player) || g.call<bool>("spectator",player)) {
        stop(g,player);priority={};return;
    }
    NativeWorld world(g,player);


    if(runBed) {
        const auto b=world.block(*runBed);
        if(b.loaded && !b.bed) {
            if(runTarget==runBed)announceBroken();
            runBed.reset();runTarget.reset();runDone=runTargetWeight=runRemaining=0;
        }
    }
    const auto now=g.call<jlong>("nanoTime");
    if(priority.yield(config.prioritizeKillAura,auraEnabled,auraTarget,now)) {stop(g,player);return;}
    const auto origin=Pos::containing(vector(g,g.call("position",player)));
    if(!origin) {stop(g,player);return;}
    static const std::set<Pos> none;
    next=plan(world,vector(g,g.call("eyes",player)),*origin,config.range,bed,digging,config.ignoreOwnBed?ownBeds:none);
    if(!next) {stop(g,player);return;}
    if(runBed!=next->bed) {runBed=next->bed;runTarget.reset();runDone=0;}

    if(runTarget && *runTarget!=next->target && world.block(*runTarget).passable)runDone+=runTargetWeight;
    runTarget=next->target;runTargetWeight=weight(next->block);
    runRemaining=runTargetWeight+(next->target!=next->bed ? weight(world.block(next->bed)) : 0);
}
void Controller::mine(Api& g,jobject player,Aim server) {
    if(!next)return;
    const auto target=next->target;
    const Vec eyes=vector(g,g.call("eyes",player));
    const Aim rotation=Aim::toward(eyes,next->block.bounds.clamp(eyes),server);
    const auto now=g.call<jlong>("nanoTime");
    if(config.keepRotation || lastTarget!=target) {aim=rotation;flickStarted=now;}
    else if(now-flickStarted>=10'000'000)aim.reset();
    Face face=Face::Up;
    auto start=g.call("vec",eyes.x,eyes.y,eyes.z);
    const Vec end=eyes+rotation.direction()*(config.range+1);
    auto hit=g.call("blockHit",start,g.call("vec",end.x,end.y,end.z),g.call("outline"),g.call("noFluid"),player);
    if(hit && g.call<bool>("isBlockHit",hit) && position(g,g.call("scHitPos",hit))==target)
        face=static_cast<Face>(g.call<int>("scHitFace",hit));
    else {
        double nearest=std::numeric_limits<double>::infinity();
        for(Face f:scaffold::faces) {
            Frame frame(g);auto p=object(g,scaffold::adjacent(target,f));
            if(!g.call<bool>("scLoaded",p) || !g.call<bool>("scAir",g.call("scState",p)))continue;
            const double d=(target.center()+scaffold::normal(f)*.5-eyes).lengthSquared();
            if(d<nearest) {nearest=d;face=f;}
        }
    }
    auto inventory=g.call("scInventory",player);
    const int current=g.call<int>("scRealSelected",inventory);
    if(current!=next->block.tool) {
        if(previousSlot<0)previousSlot=current;
        g.call<void>("bbSelect",player,next->block.tool);
    }
    bed=next->bed;digging=target;lastTarget=target;
    g.call<bool>("bbMine",object(g,target),static_cast<int>(face));
    const double broken=std::clamp(static_cast<double>(g.call<float>("bbProgress",object(g,target))),0.0,1.0);
    const double total=runDone+runRemaining;
    publish(true,static_cast<float>(total>0 ? std::clamp((runDone+runTargetWeight*broken)/total,0.0,1.0) : 1.0));
    auto hand=g.call("mainHand");
    if(config.swing==2)g.call<void>("scSwingPacket",hand);
    else if(config.swing!=3) {
        hideSwingPacket=config.swing==1;
        try {g.call<void>("swing",player,hand);}catch(...) {hideSwingPacket=false;throw;}
        hideSwingPacket=false;
    }
}
void Controller::receive(Api& g,jobject packet) {
    auto text=g.call("bbChat",packet);
    if(!text)return;
    const auto message=g.string(text);
    if(message.find(u"Protect your bed and destroy the enemy bed")!=std::u16string::npos
       || message.find(u"Destroy the enemy bed and then eliminate them")!=std::u16string::npos)gameStarted=true;
}
void Controller::teleported(Api& g,jobject player) {
    if(!gameStarted || !player)return;
    gameStarted=false;scanCenter=Pos::containing(vector(g,g.call("position",player)));
    scanAt=g.call<jlong>("nanoTime")+3'000'000'000;
}
void Controller::track(Api& g) {
    if(!scanCenter || !g.call("world") || g.call<jlong>("nanoTime")<scanAt)return;
    auto iterator=g.call("iterator",g.call("bbBeds",object(g,*scanCenter),35,15));
    while(g.call<bool>("hasNext",iterator)) {Frame frame(g);ownBeds.insert(position(g,g.call("next",iterator)));}
    scanCenter.reset();
}
}
