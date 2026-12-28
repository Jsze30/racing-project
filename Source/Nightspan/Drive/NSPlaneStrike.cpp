#include "NSAircraft.h"
#include "NSCoachwork.h"
#include "NSPark.h"

namespace night {
namespace {

constexpr float strikeMargin=.24f;

V3 strikeLocal(const Frame& frame,V3 p) {
    const V3 d=p-frame.origin;
    return {dot(d,frame.x),dot(d,frame.y),dot(d,frame.z)};
}

// Clip the whole step against a box in its own axes, including thin posts and roof panels.
bool crossesBox(V3 a,V3 b,V3 half) {
    float enter=0,leave=1;
    const auto slab=[&](float start,float end,float extent) {
        extent+=strikeMargin;
        const float delta=end-start;
        if (std::abs(delta)<1.e-6f) return std::abs(start)<=extent;
        float lo=(-extent-start)/delta,hi=(extent-start)/delta;
        if (lo>hi) std::swap(lo,hi);
        enter=std::max(enter,lo);
        leave=std::min(leave,hi);
        return enter<=leave;
    };
    return slab(a.z,b.z,half.z) && slab(a.x,b.x,half.x) && slab(a.y,b.y,half.y);
}

// A pole or bridge stay can cut through a spinning disc between its rim probes.
// Intersect the long axis of the obstacle with the plane of the blades.
bool cutsRotor(V3 hub,V3 normal,float radius,const Frame& obstacle,V3 half) {
    const V3 arm=half.z>=std::max(half.x,half.y) ? obstacle.z*half.z :
                 half.x>half.y ? obstacle.x*half.x : obstacle.y*half.y;
    const V3 offset=obstacle.origin-hub;
    const float rise=dot(arm,normal);
    const float at=std::abs(rise)>.001f ? -dot(offset,normal)/rise : -dot(offset,arm)/std::max(.001f,len2(arm));
    const V3 near=offset+arm*clamp(at,-1,1);
    return std::abs(dot(near,normal))<strikeMargin && len2(near)<radius*radius;
}

// Only the foot of each leg is in the street fixture index. Leave the centre arch open.
bool abovePylonFoot(V3 p) {
    if (p.z<3.4f || p.z>91 || std::abs(p.x)>2.2f) return false;
    const float y=std::abs(p.y);
    const float offset=p.z<=50 ? 16.45f-.145f*p.z : 9.2f+.055f*(p.z-50);
    const float half=lerp(1.94f,.94f,sat(p.z/90))+strikeMargin;
    if (std::abs(p.x)<=half && std::abs(y-offset)<=half) return true;
    if (std::abs(p.x)>1.4f) return false;
    return (std::abs(p.z-49.8f)<1.65f && y<9.6f) ||
           (p.z>37 && p.z<50 && std::abs(y-lerp(11.f,3.8f,(p.z-38)/11))<1.3f);
}

// Three 64 m trusses on Low Span. A gap between ties is open above the traffic.
bool freightSteel(float station,float edge,float z) {
    if (std::abs(station)>96.6f || z<0 || z>16) return false;
    const float x=std::abs(std::remainder(station,64.f));
    const float top=10.8f+.14f*(32-x);
    const float tie=std::min(x,32-x);
    if (tie<.6f && edge<1.8f && std::abs(z-top)<.72f) return true;
    if (std::abs(edge-1.5f)>.7f || z>top+.7f) return false;
    const float panel=std::abs(std::remainder(x,16.f));
    return tie<.7f || z>=top-.7f || std::abs(panel-8*(1-z/top))<.7f;
}

// Use the banked pavement and the thin lip of the girder, leaving clear air below it.
bool inDeck(const Road& road,int i,V2 axis,float run,V3 p) {
    const V2 d=p.xy()-road.path[i].xy();
    const float along=dot(d,axis),across=cross(axis,d);
    if (along < -strikeMargin || along>run+strikeMargin) return false;
    const float edge=std::abs(across)-road.halfWidth;
    const float lip=road.deck==Deck::HighBridge ? 2.65f : road.deck==Deck::LowBridge ? 2.f : Road::flangeWidth;
    if (edge>lip+strikeMargin) return false;
    const float t=sat(along/run),s=lerp(road.arc[i],road.arc[i+1],t);
    const float z=lerp(road.path[i].z,road.path[i+1].z,t);
    if (road.deck==Deck::LowBridge && freightSteel(s-road.length()*.5f,edge,p.z-z)) return true;
    if (p.z>z+3) return false;
    const float rim=std::copysign(road.halfWidth,across);
    const float top=road.surface(s,edge>0 ? rim : across).z;
    const float rail=edge>=-strikeMargin && edge<=.45f+strikeMargin ? 1.2f : 0.f;
    if (p.z>top+rail+strikeMargin) return false;
    const float depth=lerp(.53f,road.girder(z),sat((-edge/road.halfWidth-.15f)/.17f));
    return p.z>=road.surface(s,rim).z-depth-strikeMargin;
}

// The ground layout already includes the walls, terminal bays and parked aircraft.
bool skyportStrike(const City& city,V3 p) {
    const float z=p.z-Shelf;
    const V2 tower=p.xy()-skyport::Tower.center;
    if (len2(tower)<20*20 && z>=0 && z<113) {
        const float r=len(tower);
        if (r<.85f || (z<77 && r<4.8f) || (z>=71 && z<90 && r<section(z,{{71,5},{78,13},{85,16},{90,5}}))) return true;
        if (std::abs(r-18.5f)<1 && std::abs(z-94.1f+.17f*tower.x+.09f*tower.y)<1.1f) return true;
        if (z<77) {
            const float reach=section(z,{{0,14.2f},{10,10.6f},{26,7.4f},{46,5.7f},{62,6.6f},{76.5f,11.6f}});
            for (int i=0;i<3;++i) {
                const V2 blade=dir(Tau*i/3-.5f*Pi);
                if (std::abs(dot(tower,blade)-reach+1)<2 && std::abs(cross(blade,tower))<2.3f) return true;
            }
        }
    }
    if (z>66) return false;
    for (V2 mast:skyport::Masts)
        if (z<skyport::MastTop+1 && len2(p.xy()-mast)<3*3) return true;
    if (city.garageSlab(p,strikeMargin)) return true;
    for (const auto& site:skyport::Hangars) {
        const V2 d=p.xy()-site.center;
        if (std::abs(d.y)>site.half.y+strikeMargin || std::abs(d.x)>site.half.x) continue;
        const float t=d.x/site.half.x;
        const float roof=9+22*std::sqrt(1-t*t);
        if (z>roof+strikeMargin) continue;
        if (z>=roof-1.2f || (d.y>=site.half.y-1 && z>=21) || (d.y<=1.4f-site.half.y && z>=5.6f)) return true;
    }
    const auto& shed=skyport::AirshipHangar;
    const V2 d=p.xy()-shed.center;
    if (d.x<=shed.half.x && d.x>=-shed.half.x-41 && std::abs(d.y)<shed.half.y+1 && z>14) {
        const float end=std::min(0.f,d.x+shed.half.x)/40;
        const float scale=std::sqrt(std::max(.001f,1-end*end));
        const float side=d.y/(shed.half.y*scale);
        const float shell=side*side+std::pow(z/(64*scale),2/.86f);
        if (std::abs(shell-1)<.06f) return true;
    }
    return false;
}

bool inAirship(V3 p) {
    if (p.x < -78 || p.x>80) return false;
    const float radius=section(p.x,{{-78,.05f},{-70,4.4f},{-52,11.8f},{-30,18.6f},{-5,22.4f},{18,23},
                                    {40,21.2f},{58,16.4f},{70,10},{76.5f,4.4f},{79,.6f}})+strikeMargin;
    if (len2(V2{p.y,p.z/.97f})<=radius*radius) return true;
    if (p.x>=-10 && p.x<=33 && std::abs(p.y)<4.4f && std::abs(p.z+24)<4.3f) return true;
    // Four diagonal tail fins and the two pairs of lift ducts.
    const V2 out=unit(V2{1,.92f}),d{std::abs(p.y),std::abs(p.z)};
    const float t=(dot(d,out)-12.5f)/18.5f;
    if (t>=0 && t<=1 && std::abs(cross(out,d))<lerp(1.5f,.8f,t) &&
        p.x<=lerp(-44.f,-60.f,t) && p.x>=lerp(-69.f,-74.5f,t)) return true;
    const V2 side{d.x,p.z};
    return (std::abs(p.x-27)<2 && len2(side-V2{24.6f,-13.5f})<12) ||
           (std::abs(p.x+31)<2 && len2(side-V2{22.4f,-11.5f})<12);
}

} // namespace

bool planeStrike(const City& city,const Airfield& field,const Traffic& traffic,
                 const Airfield::Flight& from,const Airfield::Flight& to) {
    if (std::min(from.p.z,to.p.z)>1000) return false;
    const auto& body=skyport::airframe(to.craft);
    const V3 tip=wingTip(to.craft);
    const Frame start=from.frame(),end=to.frame();
    const V3 center=(from.p+to.p)*.5f;
    float radius2=0,step2=0,low=std::numeric_limits<float>::max(),high=-low;
    const auto track=[&](V3 a,V3 b) {
        radius2=std::max({radius2,len2(a-center),len2(b-center)});
        step2=std::max(step2,len2(b-a));
        low=std::min({low,a.z,b.z});
        high=std::max({high,a.z,b.z});
        return std::pair{a,b};
    };
    const auto path=[&](V3 local) {return track(start.point(local),end.point(local));};
    std::array<std::pair<V3,V3>,48> points{
        path({body.nose,0,.38f*body.height}),path(pilotEye(to.craft)),path({0,0,.23f*body.height}),
        path({0,0,.48f*body.height}),path({-body.tail,0,.46f*body.height})
    };
    std::size_t count=5;
    const float length=body.nose+body.tail;
    const bool rotor=skyport::rotorcraft(to.craft);
    const bool heli=skyport::helicopter(to.craft);
    const bool tandem=to.craft==skyport::Craft::Chinook || to.craft==skyport::Craft::Crossbill;
    V3 hub{0,0,.95f*body.height},front{};
    if (rotor) {
        const auto& fit=fittings(to.craft);
        points[count++]=path(fit.tail);
        points[count++]=path({0,0,body.height});
        for (float side:{-1.f,1.f}) {
            points[count++]=path({tip.x,side*tip.y,tip.z});
            if (heli) {
                points[count++]=path({fit.main.x,side*fit.main.y,strikeMargin});
                if (side>0 || fit.nose.y!=0) points[count++]=path({fit.nose.x,side*fit.nose.y,strikeMargin});
            }
        }
        // Sweep the rim regardless of blade phase. On a drone the outer motors
        // run around the body, while a helicopter's disc projects past its nose.
        if (tandem) {
            // Each mast is outboard of its truck, the forward one a deck lower.
            hub.x=.5f*(fit.main.x+fit.tail.x);
            front={.5f*(fit.nose.x+fit.eye.x),0,.78f*body.height};
        }
        const int samples=tandem ? 12 : heli ? 16 : 8;
        for (int i=0;i<samples;++i) {
            const V2 d=dir(Tau*i/samples);
            if (heli) {
                const V3 blade{d*body.halfSpan,0};
                points[count++]=path(hub+blade);
                if (tandem) points[count++]=path(front+blade);
            } else points[count++]=path({d.x*(d.x>0 ? body.nose : body.tail),d.y*body.halfSpan,tip.z});
        }
    } else {
        // A flying wing has nothing standing on its tail.
        const float fin=body.halfSpan>length ? 0.f : -.76f*body.tail;
        points[count++]=path({fin,0,body.height});
        // Big planes get more probes, so that no pole fits between two of them.
        const int ribs=std::clamp(int(std::ceil(tip.y/3)),4,11);
        for (int i=1;i<=ribs;++i) for (float side:{-1.f,1.f}) {
            const float t=float(i)/float(ribs);
            points[count++]=path({tip.x*t,side*tip.y*t,lerp(.46f*body.height,tip.z,t)});
        }
    }
    if (length>24) for (int i=1,n=std::min(16,int(length/4.5f));i<n;++i)
        points[count++]=path({lerp(body.nose,-body.tail,float(i)/float(n)),0,.42f*body.height});
    if (!rotor && std::min(from.stow,to.stow)<.995f) for (float side:{0.f,-1.f,1.f}) {
        const auto wheel=[&](float stow) {return gearContact(to.craft,side,stow)+Up*strikeMargin;};
        points[count++]=track(start.point(wheel(from.stow)),end.point(wheel(to.stow)));
    }
    const auto paths=std::span(points).first(count);
    const float radius=std::sqrt(radius2)+strikeMargin;
    low-=strikeMargin;
    high+=strikeMargin;
    const auto near=[&](V3 p,float reach) {return len2(center-p)<(radius+reach)*(radius+reach);};
    const auto box=[&](const Frame& frame,V3 half,V3 motion=V3{}) {
        for (const auto& [a,b]:paths)
            if (crossesBox(strikeLocal(frame,a+motion),strikeLocal(frame,b),half)) return true;
        return (heli && cutsRotor(end.point(hub),end.z,body.halfSpan,frame,half)) ||
               (tandem && cutsRotor(end.point(front),end.z,body.halfSpan,frame,half));
    };
    const auto solid=[&](const Footprint& f) {
        if (f.base.z>high || f.base.z+f.height<low) return false;
        const float reach=radius+.5f*(f.size.x+f.size.y);
        if (len2(f.base.xy()-center.xy())>reach*reach) return false;
        if (f.fixture!=Fixture::Solid)
            for (const auto& piece:traffic.broken) if (piece.matches(f.base)) return false;
        return box(pose(f.base+Up*(.5f*f.height),f.yaw),V3{f.size,f.height}*.5f);
    };
    // Curved surfaces are sampled with overlapping probes, including both ends of a step.
    const int steps=std::max(1,int(std::ceil(std::sqrt(step2)/(1.7f*strikeMargin))));
    const auto sweep=[&](auto inside,V3 motion=V3{}) {
        for (const auto& [a,b]:paths) for (int k=0;k<=steps;++k)
            if (inside(lerp(a+motion,b,float(k)/steps))) return true;
        return false;
    };

    // A stay can reach 144 m along a bridge from the tile of its tower.
    const int left=cellCoord(center.x-radius)-1,rightEdge=cellCoord(center.x+radius)+1;
    const int top=cellCoord(center.y-radius)-1,bottom=cellCoord(center.y+radius)+1;
    for (int y=top-1;y<=bottom+1;++y)
        for (int x=left-1;x<=rightEdge+1;++x) {
            const auto found=city.cells.find(cellKey(x,y));
            if (found==city.cells.end()) continue;
            const Cell& cell=found->second;
            for (auto [foot,head]:cell.stays) {
                if (foot.z>high+.21f || head.z<low-.21f) continue;
                const V3 axis=head-foot;
                const V3 closest=foot+axis*sat(dot(center-foot,axis)/len2(axis));
                if (!near(closest,.21f)) continue;
                const V3 along=unit(axis),side=unit(cross(Up,along));
                const Frame wire{(foot+head)*.5f,along,side,cross(along,side)};
                const V3 half{.5f*len(axis),.16f,.16f};
                if (box(wire,half)) return true;
                // A thin cable can pass between probes along a wing.
                for (int k=0;k<=steps;++k) {
                    const float t=float(k)/steps;
                    const auto at=[&](V3 p){return strikeLocal(wire,lerp(start.point(p),end.point(p),t));};
                    const V3 root=at({0,0,.46f*body.height});
                    if (crossesBox(root,at(tip),half) || crossesBox(root,at({tip.x,-tip.y,tip.z}),half)) return true;
                }
            }
            if (x<left || x>rightEdge || y<top || y>bottom) continue;
            for (int id:cell.lots) {
                const Lot& lot=city.lots[id];
                if (lot.landmark==Landmark::None && solid(lot.solid(low))) return true;
            }
            for (const auto& tower:cell.towers) if (solid(tower)) return true;
            for (const auto& roof:cell.roofs) if (solid(roof)) return true;
            for (const auto& fixture:cell.fixtures) if (solid(fixture)) return true;
            for (Span span:cell.spans) {
                const Road& road=city.roads[span.road];
                if (road.deck!=Deck::HighBridge && road.deck!=Deck::LowBridge && road.deck!=Deck::Viaduct) continue;
                const int i=span.segment;
                const V3 a=road.path[i],b=road.path[i+1];
                if (road.deck==Deck::HighBridge && std::abs(fromCrest(a))==150 && len2(a.xy()-center.xy())<(radius+19)*(radius+19)) {
                    const Frame tower=pose(a,heading(road.tangent(road.arc[i]).xy()));
                    if (sweep([&](V3 p){return abovePylonFoot(strikeLocal(tower,p));})) return true;
                }
                const float height=road.deck==Deck::LowBridge ? 16.f : 5.f;
                if (low>std::max(a.z,b.z)+height || high<std::min(a.z,b.z)-7) continue;
                const V2 delta=b.xy()-a.xy();
                const float run=len(delta);
                if (run<.001f || !near((a+b)*.5f,run*.5f+road.halfWidth+std::max(height,7.f))) continue;
                const V2 axis=delta/run;
                if (sweep([&](V3 p){return inDeck(road,i,axis,run,p);})) return true;
            }
        }
    if (low<Shelf+114 && center.y+radius>=skyport::Low.y && center.y-radius<=skyport::High.y &&
        std::abs(center.x)<=skyport::High.x+radius && sweep([&](V3 p){return skyportStrike(city,p);})) return true;

    // Stunt parks: the cage from both sides, whatever stands inside and the ribbons.
    for (const StuntPark& park:StuntParks) {
        if (low>Shelf+StuntPark::NetWall+StuntPark::NetVault+1 || len2(center.xy()-park.center)>(radius+len(park.half))*(radius+len(park.half))) continue;
        const V3 floor{park.center,Shelf};
        const auto caged=[&](V3 p) {
            V3 inward;
            return park.gate(p-floor) || park.net(p-floor,inward)>0;
        };
        for (const auto& [a,b]:paths) if (caged(a)!=caged(b)) return true;
        const auto& tracks=parkLayout(park).tracks;
        if (sweep([&](V3 p) {
                const V3 at=p-floor;
                if (park.edge(at.xy())<0) return false;
                if (const float top=park.rise(at.xy(),nullptr,at.z);top>.3f && at.z<top && !park.bridges(at.xy())) return true;
                return std::any_of(tracks.begin(),tracks.end(),[&](const ParkTrack& track) {
                    float s=-1,side=0;
                    if (at.x<track.low.x-1 || at.x>track.high.x+1 || at.y<track.low.y-1 || at.y>track.high.y+1 || at.z>track.high.z+1) return false;
                    if (!track.find(at,s,side,strikeMargin+.3f) || std::abs(side)>track.half) return false;
                    const Frame on=track.at(s,side);
                    return std::abs(dot(at-on.origin,on.z))<strikeMargin;
                });
            })) return true;
    }

    // Test the previous point relative to where the other vehicle was one tick ago.
    for (const auto& car:traffic.cars) {
        if (!near(car.p,10)) continue;
        Frame frame=trafficFrame(city,car);
        const V3 half{car.halfLength(),car.halfWidth(),car.height()*.5f};
        frame.origin+=frame.z*half.z;
        if (box(frame,half,car.velocity*FixedDt)) return true;
    }
    for (const auto& flight:field.flights) {
        if (skyport::flyable(flight.craft) || !near(flight.p,50)) continue;
        const Frame frame=flight.frame();
        for (const auto& part:solidParts(flight.craft)) for (float side:{-1.f,1.f}) {
            if ((part.base.y==0 && side<0) || (part.base.z==0 && flight.stow>.95f)) continue;
            const V3 half=V3{part.size,part.height}*.5f;
            const V3 local{part.base.x,side*part.base.y,part.base.z+half.z};
            if (box(frame.compose(pose(local,part.yaw)),half,flight.velocity*FixedDt)) return true;
        }
    }
    if (low<260) for (int i=0;i<Blimps;++i) {
        const Frame frame=blimpFrame(i,field.time);
        if (!near(frame.origin,85)) continue;
        const V3 motion=frame.origin-blimpFrame(i,field.time-FixedDt).origin;
        if (sweep([&](V3 p){return inAirship(strikeLocal(frame,p));},motion)) return true;
    }
    return false;
}

} // namespace night
