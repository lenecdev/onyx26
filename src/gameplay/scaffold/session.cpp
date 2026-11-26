#include "session.hpp"

namespace onyx::gameplay::scaffold {
void Session::reset() {
    generation_.reset();tick_.reset();planner_.reset();techniques_.reset();features_.reset();
    rotation_.reset();hypixel_.reset();clicks_.reset();clock_.reset();tower_.reset();slot_.reset();
    decision_={};line_.reset();edge_.reset();player_={};refillCooldown_=0;outcomeRecorded_=false;
    publishedSlot_=-1;autoSlot_=-1;selectedSlot_=-1;rawSlotChanged_=false;hypixelY_.reset();
}
const Decision& Session::prepare(World& world,const Frame& frame,const Config& config,bool deferInput) {
    if(!config.enabled || !frame.available || frame.screenOpen || frame.packetBacklog
       || !Pos::containing(frame.player.position) || !frame.player.eyes.finite() || !frame.player.motion.finite()
       || !frame.player.bounds.valid() || frame.selectedSlot<0 || frame.selectedSlot>8
       || !std::isfinite(frame.player.camera.yaw) || !std::isfinite(frame.player.camera.pitch)
       || !std::isfinite(frame.player.server.yaw) || !std::isfinite(frame.player.server.pitch)
       || !std::isfinite(frame.player.reach) || frame.player.reach<=0 || frame.player.reach>64) {
        reset();config_=config;decision_.movement={frame.player.input,frame.player.motion};return decision_;
    }
    if(!generation_ || *generation_!=frame.generation || config_!=config
       || (tick_ && frame.player.tick<*tick_)) {
        reset();config_=config;generation_=frame.generation;publishedSlot_=frame.selectedSlot;
        features_.configure(config_,random_);
        rotation_.reset(frame.player.camera);hypixel_.reset(frame.player.camera);
    }
    if(tick_ && *tick_==frame.player.tick)return decision_;
    tick_=frame.player.tick;player_=frame.player;outcomeRecorded_=false;decision_={};
    selectedSlot_=frame.selectedSlot;rawSlotChanged_=slot_.observe(selectedSlot_);
    features_.begin(player_);hypixel_.begin(player_);
    const bool hypixel=config.technique==Technique::HypixelSprint;
    if(hypixel && config.hypixel.keepY && !hypixelY_) {
        if(const auto position=Pos::containing(player_.position))hypixelY_=position->y-1;
    } else if(!hypixel || !config.hypixel.keepY) hypixelY_.reset();


    tower_.tick(config.tower,player_.grounded,player_.input.jump,player_.motion.y);
    std::vector<Stack> hotbar,inventory;
    for(const auto& stack:frame.inventory) {
        if(stack.slot>=0 && stack.slot<=8)hotbar.push_back(stack);
        else if(stack.slot>=9 && stack.slot<36)inventory.push_back(stack);
    }
    const auto held=std::find_if(hotbar.begin(),hotbar.end(),[&](const Stack& s){return s.slot==frame.selectedSlot;});
    if(held!=hotbar.end() && validStack(*held,config.blocks)) {decision_.stack=*held;slot_.reset();}
    else if(validStack(frame.offhand,config.blocks)) {decision_.stack=frame.offhand;decision_.offhand=true;slot_.reset();}
    else if(config.autoBlock.enabled) {



        decision_.stack=selectStack(hotbar,config.blocks,config.autoBlock.reserveCount,false,autoSlot_);
        if(!decision_.stack) {slot_.reset();autoSlot_=-1;}



        else {
            autoSlot_=decision_.stack->slot;
            if(config.autoBlock.alwaysHold && !rawSlotChanged_)
                slot_.select(decision_.stack->slot,selectedSlot_);
        }
    }
    else slot_.reset();
    int blockCount=validStack(frame.offhand,config.blocks)?frame.offhand.count:0;
    for(const auto& stack:hotbar)if(validStack(stack,config.blocks) && (config.autoBlock.enabled || stack.slot==frame.selectedSlot))
        blockCount+=std::min(stack.count,std::numeric_limits<int>::max()-blockCount);
    if(refillCooldown_>0)--refillCooldown_;
    else if(!decision_.stack && config.autoBlock.enabled && frame.inventoryMenu) {
        if(const auto refill=selectStack(inventory,config.blocks,0,true)) {
            decision_.refill=true;decision_.refillFrom=refill->slot;decision_.refillTo=frame.selectedSlot;
            for(int slot=0;slot<=8;++slot) {
                const auto stack=std::find_if(hotbar.begin(),hotbar.end(),[&](const Stack& s){return s.slot==slot;});
                if(stack==hotbar.end() || stack->count==0) {decision_.refillTo=slot;break;}
            }
            slot_.reset();features_.pauseForRefill();refillCooldown_=2;
        }
    }
    line_=planner_.movementLine(world,player_);edge_=line_?planner_.edge(world,player_,*line_):std::nullopt;
    Vec predicted=!hypixel && line_?planner_.predict(world,player_,*line_,config.prediction):player_.position;
    const auto position=Pos::containing(predicted);
    std::optional<Pos> base;
    if(position) {
        if(hypixel) {
            base=position->offset(0,-1,0);
            if(config.hypixel.keepY && hypixelY_)base->y=*hypixelY_;
        } else base=features_.targetedPosition(*position,world,player_,config);
    }
    if(base && decision_.stack && !decision_.refill
       && (!hypixel || world.block(*base).air)) {
        PlanRequest request{*base,predicted,line_};
        request.down=features_.down(world,player_,config,false);request.facingAway=request.down;
        request.randomX=random_.unitDouble();request.randomY=random_.unitDouble();request.randomZ=random_.unitDouble();
        decision_.target=techniques_.target(world,player_,*decision_.stack,config,request);
    }
    auto aim=techniques_.rotation(world,player_,config,decision_.target);
    if(features_.doNotAim(config)) {
        aim=config.normal.telly.jumpAim==JumpAim::LookDown
            ?std::optional<Aim>{{roundEven(player_.camera.yaw/45)*45,std::max(45.,player_.camera.pitch)}}:std::nullopt;
    }
    if(config.technique==Technique::HypixelSprint) {
        if(decision_.target) {
            const auto searched=searchHypixel(world,player_,*decision_.target,random_.unitDouble());
            if(searched.aim)hypixel_.step(*searched.aim,random_.unitDouble(),config.hypixel);
            else hypixel_.missed();
        }
        decision_.rotation=hypixel_.sent();
    } else if(features_.doNotAim(config) && config.normal.telly.jumpAim==JumpAim::FreeLook) {
        rotation_.reset(player_.camera);
    } else if(config.rotations.timing==Timing::Normal) decision_.rotation=rotation_.update(aim,player_.camera,config.rotations,frame.sensitivityGrid,random_);
    else if(config.rotations.timing==Timing::OnTickSnap) decision_.rotation=aim;





    if(config.tower.mode!=Tower::Off && config.technique!=Technique::HypixelSprint
       && player_.grounded && player_.input.jump) {
        const double yaw=player_.input.movementYaw(player_.camera.yaw);
        rotation_.rebaseYaw(yaw);
        if(decision_.rotation)decision_.rotation->yaw=yaw;
    }
    decision_.placementRotation=(config.technique==Technique::HypixelSprint || config.rotations.timing==Timing::Normal)?decision_.rotation:aim;
    const bool ready=hypixel || clock_.ready();
    if(decision_.target && decision_.stack && decision_.placementRotation && ready && !decision_.refill) {
        const Aim effective=*decision_.placementRotation;
        const auto hit=hypixel?world.trace(player_.eyes,effective,std::min(player_.reach,4.5))
            :world.trace(player_.eyes,effective,player_.reach);


        const bool matched=hit && (hypixel
            ? hit->blockHit && hit->block==decision_.target->support && hit->face==decision_.target->face
            : decision_.target->matches(*hit,config.minDistance,player_.eyes));
        if(matched
           && world.canPlace(*decision_.stack,*hit,decision_.target->destination)) {
            decision_.target->point=hit->point;
            decision_.canAttempt=true;
        } else if(config.technique==Technique::Expand || features_.down(world,player_,config,false)) {
            const auto& target=*decision_.target;
            if((target.point-player_.eyes).lengthSquared()<=player_.reach*player_.reach
               && world.canPlace(*decision_.stack,{target.support,target.face,target.point},target.destination))decision_.canAttempt=true;
        }
        if(config.technique==Technique::HypixelSprint && (!hypixel_.ready() || (player_.grounded && player_.input.jump)))decision_.canAttempt=false;


        if(config.tower.mode!=Tower::Off && player_.grounded && player_.input.jump)decision_.canAttempt=false;
        if(decision_.canAttempt && !decision_.offhand && decision_.stack->slot!=frame.selectedSlot && !rawSlotChanged_)
            slot_.select(decision_.stack->slot,selectedSlot_);
    }





    const int serverSlot=slot_.serverSlot(frame.selectedSlot);
    if(decision_.canAttempt && !decision_.offhand && serverSlot!=publishedSlot_)decision_.canAttempt=false;
    publishedSlot_=serverSlot;
    blockCount_=blockCount;



    aimReady_=decision_.canAttempt
        || (config.technique==Technique::HypixelSprint && hypixel_.ready());
    if(!deferInput)finishTick();
    decision_.movement=deferInput?MovementResult{player_.input,player_.motion}:input(world,player_,player_.input);


    decision_.simulatedClicks=hypixel?0:clicks_.tick(config.attempts,random_);


    decision_.suppressCombat=decision_.rotation.has_value() || slot_.held() || decision_.refill;
    return decision_;
}
void Session::finishTick() {
    if(config_.technique!=Technique::HypixelSprint || !active())return;
    hypixel_.finish(player_);
    decision_.rotation=hypixel_.sent();
}
MovementResult Session::input(World& world,const Player& player,Input original) {
    auto p=player;p.input=original;


    line_=planner_.movementLine(world,p);
    auto input=techniques_.breezily(world,p,original,p.tick,config_,random_);
    auto result=features_.movement(world,p,input,blockCount_,aimReady_,line_,config_,random_);
    if(decision_.refill) {result.input.stop();result.input.sneak=true;}
    if(decision_.rotation && config_.rotations.correction==Correction::Silent && result.input.moving()) {
        const auto raw=result.input;
        result.input=config_.technique==Technique::HypixelSprint
            ?nearestInput(raw.movementYaw(p.camera.yaw),decision_.rotation->yaw,raw)
            :rotateInput(raw,p.camera.yaw-decision_.rotation->yaw);
    }
    if(config_.technique==Technique::HypixelSprint && config_.hypixel.sneak) {
        const auto delay=std::clamp(config_.hypixel.sneakDelay,0,25);
        if(p.tick%static_cast<std::uint64_t>(delay+1)==0)result.input.sneak=true;
    }
    return result;
}
bool Session::simulationAllowed(const Hit& hit,bool placeable) const {
    if(!config_.attempts.enabled || !hit.blockHit || !player_.input.moving())return false;
    if(config_.attempts.failedOnly)return !placeable;
    const auto pos=Pos::containing(player_.position);if(!pos)return false;
    const bool locked=config_.sameY!=SameY::Off && !features_.tellySuspended(config_)
        && !(config_.sameY==SameY::OnJump && features_.climbing());
    if(locked)return hit.block.y==features_.placementY() && (hit.face!=Face::Up || !placeable);
    return hit.block.y<=pos->y-1 && !(hit.block.y==pos->y-1 && hit.face==Face::Up && placeable);
}
void Session::simulated(bool performed,bool success,Pos destination) {
    clicks_.attempted(performed);
    if(success) {planner_.placed(destination,player_.position,line_,config_.prediction.enabled?edge_:std::nullopt);features_.placed(config_,random_);}
}
void Session::placed(bool success) {
    if(outcomeRecorded_ || !decision_.canAttempt || !decision_.target)return;
    outcomeRecorded_=true;decision_.canAttempt=false;
    clock_.placed(success,config_.delay,random_);hypixel_.placed(success);clicks_.attempted(success);
    if(!success)return;
    planner_.placed(decision_.target->destination,player_.position,line_,config_.prediction.enabled?edge_:std::nullopt);
    features_.placed(config_,random_);
    decision_.target.reset();
}
}
