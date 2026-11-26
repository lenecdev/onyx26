#include "planner.hpp"
#include <limits>

namespace onyx::gameplay::scaffold {
namespace {
bool includes(const std::vector<std::string>& values, const std::string& value) {
    return std::find(values.begin(),values.end(),value)!=values.end();
}
bool better(const Support& a, const Support& b) {
    if(a.surfaceDelta+.001<b.surfaceDelta) return true;
    if(b.surfaceDelta+.001<a.surfaceDelta) return false;
    if(a.overlap>b.overlap+.02) return true;
    if(b.overlap>a.overlap+.02) return false;
    return a.distance<b.distance;
}
Vec rotateHorizontal(Vec v, double radians) {
    const double c=std::cos(radians),s=std::sin(radians);
    return {v.x*c+v.z*s,v.y,v.z*c-v.x*s};
}
}
bool validStack(const Stack& s, const Config::Blocks& c) {
    return s.count>0 && s.blockItem && s.standable && !s.falling && !s.blockId.empty() && !includes(c.disallowed,s.blockId);
}
bool unfavorable(const Stack& s, const Config::Blocks& c) {
    return s.friction>.6 || s.speedFactor<1 || s.jumpFactor<1 || s.entityBlock || !s.fullCube || includes(c.unfavorable,s.blockId);
}
std::optional<Stack> selectStack(std::span<const Stack> stacks, const Config::Blocks& c, int reserve, bool inventory, int preferred) {
    std::optional<Stack> best;
    bool aboveReserve=false;
    const auto score=[&](const Stack& s) {





        const double hardness=std::isfinite(s.hardness)?s.hardness:0;
        const double hardnessDistance=std::abs(hardness-1.7);


        const bool ice=(s.blockId=="minecraft:ice" || s.blockId=="minecraft:packed_ice" || s.blockId=="minecraft:blue_ice")
            && !includes(c.unfavorable,s.blockId);
        return std::tuple{ice,!unfavorable(s,c),s.solid,s.fullCube,s.walkable,
            -(hardness>=.8 && hardness<=2?0:hardnessDistance),
            s.slot>=0 && s.slot==preferred,
            inventory?-s.count:s.count,-hardnessDistance,-s.slot};
    };
    for(const auto& s:stacks) {
        if(!validStack(s,c)) continue;
        const bool enough=s.count>reserve;
        if(!inventory && aboveReserve && !enough) continue;
        if(!best || (!inventory && enough && !aboveReserve) || score(s)>score(*best)) {
            best=s; aboveReserve=enough;
        }
    }
    return best;
}
void Planner::reset() {
    placed_.clear(); previousSupport_.reset(); direction_.reset(); placementOffsets_.clear();
}
void Planner::placed(Pos pos, Vec player, const std::optional<Line>& line, const std::optional<Vec>& fallOff) {
    if(placed_.empty() || placed_.back()!=pos) {
        if(placed_.size()==4) placed_.pop_front();
        placed_.push_back(pos);
    }
    if(line && fallOff && player.finite() && fallOff->finite()) {
        const double angle=std::atan2(line->direction.z,line->direction.x);
        if(placementOffsets_.size()==4) placementOffsets_.pop_front();
        placementOffsets_.push_back(rotateHorizontal(player-*fallOff,angle));
    }
}
std::optional<Support> Planner::support(World& world, const Player& player) {
    if(!player.bounds.valid()) return {};
    const std::array xs{player.bounds.min.x,player.position.x,player.bounds.max.x};
    const std::array zs{player.bounds.min.z,player.position.z,player.bounds.max.z};
    std::vector<Support> candidates;


    for(double x:xs) for(double z:zs) for(double drop:{.0001,1.}) {
        auto pos=Pos::containing({x,player.bounds.min.y-drop,z});
        if(!pos || std::any_of(candidates.begin(),candidates.end(),[&](const Support& s){return s.block==*pos;})) continue;
        const Block block=world.block(*pos);
        if(!block.loaded) continue;
        Support candidate{*pos,std::numeric_limits<double>::infinity(),0,(pos->center()-player.position).horizontalSquared()};
        for(const Box& shape:block.collision) {
            if(!shape.valid()) continue;
            const Box box=shape.moved(pos->origin());
            const double x=std::min(box.max.x,player.bounds.max.x)-std::max(box.min.x,player.bounds.min.x);
            const double z=std::min(box.max.z,player.bounds.max.z)-std::max(box.min.z,player.bounds.min.z);
            if(x<=0 || z<=0 || box.max.y>player.bounds.min.y+.001) continue;
            const double delta=std::abs(player.bounds.min.y-box.max.y);
            if(delta+.001<candidate.surfaceDelta) {candidate.surfaceDelta=delta;candidate.overlap=x*z;}
            else if(std::abs(delta-candidate.surfaceDelta)<=.001) candidate.overlap+=x*z;
        }


        if(std::isfinite(candidate.surfaceDelta) && candidate.surfaceDelta<=1.001 && candidate.overlap>0) candidates.push_back(candidate);
    }
    if(candidates.empty()) { previousSupport_.reset(); return {}; }
    Support best=candidates.front();
    for(const auto& s:candidates) if(better(s,best)) best=s;
    const auto preferred=[&](std::optional<Pos> pos)->std::optional<Support> {
        if(!pos) return {};
        for(const auto& s:candidates) if(s.block==*pos && s.surfaceDelta<=best.surfaceDelta+.001 && s.overlap+.02>=best.overlap) return s;
        return {};
    };
    if(auto recent=preferred(placed_.empty()?std::nullopt:std::optional<Pos>{placed_.back()})) best=*recent;
    else if(auto previous=preferred(previousSupport_)) best=*previous;
    previousSupport_=best.block;
    return best;
}
std::optional<Line> Planner::movementLine(World& world, const Player& player) {
    if(!player.input.moving() || !player.position.finite()) return {};
    const double yaw=player.input.movementYaw(player.camera.yaw);
    if(!direction_ || std::abs(wrap(yaw-*direction_))>30) direction_=wrap(roundEven(yaw/45)*45);
    const Vec direction=Aim{*direction_,0}.direction();
    const auto current=support(world,player);
    if(!current) return {};
    Vec anchor=player.position;
    if(placed_.size()>=2) {
        const Vec a=placed_[placed_.size()-2].center(),b=placed_.back().center();
        const Vec delta=(b-a).horizontal().normalized();
        if(delta.dot(direction)>=.5) anchor=Line{(a+b)*.5,delta}.nearest(player.position);
    }
    anchor.y=player.position.y;
    return Line{anchor,direction};
}
bool Planner::supported(World& world, Box bounds, double maxDrop) {
    if(!bounds.valid() || !std::isfinite(maxDrop) || maxDrop<=0 || maxDrop>4) return false;
    const auto lo=Pos::containing({bounds.min.x,bounds.min.y-maxDrop,bounds.min.z});
    const auto hi=Pos::containing({bounds.max.x,bounds.min.y,bounds.max.z});
    if(!lo || !hi || hi->x-lo->x>4 || hi->z-lo->z>4) return false;
    for(int x=lo->x;x<=hi->x;++x) for(int y=lo->y;y<=hi->y;++y) for(int z=lo->z;z<=hi->z;++z) {
        const Pos pos{x,y,z}; const auto block=world.block(pos);
        if(!block.loaded) continue;
        for(const Box& shape:block.collision) {
            if(!shape.valid()) continue;
            const Box box=shape.moved(pos.origin());
            if(box.max.y>bounds.min.y+1e-5 || box.max.y<bounds.min.y-maxDrop) continue;
            if(box.max.x>bounds.min.x+1e-7 && box.min.x<bounds.max.x-1e-7 && box.max.z>bounds.min.z+1e-7 && box.min.z<bounds.max.z-1e-7) return true;
        }
    }
    return false;
}
bool Planner::closeToEdge(World& world, const Player& player, Input input, double distance) {
    if(player.flying || !std::isfinite(distance)) return false;
    Vec direction=input.moving()?Aim{input.movementYaw(player.camera.yaw),0}.direction():player.motion.horizontal().normalized();
    return !supported(world,player.bounds.moved(direction*std::clamp(distance,0.,3.)));
}
std::optional<Vec> Planner::edge(World& world, const Player& player, const Line& line) {
    const Vec start=line.nearest(player.position), direction=line.direction.horizontal().normalized();
    if(direction.lengthSquared()<.5 || !start.finite()) return {};
    const Vec end=start+direction*3;
    const auto lo=Pos::containing({std::min(start.x,end.x)-.0001,player.bounds.min.y-.6,std::min(start.z,end.z)-.0001});
    const auto hi=Pos::containing({std::max(start.x,end.x)+.0001,player.bounds.min.y,std::max(start.z,end.z)+.0001});
    if(!lo || !hi)return {};
    std::vector<std::pair<double,double>> intervals;
    for(int x=lo->x;x<=hi->x;++x)for(int y=lo->y;y<=hi->y;++y)for(int z=lo->z;z<=hi->z;++z) {
        const Pos pos{x,y,z};const Block block=world.block(pos);if(!block.loaded)continue;
        for(const Box& shape:block.collision) {
            if(!shape.valid())continue;
            const Box box=shape.moved(pos.origin());
            if(box.max.y>player.bounds.min.y+1e-5 || box.max.y<player.bounds.min.y-.6)continue;
            double enter=0,exit=3;
            const auto slab=[&](double origin,double velocity,double min,double max) {
                if(std::abs(velocity)<1e-12)return origin>=min && origin<=max;
                double a=(min-origin)/velocity,b=(max-origin)/velocity;
                if(a>b)std::swap(a,b);enter=std::max(enter,a);exit=std::min(exit,b);return enter<=exit;
            };
            if(slab(start.x,direction.x,box.min.x-.0001,box.max.x+.0001)
               && slab(start.z,direction.z,box.min.z-.0001,box.max.z+.0001))intervals.emplace_back(enter,exit);
        }
    }


    std::sort(intervals.begin(),intervals.end());double covered=0;bool supportedStart=false;
    for(const auto& [enter,exit]:intervals) {
        if(enter>covered+1e-9)break;
        supportedStart=true;covered=std::max(covered,exit);
    }
    if(!supportedStart || covered>=3)return {};
    Vec result=start+direction*covered;result.y=player.position.y;return result;
}
Vec Planner::predict(World& world, const Player& player, const Line& line, const Config::Prediction& config) {
    if(!config.enabled || closeToEdge(world,player,player.input,config.edgeCutoff)) return player.position;
    const auto fallOff=edge(world,player,line);
    if(!fallOff) return player.position;
    const Vec bootstrap=*fallOff-(*fallOff-player.position).normalized()*config.startOffset;
    if(placementOffsets_.empty()) return bootstrap;
    Vec average{}; for(Vec v:placementOffsets_) average=average+v;
    average=average*(1./placementOffsets_.size());
    const Vec predicted=*fallOff+rotateHorizontal(average,-std::atan2(line.direction.z,line.direction.x));
    const double blend=config.warmup<=0?1:std::clamp(double(placementOffsets_.size())/config.warmup,0.,1.);
    return bootstrap+(predicted-bootstrap)*blend;
}
std::vector<Pos> Planner::offsets(bool down) {
    std::vector<Pos> result;
    const int radius=down?2:1;
    for(int x=-radius;x<=radius;++x) for(int z=-radius;z<=radius;++z) for(int y:{0,-1}) result.push_back({x,y,z});
    std::sort(result.begin(),result.end(),[](Pos a,Pos b){return std::tuple{a.x*a.x+a.y*a.y+a.z*a.z,a.y,a.x,a.z}<std::tuple{b.x*b.x+b.y*b.y+b.z*b.z,b.y,b.x,b.z};});
    return result;
}
Vec Planner::facePoint(Box box, Face side, Pos support, const Player& player, const PlanRequest& request) {


    Box face=box.face(side).moved(support.origin());
    if(face.max.y>=support.y+.9 && face.min.y<support.y+.6) face.min.y=support.y+.6;
    if(request.aim==FaceAim::Center) return face.center();
    face=face.trimmed();
    const Line rotation{player.eyes,player.server.direction()};
    if(request.aim==FaceAim::Random) return {face.min.x+(face.max.x-face.min.x)*request.randomX,
        face.min.y+(face.max.y-face.min.y)*request.randomY,face.min.z+(face.max.z-face.min.z)*request.randomZ};
    if(request.aim==FaceAim::Stabilized && request.line) {
        const auto intersection=planeIntersection(face,side,{player.eyes,request.line->direction});
        if(intersection) {
            Vec toward=(player.position-request.line->nearest(player.position)).horizontal().normalized();
            Vec b=player.position+toward*2;
            Box crop{{std::min(intersection->x,b.x),player.position.y-2,std::min(intersection->z,b.z)},
                     {std::max(intersection->x,b.x),player.position.y+1,std::max(intersection->z,b.z)}};
            Box cropped{{std::max(face.min.x,crop.min.x),std::max(face.min.y,crop.min.y),std::max(face.min.z,crop.min.z)},
                        {std::min(face.max.x,crop.max.x),std::min(face.max.y,crop.max.y),std::min(face.max.z,crop.max.z)}};
            if(cropped.valid() && (cropped.max-cropped.min).lengthSquared()>1e-4) face=cropped;
        }
    }
    if(!player.input.moving() || request.aim==FaceAim::NearestRotation || request.aim==FaceAim::Stabilized) return nearestOnFace(face,rotation);
    if(request.aim==FaceAim::EdgePoint) {
        Vec point=face.center(); double best=-1;
        for(Vec vertex:face.vertices()) if(const double distance=(vertex-player.position).lengthSquared();distance>best) {best=distance;point=vertex;}
        return point;
    }
    const double angle=request.aim==FaceAim::ReverseYaw?180:request.aim==FaceAim::DiagonalYaw?75:45;
    Vec best=nearestOnFace(face,rotation); double error=std::numeric_limits<double>::infinity();
    for(double yaw:{player.camera.yaw+angle,player.camera.yaw-angle}) {



        const Vec direction=Aim{yaw,0}.direction(), n{direction.z,0,-direction.x};
        std::vector<Vec> points; const auto vertices=face.vertices();
        for(Vec a:vertices) for(Vec b:vertices) {
            const Vec delta=b-a;
            if((int(delta.x!=0)+int(delta.y!=0)+int(delta.z!=0))!=1) continue;
            const double denominator=n.dot(delta);
            if(std::abs(denominator)<1e-12) continue;
            const double t=n.dot(player.eyes-a)/denominator;
            if(t>=0 && t<=1) points.push_back(a+delta*t);
        }
        for(Vec point:points) {
            const Aim aim=Aim::toward(player.eyes,point,player.server);
            const double yawError=std::abs(wrap(aim.yaw-yaw));
            if(yawError>5) continue;
            const double score=aim.distance(player.server);
            if(score<error) {best=point;error=score;}
        }
    }
    return best;
}
std::optional<Placement> Planner::find(World& world, const Player& player, const Stack& stack, const PlanRequest& request) {
    if(!Pos::containing(request.base.origin()) || !player.position.finite() || !player.eyes.finite()
       || !std::isfinite(player.reach) || player.reach<=0 || player.reach>64) return {};
    const auto base=world.block(request.base);
    if(!base.loaded || base.supportsCenter) return {};
    auto offsetsToTry=request.exactPosition?std::vector<Pos>{{}}:offsets(request.down);
    const auto score=[&](Pos offset) {
        const Vec center=request.base.offset(offset.x,offset.y,offset.z).center();
        return request.line?request.line->distanceSquared(center):(center-request.predicted).lengthSquared();
    };
    std::stable_sort(offsetsToTry.begin(),offsetsToTry.end(),[&](Pos a,Pos b){return score(a)<score(b);});
    for(Pos offset:offsetsToTry) {
        const Pos destination=request.base.offset(offset.x,offset.y,offset.z);
        const Block current=world.block(destination);
        if(!current.loaded || current.supportsCenter || !current.replaceable) continue;
        std::optional<Placement> best; double bestAngle=std::numeric_limits<double>::infinity();
        for(Face side:faces) {
            const Pos support=(!current.air && !current.fluid)?destination:adjacent(destination,side,-1);
            const Block block=world.block(support);
            if(!block.loaded || (support!=destination && block.replaceable)) continue;
            for(const Box& shape:block.outline) {
                if(!shape.valid()) continue;
                const Vec point=facePoint(shape,side,support,player,request);
                if(!point.finite() || (!request.facingAway && (player.eyes-point).dot(normal(side))<0)) continue;
                if((point-player.eyes).lengthSquared()>player.reach*player.reach) continue;
                const Aim aim=Aim::toward(player.eyes,point,player.server);
                const Hit hit{support,side,point};
                if(!world.canPlace(stack,hit,destination)) continue;
                Placement candidate{support,destination,side,point,shape.face(side).min.y+support.y,aim};
                if(request.requiresSight) {
                    const auto traced=world.trace(player.eyes,aim,player.reach);
                    if(!traced || !candidate.matches(*traced,0,player.eyes)) continue;
                }
                const double angle=aim.distance(player.server);
                if(angle<bestAngle) {best=candidate;bestAngle=angle;}
            }
        }
        if(best) return best;
    }
    return {};
}
}
