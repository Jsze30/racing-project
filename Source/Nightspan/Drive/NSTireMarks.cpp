#include "NSGame.h"
#include "NSSpeedway.h"

namespace night {
namespace {

float rubberTransfer(const Vehicle& v,const Spec& s,int i,bool handbrake) {
    const Wheel& w=v.wheels[i];
    const bool front=i<2;
    const float slip=std::abs(w.slip)/s.slipRatio;
    const float slide=std::abs(w.slide)/(front ? s.frontSlip : s.rearSlip);
    // ABS holds the tread just below peak slip. Distinguish it from
    // acceleration at the same slip ratio and from ordinary pedal travel.
    const float brake=handbrake && !front ? 1.f : v.brakeDemand;
    const float stop=.52f*smooth(.55f,.92f,brake)*smooth(.37f,.81f,slip);
    const float frontScrub=front && !s.bike ? 1.f-.20f*v.accelDemand*smooth(.12f,.33f,std::abs(w.slide)) : 1.f;
    const float drag=std::max(frontScrub*smooth(.88f,1.78f,slide),smooth(.88f,1.78f,slip));
    const float weight=(front ? s.frontWeight : 1-s.frontWeight)*(s.bike ? 1.f : .5f);
    const float load=w.load/(s.mass*Gravity*weight);
    return std::max(stop,drag)*smooth(.02f,.44f,load)*(.46f+.21f*std::min(1.6f,load));
}

// Where a branch merges, the through road owns part of the asphalt.
// Include its neighboring spans even if the tire is nearer the branch axis.
void includeMerge(Cell& cell,const City& city,const Road& road,const Hit& hit,V3 point) {
    const auto bucket=city.nearby.find(cellKey(cellCoord(point.x),cellCoord(point.y)));
    if (bucket==city.nearby.end()) return;
    const float length=road.arc[hit.segment+1]-road.arc[hit.segment];
    for (Span other:bucket->second) {
        if (other.road==hit.road && other.segment==hit.segment) continue;
        const Road& r=city.roads[other.road];
        if (r.a!=road.a && r.a!=road.b && r.b!=road.a && r.b!=road.b) continue;
        const V3 a=r.path[other.segment],b=r.path[other.segment+1];
        const float reach=road.halfWidth+r.halfWidth+.5f*len(b-a)+length;
        if (len2(point-(a+b)*.5f)<reach*reach) cell.spans.push_back(other);
    }
}

} // namespace

float Game::TireTrail::height(const City& streets,V3 point,const Hit& hit,V2& grade) {
    // On twisting decks the physics crossfall can miss the paving by
    // several cm. Reuse the road builder's unpainted triangles for this
    // span, including the split at the crown and the trimmed merge edge.
    const Road& road=streets.roads[hit.road];
    if (road.kind==Street::Track || (road.kind!=Street::Express && !streets.branch(road))) return streets.driveHeight(point,hit,&grade);

    if (span.road!=hit.road || span.segment!=hit.segment) {
        span={hit.road,hit.segment};
        Cell cell;
        cell.spans.push_back(span);
        if (road.deck==Deck::Ground && streets.branch(road)) includeMerge(cell,streets,road,hit,point);
        Tile tile;
        roadGeometry(tile,streets,cell,2);
        pavement.clear();
        const Mesh& mesh=tile.mesh;
        for (std::size_t j=0;j<mesh.indices.size();j+=3) {
            const auto& a=mesh.vertices[mesh.indices[j]];
            if (a.mat.surface==Surface::Asphalt)
                pavement.push_back({a.p,mesh.vertices[mesh.indices[j+1]].p,mesh.vertices[mesh.indices[j+2]].p});
        }
    }
    for (const auto& [a,b,c]:pavement) {
        const V2 p=(point-a).xy();
        const V3 normal=cross(b-a,c-a);
        const float u=cross(p,(c-a).xy()),v=cross((b-a).xy(),p);
        if (normal.z<=0 || u<0 || v<0 || u+v>normal.z) continue;
        grade=-normal.xy()/normal.z;
        return a.z+dot(grade,p);
    }
    return streets.driveHeight(point,hit,&grade);
}

void Game::breakTireMarks() {
    for (auto& trail:tireTrails) {
        trail.pressure=trail.heat=0;
        trail.smoke={};
    }
}

void Game::recordTireMarks() {
    if (player.parking || len2(player.p-previous.p)>2.25f) {
        breakTireMarks();
        return;
    }
    const Spec& s=spec(player.model);
    const V2 forward=dir(previous.yaw);
    const bool moving=len2(previous.velocity.xy())>=1.f;
    for (int i=0;i<4;i+=s.bike ? 2 : 1) {
        auto& trail=tireTrails[i];
        const Wheel& wheel=player.wheels[i];
        const bool bare=player.damage.detached(Damage::Corner+i); // The brake disc cuts a groove.
        if (!wheel.contact || wheel.load<=0 || (player.damage.failed(i) && !bare)) {
            trail.pressure=trail.heat=0;
            continue;
        }
        const float target=bare ? .7f : rubberTransfer(player,s,i,filtered.handbrake);
        if (target<.015f && !trail.pressure) continue;

        // The force solver sampled the beginning of this step. Match its
        // rounded bike sections, including the lateral shift under lean.
        const float section=s.bikeSection(i<2);
        const float offset=s.bike ? section*std::sin(previous.roll) : (i%2 ? .5f : -.5f)*s.track;
        const V2 arm=forward*((i<2 ? .5f : -.5f)*s.wheelbase)+right(forward)*offset;
        const V3 point=previous.p+V3{arm,0};
        const V2 step=player.p.xy()-previous.p.xy()+rotate(arm,player.yaw-previous.yaw)-arm;
        const float speed=len(step)/FixedDt;
        // At a stop the slipping tread still crosses the pavement. A locked
        // brake, a free wheel or a sideways slide cannot heat this patch.
        V2 along=unit(step);
        float excess=0;
        const bool driven=i<2 ? s.driveFront>0 : s.driveFront<1;
        const bool launching=filtered.burnout || filtered.launch>0 || trail.heat>0;
        if (launching && speed<(filtered.launch>0 ? 12.f : 4.f) && driven && !bare && !wheel.rough && player.gear>0 &&
            !filtered.handbrake && wheel.omega>0 && wheel.slip>s.slipRatio) {
            const V2 axis=dir(previous.yaw+wheel.steer);
            const V2 velocity=previous.velocity.xy()+right(arm)*previous.yawRate;
            excess=wheel.omega*rollingRadius(s,player.damage,i)-dot(velocity,axis);
            if (speed<1.f) along=axis;
        }
        const float spin=smooth(.6f,7.f,excess);
        const float travel=moving ? smooth(1.f,4.f,speed) : 0.f;
        float opacity=std::max(std::max(target,trail.pressure*.73f)*travel,
                               target*spin*lerp(.32f,1.f,trail.heat));
        if (filtered.launch>0 && spin>0) opacity=std::min(.45f,opacity);
        if (opacity<.015f || speed>140.f) {
            trail.pressure=trail.heat=0;
            continue;
        }
        const Hit hit=city->sample(point,previous.road);
        const float width=bare ? .03f : s.bike ? section*.74f : .45f*(i<2 ? s.tireWidths.x : s.tireWidths.y);
        const bool road=hit.valid() && hit.distance+width<=hit.halfWidth && std::abs(hit.groundZ-point.z)<1.f;
        const bool covered=(!road || spin>0) && (city->garageCover(point)>0 || skyport::hangarDepth(point)>0);
        const bool lake=spin>0 && speedway::lakeDepth(point.xy())>0;
        V2 grade;
        const float ground=road ? trail.height(*city,point,hit,grade) : city->driveHeight(point,hit,&grade);
        const V2 across=right(along)*width;
        // Clear the 8 mm lane paint. Translucent shade keeps road grain,
        // wet reflections and overlapping front/rear passes visible.
        const V3 center{point.xy(),ground+.014f};
        const V3 span{across,dot(grade,across)};
        const float wet=weather.wet*(covered ? 0.f : road ? city->rainExposure(city->roads[hit.road],hit.s) : 1.f);
        // Floored from a stop, the tires smoke at once but not for long. Stagger the
        // two sides and keep the hot contact fixed at the time of emission. On a wet
        // road the water steams off, so it takes little from the cloud.
        const bool floored=filtered.launch>0;
        const float heat=(filtered.burnout || floored) && !lake ? smooth(floored ? 1.f : 4.f,floored ? 6.f : 11.f,excess)*smooth(.08f,.50f,target) : 0.f;
        trail.heat=approach(trail.heat,heat,FixedDt*(floored ? 5.f : 1.9f));
        if (heat>0 && trail.heat>.32f) {
            const float smoke=smooth(.32f,.94f,trail.heat)*(1-.15f*wet);
            const double rate=double(trail.smoke.size())/TireTrail::SmokeLife;
            const double phase=seconds*rate+.5*(i%2);
            const auto tick=std::size_t(phase);
            if (smoke>.01f && tick!=std::size_t(phase-FixedDt*rate))
                trail.smoke[tick%trail.smoke.size()]={center,span,seconds,smoke,false};
        }
        if (lake || (!road && point.y<=CityEdge && !(spin>0 && covered))) {
            trail.pressure=0;
            continue;
        }
        bool start=!trail.pressure;
        auto& samples=trail.samples;
        constexpr int capacity=TireTrail::Capacity;
        float ink=opacity*(1-.18f*wet);
        if (!start) {
            const int last=(trail.next+capacity-1)%capacity;
            const auto& tip=samples[last];
            const V3 delta=center-tip.center;
            start=len2(delta)>2.25f || std::abs(delta.z-dot(grade,delta.xy()))>.055f ||
                  dot(tip.halfSpan,span)<.7f*len2(span);
            // Extend the live end, then freeze it about every 40 cm.
            const int base=(last+capacity-1)%capacity;
            if (!start && !tip.start && len2(tip.center-samples[base].center)<.16f) {
                if (spin>0 && speed<1.f) {
                    ink=std::max(ink,tip.opacity);
                    samples[base].time=seconds;
                }
                trail.next=last;
            }
        }
        if (samples.empty()) samples.reserve(capacity);
        const auto put=[&](V3 at,float shade,bool first) {
            if (trail.next==int(samples.size())) samples.emplace_back();
            samples[trail.next]={at,span,seconds,shade,first};
            trail.next=(trail.next+1)%capacity;
        };
        if (start && spin>0) {
            // Give a stationary contact a tire-sized footprint. The live end
            // darkens in place until the wheel rolls away from this edge.
            put(center-V3{along,dot(grade,along)}*.20f,0,true);
            start=false;
        }
        put(center,start ? 0.f : ink,start);
        trail.pressure=opacity;
        trail.advance={step,dot(grade,step)};
    }
}

void Game::drawTireMarks(Mesh& out,int detail) const {
    Geo g{out};
    const float range=detail ? 51.f : 85.f;
    const float fraction=sat(float(accumulator/FixedDt));
    const int columns=detail ? 4 : 6;
    for (unsigned wheel=0;wheel<tireTrails.size();++wheel) {
        const auto& trail=tireTrails[wheel];
        const auto& samples=trail.samples;
        int budget=detail ? 160 : 320;
        int next=-1;
        for (int n=0;n<int(samples.size()) && budget;++n) {
            const int index=(trail.next+TireTrail::Capacity-1-n)%TireTrail::Capacity;
            const auto& sample=samples[index];
            const float age=float(seconds-sample.time);
            if (age>=120.f) break;
            const V3 center=sample.center+(!n && trail.pressure ? trail.advance*fraction : V3{});
            const float distance=len2(center-player.p);
            if (distance>=range*range) {
                next=-1;
                continue;
            }
            if (next<0 && sample.start) continue;
            --budget;
            const float fade=smooth(120,12,age)*smooth(range*range,.5f*range*range,distance);
            const float alpha=sample.opacity*fade*smooth(0,12,float(budget));
            // Stable abrasion at the shoulders and a lighter groove down
            // the tread. Adjacent slices share the exact same vertices.
            Rng wear{mixBits(unsigned(index)+wheel*TireTrail::Capacity)};
            const int row=int(out.vertices.size());
            auto point=[&](float u,float strength) {
                g.vertex(center+sample.halfSpan*u,Up,{},{0x040405,1,0,alpha*strength,Surface::Shade});
            };
            const float left=wear.range(.62f,.81f),rightEdge=wear.range(.62f,.81f);
            point(-wear.range(.91f,1.06f),0);
            point(-left,wear.range(.74f,1.f));
            if (!detail) {
                point(-.14f,wear.range(.92f,1.f));
                point(.04f,wear.range(.43f,.68f));
            }
            point(rightEdge,wear.range(.74f,1.f));
            point(wear.range(.91f,1.06f),0);
            if (next>=0) {
                for (int k=0;k<columns-1;++k) {
                    g.face(row+k,next+k,next+k+1);
                    g.face(row+k,next+k+1,row+k+1);
                }
            }
            next=sample.start ? -1 : row;
        }
    }
}

} // namespace night
