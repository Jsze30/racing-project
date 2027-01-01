#include "NSGame.h"

namespace night {
namespace {

// Use the map jump's parked step to reject missing tire contact
// and any push from a wall, rail or other solid.
bool parks(const City& city,Model model,const Spawn& spawn,float wet) {
    Vehicle probe=spawnVehicle(model,spawn);
    integrateVehicle(probe,{},city,FixedDt,wet);
    for (int i=0;i<4;i+=spec(model).bike ? 2 : 1)
        if (!probe.wheels[i].contact) return false;
    constrainVehicle(probe,city,spawn.p,FixedDt);
    return probe.road==spawn.road && std::abs(probe.p.z-spawn.p.z)<.35f &&
           len2(probe.p.xy()-spawn.p.xy())<1.e-6f;
}

} // namespace

// With more than one hunter the rest wait in rows behind the first two cars,
// back along the street and round the corner if need be.
std::vector<Spawn> Game::chasePack(const std::array<Spawn,2>& front,V3 line,std::span<const Model> models) const {
    std::vector<Spawn> pack(front.begin(),front.end());
    const std::size_t total=pack.size()+models.size();
    const auto add=[&](const Spawn& spawn) {
        if (pack.size()==total) return;
        const Model model=models[pack.size()-front.size()];
        for (const Spawn& other:pack) {
            const V2 gap=rotate((spawn.p-other.p).xy(),-other.yaw);
            const float along=std::abs(std::cos(spawn.yaw-other.yaw)),reach=.5f*spec(model).length;
            if (std::abs(gap.x)<3.6f+lerp(1.3f,reach,along) && std::abs(gap.y)<1.6f+lerp(reach,1.3f,along) &&
                std::abs(spawn.p.z-other.p.z)<3.f) return;
        }
        if (parks(*city,model,spawn,weather.wet)) pack.push_back(spawn);
    };
    struct Leg {int road; float s,travel,covered;};
    std::vector<Leg> legs;
    const Hit here=city->sample(front[0].p,front[0].road);
    if (here.valid()) legs.push_back({here.road,here.s,dot(here.tangent.xy(),dir(front[0].yaw))>0 ? -1.f : 1.f,0});
    for (std::size_t n=0;n<legs.size() && n<24 && pack.size()<total;++n) {
        const Leg leg=legs[n];
        const Road& road=city->roads[leg.road];
        const float lo=junctionSetback(*city,road,road.a)+4.f,hi=road.length()-junctionSetback(*city,road,road.b)-4.f;
        const float end=leg.travel>0 ? road.length() : 0.f;
        for (float d=0;d<std::abs(end-leg.s) && pack.size()<total;d+=2.f) {
            const float s=leg.s+leg.travel*d;
            if (s<lo || s>hi) continue;
            const V2 tangent=unit(road.tangent(s).xy());
            const float facing=dot(tangent,(line-road.at(s)).xy())<0 ? -1.f : 1.f;
            for (float side:{1.f,-1.f}) for (int lane=0;lane<road.lanes;++lane)
                if (side>0 || !road.oneWay)
                    add({road.surface(s,side*facing*road.laneOffset(lane)),heading(tangent*facing),leg.road});
        }
        const int node=leg.travel>0 ? road.b : road.a;
        const float covered=leg.covered+std::abs(end-leg.s);
        if (node<0 || covered>200.f) continue;
        for (int arm:city->nodes[node].roads) {
            if (arm==city->garage.road || std::any_of(legs.begin(),legs.end(),[&](const Leg& old) {return old.road==arm;})) continue;
            const float start=city->roads[arm].a==node ? 0.f : city->roads[arm].length();
            legs.push_back({arm,start,start>0 ? -1.f : 1.f,covered});
        }
    }
    // Nowhere left behind them: any clear lane will do.
    for (float reach=40.f;pack.size()<total && reach<2000.f;reach+=20.f) add(waypoint(line.xy()+dir(reach)*reach));
    while (pack.size()<total) pack.push_back(city->garage);
    return pack;
}

// Line both cars up side by side on the nearest straight, facing the way the
// player was. The player takes the first place.
std::array<Spawn,2> Game::chaseGrid(const Spawn& origin,Model first,Model second) const {
    const V2 forward=dir(origin.yaw);
    const float width=std::max(spec(first).width,spec(second).width);
    const float setback=std::max(spec(first).nose,spec(second).nose)+.8f;
    constexpr float Open=400;

    struct Place {float score; int road; float s,travel;};
    std::vector<Place> places;
    const auto consider=[&](float radius) {
        for (int id=0;id<int(city->roads.size());++id) {
            const Road& road=city->roads[id];
            if (city->apron(road)) continue;
            const float lo=junctionSetback(*city,road,road.a)+setback+2.f;
            const float hi=road.length()-junctionSetback(*city,road,road.b)-setback-2.f;
            for (float s=lo;s<=hi;s+=6.f) {
                const V3 gap=road.at(s)-origin.p;
                const float range=len(gap.xy())+6*std::abs(gap.z);
                if (range>radius) {
                    // Skip the part of a long road that cannot come back in reach.
                    s+=std::max(0.f,range-radius-7*std::abs(gap.z));
                    continue;
                }
                const V2 axis=unit(road.tangent(s).xy());
                const float travel=road.oneWay || dot(axis,forward)>=0 ? 1.f : -1.f;
                float score=range+45*(1-travel*dot(axis,forward));
                // Both cars need room to get up to speed before the first bend.
                for (float ahead:{20.f,45.f,75.f,110.f}) {
                    const float at=s+travel*ahead;
                    score+=at<0 || at>road.length() ? 9.f : 45*(1-dot(axis,unit(road.tangent(at).xy())));
                }
                // Nobody gets away who has to turn off before the cars are apart.
                score+=2*(Open-straightOn(*city,id,s,travel>0,Open));
                places.push_back({score,id,s,travel});
            }
        }
        std::sort(places.begin(),places.end(),[](const Place& a,const Place& b) {return a.score<b.score;});
    };
    for (float radius:{140.f,600.f,6000.f}) {
        places.clear();
        consider(radius);
        for (const Place& place:places) {
            const Road& road=city->roads[place.road];
            // Take the two lanes of a wide road, or both sides of a narrow one.
            const bool lanes=road.lanes>1 && !road.oneWay;
            const float center=lanes ? .5f*(road.laneOffset(0)+road.laneOffset(1)) : 0.f;
            const float half=std::min(1.9f,road.halfWidth-center-.5f*width-.35f);
            if (2*half<width+.7f) continue;
            const auto spot=[&](float side,Model model) {
                const float s=place.s-place.travel*(spec(model).nose+.8f);
                return Spawn{road.surface(s,place.travel*(center+side*half)),
                             heading(road.tangent(s).xy()*place.travel),place.road};
            };
            const std::array<Spawn,2> pair{spot(-1,first),spot(1,second)};
            if (parks(*city,first,pair[0],weather.wet) && parks(*city,second,pair[1],weather.wet)) return pair;
        }
    }
    return {city->garage,city->garage};
}

} // namespace night
