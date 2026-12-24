#include "NSGame.h"

namespace night {

Spawn Game::chaseStart() const {
    const Spawn& origin=race.origin;
    const float side=race.mode==Race::Mode::Chase ? 1.f : -1.f;
    const float lead=54.f+side*6.f*(race.skill-2);
    const V2 forward=dir(origin.yaw);
    const Hit here=routeMatch(*city,origin.p,forward,city->sample(origin.p,origin.road));
    if (!here.valid()) return city->garage;
    const Model model=race.rivals[0].car.model;
    const Spec& vehicle=spec(model);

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

    const Road& entry=city->roads[here.road];
    const bool offRoad=here.distance>entry.edgeRadius() || std::abs(here.groundZ-origin.p.z)>1.f;
    Spawn best;
    float lowest=std::numeric_limits<float>::infinity();

    // Walk along the connected pavement, even through a change of deck.
    // Measure the gap in space so a bend doesn't put the cars side by side.
    const auto search=[&](int id,float start,float along,float covered) {
        const Road& road=city->roads[id];
        const float travel=along*side;
        const float margin=.5f*vehicle.length+1.f;
        const float lo=city->apron(road) ? 0.f : std::max(margin,junctionSetback(*city,road,road.a));
        const float hi=road.length()-std::max(margin,junctionSetback(*city,road,road.b));
        for (float distance:{lead,36.f,42.f,48.f,54.f,60.f,66.f,72.f,78.f,84.f}) {
            if (lowest<.01f) return;
            const float s=clamp(start+along*(distance-covered),lo,hi);
            const V2 tangent=unit(road.tangent(s).xy())*travel;
            for (int lane=0;lane<road.lanes;++lane) {
                const float offset=city->apron(road) ? 0.f : travel*road.laneOffset(lane);
                V3 p=road.surface(s,offset);
                // At a square corner the normal lane can fall just behind
                // the start. The other lane is empty during a chase.
                if (!road.oneWay && dot((p-origin.p).xy(),forward)*side<=0) {
                    const V3 other=road.surface(s,-offset);
                    if (dot((other-origin.p).xy(),forward)*side>0) p=other;
                }
                const V3 gap=p-origin.p;
                const float range=len(gap);
                if (range<15.f) continue;
                const float alignment=dot(unit(gap.xy()),forward)*side;
                const float score=std::abs(range-lead)+25.f*(1.f-alignment)
                    +8.f*(1.f-dot(tangent,forward))
                    +(range<35.f || range>80.f ? 50.f : 0.f);
                if (score>=lowest) continue;
                const Spawn spawn{p,heading(tangent),id};
                if (!clear(spawn)) continue;
                lowest=score;
                best=spawn;
            }
        }
    };

    const float along=dot(here.tangent.xy(),forward)>=0 ? side : -side;
    search(here.road,here.s,along,0);
    const int node=along>0 ? entry.b : entry.a;
    const float remaining=along>0 ? entry.length()-here.s : here.s;
    if (node>=0 && remaining<80.f) {
        for (int id:city->nodes[node].roads) {
            if (id==here.road || id==city->garage.road) continue;
            const Road& arm=city->roads[id];
            const float out=arm.a==node ? 1.f : -1.f;
            if (arm.oneWay && out*side<0) continue;
            if (dot(entry.outwardAxis(node),arm.outwardAxis(node))>.85f) continue;
            search(id,out>0 ? 0.f : arm.length(),out,remaining);
        }
    }

    // The garage driveway ends at the bay. Its parallel street provides
    // a run-up behind the parked player. Use the same snap away from roads.
    if (city->apron(entry) || offRoad || best.road<0) {
        const V3 target=origin.p+V3{forward*(side*lead),0};
        const Hit near=city->sample(target);
        if (near.valid() && std::abs(near.groundZ-origin.p.z)<2.f) {
            const float direction=dot(near.tangent.xy(),forward)>=0 ? side : -side;
            search(near.road,near.s,direction,lead);
        }
    }

    // In an open yard the nearest road may be a tunnel or a flyover.
    // Keep both cars on the yard floor when no suitable lane is in sight.
    if (offRoad && (lowest>15.f || std::abs(best.p.z-origin.p.z)>2.f)) {
        for (float angle:{0.f,15.f,-15.f,30.f,-30.f,45.f,-45.f,60.f,-60.f}) {
            const V2 axis=rotate(forward,radians(angle));
            for (float distance:{lead,42.f,54.f,66.f,36.f,75.f}) {
                V3 p{origin.p.xy()+axis*(side*distance),origin.p.z};
                const Hit surface=city->sample(p);
                p.z=city->driveHeight(p,surface);
                if (!surface.valid() || std::abs(p.z-origin.p.z)>2.f) continue;
                const Spawn spawn{p,heading(axis),surface.road};
                if (clear(spawn)) return spawn;
            }
        }
    }
    return best.road>=0 ? best : city->garage;
}

} // namespace night
