#include "NSGame.h"

namespace night {

// Line both cars up side by side on the nearest straight, facing the way the
// player was. The player takes the first place.
std::array<Spawn,2> Game::chaseGrid() const {
    const Spawn& origin=race.origin;
    const V2 forward=dir(origin.yaw);
    const Model model=race.choice;
    const Spec& vehicle=spec(model);
    const float setback=vehicle.nose+.8f;

    // Use the map jump's parked step to reject missing tire contact
    // and any push from a wall, rail or other solid.
    const auto clear=[&](const Spawn& spawn) {
        Vehicle probe=spawnVehicle(model,spawn);
        integrateVehicle(probe,{},*city,FixedDt,weather.wet);
        for (int i=0;i<4;i+=vehicle.bike ? 2 : 1)
            if (!probe.wheels[i].contact) return false;
        constrainVehicle(probe,*city,spawn.p,FixedDt);
        return probe.road==spawn.road && std::abs(probe.p.z-spawn.p.z)<.35f &&
               len2(probe.p.xy()-spawn.p.xy())<1.e-6f;
    };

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
            const float half=std::min(1.9f,road.halfWidth-center-.5f*vehicle.width-.35f);
            if (2*half<vehicle.width+.7f) continue;
            const auto spot=[&](float side) {
                const float s=place.s-place.travel*setback;
                return Spawn{road.surface(s,place.travel*(center+side*half)),
                             heading(road.tangent(s).xy()*place.travel),place.road};
            };
            const std::array<Spawn,2> pair{spot(-1),spot(1)};
            if (clear(pair[0]) && clear(pair[1])) return pair;
        }
    }
    return {city->garage,city->garage};
}

} // namespace night
