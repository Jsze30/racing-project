#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace night {
constexpr float Pi = 3.14159265358979323846f;
constexpr float Tau = 2.0f * Pi;
constexpr float Gravity = 9.81f;
constexpr float FixedDt = 1.0f / 120.0f;
constexpr float radians(float deg) { return deg * (Pi/180.0f); }
constexpr float degrees(float rad) { return rad * (180.0f/Pi); }
constexpr float clamp(float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }
constexpr float sat(float x) { return clamp(x, 0.0f, 1.0f); }
constexpr float smooth(float a,float b,float x) {
    float t = sat((x-a)/(b-a));
    return t*t*(3.0f-2.0f*t);
}
template<class T> constexpr T lerp(T a,T b,float f) {return a+(b-a)*f;}
inline float wrapAngle(float x){return std::remainder(x,Tau);}
inline float approach(float x,float target,float delta){return x+clamp(target-x,-delta,delta);}
inline float damp(float x,float target,float rate,float dt){return lerp(x,target,1.f-std::exp(-rate*dt));}
// Solved, not stepped, so it moves the same at every frame rate. The pace is in radians per second, and a damping of 1 never overshoots.
struct Spring {
    float x=0,v=0;
    void step(float target,float pace,float damping,float dt) {
        const float gap=x-target, pull=damping*pace, turn=pace*std::sqrt(std::max(0.f,1-damping*damping)), left=std::exp(-pull*dt);
        const float c=std::cos(turn*dt), s=turn>0 ? std::sin(turn*dt)/turn : dt;
        x=target+left*(gap*c+(v+pull*gap)*s);
        v=left*(v*c-(pull*v+pace*pace*gap)*s);
    }
    void rest(float at){x=at;v=0;}
};

struct V2 {
    float x=0, y=0;
    constexpr V2()=default;
    constexpr V2(float a,float b):x(a),y(b){}
    constexpr V2 operator+(V2 b)const{return {x+b.x,y+b.y};}
    constexpr V2 operator-(V2 b)const{return {x-b.x,y-b.y};}
    constexpr V2 operator-()const{return {-x,-y};}
    constexpr V2 operator*(float a)const{return {x*a,y*a};}
    constexpr V2 operator/(float a)const{return {x/a,y/a};}
    constexpr V2& operator+=(V2 b){return *this=*this+b;}
    constexpr V2& operator-=(V2 b){return *this=*this-b;}
    constexpr V2& operator*=(float a){return *this=*this*a;}
};
struct V3 {
    float x=0,y=0,z=0;
    constexpr V3()=default;
    constexpr V3(float a,float b,float c):x(a),y(b),z(c){}
    constexpr V3(V2 p,float h):x(p.x),y(p.y),z(h){}
    constexpr V2 xy()const{return {x,y};}
    constexpr V3 operator+(V3 b)const{return {x+b.x,y+b.y,z+b.z};}
    constexpr V3 operator-(V3 b)const{return {x-b.x,y-b.y,z-b.z};}
    constexpr V3 operator-()const{return {-x,-y,-z};}
    constexpr V3 operator*(float a)const{return {x*a,y*a,z*a};}
    constexpr V3 operator/(float a)const{return {x/a,y/a,z/a};}
    constexpr V3& operator+=(V3 b){return *this=*this+b;}
    constexpr V3& operator-=(V3 b){return *this=*this-b;}
    constexpr V3& operator*=(float a){return *this=*this*a;}
};
constexpr V3 Up{0,0,1};
constexpr V2 operator*(float a,V2 b){return b*a;}
constexpr V3 operator*(float a,V3 b){return b*a;}
constexpr float dot(V2 a,V2 b){return a.x*b.x+a.y*b.y;}
constexpr float dot(V3 a,V3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
constexpr float cross(V2 a,V2 b){return a.x*b.y-a.y*b.x;}
constexpr V3 cross(V3 a,V3 b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
template<class V> constexpr float len2(V v){return dot(v,v);}
template<class V> inline float len(V v){return std::sqrt(len2(v));}
template<class V> inline V unit(V v,V fallback={}){float r=len2(v);return r>1e-12f?v/std::sqrt(r):fallback;}
constexpr V2 right(V2 v){return {-v.y,v.x};}
inline V2 dir(float yaw){return {std::cos(yaw),std::sin(yaw)};}
inline float heading(V2 v){return std::atan2(v.y,v.x);}
inline V2 rotate(V2 p,float yaw){V2 f=dir(yaw);return f*p.x+right(f)*p.y;}
inline V3 rotateZ(V3 p,float yaw){return {rotate(p.xy(),yaw),p.z};}

// Positive roll lowers the right side. Poses use meters and radians.
struct Frame {
    V3 origin{}, x{1,0,0}, y{0,1,0}, z{0,0,1};
    constexpr V3 vector(V3 v)const{return x*v.x+y*v.y+z*v.z;}
    constexpr V3 point(V3 p)const{return origin+vector(p);}
    constexpr Frame compose(const Frame& b)const{return {point(b.origin),vector(b.x),vector(b.y),vector(b.z)};}
};
inline Frame pose(V3 p,float yaw,float pitch=0,float roll=0) {
    V2 d=dir(yaw);
    V3 f{d*std::cos(pitch),std::sin(pitch)}, r{right(d),0};
    V3 u=cross(f,r);
    return {p,f,r*std::cos(roll)-u*std::sin(roll),u*std::cos(roll)+r*std::sin(roll)};
}
// The turn from one frame to another, as an axis times its angle.
inline V3 rotationBetween(const Frame& from,const Frame& to) {
    const V3 turn=(cross(from.x,to.x)+cross(from.y,to.y)+cross(from.z,to.z))*.5f;
    const float sine=len(turn),cosine=.5f*(dot(from.x,to.x)+dot(from.y,to.y)+dot(from.z,to.z)-1);
    if (sine>1.e-3f) return turn*(std::atan2(sine,cosine)/sine);
    return cosine>0 ? turn : V3{0,0,Pi};
}

// A vertical sight line still has a bearing along its right axis.
inline V3 frameAngles(const Frame& frame) {
    const float run=len(frame.x.xy());
    const float yaw=run>1.e-6f ? heading(frame.x.xy()) : heading(-right(frame.y.xy()));
    const V2 side=right(dir(yaw));
    return {yaw,std::atan2(frame.x.z,run),std::atan2(dot(frame.z.xy(),side),dot(frame.y.xy(),side))};
}
// Whether p lies within reach of a body of the given length, width and height.
inline bool covers(const Frame& body,V3 size,V3 p,float reach) {
    const V3 gap=p-body.origin;
    const float up=dot(gap,body.z);
    return std::abs(dot(gap,body.x))<.5f*size.x+reach && std::abs(dot(gap,body.y))<.5f*size.y+reach &&
           up>-reach && up<size.z+reach;
}
constexpr std::uint32_t mixBits(std::uint32_t n){
    n ^= n>>16; n *= 0x7feb352du; n ^= n>>15; n *= 0x846ca68bu; return n^(n>>16);
}
struct Rng {
    std::uint32_t seed;
    std::uint32_t next(){seed+=0x9e3779b9u;return mixBits(seed);}
    float value(){return static_cast<float>(next()>>8)*(1.f/16777216.f);}
    float range(float a,float b){return lerp(a,b,value());}
    int index(int n){return n>0?static_cast<int>(next()%static_cast<unsigned>(n)):0;}
};
} // namespace night
