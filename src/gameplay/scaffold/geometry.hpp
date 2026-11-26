#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <numbers>
#include <optional>
#include <tuple>
#include <vector>

namespace onyx::gameplay::scaffold {
constexpr double pi = std::numbers::pi_v<double>;
struct Vec {
    double x{}, y{}, z{};
    Vec operator+(Vec b) const { return {x+b.x,y+b.y,z+b.z}; }
    Vec operator-(Vec b) const { return {x-b.x,y-b.y,z-b.z}; }
    Vec operator*(double s) const { return {x*s,y*s,z*s}; }
    double dot(Vec b) const { return x*b.x+y*b.y+z*b.z; }
    double lengthSquared() const { return dot(*this); }
    double horizontalSquared() const { return x*x+z*z; }
    bool finite() const { return std::isfinite(x) && std::isfinite(y) && std::isfinite(z); }
    Vec normalized() const {
        const double length = std::sqrt(lengthSquared());
        return std::isfinite(length) && length > 1e-12 ? *this*(1/length) : Vec{};
    }
    Vec horizontal() const { return {x,0,z}; }
    bool operator==(const Vec&) const = default;
};
struct Pos {
    int x{}, y{}, z{};
    auto operator<=>(const Pos&) const = default;
    Vec origin() const { return {double(x),double(y),double(z)}; }
    Vec center() const { return origin()+Vec{.5,.5,.5}; }
    Pos offset(int dx, int dy, int dz) const { return {x+dx,y+dy,z+dz}; }


    static std::optional<Pos> containing(Vec v) {
        constexpr double bound = 30'000'128;
        if (!v.finite() || std::abs(v.x)>bound || std::abs(v.y)>bound || std::abs(v.z)>bound) return {};
        return Pos{int(std::floor(v.x)),int(std::floor(v.y)),int(std::floor(v.z))};
    }
};
enum class Face { Down, Up, North, South, West, East };
inline constexpr std::array faces{Face::Down,Face::Up,Face::North,Face::South,Face::West,Face::East};
inline constexpr std::array<Pos,6> normals{{{0,-1,0},{0,1,0},{0,0,-1},{0,0,1},{-1,0,0},{1,0,0}}};
inline Pos adjacent(Pos p, Face f, int sign=1) {
    auto n=normals[static_cast<size_t>(f)]; return p.offset(n.x*sign,n.y*sign,n.z*sign);
}
inline Vec normal(Face f) { return normals[static_cast<size_t>(f)].origin(); }
inline double wrap(double angle) {
    if (!std::isfinite(angle)) return 0;
    angle=std::fmod(angle+180,360); if (angle<0) angle+=360;
    return angle-180;
}

inline double roundEven(double value) {
    const double low=std::floor(value), fraction=value-low;
    if (fraction<.5) return low;
    if (fraction>.5) return low+1;
    return std::fmod(low,2)==0 ? low : low+1;
}
struct Aim {
    double yaw{}, pitch{};
    Vec direction() const {
        const double y=yaw*pi/180, p=pitch*pi/180;
        return {-std::sin(y)*std::cos(p),-std::sin(p),std::cos(y)*std::cos(p)};
    }
    double distance(Aim b) const { return std::hypot(wrap(b.yaw-yaw),b.pitch-pitch); }
    static Aim toward(Vec eyes, Vec point, Aim fallback) {
        const Vec d=point-eyes;
        if (!d.finite() || d.lengthSquared()<1e-16) return fallback;
        return {wrap(std::atan2(d.z,d.x)*180/pi-90),std::clamp(-std::atan2(d.y,std::hypot(d.x,d.z))*180/pi,-90.,90.)};
    }
};
struct Box {
    Vec min, max;
    bool valid() const { return min.finite() && max.finite() && min.x<=max.x && min.y<=max.y && min.z<=max.z; }
    Box moved(Vec v) const { return {min+v,max+v}; }
    Vec center() const { return (min+max)*.5; }
    Vec clamp(Vec p) const { return {std::clamp(p.x,min.x,max.x),std::clamp(p.y,min.y,max.y),std::clamp(p.z,min.z,max.z)}; }
    double distanceSquared(Vec p) const { return (p-clamp(p)).lengthSquared(); }
    bool intersects(Box b) const {
        return max.x>b.min.x && min.x<b.max.x && max.y>b.min.y && min.y<b.max.y && max.z>b.min.z && min.z<b.max.z;
    }
    Box face(Face f) const {
        Box b=*this;
        switch(f) {
            case Face::Down: b.max.y=b.min.y; break;
            case Face::Up: b.min.y=b.max.y; break;
            case Face::North: b.max.z=b.min.z; break;
            case Face::South: b.min.z=b.max.z; break;
            case Face::West: b.max.x=b.min.x; break;
            case Face::East: b.min.x=b.max.x; break;
        }
        return b;
    }
    Box trimmed(double amount=.15) const {
        const Vec inset=(max-min)*std::clamp(amount,0.,.5); return {min+inset,max-inset};
    }
    std::array<Vec,8> vertices() const {
        return {{{min.x,min.y,min.z},{min.x,min.y,max.z},{min.x,max.y,min.z},{min.x,max.y,max.z},
                 {max.x,min.y,min.z},{max.x,min.y,max.z},{max.x,max.y,min.z},{max.x,max.y,max.z}}};
    }
};
struct Line {
    Vec origin, direction;
    Vec nearest(Vec p) const {
        const double squared=direction.lengthSquared();
        return squared>1e-12 ? origin+direction*((p-origin).dot(direction)/squared) : origin;
    }
    double distanceSquared(Vec p) const { return (nearest(p)-p).lengthSquared(); }
};
inline std::optional<Vec> planeIntersection(Box face, Face side, Line line) {
    const Vec n=normal(side);
    const double denominator=n.dot(line.direction);
    if (std::abs(denominator)<1e-12) return {};
    const double t=n.dot(face.center()-line.origin)/denominator;
    const Vec p=line.origin+line.direction*t;
    return p.finite() ? std::optional<Vec>{p} : std::nullopt;
}



inline Vec nearestOnFace(Box box, Line line) {
    const std::array o{line.origin.x,line.origin.y,line.origin.z};
    const std::array d{line.direction.x,line.direction.y,line.direction.z};
    const std::array lo{box.min.x,box.min.y,box.min.z}, hi{box.max.x,box.max.y,box.max.z};
    std::vector<double> breaks;
    for(size_t i=0;i<3;++i) if(std::abs(d[i])>1e-12) {
        breaks.push_back((lo[i]-o[i])/d[i]); breaks.push_back((hi[i]-o[i])/d[i]);
    }
    std::sort(breaks.begin(),breaks.end());
    breaks.erase(std::unique(breaks.begin(),breaks.end()),breaks.end());
    double best=std::numeric_limits<double>::infinity(); Vec result=box.clamp(line.origin);
    const auto consider=[&](double t) {
        const Vec p=line.origin+line.direction*t, q=box.clamp(p);
        const double dist=(p-q).lengthSquared();
        if(dist<best) { best=dist; result=q; }
    };
    consider(0);
    for(double t:breaks) consider(t);
    for(size_t interval=0;interval<=breaks.size();++interval) {
        const double low=interval ? breaks[interval-1] : -std::numeric_limits<double>::infinity();
        const double high=interval<breaks.size() ? breaks[interval] : std::numeric_limits<double>::infinity();
        const double sample=std::isinf(low) ? (std::isinf(high)?0:high-1) : std::isinf(high)?low+1:(low+high)*.5;
        double a=0,b=0;
        for(size_t axis=0;axis<3;++axis) {
            const double value=o[axis]+d[axis]*sample;
            if(value>=lo[axis] && value<=hi[axis]) continue;
            const double bound=value<lo[axis]?lo[axis]:hi[axis];
            a+=d[axis]*d[axis]; b+=d[axis]*(o[axis]-bound);
        }
        if(a>1e-24) consider(std::clamp(-b/a,low,high));
    }
    return result;
}
struct Input {
    bool forward{}, backward{}, left{}, right{}, jump{}, sneak{}, sprint{};
    int sideways() const { return int(left)-int(right); }
    int frontal() const { return int(forward)-int(backward); }
    bool moving() const { return sideways()!=0 || frontal()!=0; }
    double movementYaw(double cameraYaw) const {
        return moving() ? wrap(cameraYaw-std::atan2(double(sideways()),double(frontal()))*180/pi) : wrap(cameraYaw);
    }
    void stop() { forward=backward=left=right=false; }
    void invert() { std::swap(forward,backward); std::swap(left,right); }
};
inline Input rotateInput(Input original, double deltaYaw) {
    const double angle=wrap(deltaYaw)*pi/180,c=std::cos(angle),s=std::sin(angle);
    const double x=std::floor(original.sideways()*c-original.frontal()*s+.5);
    const double z=std::floor(original.frontal()*c+original.sideways()*s+.5);
    original.left=x>0;original.right=x<0;original.forward=z>0;original.backward=z<0;
    return original;
}
inline Input nearestInput(double wantedYaw, double basisYaw, Input original) {
    constexpr std::array<std::array<int,2>,8> candidates{{{0,1},{-1,1},{-1,0},{-1,-1},{0,-1},{1,-1},{1,0},{1,1}}};
    double error=std::numeric_limits<double>::infinity(); Input result=original;
    for(auto c:candidates) {
        Input candidate=original;
        candidate.forward=c[1]>0; candidate.backward=c[1]<0; candidate.left=c[0]>0; candidate.right=c[0]<0;
        const double current=std::abs(wrap(candidate.movementYaw(basisYaw)-wantedYaw));
        if(current<error) { result=candidate; error=current; }
    }
    return result;
}
}
