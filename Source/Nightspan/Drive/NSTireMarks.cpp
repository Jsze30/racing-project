#include "NSGame.h"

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

// Rubber smokes when it breaks away. High road speed alone slips several m/s under normal power.
float tireSmoke(const Vehicle& v,const Spec& s,int i,V2 axis,V2 velocity) {
    const Wheel& w=v.wheels[i];
    const bool front=i<2;
    const float slide=std::abs(w.slide),scrub=std::max(std::abs(w.slip)/s.slipRatio,slide/(front ? s.frontSlip : s.rearSlip));
    const float loose=front ? 0.f : s.bike ? smooth(.08f,.24f,slide)*smooth(.01f,.15f,v.driftTime) : smooth(.12f,.32f,slide)*v.accelDemand;
    const float load=sat(w.load*(s.bike ? 2.f : 4.f)/(s.mass*Gravity));
    return smooth(1.9f-.55f*loose,3.8f-.48f*loose,scrub)*smooth(1.5f,8,len(velocity-axis*(w.omega*(front ? s.frontRadius : s.rearRadius))))*load*(2.f-load);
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
    for (auto& trail:tireTrails) trail.pressure=0;
}

void Game::recordTireMarks() {
    if (player.parking || len2(previous.velocity.xy())<.09f || len2(player.p-previous.p)>2.25f) {
        breakTireMarks();
        return;
    }
    const Spec& s=spec(player.model);
    const V2 forward=dir(previous.yaw);
    for (int i=0;i<4;i+=s.bike ? 2 : 1) {
        auto& trail=tireTrails[i];
        const Wheel& wheel=player.wheels[i];
        const bool bare=player.damage.detached(Damage::Corner+i); // The brake disc cuts a groove.
        if (!wheel.contact || wheel.load<=0 || (player.damage.failed(i) && !bare)) {
            trail.pressure=0;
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
        const float opacity=std::max(target,trail.pressure*.73f)*smooth(1.f,4.f,speed);
        // Wheels that spin on the spot smoke before they leave a mark.
        float smoke=bare ? 0.f : tireSmoke(player,s,i,dir(player.yaw+wheel.steer),step/FixedDt);
        if ((opacity<.015f && smoke<.02f) || speed>140.f) {
            trail.pressure=0;
            continue;
        }
        const Hit hit=city->sample(point,previous.road);
        const float width=bare ? .03f : s.bike ? section*.74f : (i<2 ? .116f : .139f);
        const bool road=hit.valid() && hit.distance+width<=hit.halfWidth && std::abs(hit.groundZ-point.z)<1.f;
        if (!road && point.y<=CityEdge) {
            trail.pressure=0;
            continue;
        }
        V2 grade;
        const float ground=road ? trail.height(*city,point,hit,grade) : city->driveHeight(point,hit,&grade);
        const V2 across=right(unit(step))*width;
        // Clear the 8 mm lane paint. Translucent shade keeps road grain,
        // wet reflections and overlapping front/rear passes visible.
        const V3 center{point.xy(),ground+.014f};
        const V3 span{across,dot(grade,across)};
        const float wet=weather.wet*(road ? city->rainExposure(city->roads[hit.road],hit.s) : city->garageCover(point)>0 ? 0.f : 1.f);
        smoke*=smooth(.48f,0,wet);
        bool start=!trail.pressure;
        auto& samples=trail.samples;
        constexpr int capacity=TireTrail::Capacity;
        if (!start) {
            const int last=(trail.next+capacity-1)%capacity;
            const auto& tip=samples[last];
            const V3 delta=center-tip.center;
            start=len2(delta)>2.25f || std::abs(delta.z-dot(grade,delta.xy()))>.055f ||
                  dot(tip.halfSpan,span)<.7f*len2(span);
            // Extend the live end, then freeze it about every 40 cm, in smoke 40 times a second.
            const auto& frozen=samples[(last+capacity-1)%capacity];
            if (!start && !tip.start && len2(tip.center-frozen.center)<.16f && (smoke<.02f || seconds-frozen.time<.025)) {
                trail.next=last;
                smoke=std::max(smoke,tip.smoke);
            }
        }
        if (samples.empty()) samples.reserve(capacity);
        if (trail.next==int(samples.size())) samples.emplace_back();
        samples[trail.next]={center,span,seconds,start ? 0.f : opacity*(1-.18f*wet),start,smoke};
        trail.next=(trail.next+1)%capacity;
        trail.pressure=std::max(opacity,.001f);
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

// Smoke stays in the air where the rubber burned, over the marks. It boils up thick at the tire, rolls, tears and thins out.
void Game::drawTireSmoke(Mesh& out,const Frame& eye,int detail,float daylight) const {
    constexpr float life=1.2f;
    std::vector<Puff> cloud;
    V3 light{};
    for (unsigned wheel=0;wheel<tireTrails.size();++wheel) {
        const auto& trail=tireTrails[wheel];
        const bool front=wheel<2;
        for (int n=0;n<int(trail.samples.size());++n) {
            const int index=(trail.next+TireTrail::Capacity-1-n)%TireTrail::Capacity;
            const auto& sample=trail.samples[index];
            const float age=float(seconds+accumulator-sample.time),share=age/life;
            if (share>=1) break;
            // Every puff close to the tire, then one of two or four of the bigger ones.
            const float kept=index%2 ? smooth(.40f,.22f,age) : detail && index%4 ? smooth(.62f,.40f,age) : 1.f;
            const float thick=sample.smoke*smooth(0,.025f,age)*(1-share)*(1-share)*kept;
            if (thick<.01f) continue;
            if (cloud.empty()) light=airLight(*city,player.p+Up,daylight)*.72f;
            Rng rng{mixBits(unsigned(index)*4u+wheel)};
            const V3 across=unit(sample.halfSpan),along=cross(Up,across);
            const float grown=1-std::exp(-3.4f*age),turn=rng.range(0,Tau)+5.f*age;
            const float size=(.23f+1.05f*grown)*rng.range(.7f,1.25f)*(front ? .6f : 1.f);
            const V3 roll=(across*std::cos(turn)+Up*std::sin(turn))*(.30f*size);
            cloud.push_back({sample.center+roll+across*(rng.range(-.55f,.55f)*grown)+Up*(.55f*size+.75f*grown*rng.range(.3f,1.f)),
                             along*(.26f*(1-grown))+Up*(.10f*size),size,
                             torn(light*rng.range(.72f,1.12f),.92f*thick,lerp(.26f,.74f,share)),
                             {rng.value(),rng.value()-.30f*age},.30f/size,.40f});
        }
    }
    puffs({out},eye,cloud);
}

} // namespace night
