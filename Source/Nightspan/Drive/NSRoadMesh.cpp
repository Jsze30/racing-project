#include "NSMesh.h"
#include <initializer_list>
#include <tuple>

namespace night {
namespace {

constexpr Mat pavement{0x9da3af,.39f,0,0,Surface::Asphalt};
constexpr Mat whiteLine{0xe5e4d9,.42f,0,.065f,Surface::Marking};
constexpr Mat amberLine{0xd9a441,.42f,0,.055f,Surface::Marking};
// Coloured asphalt. Road.ush keeps a third of a color, so a full red comes out as a dull brick a little darker than the lane beside it.
constexpr Mat redField{0xe00000,.42f,0,0,Surface::Asphalt},ochreField{0xcb8900,.42f,0,0,Surface::Asphalt};
constexpr Mat rumble{pavement.color,.39f,-41,0,Surface::Marking}; // Grooves beside a highway, which Paint.ush mills by this metal.
constexpr float paintLift=.008f,fieldLift=.004f; // Lines lie on top of a colored field.
constexpr float wholeBar=-2; // Paint.ush draws no wheel track there, so stop bars and crossings stay whole.
constexpr float paintRepeat=3.2f;
constexpr float loweredCurb=Curb::entrance;
constexpr float curbEase=1.5f;
constexpr float slabScore=.019f;
constexpr float lidHalf=.2f,lidCenter=.44f,lidDepth=.17f;
constexpr float crownInset=1.45f;
constexpr float dashPeriod=Road::dashPeriod;
constexpr float reflectorPhase=5.f;
constexpr float tireOffset=.79f;
constexpr float wearSetback=6.f;

bool cityStreet(const Road& road) {
    return road.deck==Deck::Ground && !road.wide() &&
        (road.kind==Street::Local || road.kind==Street::Avenue);
}

Zone district(const Road& road) {return zoneAt(road.at(road.length()*.5f).xy());}

// How long ago a road was paved, from 0 to 1. The name of a street decides, so one drives along the same surface for a
// while, and here and there a block was laid last year. Highways are kept smooth and dark, the pass is not.
float streetAge(const Road& road) {
    if (road.wide() || road.oneWay) return .15f;
    if (road.kind==Street::Ridge) return .8f;
    if (!cityStreet(road)) return .5f;
    unsigned seed=17;
    for (char c:road.name) seed=mixBits(seed+unsigned(static_cast<unsigned char>(c)));
    float age=Rng{seed}.range(-.42f,.42f);
    switch (district(road)) {
        case Zone::Kiln:
        case Zone::Breakwater: age+=.78f; break;
        case Zone::Lantern:
        case Zone::Highbank: age+=.62f; break;
        case Zone::Northline: age+=1.f; break;
        case Zone::Crown:
        case Zone::Skyport: age+=.42f; break;
        case Zone::Helix: age+=.24f; break;
        default: age+=.5f;
    }
    if (Rng{mixBits(unsigned(road.a)*911u+unsigned(road.b))}.value()<.25f) age=.04f;
    return sat(age);
}

// Asphalt pales with its age. Road.ush reads it back from the color, and Paint.ush from the finish of the paint.
RGB streetTone(const Road& road) {return mixColor(0x868b95,0xafb5c2,streetAge(road));}

// Lantern still drives on setts, off its avenues. Freight and bridges need slabs, which Road.ush casts by the finish.
Mat streetFinish(const Road& road) {
    const bool city=cityStreet(road);
    if (city && road.kind==Street::Local && district(road)==Zone::Lantern) return paved(Cover::Setts,0x8f867c,.66f);
    if ((city && district(road)==Zone::Kiln) || road.deck==Deck::HighBridge || road.deck==Deck::LowBridge)
        return {0xb8b5ab,.3f,0,0,Surface::Asphalt};
    Mat mat=pavement;
    mat.color=streetTone(road);
    return mat;
}
bool isCast(const Mat& mat) {return mat.surface==Surface::Asphalt && mat.rough<.345f;}

Mat aged(Mat paint,const Road& road) {
    paint.rough=.42f+.08f*streetAge(road); // Lines have to read at 160 km/h, so they are never left to fade.
    return paint;
}

// Where Road.ush and Paint.ush count a point across the road: 2 at the edge of the outer lane and 1 more per lane
// toward the middle, or 6 around the only lane of a slip road.
float laneAcross(const Road& road,float u) {
    const float width=road.lanes>1 ? road.laneOffset(1)-road.laneOffset(0) : 3.2f;
    return road.oneWay ? 6.5f-u/width : 2.5f+(road.laneOffset(road.lanes-1)-std::abs(u))/width;
}

// Keep UVs small enough for half precision in a streamed tile. CellSize is an
// integer number of repeats, so the projection continues across every cut.
V2 asphaltUV(const Cell& cell,V3 p) {
    return (p.xy()-cellCenter(cell.x,cell.y))*.25f;
}

// Asphalt glows nowhere and is no metal, so its shader (Road.ush) reads there where on the road a point is: across, and
// how far along the road, 1 per 128 m. `from` keeps that number small, so that half precision is enough, and always
// takes off an even number, because the shader tells odd tiles from even ones.
Mat laneMark(Mat mat,const Road& road,float from,float s,float u,float side) {
    const float shift=float(mixBits(unsigned(road.a)*7919u+unsigned(road.b)*137u+unsigned(side>0))>>8)/16777216.f;
    const float tile=2*std::floor((from/128+shift)/2),along=s/128+shift-tile;
    mat.glow=laneAcross(road,u);
    mat.metal=side<0 && !road.oneWay ? -along : along; // Both sides run with their own traffic.
    return mat;
}

struct PavingRow {
    V3 left,center,rightEdge;
    V3 tangent;
    float s;
    std::uint8_t shelter;

    V3 outward(float side) const {return {unit((at(side)-center).xy()),0};}

    V3 at(float fraction) const {
        return lerp(center,fraction<0 ? left : rightEdge,std::abs(fraction));
    }

    std::uint8_t shelterAt(const PavingRow& next,float fraction) const {
        return std::uint8_t(lerp(float(shelter),float(next.shelter),sat(fraction))+.5f);
    }
};

PavingRow roadRow(const City& city,const Road& r,float s) {
    V3 tangent=r.tangent(s);
    V3 center=r.at(s);
    V3 left=r.surface(s,-r.halfWidth),edge=r.surface(s,r.halfWidth);
    if ((s==0 || s==r.length()) && !city.branch(r)) {
        const int node=s==0 ? r.a : r.b;
        // Weld the tiny chord-angle difference at the bridge crest and ends.
        for (int id:city.nodes[node].roads) {
            const Road& other=city.roads[id];
            if (&other==&r || city.branch(other)) continue;
            V3 entering=other.a==node ? other.tangent(0) : -other.tangent(other.length());
            entering*=s==0 ? -1.f : 1.f;
            if (dot(tangent,entering)<.999f) continue;
            tangent=unit(tangent+entering);
            V3 offset{right(unit(tangent.xy()))*r.halfWidth,0};
            left=center-offset;
            edge=center+offset;
            break;
        }
    }
    return {left,center,edge,tangent,s,std::uint8_t((1-city.rainExposure(r,s))*255.f+.5f)};
}

// Dust gathers along the edge that no tire sweeps. The same station belongs to both adjoining spans.
void laneFinish(Geo g,const Road& road,unsigned seed,std::uint32_t p,std::uint32_t q,
                std::uint32_t r,std::uint32_t u,float nearStation,float farStation) {
    auto& vertices=g.mesh.vertices;
    const bool parallel=len2((vertices[u].p-vertices[p].p)-(vertices[r].p-vertices[q].p))==0;
    auto dustAt=[&](float s) {
        // The left lane is laid in reverse. Tires sweep the verge at a turn.
        const float side=nearStation<farStation ? 1.f : -1.f;
        if (road.deck==Deck::Ground) for (const auto& entry:road.driveways)
            if (entry.launch && entry.side==side && std::abs(s-entry.s)<=entry.width*.5f) return 0.f;
        const float x=s/13.f;
        auto dust=[&](unsigned i) {return Rng{mixBits(seed+i)}.range(.26f,1.f);};
        const unsigned i=unsigned(x);
        return smooth(wearSetback,wearSetback+14,std::min(s,road.length()-s))*lerp(dust(i),dust(i+1),smooth(0,1,x-i));
    };
    const Mat finish=streetFinish(road);
    const float nearDust=dustAt(nearStation),farDust=dustAt(farStation);
    // Salt dries pale along the seawall. In the freight yards the tires
    // push clay to the verge. Sample the shared row, even at district edges.
    auto residue=[&](std::uint32_t edge) -> RGB {
        if (cityStreet(road)) {
            switch (zoneAt(vertices[edge].p.xy())) {
                case Zone::WestQuay:
                case Zone::Breakwater:
                case Zone::Skyport:
                case Zone::Speedway: return 0xbcb9ac;
                case Zone::Kiln: return 0x92715d;
                case Zone::Lantern: return 0x8b7d6d;
                default: break;
            }
        }
        return 0x786e63;
    };
    const RGB nearTone=residue(u),farTone=residue(r);
    auto sample=[&](std::uint32_t i,std::uint32_t j,float t,float dust,RGB tone) {
        const Vertex a=vertices[i],b=vertices[j];
        Mat mat=a.mat;
        mat.shelter=std::uint8_t(lerp(float(a.mat.shelter),float(b.mat.shelter),t)+.5f);
        mat.glow=lerp(a.mat.glow,b.mat.glow,t);
        mat.metal=lerp(a.mat.metal,b.mat.metal,t);
        mat.color=mixColor(finish.color,tone,dust);
        mat.rough=lerp(a.mat.rough,b.mat.rough,t)+(isCast(finish) ? 0.f : .105f*dust);
        if (t==1) {
            vertices[j].mat=mat;
            return j;
        }
        return g.vertex(lerp(a.p,b.p,t),lerp(a.n,b.n,t),lerp(a.uv,b.uv,t),mat);
    };
    // Insert the samples into the existing two triangles. Keep the
    // p-r diagonal on bends and changing crossfalls, including banked decks.
    auto prevNear=p,prevFar=q,prevDiagonal=p;
    auto column=[&](float offset,float grit) {
        const float t=offset/road.halfWidth;
        auto nextNear=sample(p,u,t,grit*nearDust,nearTone);
        auto nextFar=sample(q,r,t,grit*farDust,farTone);
        if (parallel) {
            g.face(prevNear,prevFar,nextFar);
            g.face(prevNear,nextFar,nextNear);
        } else {
            auto diagonal=nextFar==r ? r : sample(p,r,t,grit*lerp(nearDust,farDust,t),farTone);
            if (prevNear!=prevDiagonal) g.face(prevNear,prevDiagonal,diagonal);
            g.face(prevNear,diagonal,nextNear);
            g.face(prevDiagonal,prevFar,nextFar);
            if (nextFar!=diagonal) g.face(prevDiagonal,nextFar,diagonal);
            prevDiagonal=diagonal;
        }
        prevNear=nextNear;
        prevFar=nextFar;
    };
    const float swept=road.laneOffset(road.lanes-1)+1.02f;
    column(swept,0);
    if (road.wide()) column(road.halfWidth-.46f,.24f);
    else if (cityStreet(road)) column(swept+.33f,.26f);
    column(road.halfWidth,.77f);
}

void pave(Geo g,const Cell& cell,const PavingRow& a,const PavingRow& b,std::span<const V3> seam,
          const Road& road,bool wear,V2 waiting) {
    const bool startTip=len2(a.rightEdge-a.left)<1e-8f;
    const bool endTip=len2(b.rightEdge-b.left)<1e-8f;
    if (startTip && endTip) return;
    // Cars drip and brake in front of a junction, on the side that drives toward it. The shader reads it from the finish.
    const Mat finish=streetFinish(road);
    const bool setts=finish.surface==Surface::Concrete;
    auto mark=[&](Mat mat,V3 p,const PavingRow& r,float side) {
        if (setts) return mat;
        const bool onward=road.oneWay || side>0;
        const float stop=onward ? road.length()-waiting.y-r.s : r.s-waiting.x;
        if (!isCast(mat) && (onward ? waiting.y : waiting.x)>0) mat.rough=lerp(mat.rough,.77f,smooth(26,4,stop)); // Up to 1 it would blacken the street before the bar.
        return laneMark(mat,road,a.s,r.s,dot((p-r.center).xy(),right(unit(r.tangent.xy()))),side);
    };
    // Left edge, crown as seen from the left and from the right side, right edge.
    auto row=[&](const PavingRow& r) {
        Mat asphalt=finish;
        asphalt.shelter=r.shelter;
        auto point=[&](V3 p,V3 across,float side) {
            return g.vertex(p,cross(r.tangent,across),asphaltUV(cell,p),mark(asphalt,p,r,side));
        };
        if (len2(r.rightEdge-r.left)<1e-8f)
            return g.vertex(r.center,Up,asphaltUV(cell,r.center),mark(asphalt,r.center,r,1));
        auto index=point(r.left,r.center-r.left,-1);
        point(r.center,r.rightEdge-r.left,-1);
        point(r.center,r.rightEdge-r.left,1);
        point(r.rightEdge,r.rightEdge-r.center,1);
        return index;
    };
    const auto first=row(a),last=row(b);
    if (wear && !setts && b.s>wearSetback && a.s<road.length()-wearSetback) {
        const unsigned seed=unsigned(road.a)*7919u+unsigned(road.b)*137u;
        laneFinish(g,road,seed,first+2,last+2,last+3,first+3,a.s,b.s);
        laneFinish(g,road,mixBits(seed),last+1,first+1,first,last,b.s,a.s);
        return;
    }
    const auto farLeft=endTip ? last : last+1,farRight=endTip ? last : last+2;
    const auto nearLeft=startTip ? first : first+1,nearRight=startTip ? first : first+2;
    const auto anchor=endTip ? nearLeft : farLeft;
    auto prev=first;
    for (V3 p:seam) {
        PavingRow at=a;
        at.s+=dot(p-a.center,a.tangent);
        at.center=a.center+a.tangent*(at.s-a.s);
        auto next=g.vertex(p,Up,asphaltUV(cell,p),mark(finish,p,at,-1));
        g.face(prev,next,anchor);
        prev=next;
    }
    g.face(prev,last,anchor);
    if (!startTip && !endTip) g.face(first,farLeft,nearLeft);
    if (!endTip) g.face(nearRight,farRight,last+3);
    if (!startTip) g.face(nearRight,endTip ? last : last+3,first+3);
}

// Use the existing panel corners for damp edges, retaining Geo's choice of
// diagonal on twisted cuts. A degenerate panel may emit no vertices.
void dampen(Geo g,size_t first,float a,float b,float c=0,float d=0,float wetRoughness=.32f) {
    if (g.mesh.vertices.size()!=first+4) return;
    for (float wet:{a,b,c,d}) {
        Mat& m=g.mesh.vertices[first++].mat;
        if (wet<=0) continue;
        m.color=mixColor(m.color,0x282e30,wet);
        m.rough=lerp(m.rough,wetRoughness,wet);
    }
}

float grateHalf(float length) {return std::min(.39f/length,.45f);}
int slabCount(float length) {return std::max(1,int(std::round(length/2.f)));}

// Each knot gives the fraction along the original panel, riser height and
// blend into the plain distant slab. Clip finishes without moving the iron.
template<class Emit>
void curbSections(std::span<const V3> knots,float s,float t,Emit emit) {
    for (size_t i=1;i<knots.size();++i) {
        const V3 a=knots[i-1],b=knots[i];
        const float lo=std::max(a.x,s),hi=std::min(b.x,t);
        if (lo>=hi) continue;
        auto height=[&](float x) {
            if (x==a.x) return a.y;
            if (x==b.x) return b.y;
            return lerp(a.y,b.y,(x-a.x)/(b.x-a.x));
        };
        emit(lo,hi,height(lo),height(hi));
    }
}

// The 35 cm channel falls 20 mm to the curb. Replace a short section with
// the grate itself, keeping both the frame and the openings on that slope.
void channel(Geo g,V3 a,V3 b,V3 lipA,V3 lipB,V3 frontA,V3 frontB,float length,
             bool inlet,bool approach,int detail,std::span<const V3> knots,bool driveway) {
    const Mat bed{0x7c7d7a,.46f,0,0,Surface::Concrete};
    auto band=[&](float s,float t,float y,float z,Mat m) {
        auto point=[&](float x,float u) {return lerp(lerp(a,b,x),lerp(lipA,lipB,x),u);};
        g.quad(point(s,y),point(t,y),point(t,z),point(s,z),m,
               {(t-s)*length/2.4f,(z-y)*.35f/2.4f},{s*length/2.4f,y*.35f/2.4f});
    };
    // Leaves and sand follow the low side of the fall. The material reads them from the metal of a slab.
    auto silted=[&](float s,float t,float y) {
        const auto first=g.mesh.vertices.size();
        band(s,t,y,1,bed);
        if (g.mesh.vertices.size()!=first+4) return;
        g.mesh.vertices[first+2].mat.metal=g.mesh.vertices[first+3].mat.metal=-1;
    };
    auto run=[&](float s,float t) {
        if (detail) {
            return silted(s,t,0);
        }
        band(s,t,0,.09f,{0x363a3c,.57f});
        silted(s,t,.09f);
    };
    auto face=[&](float s,float t) {
        curbSections(knots,s,t,[&](float x,float y,float h,float k) {
            const auto first=g.mesh.vertices.size();
            V3 p=lerp(lipA,lipB,x),q=lerp(lipA,lipB,y);
            V3 u=lerp(frontA,frontB,x),v=lerp(frontA,frontB,y);
            if (driveway) {
                u+=Up*(h-Curb::rise);
                v+=Up*(k-Curb::rise);
            }
            g.quad(p,q,v,u,
                   {0x777773,.58f,0,0,Surface::Concrete},{(y-x)*length/2.4f,.06f},{x*length/2.4f,0});
            dampen(g,first,.52f,.52f);
            // The material reads the height of the face from here and lets tires rub along it.
            if (!detail && g.mesh.vertices.size()==first+4)
                for (int i=0;i<4;++i) g.mesh.vertices[first+i].mat.metal=i<2 ? -1.f : -.2f;
        });
    };
    if (!inlet || length<.5f) {
        run(0,1);
        return face(0,1);
    }
    float lo=.5f-grateHalf(length),hi=1-lo;
    run(0,lo);
    run(hi,1);
    Mat iron{0x77756c,.47f,.6f,0,Surface::Metal};
    band(lo,hi,0,.17f,iron);
    band(lo,hi,.83f,1,iron);
    for (int i=0;i<17;++i)
        band(lerp(lo,hi,i/17.f),lerp(lo,hi,(i+1)/17.f),.17f,.83f,
             i%2 ? Mat{0x13181c,.68f} : iron);
    if (!approach) return face(0,1);
    // Recess the inlet under a cast lintel, keeping the grate and bevel edges.
    face(0,lo);
    face(hi,1);
    V3 p=lerp(lipA,lipB,lo),q=lerp(lipA,lipB,hi);
    V3 u=p+Up*.09f,v=q+Up*.09f;
    V3 inset{right(unit((q-p).xy()))*.045f,0};
    constexpr Mat throat{0x101419,.74f};
    g.quad(p,q,v+inset,u+inset,throat);
    g.tri(p,u+inset,u,throat);
    g.tri(q,v,v+inset,throat);
    g.quad(u,u+inset,v+inset,v,throat);
    g.quad(u,v,lerp(frontA,frontB,hi),lerp(frontA,frontB,lo),iron);
}

Mat curbstone(Zone zone) {
    switch (zone) {
        case Zone::Lantern: return {0x786a61,.68f,0,0,Surface::Concrete};
        case Zone::WestQuay: return {0xb1b7b6,.44f,.55f,0,Surface::Metal};
        case Zone::Kiln: return {0xd8a453,.57f,0,0,Surface::Marking};
        case Zone::Crown: return {0xb2b4b6,.53f,0,0,Surface::Concrete};
        default: return {0xaaa599,.62f,0,0,Surface::Concrete};
    }
}

RGB walkColor(Zone zone) {
    switch (zone) {
        case Zone::Crown: return 0x898e94;
        case Zone::Lantern: return 0x786d66;
        case Zone::WestQuay: return 0x747d80;
        case Zone::Breakwater: return 0x6e7776;
        case Zone::Kiln: return 0x766c60;
        case Zone::Helix: return 0x838e8e;
        case Zone::Northline: return 0x797672;
        case Zone::Highbank: return 0x807f73;
        case Zone::Skyport:
        case Zone::Speedway: return 0x8b9092;
    }
    return 0x797977;
}

// Replace the middle of a level slab with a flush access lid. The two
// rings share their corners exactly and leave the slab perimeter intact.
template<class Map>
void accessLid(Geo g,std::array<V3,4> slab,const std::array<V3,4>& original,Map uv,Mat concrete) {
    auto inset=[&](float x,float y) {
        auto at=[&](float s,float t) {
            return lerp(lerp(original[0],original[1],s),lerp(original[3],original[2],s),t);
        };
        return std::array{at(.5f-x,lidCenter-y),at(.5f+x,lidCenter-y),
                          at(.5f+x,lidCenter+y),at(.5f-x,lidCenter+y)};
    };
    const auto frame=inset(lidHalf,lidDepth),lid=inset(.18f,.145f);
    for (int i=0;i<4;++i) {
        int j=(i+1)%4;
        g.panel(slab[i],slab[j],frame[j],frame[i],concrete,
                uv(slab[i]),uv(slab[j]),uv(frame[j]),uv(frame[i]));
        g.quad(frame[i],frame[j],lid[j],lid[i],steel(i==2 ? 0x827b70 : 0x393635,.48f));
    }
    g.quad(lid[0],lid[1],lid[2],lid[3],{0x595c5b,.49f,.58f,0,Surface::Metal},{.68f,.46f});
}

// Continue the fitted rays of the walk, including the second Bezier on
// tight returns. A fresh normal offset can fold across the next panel.
V2 walkRun(const City& city,V3 edge,V3 back) {
    const V2 ray=(back-edge).xy();
    const float width=len(ray);
    // End flush against the narrow maintenance walks, separator and pad.
    if (width<1.f) return {};
    // Leave 40 cm inside a 4.4 m return for the last curve of the toe.
    const V2 run=ray*(.86f*smooth(1.f,2.15f,width));
    if (city.garage.road>=0 && len2((back-city.garage.p).xy())<CellSize*CellSize) {
        // Ferry Street shares its inside walk with the launch apron.
        // Allow one 8 m span for the taper before the 18 m garage base.
        const V2 along=dir(city.garage.yaw),delta=(back-city.garage.p).xy();
        const float x=dot(delta,along),y=cross(along,delta);
        const Road& apron=city.roads[city.garage.road];
        if (x>=-18-8 && x<=dot((apron.path.back()-city.garage.p).xy(),along)+apron.halfWidth &&
            y<0 && y>-apron.edgeRadius() && cross(along,run)>0) return {};
    }
    return waterAt(back.xy()+run) ? V2{} : run;
}

// Clip each wing along its actual crease, even through slab scores and
// panel boundaries. The crease runs from the high rear to the low rim.
template<class Map>
void drivewayWalk(Geo g,V3 p,V3 q,V3 r,V3 u,float h,float k,Map uv,Mat slab,
                  float wetA=0,float wetB=0,int detail=2) {
    const float rear=detail ? 0.f : .2f;
    auto strip=[&](V3 a,V3 b,V3 c,V3 d,float x,float y,float z,float w) {
        const auto first=g.mesh.vertices.size();
        g.panel(a,b,c,d,slab,uv(a),uv(b),uv(c),uv(d));
        if (detail<2) dampen(g,first,x*wetA,y*wetB,z*wetB,w*wetA,detail ? .32f : .18f);
    };
    if (h==k) return strip(p,q,r,u,1,1,rear,rear);
    auto crease=[](V3 rim,V3 back,float height) {
        if (height==Curb::rise) return back;
        if (height==loweredCurb) return rim;
        V3 v=lerp(rim,back,(height-loweredCurb)/(Curb::rise-loweredCurb));
        v.z=rim.z;
        return v;
    };
    const V3 a=crease(p,u,h),b=crease(q,r,k);
    const float x=lerp(1.f,rear,(h-loweredCurb)/(Curb::rise-loweredCurb));
    const float y=lerp(1.f,rear,(k-loweredCurb)/(Curb::rise-loweredCurb));
    strip(p,q,b,a,1,1,y,x);
    strip(a,b,r,u,x,y,rear,rear);
}

// Use the existing apron folds for the utility course, concrete and drain.
// Cut a flush slot only where opposite edges translate exactly. Splitting
// a twisted quad would choose a different diagonal from the tire surface.
void apronFinish(Geo g,V3 p,V3 q,V3 v,V3 u,Mat mat,V2 lo,V2 hi,bool utility,bool last,bool drain,int detail) {
    const bool slot=drain && last;
    if (utility) {
        mat.color=mixColor(mat.color,0x46423e,detail ? .27f : .58f);
        mat.rough=.74f;
    } else if (slot) {
        mat={detail ? 0x66696au : 0x575b5bu,.42f,.38f,0,Surface::Metal};
    }
    const float width=len(u-p);
    if (!detail && (slot || (utility && !drain)) && width>.15f && len2((q-p)-(v-u))==0) {
        const float cut=(slot ? .042f : .024f)/width;
        const V3 a=lerp(p,u,cut),b=lerp(q,v,cut);
        g.quad(p,q,b,a,slot ? Mat{0x202526,.41f} : Mat{0x383937,.75f});
        p=a;
        q=b;
        lo.y=lerp(lo.y,hi.y,cut);
    }
    g.panel(p,q,v,u,mat,lo,{hi.x,lo.y},hi,{lo.x,hi.y});
}

// Walk with the street on the left. The lip, eased nose, scored slabs and
// outer slope share a section. The back of the walk stays up at curb cuts.
// Ribbed plates of buff stone warn whoever cannot see that the walk ends here. They lie flush, so no tire feels them.
void tactilePlate(Geo g,V3 rimA,V3 rimB,V3 rearA,V3 rearB,int detail) {
    const float width=len((rearA-rimA).xy());
    if (width<1.f || len(rimB-rimA)<.3f) return;
    auto band=[&](float from,float to,float lift,Mat mat) {
        auto point=[&](V3 rim,V3 rear,float away) {return lerp(rim,rear,away/width)+Up*lift;};
        g.quad(point(rimA,rearA,from),point(rimB,rearB,from),point(rimB,rearB,to),point(rimA,rearA,to),mat);
    };
    band(.14f,.74f,.004f,paved(Cover::Pavers,0xd6ad58,.7f));
    if (!detail) for (int i=0;i<5;++i) band(.19f+.11f*i,.24f+.11f*i,.008f,{0xb8924a,.68f});
}

void curb(Geo g,const City& city,V3 a,V3 b,V3 outA,V3 outB,V3 backA,V3 backB,V2 runA,V2 runB,float hA,float hB,
          int detail,bool inlet=false,bool approach=false,bool capStart=false,bool capEnd=false,float service=-1,
          std::span<const V3> cuts={},bool midblock=false,const Cell* launch=nullptr) {
    const float length=len(b-a);
    if (length<.001f) return;
    const std::array defaults{V3{0,hA,0},V3{1,hB,0}};
    const auto knots=cuts.empty() ? std::span<const V3>(defaults) : cuts;
    if (g.mesh.layout) {
        if (cuts.empty()) {
            g.mesh.layout->curbs.push_back({a,b,backA,backB,hA,hB,runA,runB});
            return;
        }
        curbSections(knots,0,1,[&](float x,float y,float h,float k) {
            g.mesh.layout->curbs.push_back({lerp(a,b,x),lerp(a,b,y),lerp(backA,backB,x),lerp(backA,backB,y),
                                            h,k,lerp(runA,runB,x),lerp(runA,runB,y),true});
        });
        return;
    }
    const Zone zone=zoneAt((a.xy()+b.xy())*.5f);
    const V3 lipA=a+Curb::channel*outA-Up*Curb::depth,lipB=b+Curb::channel*outB-Up*Curb::depth;
    const V3 topA=lipA+Up*hA,topB=lipB+Up*hB;
    const V3 rimA=topA+outA*Curb::nose,rimB=topB+outB*Curb::nose;
    const bool hasWalk=len2((backA-rimA).xy())>.000001f;
    const V3 rearA=hasWalk ? backA+Up*Curb::top : rimA;
    const V3 rearB=hasWalk ? backB+Up*Curb::top : rimB;
    auto asphalt=[&](V3 p,V3 q,V3 v,V3 u) {
        g.panel(p,q,v,u,pavement,asphaltUV(*launch,p),asphaltUV(*launch,q),asphaltUV(*launch,v),asphaltUV(*launch,u));
    };
    constexpr Mat skirt{0x55585a,.7f,0,0,Surface::Concrete};
    const RGB distant=zone==Zone::Lantern ? 0x918780 : zone==Zone::Crown ? 0xa7aaac : 0x979892;
    const bool finishWalk=midblock && len2(runA)>0 && len2(runB)>0;
    // The material scores the slabs of the walk, straight across. The apron behind it drops up to 33 cm in a curve that
    // would bend such a joint into an S, so small stones cover it.
    const int slabs=std::max(1,int(std::round(length/1.3f)));
    const float walkway=detail==2 ? 0.f : Walkway-float(mixBits(unsigned(std::lround(8*a.x))*31u+unsigned(std::lround(8*a.y)))%24)/64;
    if (len2(runA)+len2(runB)>0) {
        Mat finish=forecourt((rearA.xy()+rearB.xy())*.5f,true);
        if (finish.metal!=paved(Cover::Pavers,0,0).metal) finish.metal=paved(Cover::Setts,0,0).metal;
        apronSections(city,rearA,rearB,runA,runB,[&](V3 start,V3 end,float zA,float zB,float from,float to) {
            V3 p=start,q=end;
            // A drop over 10% across a standard 1.85 m run needs a toe drain.
            const bool drain=std::min(start.z-zA,end.z-zB)>.19f;
            float last=0;
            auto band=[&](float t) {
                const float fall=smooth(0,1,t);
                const V3 u{start.xy()+runA*t,lerp(start.z,zA,fall)};
                const V3 v{end.xy()+runB*t,lerp(end.z,zB,fall)};
                const V2 lo{from*slabs,1+last},hi{to*slabs,1+t};
                if (launch) asphalt(p,q,v,u);
                else if (finishWalk) apronFinish(g,p,q,v,u,finish,lo,hi,last==0,t==1,drain,detail);
                else g.panel(p,q,v,u,finish,lo,{hi.x,lo.y},hi,{lo.x,hi.y});
                // A grid break is internal to the apron. Only cap real ends.
                if (capStart && from==0 && len2(runA)>0) g.quad(p,u,u-Up*.55f,p-Up*.55f,skirt);
                if (capEnd && to==1 && len2(runB)>0) g.quad(v,q,q-Up*.55f,v-Up*.55f,skirt);
                p=u;
                q=v;
                last=t;
            };
            if (!detail) band(.15f);
            if (detail<2) {band(.33f);band(.67f);}
            if (!detail) band(.85f);
            band(1);
        });
    } else if (detail<2) {
        g.quad(rearA,rearB,backB-Up*.4f,backA-Up*.4f,skirt,{length/2.4f,.23f});
    }
    if (detail==2) {
        if (launch) {
            asphalt(a,b,rimB,rimA);
            return asphalt(rimA,rimB,rearB,rearA);
        }
        Mat slab{distant,.62f,0,0,Surface::Concrete};
        if (capStart) g.quad(a,rearA,rearA-Up*.55f,a-Up*.55f,skirt);
        if (capEnd) g.quad(rearB,b,b-Up*.55f,rearB-Up*.55f,skirt);
        if (!cuts.empty()) {
            const float fraction=(Curb::channel+Curb::nose)/len((backA-a).xy());
            auto rim=[&](V3 knot) {
                const V3 p=lerp(rimA,rimB,knot.x)+Up*(knot.y-Curb::rise);
                const V3 flat=lerp(lerp(a,b,knot.x),lerp(rearA,rearB,knot.x),fraction);
                return lerp(p,flat,knot.z);
            };
            for (size_t i=1;i<cuts.size();++i) {
                const V3 x=cuts[i-1],y=cuts[i];
                const V3 p=rim(x),q=rim(y);
                g.quad(lerp(a,b,x.x),lerp(a,b,y.x),q,p,slab);
                drivewayWalk(g,p,q,lerp(rearA,rearB,y.x),lerp(rearA,rearB,x.x),x.y,y.y,[](V3 v){return v.xy()/2.4f;},slab);
            }
            return;
        }
        if (hA==Curb::rise && hB==Curb::rise) return g.quad(a,b,rearB,rearA,slab,{length/2.4f,.9f});
        // Meet the unsplit distant walk at either end of the curb cut.
        auto cut=[](V3 edge,V3 rim,V3 rear) {
            float t=len((rim-edge).xy())/len((rear-edge).xy());
            V3 p=lerp(edge,rear,t);
            p.z=std::min(p.z,rim.z);
            return p;
        };
        V3 cutA=cut(a,rimA,rearA),cutB=cut(b,rimB,rearB);
        g.quad(a,b,cutB,cutA,slab,{length/2.4f,.23f});
        g.quad(cutA,cutB,rearB,rearA,slab,{length/2.4f,.67f},{0,.23f});
        return;
    }
    const Mat cap=curbstone(zone);
    const float bevel=detail ? 0.f : .02f;
    const V3 noseA=topA+outA*bevel,noseB=topB+outB*bevel;
    const V3 frontA=topA-Up*bevel,frontB=topB-Up*bevel;
    if (launch) {
        // Match the adjoining profile exactly. Shade the shallow channel
        // and lowered lip as one surface so the bevel doesn't flash white.
        const auto first=g.mesh.vertices.size();
        asphalt(a,b,lipB,lipA);
        asphalt(lipA,lipB,frontB,frontA);
        if (!detail) asphalt(frontA,frontB,noseB,noseA);
        asphalt(noseA,noseB,rimB,rimA);
        for (auto i=first;i<g.mesh.vertices.size();++i) g.mesh.vertices[i].n=Up;
        return asphalt(rimA,rimB,rearB,rearA);
    }
    channel(g,a,b,lipA,lipB,frontA,frontB,length,inlet,approach,detail,knots,!cuts.empty());
    auto drop=[&](float x,float h){return Up*(h-lerp(hA,hB,x));};
    if (!detail) curbSections(knots,0,1,[&](float x,float y,float h,float k) {
        const V3 start=drop(x,h),end=drop(y,k);
        Mat bevelFinish=cap;
        if (finishWalk) {
            bevelFinish.color=mixColor(cap.color,0xcac6ba,.36f);
            bevelFinish.rough=.4f;
        }
        g.quad(lerp(frontA,frontB,x)+start,lerp(frontA,frontB,y)+end,lerp(noseA,noseB,y)+end,
               lerp(noseA,noseB,x)+start,bevelFinish,{(y-x)*length/1.2f,.024f},{x*length/1.2f,0});
    });
    auto close=[&](V3 lip,V3 front,V3 nose,V3 rim,V3 rear,bool start) {
        auto fill=[&](V3 p,V3 q) {
            if (!start) std::swap(p,q);
            g.quad(p,q,q-Up*.55f,p-Up*.55f,skirt);
        };
        if (!detail) fill(front,nose);
        fill(nose,rim);
        if (hasWalk) fill(rim,rear);
        // Close the exposed channel end below the walking surface.
        V3 edge=start ? a : b;
        fill(edge,lip);
    };
    if (capStart) close(lipA,frontA,noseA,rimA,rearA,true);
    if (capEnd) close(lipB,frontB,noseB,rimB,rearB,false);

    // Keep the scores in the surface, including where a span crosses a cell.
    const V2 street=(rimB-rimA).xy();
    auto uv=[&](V3 p) {
        const float away=cross(street,(p-rimA).xy())/cross(street,(rearA-rimA).xy());
        const V2 start=lerp(rimA,rearA,away).xy(),along=lerp(rimB,rearB,away).xy()-start;
        return V2{slabs*dot(p.xy()-start,along)/len2(along),away};
    };
    const int count=slabCount(length);
    Rng rng{mixBits(unsigned(std::lround(4*(a.x+3200))) ^ (unsigned(std::lround(4*(a.y+2700)))<<15))};
    // Keep the slab sequence identical when the narrow joints drop out.
    Rng joints{mixBits(rng.seed)};
    // Let one wet patch span several slabs. Water gathers at the grate
    // and along the lowered edge of a crossing.
    Rng rain{mixBits(joints.seed)};
    const float center=inlet ? .5f : rain.range(.25f,.75f);
    const float radius=rain.range(2.5f,4.2f);
    const float pool=inlet ? .50f : std::max(0.f,rain.range(-.17f,.54f));
    auto runoff=[&](float x) {
        float height=lerp(hA,hB,x);
        for (size_t i=1;i<cuts.size();++i) {
            const V3 p=cuts[i-1],q=cuts[i];
            if (x<=q.x) {height=lerp(p.y,q.y,(x-p.x)/(q.x-p.x));break;}
        }
        float low=smooth(Curb::rise,loweredCurb,height);
        float splash=length<1.2f ? 0 : pool*smooth(radius,0,std::abs(x-center)*length);
        return std::max(.39f*low,splash);
    };
    const float contrast=detail ? .55f : 1.f;
    const RGB cement=mixColor(walkColor(zone),distant,detail ? .22f : 0.f);
    auto section=[&](float s,float t,Mat stone,Mat slab,float wetA,float wetB,bool lid) {
        curbSections(knots,s,t,[&](float x,float y,float h,float k) {
            const V3 start=drop(x,h),end=drop(y,k);
            const V3 p=lerp(rimA,rimB,x)+start,q=lerp(rimA,rimB,y)+end;
            const V3 r=lerp(rearA,rearB,y),u=lerp(rearA,rearB,x);
            const auto block=g.mesh.vertices.size();
            g.quad(lerp(noseA,noseB,x)+start,lerp(noseA,noseB,y)+end,q,p,stone,
                   {(y-x)*length/1.2f,.16f},{x*length/1.2f,0});
            if (finishWalk && !detail) dampen(g,block,0,0,.12f+.46f*wetB,.12f+.46f*wetA);
            if (!hasWalk) return;
            if (lid && x<=(s+t)*.5f && (s+t)*.5f<y)
                return accessLid(g,{p,q,r,u},{lerp(rimA,rimB,s),lerp(rimA,rimB,t),
                                               lerp(rearA,rearB,t),lerp(rearA,rearB,s)},uv,slab);
            if (!cuts.empty()) {
                const float wetX=lerp(wetA,wetB,(x-s)/(t-s)),wetY=lerp(wetA,wetB,(y-s)/(t-s));
                return drivewayWalk(g,p,q,r,u,h,k,uv,slab,wetX,wetY,detail);
            }
            const auto first=g.mesh.vertices.size();
            g.panel(p,q,r,u,slab,uv(p),uv(q),uv(r),uv(u));
            if (detail) return dampen(g,first,wetA,wetB);
            dampen(g,first,wetA,wetB,.2f*wetB,.2f*wetA,.18f);
        });
    };
    float damp=.12f;
    for (int i=0;i<count;++i) {
        float s=float(i)/count,t=float(i+1)/count;
        const Mat slab{cement,.56f,walkway,0,Surface::Concrete};
        Mat stone=cap;
        const bool lid=service>=s && service<t;
        float wetA=damp,wetB=.12f;
        if (length>=1.2f) {
            stone.color=tint(cap.color,1+contrast*rng.range(-.18f,.05f));
            if (zone==Zone::Kiln) stone.color=mixColor(stone.color,0x858079,rng.range(.05f,.67f));
            wetB=contrast*rng.range(.04f,.26f);
        }
        damp=wetB;
        if (!detail) {
            wetA+=runoff(s);
            wetB+=runoff(t);
        }
        if (!detail && length>=1.2f) {
            const Mat joint{mixColor(0x22282b,cement,joints.range(.08f,.35f)),.65f};
            const float score=slabScore/length;
            section(s,s+score,joint,slab,wetA,wetA,false);
            s+=score;
        }
        if (finishWalk && length>=1.2f) {
            const float wear=Rng{mixBits(rng.seed)}.range(.04f,.29f);
            stone.color=mixColor(stone.color,0xbcb8aa,wear);
            stone.rough-=wear*.48f;
        }
        section(s,t,stone,slab,wetA,wetB,lid);
    }
    if (hasWalk && cuts.empty() && std::max(hA,hB)<loweredCurb+.001f)
        tactilePlate(g,rimA+drop(0,hA),rimB+drop(1,hB),rearA,rearB,detail);
}

// One candidate per five lamp stations on each side, upstream of a post
// and clear of the furniture bays halfway between them. Return a fraction
// in the direction the walk is laid, or -1 outside the owning span.
float serviceLocation(const Road& road,float a,float b,float side) {
    constexpr float pitch=24, reserve=19;
    int gaps=int(std::floor((road.length()-2*reserve)/pitch));
    float first=.5f*(road.length()-pitch*gaps);
    int group=int(std::floor(((a+b)*.5f-first)/(5*pitch)));
    if (group<0 || 5*group+4>gaps) return -1;
    Rng rng{mixBits(unsigned(road.a)*7919u+unsigned(road.b)*137u+2u*unsigned(group)+unsigned(side>0))};
    float target=first+(5*group+1+rng.index(3))*pitch-side*4;
    if (target<a || target>=b) return -1;
    return side>0 ? (target-a)/(b-a) : (b-target)/(b-a);
}

// Choose hardware once on the uncut parent, in the original laying direction.
auto curbHardware(const Road& r,const PavingRow& a,const PavingRow& b,float side,
                  float start,float end,bool garage) {
    // One inlet just upstream of each return, plus staggered midblock drains.
    auto contains=[&](float s){return a.s<=s && s<b.s;};
    float phase=side<0 ? 21.f : 8.f;
    float drain=phase+38*std::ceil((a.s-phase)/38);
    bool approach=side<0 ? start>0 && contains(start+6) : end>0 && contains(r.length()-end-6);
    bool midblock=contains(drain) && (garage || (drain>start+16 && drain<r.length()-end-16));
    bool inlet=approach || midblock;
    float service=-1;
    if (!inlet && !garage && a.at(side).z==b.at(side).z && b.s-a.s>=5 &&
        dot(a.outward(side),b.outward(side))>.99999f)
        service=serviceLocation(r,a.s,b.s,side);
    return std::tuple{inlet,approach,service};
}

// The same driveway can straddle an arbitrary number of pavement panels.
// Work in road stations until the final reversal onto the left sidewalk.
std::vector<V3> drivewayCuts(const Road& r,float a,float b,float side,bool distant) {
    std::vector<V3> cuts;
    // Start the distant transition beyond the wing, even when the wing
    // ends precisely on a cell boundary. The near gutter never tapers.
    const float reach=distant ? 2*curbEase : curbEase;
    for (const auto& entry:r.driveways) {
        if (entry.side!=side) continue;
        const float lo=entry.s-entry.width*.5f,hi=entry.s+entry.width*.5f;
        if (lo-reach>=b || hi+reach<=a) continue;
        if (cuts.empty()) {
            cuts.reserve(6);
            cuts={{a,Curb::rise,1},{b,Curb::rise,1}};
        }
        for (int i:{0,1}) {
            auto& end=cuts[i];
            const float distance=std::max(lo-end.x,end.x-hi);
            end.y=std::min(end.y,lerp(loweredCurb,Curb::rise,sat(distance/curbEase)));
            end.z=std::min(end.z,sat((distance-curbEase)/curbEase));
        }
        // Mouths are disjoint but their wings can meet, even across a
        // panel boundary. Keep the lower profile up to the shared crest.
        bool sharedStart=false;
        float wing=curbEase;
        for (const auto& other:r.driveways) {
            if (other.side!=side) continue;
            if (other.s<entry.s) sharedStart|=lo-(other.s+other.width*.5f)<=2*curbEase;
            if (other.s>entry.s) wing=std::min(wing,((other.s-other.width*.5f)-hi)*.5f);
        }
        auto knot=[&](float s,float height) {
            if (s>a && s<b) cuts.push_back({s,height,0});
        };
        // Only the earlier mouth emits the intersection of the two ramps.
        if (!sharedStart) knot(lo-curbEase,Curb::rise);
        knot(lo,loweredCurb);
        knot(hi,loweredCurb);
        knot(hi+wing,lerp(loweredCurb,Curb::rise,wing/curbEase));
    }
    for (auto& knot:cuts) knot.x=(side>0 ? knot.x-a : b-knot.x)/(b-a);
    std::sort(cuts.begin(),cuts.end(),[](V3 p,V3 q){return p.x<q.x;});
    return cuts;
}

// Each launch has its own road. Clip to the original stations, even when
// several straight spans share a single distant paving panel.
V2 launchCut(const Road& road,float side,float a,float b) {
    for (const auto& entry:road.driveways) {
        if (!entry.launch || entry.side!=side) continue;
        const float lo=std::max(a,entry.s-entry.width*.5f),hi=std::min(b,entry.s+entry.width*.5f);
        if (lo<hi) return {lo,hi};
    }
    return {};
}

void roadCurb(Geo g,const City& city,const Cell& cell,const Road& r,const PavingRow& a,const PavingRow& b,float side,
              float start,float end,int detail,bool garage,bool stop,bool resume) {
    V3 p=a.at(side),q=b.at(side);
    V3 u=a.outward(side),v=b.outward(side);
    // Leave a 1 cm joint in the garage's 80 cm reserve against Ferry
    // Street so the two skirts do not overlap or catch a tire.
    // On the opposite side the quay's concrete pad begins at the curb.
    float width=garage ? (side<0 ? .79f : Curb::channel+Curb::nose) : r.edgeRadius()-r.halfWidth;
    if (side<0) {
        std::swap(p,q);
        std::swap(u,v);
        std::swap(stop,resume);
    }
    const V3 backP=p+u*width,backQ=q+v*width;
    const V2 runP=walkRun(city,p,backP),runQ=walkRun(city,q,backQ);
    const V2 cut=g.mesh.layout ? V2{} : launchCut(r,side,a.s-curbEase,b.s+curbEase);
    const V2 mouth{std::max(a.s,cut.x),std::min(b.s,cut.y)};
    const bool distant=detail==2 && !g.mesh.layout;
    const std::size_t first=g.mesh.vertices.size();
    if (mouth.x>=mouth.y) {
        // A drain or utility lid can straddle a wing in the adjoining panel.
        const auto [inlet,approach,service]=detail || cut.x<cut.y ? std::tuple{false,false,-1.f} :
                                                                   curbHardware(r,a,b,side,start,end,garage);
        const auto cuts=drivewayCuts(r,a.s,b.s,side,distant);
        // Clear the entire panel at driveways, painted approaches and launches.
        const bool midblock=detail<2 && !garage && cityStreet(r) && cuts.empty() &&
            a.s>=start+wearSetback && b.s<=r.length()-end-wearSetback &&
            std::none_of(Jumps.begin(),Jumps.end(),[&](const Jump& jump) {
                const V2 delta=(p.xy()+q.xy())*.5f-jump.toe.xy();
                const float reach=190.f+4.f+.5f*len(q-p);
                return len2(delta-jump.direction*clamp(dot(delta,jump.direction),0,jump.length))<=reach*reach;
            });
        curb(g,city,p,q,u,v,backP,backQ,runP,runQ,Curb::rise,Curb::rise,detail,
             inlet,approach,resume,stop,service,cuts,midblock);
    } else {
        // Interpolate the same four chords and apron runs as the collision
        // layout. Re-sampling a curved road here would move the cut off them.
        auto section=[&](float lo,float hi,bool launch) {
            if (lo>=hi) return;
            const float x=(side>0 ? lo-a.s : b.s-hi)/(b.s-a.s);
            const float y=(side>0 ? hi-a.s : b.s-lo)/(b.s-a.s);
            const float h=launch ? loweredCurb : Curb::rise;
            const auto wings=launch ? std::vector<V3>{} : drivewayCuts(r,lo,hi,side,distant);
            curb(g,city,lerp(p,q,x),lerp(p,q,y),lerp(u,v,x),lerp(u,v,y),
                 lerp(backP,backQ,x),lerp(backP,backQ,y),lerp(runP,runQ,x),lerp(runP,runQ,y),
                 h,h,detail,false,false,resume && x==0,stop && y==1,-1,wings,false,launch ? &cell : nullptr);
        };
        section(a.s,mouth.x,false);
        section(mouth.x,mouth.y,true);
        section(mouth.y,b.s,false);
    }
    for (std::size_t i=first; i<g.mesh.vertices.size(); ++i) g.mesh.vertices[i].mat.shelter=a.shelter;
}

// The apron, turnout and motorway ramps all peel off to the right of a
// straight section. Only pave the part outside that section. At the seam,
// sample the rendered edge chord, including its changing crown.
float edgeHeight(const Road& r,float s,float side) {
    s=clamp(s,0,r.length());
    auto it=std::upper_bound(r.arc.begin()+1,r.arc.end()-1,s);
    float a=*(it-1),b=*it;
    return lerp(r.surface(a,side*r.halfWidth).z,r.surface(b,side*r.halfWidth).z,(s-a)/(b-a));
}

bool trimBranch(const City& city,const Road& r,PavingRow& a,PavingRow& b,std::vector<V3>& knots) {
    bool fromStart=!city.apron(r) && a.s+b.s<r.length();
    int node=fromStart ? r.a : r.b;
    // The fork shares a straight edge only near the split. A long slip can
    // cross back under that edge after it has descended to another deck.
    if (r.kind==Street::Ramp) {
        const float distance=fromStart ? a.s : r.length()-b.s;
        if (city.nodes[node].signal || distance>Road::forkReach) return true;
    }
    V2 intoBranch=r.outwardAxis(node);
    for (int id:city.nodes[node].roads) {
        const Road& through=city.roads[id];
        if (city.branch(through)) continue;
        V2 axis=through.outwardAxis(node);
        if (dot(axis,intoBranch)<.9f) continue;
        V2 out=right(axis)*(fromStart ? 1.f : -1.f);
        V2 start=city.nodes[node].p.xy();
        auto gap=[&](V3 p) {
            float d=dot(p.xy()-start,out)-through.halfWidth;
            return std::abs(d)<.00025f ? 0.f : d;
        };
        bool forward=through.a==node;
        float side=forward==fromStart ? 1.f : -1.f;
        auto station=[&](V3 p) {
            float d=dot(p.xy()-start,axis);
            return forward ? d : through.length()-d;
        };
        auto seam=[&](V3 p) {
            float d=dot(p.xy()-start,axis);
            return V3{start+axis*d+out*through.halfWidth,edgeHeight(through,station(p),side)};
        };
        if (city.apron(r)) {
            // Narrow the eight metre apron to the receiving lane at its tip.
            for (PavingRow* row:{&a,&b}) {
                float tip=smooth(10,0,r.length()-row->s);
                row->rightEdge=lerp(row->rightEdge,seam(row->rightEdge),tip);
            }
        }
        float ga=gap(a.rightEdge),gb=gap(b.rightEdge);
        if (ga<=0 && gb<=0) return false;
        float leftA=gap(a.left),leftB=gap(b.left);
        if (leftA>0 && leftB>0) break;
        V3 crossingPoint{};
        if (leftA*leftB<0)
            crossingPoint=seam(lerp(a.left,b.left,leftA/(leftA-leftB)));
        auto trim=[&](PavingRow& row,float left,float distance) {
            if (distance<=0) {
                V3 tip=seam(lerp(a.rightEdge,b.rightEdge,ga/(ga-gb)));
                row.left=row.center=row.rightEdge=tip;
            } else if (left<=0) {
                row.left=seam(lerp(row.left,row.rightEdge,-left/(distance-left)));
                row.center=lerp(row.left,row.rightEdge,.5f);
            }
        };
        trim(a,leftA,ga);
        trim(b,leftB,gb);
        // A single touching row needs the shared height but has no shared run.
        if ((leftA==0 && leftB>0) || (leftB==0 && leftA>0)) break;
        // The left edge can enter or leave the mainline between two rows.
        // Preserve that corner and each mainline vertex in the shared run.
        if (leftA>0) knots.push_back(crossingPoint);
        float s=station(leftA>0 ? crossingPoint : a.left);
        float t=station(leftB>0 ? crossingPoint : b.left);
        auto begin=std::upper_bound(through.arc.begin(),through.arc.end(),std::min(s,t)+.0005f);
        auto first=knots.size();
        for (auto it=begin;it!=through.arc.end() && *it<std::max(s,t)-.0005f;++it)
            knots.push_back(through.surface(*it,side*through.halfWidth));
        if (t<s) std::reverse(knots.begin()+first,knots.end());
        if (leftB>0) knots.push_back(crossingPoint);
        break;
    }
    return true;
}

// Use the same diagonal as pave(). Bilinear interpolation cuts through
// the triangle on one side of a changing crown and floats on the other.
V3 stripPoint(const PavingRow& a,const PavingRow& b,float s,float u) {
    float t=(s-a.s)/(b.s-a.s);
    float left=u<0 ? -1.f : 0.f;
    float across=u-left;
    V3 start=a.at(left),end=b.at(left+1);
    if (across<t) return start+(b.at(left)-start)*t+(end-b.at(left))*across;
    return start+(a.at(left+1)-start)*across+(end-a.at(left+1))*t;
}

// Road Lines 004 has black margins. Keep the chipped edges at columns
// 86 and 189 across the stroke and run its long axis down the road.
V2 paintUV(float across,float along) {
    return {.336f+.402f*across,along};
}
// Any other shape than a stroke has to stay clear of those margins and edges, at one scale both ways.
float shapeRepeat(float low,float high) {return (high-low)/(.8f*.402f);}
V2 paintUV(float across,float low,float high,float along) {
    return paintUV(.1f+.8f*(across-low)/(high-low),along/shapeRepeat(low,high));
}

void stripe(Geo g,const Road& road,const PavingRow& a,const PavingRow& b,float start,float end,
            float left,float edge,Mat m,float repeatsPerMeter=0) {
    const float barStart=start,barDepth=end-start;
    start=std::max(start,a.s);
    end=std::min(end,b.s);
    if (end-start<.0005f) return;
    auto corner=[&](float s,float u) {
        return stripPoint(a,b,s,u)+Up*paintLift;
    };
    auto panel=[&](float from,float to,Mat ink) {
        V3 p=corner(from,left),q=corner(to,left),u=corner(to,edge),v=corner(from,edge);
        if (ink.surface==Surface::Marking) {
            const auto first=g.mesh.vertices.size();
            ink=aged(ink,road);
            ink.shelter=a.shelter;
            if (a.shelter!=b.shelter) ink.shelter=a.shelterAt(b,(from-a.s)/(b.s-a.s));
            if (!repeatsPerMeter) { // Stop bar, including pieces cut by a paving row.
                ink.metal=wholeBar;
                float w=len(a.rightEdge-a.center)/paintRepeat;
                auto uv=[&](float s,float y){return paintUV((s-barStart)/barDepth,y*w);};
                g.panel(p,q,u,v,ink,uv(from,left),uv(to,left),uv(to,edge),uv(from,edge));
            } else {
                // Stagger parallel strokes and rebase by whole repeats across cuts.
                float phase=std::fmod(from*repeatsPerMeter+left,1.f);
                float finish=phase+(to-from)*repeatsPerMeter;
                g.panel(p,q,u,v,ink,paintUV(0,phase),paintUV(0,finish),
                        paintUV(1,finish),paintUV(1,phase));
            }
            if (g.mesh.vertices.size()!=first+4) return;
            if (a.shelter!=b.shelter) {
                const auto farShelter=a.shelterAt(b,(to-a.s)/(b.s-a.s));
                g.mesh.vertices[first+1].mat.shelter=farShelter;
                g.mesh.vertices[first+2].mat.shelter=farShelter;
            }
            if (ink.metal==0) for (size_t i=0;i<4;++i)
                g.mesh.vertices[first+i].mat.metal=-1-laneAcross(road,(i<2 ? left : edge)*road.halfWidth);
            return;
        }
        float phase=std::fmod(from*.5f,1.f);
        float across=std::fmod(left*len(a.rightEdge-a.center)*.5f,1.f);
        g.quad(p,q,u,v,ink,{(to-from)*.5f,len(v-p)*.5f},{phase,across});
    };
    float u=(left+edge)*.5f;
    float split=lerp(a.s,b.s,u<0 ? u+1 : u);
    float side=u<0 ? -1.f : 1.f;
    float twist=(b.at(side)-b.center).z-(a.at(side)-a.center).z;
    if (std::abs(twist)>.003f && split>start+.002f && split<end-.002f) {
        panel(start,split,m);
        panel(split,end,m);
    } else panel(start,end,m);
}

void catEye(Geo g,V3 p,V3 tangent,RGB color) {
    Geo stud=g.local(p,heading(tangent.xy()),std::asin(clamp(tangent.z,-1,1)));
    constexpr Mat base{0x494a48,.46f,.35f};
    Mat lens=lit(color,.65f);
    for (float sign:{-1.f,1.f}) {
        float x=sign*.078f,y=sign*.052f;
        stud.quad({x,-y,.006f},{x,y,.006f},{x*.46f,y,.034f},{x*.46f,-y,.034f},lens);
    }
    stud.quad({-.036f,-.052f,.034f},{.036f,-.052f,.034f},
              {.036f,.052f,.034f},{-.036f,.052f,.034f},base);
}

void longitudinal(Geo g,const City& city,const Road& r,const PavingRow& a,const PavingRow& b,
                  float start,float end,int detail) {
    const float w=r.halfWidth;
    const bool bridge=r.deck==Deck::HighBridge || r.deck==Deck::LowBridge;
    float lo=start>0 ? start+.4f : 0;
    float hi=r.length()-(end>0 ? end+.4f : 0);
    if (bridge) {
        lo=.1f;
        hi=r.length()-.1f;
        for (float side:{-1.f,1.f}) {
            float u=side<0 ? -1.f : 0.f;
            for (float joint:{0.f,hi}) {
                stripe(g,r,a,b,joint,joint+.07f,u,u+1,steel(0x272d32));
                stripe(g,r,a,b,joint+.07f,joint+.1f,u,u+1,steel(0x84898c));
            }
        }
    }
    const bool clipped=std::min(len2(a.rightEdge-a.left),len2(b.rightEdge-b.left))<4*w*w-.1f;
    // End on a whole repeat where continuous stripes cross road IDs.
    const float rate=std::max(1.f,std::round(r.length()/paintRepeat))/r.length();
    city.stripes(r,(a.s+b.s)*.5f,clipped,[&](float offset,bool amber,float on,float period) {
        float left=(offset-Road::stripeHalfWidth)/w,rightLine=(offset+Road::stripeHalfWidth)/w;
        if (!period) {
            if (!amber) {
                const V2 mouth=launchCut(r,offset<0 ? -1.f : 1.f,a.s,b.s);
                if (mouth.x<mouth.y) {
                    stripe(g,r,a,b,lo,std::min(mouth.x,hi),left,rightLine,whiteLine,rate);
                    return stripe(g,r,a,b,std::max(mouth.y,lo),hi,left,rightLine,whiteLine,rate);
                }
            }
            stripe(g,r,a,b,lo,hi,left,rightLine,amber ? amberLine : whiteLine,rate);
            if (amber || detail || !r.wide()) return;
            const float out=offset<0 ? -1.f : 1.f,near=(offset+out*.35f)/w,far=(offset+out*.70f)/w;
            stripe(g,r,a,b,lo,hi,std::min(near,far),std::max(near,far),rumble,rate);
        } else for (float s=std::floor(a.s/period)*period;s<b.s;s+=period)
            stripe(g,r,a,b,std::max(lo,s),std::min(hi,s+on),left,rightLine,whiteLine,rate);
    });
    if (detail || city.branch(r)) return;
    float s=std::ceil((a.s-reflectorPhase)/dashPeriod)*dashPeriod+reflectorPhase;
    if (s>=b.s || s<lo || s>hi) return;
    auto reflect=[&](float u,RGB color) {
        catEye(g,stripPoint(a,b,s,u/w),r.tangent(s),color);
    };
    if (r.lanes>1) {
        for (float side:{-1.f,1.f}) reflect(side*r.laneDivider(),0xe9f5fb);
    } else reflect(0,0xffb44e);
}

// Clip a convex marking to a half-plane, keeping any height on its edges.
// Intersecting a quad and a triangle needs at most seven vertices.
void clip(std::array<V3,8>& poly,int& n,V2 normal,float limit) {
    if (!n) return;
    std::array<V3,8> next{};
    int count=0;
    V3 last=poly[n-1];
    float before=dot(last.xy(),normal)-limit;
    for (int k=0;k<n;++k) {
        V3 current=poly[k];
        float now=dot(current.xy(),normal)-limit;
        if (now*before<0) next[count++]=lerp(last,current,before/(before-now));
        if (now>=0) next[count++]=current;
        last=current;
        before=now;
    }
    poly=next;
    n=count;
}

// Input is (station, lateral meters). Work in a unit square on each side of
// the crown and split on the same diagonal as pave, even on the garage bend.
void imprint(Geo g,const Road& road,const PavingRow& a,const PavingRow& b,
             std::initializer_list<V2> shape,Mat mat,float lift=paintLift) {
    const float width=road.halfWidth;
    const bool track=mat.surface==Surface::Asphalt;
    if (!track) mat=aged(mat,road);
    mat.shelter=a.shelter;
    if (track) lift=fieldLift;
    const V2 origin=cellCenter(cellCoord(a.center.x),cellCoord(a.center.y));
    const auto [low,high]=std::minmax_element(shape.begin(),shape.end(),[](V2 p,V2 q) {return p.y<q.y;});
    const float repeat=shapeRepeat(low->y,high->y),rebase=repeat*std::floor(a.s/repeat);
    for (float left:{-1.f,0.f}) {
        V3 p=a.at(left),q=b.at(left),r=b.at(left+1),u=a.at(left+1);
        for (bool lower:{true,false}) {
            std::array<V3,8> poly{};
            int n=0;
            for (V2 v:shape) poly[n++]={(v.x-a.s)/(b.s-a.s),v.y/width-left,0};
            if (lower) {
                clip(poly,n,{0,1},0);
                clip(poly,n,{-1,0},-1);
                clip(poly,n,{1,-1},0);
            } else {
                clip(poly,n,{1,0},0);
                clip(poly,n,{0,-1},-1);
                clip(poly,n,{-1,1},0);
            }
            if (n<3) continue;
            V3 dx=lower ? q-p : r-u,dy=lower ? r-q : u-p;
            V3 normal=cross(dx,dy);
            auto base=static_cast<std::uint32_t>(g.mesh.vertices.size());
            for (int i=0;i<n;++i) {
                V3 at=p+dx*poly[i].x+dy*poly[i].y+Up*lift;
                if (a.shelter!=b.shelter) mat.shelter=a.shelterAt(b,poly[i].x);
                if (!track) mat.metal=-21-laneAcross(road,(poly[i].y+left)*width);
                if (track) mat=laneMark(mat,road,a.s,lerp(a.s,b.s,poly[i].x),(poly[i].y+left)*width,left<0 ? -1 : 1);
                const V2 lane{lerp(a.s,b.s,poly[i].x)-rebase,(poly[i].y+left)*width};
                poly[i]=at;
                g.vertex(at,normal,track ? (at.xy()-origin)*.25f : paintUV(lane.y,low->y,high->y,lane.x),mat);
                // Clipping can leave a sliver narrower than a world-space float.
                if (i>=2 && cross((poly[i-1]-poly[0]).xy(),(at-poly[0]).xy())>1e-7f)
                    g.face(base,base+i-1,base+i);
            }
        }
    }
}

// A tapered shaft and swept head, facing the legal direction of travel.
void arrow(Geo g,const Road& r,const PavingRow& a,const PavingRow& b,float s,float sign,float offset) {
    auto p=[&](float x,float y){return V2{s+sign*x,offset+sign*y};};
    V2 left=p(.58f,-.15f),edge=p(.58f,.15f),tip=p(2.2f,0);
    imprint(g,r,a,b,{p(-2.2f,-.15f),left,edge,p(-2.2f,.15f)},whiteLine);
    imprint(g,r,a,b,{left,p(.20f,-.74f),tip},whiteLine);
    imprint(g,r,a,b,{left,tip,edge},whiteLine);
    imprint(g,r,a,b,{edge,tip,p(.20f,.74f)},whiteLine);
}

// At a T the inner lane turns left and the outer lane turns right.
// Keep the bent arrow inside the actual swept lane, on the banked pavement.
void turnArrow(Geo g,const Road& r,const PavingRow& a,const PavingRow& b,float s,float sign,float offset,float turn) {
    auto p=[&](float x,float y){return V2{s+sign*x,offset+sign*y*turn};};
    auto shaft=[&](V2 l,V2 m,V2 n,V2 o) {
        if (turn>0) imprint(g,r,a,b,{l,m,n,o},whiteLine);
        else imprint(g,r,a,b,{o,n,m,l},whiteLine);
    };
    shaft(p(-2.2f,-.15f),p(.38f,-.15f),p(.38f,.15f),p(-2.2f,.15f));
    shaft(p(.38f,-.15f),p(1.23f,.46f),p(.82f,.56f),p(.38f,.15f));
    shaft(p(1.23f,.46f),p(1.27f,.68f),p(.84f,.68f),p(.82f,.56f));
    const V2 l=p(.1f,.5f), tip=p(1.06f,1.39f), rim=p(2.02f,.5f);
    if (turn>0) imprint(g,r,a,b,{l,rim,tip},whiteLine);
    else imprint(g,r,a,b,{l,tip,rim},whiteLine);
}

// Stretch the bend and swept head along the road for the low chase view.
void mergeArrow(Geo g,const Road& r,const PavingRow& a,const PavingRow& b) {
    if (a.s>=21.65f || b.s<=12.f) return;
    imprint(g,r,a,b,{{12,.42f},{14.7f,.42f},{14.7f,.88f},{12,.88f}},whiteLine);
    imprint(g,r,a,b,{{14.7f,.42f},{16,.24f},{16,.72f},{14.7f,.88f}},whiteLine);
    V2 left{16.8f,-.31f},edge{18.6f,-.13f},tip{18.65f,-1.75f};
    imprint(g,r,a,b,{{16,.24f},left,edge,{16,.72f}},whiteLine);
    imprint(g,r,a,b,{left,{14.7f,-.54f},tip},whiteLine);
    imprint(g,r,a,b,{left,tip,edge},whiteLine);
    imprint(g,r,a,b,{edge,tip,{21.65f,.05f}},whiteLine);
}

// A short pair of uneven tire prints. The narrowing ends, drift and wear
// belong to the whole braking path rather than the individual mesh span.
void scuffs(Geo g,const Road& r,const PavingRow& a,const PavingRow& b,float begin,float end,
            float offset,float drift,int detail,float strength=.32f) {
    const Mat finish=streetFinish(r);
    if (a.s>=end || b.s<=begin || finish.surface!=Surface::Asphalt) return;
    constexpr int steps=7;
    for (float tire:{-1.f,1.f}) {
        auto edge=[&](float t,float side) {
            float fade=4*t*(1-t);
            float half=.012f+fade*(tire>0 ? .093f : .076f);
            float y=offset+tireOffset*tire+drift*t*t*(2-t)+side*half;
            return V2{lerp(begin,end,t),y};
        };
        int count=detail ? 3 : steps;
        for (int i=0;i<count;++i) {
            float s=float(i)/count,t=float(i+1)/count;
            if (lerp(begin,end,t)<=a.s || lerp(begin,end,s)>=b.s) continue;
            float wear=std::sin(Pi*(s+t)*.5f)*(tire>0 ? 1 : .8f);
            Mat rubbered=finish;
            rubbered.color=tint(finish.color,1-strength*wear);
            if (!isCast(finish)) rubbered.rough+=.11f*wear;
            imprint(g,r,a,b,{edge(s,-1),edge(t,-1),edge(t,1),edge(s,1)},rubbered);
        }
    }
}

// Buses have the outer lane of two long boulevards to themselves until the lanes sort for a junction.
void busLane(Geo g,const Road& r,const PavingRow& a,const PavingRow& b,float start,float end) {
    if (!cityStreet(r) || r.kind!=Street::Avenue || (r.name!="Quay Boulevard" && r.name!="Foundry Avenue")) return;
    const float lo=std::max(a.s,start+24),hi=std::min(b.s,r.length()-end-24);
    const float inner=r.laneDivider()+.14f,outer=r.halfWidth-.22f-Road::stripeHalfWidth-.1f;
    if (hi<=lo) return;
    imprint(g,r,a,b,{{lo,inner},{hi,inner},{hi,outer},{lo,outer}},redField);
    imprint(g,r,a,b,{{lo,-outer},{hi,-outer},{hi,-inner},{lo,-inner}},redField);
}

void approachPaint(Geo g,const City& city,const Road& r,const PavingRow& a,
                   const PavingRow& b,float distance,bool forward,int detail) {
    if (r.oneWay && !forward) return;
    int node=forward ? r.b : r.a;
    const Junction& j=city.nodes[node];
    if (!distance || j.roads.size()<3) return;
    float sign=forward ? 1.f : -1.f;
    float bar=forward ? r.length()-distance : distance;
    if (j.signal || r.kind!=Street::Avenue) {
        float inner=r.wide() ? 1.8f/r.halfWidth : r.oneWay ? 0.f : r.lanes>1 ? .2f : .04f;
        float outer=r.wide() ? (r.halfWidth-2.f)/r.halfWidth : .96f;
        float lo=forward ? bar-.4f : bar;
        stripe(g,r,a,b,lo,lo+.4f,forward ? inner : -outer,forward ? outer : -inner,whiteLine);
        if (r.oneWay) stripe(g,r,a,b,lo,lo+.4f,-.96f,0,whiteLine);
    }
    Rng rng{mixBits(unsigned(node)*137u+unsigned(forward ? r.a : r.b))};
    if (r.deck==Deck::Ground && (j.signal || rng.index(3)==0)) {
        float near=bar-sign*rng.range(.7f,2.8f),far=bar-sign*rng.range(7.2f,11.5f);
        float offset=sign*r.laneOffset(rng.index(r.lanes));
        scuffs(g,r,a,b,std::min(near,far),std::max(near,far),offset,rng.range(-.24f,.29f),detail);
    }
    float s=bar-sign*14;
    if (s+2.2f<=a.s || s-2.2f>=b.s || (!j.signal && r.kind!=Street::Ramp)) return;
    V2 headingIn=-r.outwardAxis(node);
    for (int id:j.roads) {
        const Road& other=city.roads[id];
        if (other.oneWay && other.a!=node) continue;
        if (dot(headingIn,other.outwardAxis(node))>.85f) {
            for (int i=0;i<r.lanes;++i) arrow(g,r,a,b,s,sign,sign*r.laneOffset(i));
            return;
        }
    }
    if (j.signal && j.roads.size()==3 && r.lanes==2 && !r.oneWay) {
        for (int i=0;i<2;++i) turnArrow(g,r,a,b,s,sign,sign*r.laneOffset(i),i ? 1.f : -1.f);
    }
}

// Clip the asphalt triangle to each white rectangle in the arm's local frame.
// Keeping Z in the interpolation lets a crossing run over a ramp landing.
void crossing(Geo g,V3 origin,V3 p,V3 q,V3 r,const Road& road,int node,int bars,float outer) {
    const V2 axis=road.outwardAxis(node);
    const V2 lateral=right(axis);
    auto local=[&](V3 v) {
        V3 d=v-origin;
        return V3{dot(d.xy(),axis),dot(d.xy(),lateral),d.z};
    };
    V3 a=local(p),b=local(q),c=local(r);
    float inner=outer-Junction::crossingWidth;
    constexpr float margin=.3f; // Of the colored field around the bars.
    if (std::max({a.x,b.x,c.x})<=inner-margin || std::min({a.x,b.x,c.x})>=outer+margin) return;
    auto fill=[&](float y,float half,float grow,float lift,Mat paint) {
        if (y+half<=std::min({a.y,b.y,c.y}) || y-half>=std::max({a.y,b.y,c.y})) return;
        Geo ink=g.local(Frame{origin+Up*lift,{axis,0},{lateral,0},Up});
        std::array<V3,8> poly{{a,b,c}};
        int n=3;
        clip(poly,n,{1,0},inner-grow);
        clip(poly,n,{-1,0},-outer-grow);
        clip(poly,n,{0,1},y-half);
        clip(poly,n,{0,-1},-y-half);
        if (n<3) return;
        const bool field=paint.surface==Surface::Asphalt;
        if (!field) paint=aged(paint,road);
        // Keep the underlying plane and the same UVs on both sides of each cut.
        const V3 normal=cross(b-a,c-a);
        const auto base=static_cast<std::uint32_t>(ink.mesh.vertices.size());
        const V2 ground=cellCenter(cellCoord(origin.x),cellCoord(origin.y));
        for (int k=0;k<n;++k) {
            V3 v=poly[k];
            if (field) { // Seen as part of a young street, which has no cracks yet.
                paint.glow=laneAcross(road,v.y);
                paint.metal=.3f+v.x/128;
            } else paint.metal=wholeBar;
            ink.vertex(v,normal,field ? (ink.frame.point(v).xy()-ground)*.25f : paintUV(.5f+(v.y-y)/.48f,(v.x+y)/paintRepeat),paint);
            if (k>=2 && len2(cross(poly[k-1]-poly[0],v-poly[0]))>0)
                ink.face(base,base+k-1,base+k);
        }
    };
    const Zone zone=zoneAt(origin.xy());
    if (zone==Zone::Lantern || zone==Zone::Crown)
        fill(0,.435f*bars+.1f,margin,fieldLift,zone==Zone::Lantern ? redField : ochreField);
    for (int i=0;i<bars;++i) fill((i-.5f*(bars-1))*.87f,.24f,0,paintLift,whiteLine);
}

// Follow the exposed perimeter from one mouth to the next. A T has a
// straight back edge. An outside bend wraps around the node instead of
// cutting diagonally across the turning lane.
template<class Emit>
void returnCurve(V3 center,V3 p,V3 q,V2 from,V2 to,float widthP,float widthQ,
                 float outer,bool crowned,int detail,Emit emit) {
    V3 u{right(from),0},v{-right(to),0};
    float angle=cross(from,to);
    // Project the painted limits onto the straight walk, including tapers.
    // Every cut is a shared knot of the asphalt and gutter.
    auto straight=[&](V3 mid,V3 normal,V3 back,V3 end,V3 out,V2 axis,float width,bool reverse) {
        V3 rear=end+out*width;
        float lo=dot((mid-center).xy(),axis),hi=dot((end-center).xy(),axis);
        V3 prev=mid,n=normal,walk=back;
        float h=.15f;
        auto step=[&](V3 next,V3 dir,V3 edge,float height) {
            if (reverse) emit(next,prev,dir,n,edge,walk,height,h);
            else emit(prev,next,n,dir,walk,edge,h,height);
            prev=next;
            n=dir;
            walk=edge;
            h=height;
        };
        auto cut=[&](float s,float height) {
            if (s<=lo || s>=hi) return;
            float t=(s-lo)/(hi-lo);
            step(lerp(mid,end,t),unit(lerp(normal,out,t)),lerp(back,rear,t),height);
        };
        if (outer>0) {
            const float inner=outer-Junction::crossingWidth;
            cut(inner-curbEase,.15f);
            cut(inner,loweredCurb);
            cut(outer,loweredCurb);
            cut(outer+curbEase,.15f);
        } else if (crowned) cut(hi-crownInset,.15f);
        step(end,out,rear,.15f);
    };
    if (std::abs(angle)<.05f) {
        // Only the narrower approach tapers along the back of a T.
        if (dot(from,to)<0) {
            float a=dot(p-center,u),b=dot(q-center,v);
            V3 normal=a>b ? u : v;
            V3 mid=center+normal*std::max(a,b);
            V3 back=mid+normal*std::max(widthP,widthQ);
            straight(mid,normal,back,p,u,from,widthP,true);
            straight(mid,normal,back,q,v,to,widthQ,false);
        } else emit(p,q,u,v,p+u*widthP,q+v*widthQ,.15f,.15f);
        return;
    }
    if (angle<0) {
        V3 first=p-V3{from*dot((p-center).xy(),from),0};
        V3 last=q-V3{to*dot((q-center).xy(),to),0};
        straight(first,u,first+u*widthP,p,u,from,widthP,true);
        straight(last,v,last+v*widthQ,q,v,to,widthQ,false);
        p=first;
        q=last;
    }
    // Tangent-matched quarter ellipse, including differences in arm width.
    float x=cross((p-q).xy(),to)/angle;
    float y=cross(from,(q-p).xy())/angle;
    V3 c1=p-V3{from,0}*(.552285f*x);
    V3 c2=q-V3{to,0}*(.552285f*y);
    // Fit a second curve to the back corners. A normal offset folds over
    // near the tight end of a return between a local road and an avenue.
    V3 rearP=p+u*widthP,rearQ=q+v*widthQ;
    V3 r1=rearP-V3{from,0}*(.552285f*cross((rearP-rearQ).xy(),to)/angle);
    V3 r2=rearQ-V3{to,0}*(.552285f*cross(from,(rearQ-rearP).xy())/angle);
    V3 prev=p,normal=u,back=rearP;
    float h=.15f;
    constexpr int steps=12;
    const int stride=detail==2 ? 4 : detail ? 2 : 1;
    for (int i=1;i<=steps;++i) {
        // Keep the first crown sample at each end even on distant corners.
        if (i%stride && !(crowned && (i==1 || i==steps-1))) continue;
        float t=float(i)/steps;
        V3 a=lerp(lerp(p,c1,t),lerp(c1,c2,t),t);
        V3 b=lerp(lerp(c1,c2,t),lerp(c2,q,t),t);
        V3 next=i==steps ? q : lerp(a,b,t);
        V3 n=i==steps ? v : V3{-right(unit((b-a).xy())),0};
        float drop=smooth(.48f,.19f,std::abs(t-.5f));
        float height=lerp(.15f,loweredCurb,drop);
        V3 ra=lerp(lerp(rearP,r1,t),lerp(r1,r2,t),t);
        V3 rb=lerp(lerp(r1,r2,t),lerp(r2,rearQ,t),t);
        V3 rear=i==steps ? rearQ : lerp(ra,rb,t);
        emit(prev,next,normal,n,back,rear,h,height);
        back=rear;
        prev=next;
        normal=n;
        h=height;
    }
}

void intersection(Geo g,const City& city,const Cell& cell,int node,int detail) {
    float distance=city.mouth(node);
    if (!distance) return;
    const Junction& j=city.nodes[node];
    auto arms=j.roads;
    std::sort(arms.begin(),arms.end(),[&](int a,int b) {
        return heading(city.roads[a].outwardAxis(node))<heading(city.roads[b].outwardAxis(node));
    });
    auto row=[&](const Road& r) {
        float d=junctionSetback(city,r,node);
        auto result=roadRow(city,r,node==r.a ? d : r.length()-d);
        if (node==r.b) std::swap(result.left,result.rightEdge);
        return result;
    };
    // A junction is as old as the streets around it, and has their setts or slabs where most of them do.
    Mat fan=pavement;
    int same=0,mixed=0;
    for (int id:arms) {
        const Mat finish=streetFinish(city.roads[id]);
        if (finish.surface==Surface::Asphalt && !isCast(finish)) fan.color=mixColor(fan.color,finish.color,1.f/++mixed);
        else ++same;
    }
    if (same>mixed) for (int id:arms) {
        const Mat finish=streetFinish(city.roads[id]);
        if (finish.surface!=Surface::Asphalt || isCast(finish)) fan=finish;
    }
    auto point=[&](V3 p) {return g.vertex(p,Up,asphaltUV(cell,p),fan);};
    auto center=g.mesh.layout ? 0u : point(j.p);
    const bool elevated=arms.size()>=3 && std::all_of(arms.begin(),arms.end(),[&](int id) {
        return city.roads[id].deck==Deck::Viaduct;
    });
    const float outer=arms.size()>=3 && !elevated ? distance-Junction::setbackFromBar : 0;
    bool crowned=false,landing=false,ridge=false;
    std::vector<int> bars(detail==2 || !outer ? 0 : arms.size());
    for (size_t i=0;i<arms.size();++i) {
        const Road& arm=city.roads[arms[i]];
        auto a=row(arm);
        landing|=arm.kind==Street::Ramp;
        ridge|=arm.kind==Street::Ridge;
        crowned|=std::abs(a.rightEdge.z-a.center.z)>.002f;
        if (bars.empty()) continue;
        // Only a local street flanked by two perpendicular avenues has
        // enough pavement on both returns for two more bars at each end.
        auto avenue=[&](size_t j) {
            const Road& other=city.roads[arms[j%arms.size()]];
            return other.deck==Deck::Ground && other.kind==Street::Avenue &&
                std::abs(dot(arm.outwardAxis(node),other.outwardAxis(node)))<.001f;
        };
        bool extend=arm.deck==Deck::Ground && arm.kind==Street::Local &&
                    avenue(i+1) && avenue(i+arms.size()-1);
        bars[i]=int((2*arm.halfWidth-.25f)/.87f)+(extend ? 4 : 0);
    }
    const bool refine=crowned || landing;
    auto triangle=[&](V3 o,V3 p,V3 q) {
        if (cross((p-o).xy(),(q-o).xy())<.000001f) return;
        if (g.mesh.layout) {
            g.mesh.layout->ground.push_back({o,p,q});
            return;
        }
        auto i=len2(o-j.p)==0 ? center : point(o);
        auto first=point(p);
        g.face(i,first,point(q));
        for (size_t k=0;k<bars.size();++k)
            crossing(g,j.p,o,p,q,city.roads[arms[k]],node,bars[k],outer);
    };
    // On ramp landings bring the inner row through the crossing so that the
    // grade at the cut doesn't extend all the way to the junction center.
    const bool gradedLanding=landing && ridge;
    const float innerScale=landing ? .75f : 1-crownInset/distance;
    const int steps=gradedLanding ? 6 : 2;
    auto wedge=[&](V3 p,V3 q,bool ridgeReturn=false) {
        if (g.mesh.layout && !ridgeReturn) return;
        if (!refine) return triangle(j.p,p,q);
        auto inner=[&](V3 v,float scale) {
            V3 t=lerp(j.p,v,scale);
            t.z=city.sample(t).groundZ;
            return t;
        };
        // At a pass landing the through grade eases out across the width
        // of the slip. Sample that twist right through the turn.
        V3 u=j.p,v=j.p;
        for (int k=1;k<steps;++k) {
            const float scale=gradedLanding ? float(k)/steps : innerScale;
            V3 a=inner(p,scale),b=inner(q,scale);
            triangle(u,a,b);
            if (k>1) triangle(u,b,v);
            u=a;
            v=b;
        }
        triangle(u,p,q);
        triangle(u,q,v);
    };
    for (size_t i=0;i<arms.size();++i) {
        const Road& r=city.roads[arms[i]];
        const Road& next=city.roads[arms[(i+1)%arms.size()]];
        auto a=row(r),b=row(next);
        wedge(a.left,a.center);
        wedge(a.center,a.rightEdge);
        // Beyond a ridge's narrow shoulder both tires and chassis sample
        // the terrain. Include only the asphalt up to the shared curb.
        const bool ridgeReturn=r.deck==Deck::Ground && next.deck==Deck::Ground &&
            (r.kind==Street::Ridge || next.kind==Street::Ridge);
        auto walk=[](const Road& road) {return std::max(Road::walkWidth,road.edgeRadius()-road.halfWidth);};
        // Physics follows the near curb even when the index skips the paint pass.
        // A coarser return chord can overlap a raised block corner by 17 cm.
        // Keep its exact perimeter through LOD switches on that side only.
        const bool raised = [&] {
            if (!detail || g.mesh.layout || elevated || gradedLanding) return false;
            const V3 back = a.rightEdge + V3{right(r.outwardAxis(node))*walk(r),0};
            const V2 toe = back.xy() + walkRun(city,a.rightEdge,back);
            auto owner = city.cells.find(cellKey(cellCoord(toe.x),cellCoord(toe.y)));
            return owner!=city.cells.end() && owner->second.onPromenade(toe);
        }();
        const int curveDetail = g.mesh.layout || elevated || gradedLanding || raised ? 0 : detail;
        returnCurve(j.p,a.rightEdge,b.left,r.outwardAxis(node),next.outwardAxis(node),walk(r),walk(next),outer,crowned,curveDetail,
            [&](V3 p,V3 q,V3 outP,V3 outQ,V3 backP,V3 backQ,float hP,float hQ) {
                auto fit=[&](V3& point,V3& rear) {
                    if (!refine || len2(point-a.rightEdge)==0 || len2(point-b.left)==0) return;
                    float z=city.sample(point).groundZ;
                    rear.z+=z-point.z;
                    point.z=z;
                };
                fit(p,backP);
                fit(q,backQ);
                wedge(p,q,ridgeReturn);
                // The parapet follows the indexed curb at every detail.
                // Close its level ledge to the top of the deck fascia.
                if (elevated) {
                    if (!g.mesh.layout) {
                        constexpr Mat ledge{0x93999b,.72f,0,0,Surface::Concrete};
                        g.quad(q,p,backP,backQ,ledge);
                        g.quad(backQ,backP,backP-Up*.35f,backQ-Up*.35f,ledge);
                        return;
                    }
                    hP=hQ=Curb::rise;
                }
                curb(g,city,q,p,outQ,outP,backQ,backP,walkRun(city,q,backQ),walkRun(city,p,backP),hQ,hP,detail);
            });
    }
}

constexpr int lidSides=22;
constexpr float seatRadius=.438f,seatLift=.003f;

// Repeated drain work leaves hand-packed asphalt outside the iron seat.
// Stitch directly to the tar ring in its own frame, with street-space UVs.
void lidPatch(Geo g,float clearance,RGB tone,Rng rng) {
    const Zone zone=zoneAt(g.frame.origin.xy());
    const bool drains=zone==Zone::Lantern || zone==Zone::WestQuay;
    if (rng.value()>(drains ? .75f : .125f)) return;
    const V2 origin=cellCenter(cellCoord(g.frame.origin.x),cellCoord(g.frame.origin.y));
    Mat packed=pavement;
    packed.color=tint(tone,rng.range(.66f,.81f));
    packed.rough=.48f;
    auto sample=[&](V3 p,Mat m) {
        return g.vertex(p,Up,(g.frame.point(p).xy()-origin)*.25f,m);
    };
    const auto first=static_cast<std::uint32_t>(g.mesh.vertices.size());
    const float radius=std::min(clearance-.08f,rng.range(.59f,.73f));
    for (int i=0;i<lidSides;++i) {
        V2 radial=dir(Tau*i/lidSides);
        Mat worn=packed;
        worn.color=mixColor(packed.color,tone,rng.range(.35f,.84f));
        sample({radial*seatRadius,seatLift},packed);
        sample({radial*(radius+rng.range(-.055f,.075f)),.004f},worn);
        const auto here=first+2*i,next=first+2*((i+1)%lidSides);
        g.face(here,here+1,next+1);
        g.face(here,next+1,next);
    }
}

// Cast cover with a saw-cut tar surround, oxidized seat, polished rim and
// two lifting slots. Each ring replaces the previous surface at its edge.
void manhole(Geo g,int detail,Rng& rng) {
    const int sides=detail ? 10 : lidSides;
    Mat iron{mixColor(0x636463,0x825f4b,rng.value()),.44f,.56f,0,Surface::Metal};
    constexpr Mat lid{0x53585a,.51f,.62f,0,Surface::Metal};
    constexpr Mat tar{0x272a2c,.43f};
    auto uv=[](V3 p){return p.xy()+V2{.5f,.5f};};
    V3 center{0,0,.005f};
    auto hub=g.vertex(center,Up,uv(center),lid);
    auto point=[](V2 v,float r,float z){return V3{v*r,z};};
    V2 a{1,0};
    for (int i=1;i<=sides;++i) {
        V2 b=i==sides ? V2{1,0} : dir(Tau*i/sides);
        auto course=[&](float outer,float inner,float h,float k,Mat m) {
            V3 p=point(a,outer,h),q=point(b,outer,h),r=point(b,inner,k),u=point(a,inner,k);
            g.panel(p,q,r,u,m,uv(p),uv(q),uv(r),uv(u));
        };
        if (!detail) {
            course(seatRadius,.387f,seatLift,.004f,tar);
            course(.387f,.342f,.004f,.007f,iron);
            course(.342f,.325f,.007f,.006f,steel(0x9c968b,.4f));
            course(.325f,.309f,.006f,.005f,tar);
        } else course(seatRadius,.309f,.004f,.005f,iron);
        V3 p=point(a,.309f,.005f),q=point(b,.309f,.005f);
        auto first=g.vertex(p,Up,uv(p),lid);
        g.face(hub,first,g.vertex(q,Up,uv(q),lid));
        a=b;
    }
    if (detail) return;
    // Dust and oil creep from the seat into the stones around it.
    const auto first=static_cast<std::uint32_t>(g.mesh.vertices.size());
    for (int i=0;i<sides;++i) {
        const V2 radial=dir(Tau*i/sides);
        g.vertex({radial*seatRadius,.0045f},Up,{},{0x05040c,1,0,.5f,Surface::Shade});
        g.vertex({radial*rng.range(.55f,.72f),.0045f},Up,{},{0x05040c,1,0,0,Surface::Shade});
        const auto here=first+2*i,next=first+2*((i+1)%sides);
        g.face(here,here+1,next+1);
        g.face(here,next+1,next);
    }
    auto inset=[&](float y,float x,float dy,Mat m) {
        g.quad({-x,y-dy,.007f},{x,y-dy,.007f},{x,y+dy,.007f},{-x,y+dy,.007f},m);
    };
    for (float y:{-.237f,.237f}) inset(y,.053f,.018f,{0x171b1e,.63f});
    for (int i=-3;i<=3;++i) inset(i*.055f,.255f-.017f*std::abs(i),.008f,steel(0x70726e,.54f));
}

// Confine rigid ironwork to planar stretches between approaches.
// Pick one candidate per block of spans so successive lids never bunch up.
void repairs(Geo g,const Road& road,Span span,const PavingRow& a,const PavingRow& b,
             float start,float end,bool garage,int detail) {
    if (road.deck!=Deck::Ground || road.kind==Street::Ridge) return;
    if (b.s-a.s<5 || (!garage && (a.s<std::max(25.f,start+19) ||
        road.length()-b.s<std::max(25.f,end+19)))) return;
    Rng rng{mixBits(unsigned(span.road)*911u+unsigned(span.segment/10))};
    if (garage ? a.s>28 || b.s<=28 : span.segment%10!=2+rng.index(6)) return;
    const float side=garage || rng.index(2) ? 1.f : -1.f;
    const float offset=road.halfWidth-rng.range(.94f,1.36f);
    float mid=(a.s+b.s)*.5f;
    const V2 mouth=launchCut(road,side,mid-1,mid+1);
    if (mouth.x<mouth.y) return;
    V3 p=stripPoint(a,b,mid,side*offset/road.halfWidth);
    V3 forward=unit(b.center-a.center);
    V3 up=unit(cross(forward,(b.at(side)-b.center)*side));
    Geo local=g.local(Frame{p,forward,cross(up,forward),up});
    Geo lid=local.local(V3{},rng.range(0,Pi));
    if (!detail && !garage && cityStreet(road) && !a.shelter && !b.shelter &&
        len2((a.at(side)-a.center)-(b.at(side)-b.center))<1e-8f) {
        const float stripe=road.kind==Street::Avenue ? .22f+Road::stripeHalfWidth : 0.f;
        lidPatch(lid,road.halfWidth-offset-stripe,streetTone(road),rng);
    }
    manhole(lid,detail,rng);
}

// Stay flush with the trimmed asphalt. A raised walk on this bend would
// kick the tires before the guardrail.
void garageShoulder(Geo g,const Road& r,const PavingRow& a,const PavingRow& b,float yaw) {
    V3 p=r.surface(a.s,r.edgeRadius()),q=r.surface(b.s,r.edgeRadius());
    V3 end=b.rightEdge;
    if (b.s==r.length()) {
        // The last oblique row reaches slightly past the start of Ferry's gutter.
        V2 axis=dir(yaw);
        q=r.path.back()+V3{right(axis)*r.edgeRadius(),0};
        end=lerp(a.rightEdge,end,dot((q-a.rightEdge).xy(),axis)/dot((end-a.rightEdge).xy(),axis));
    }
    p.z=a.rightEdge.z;
    q.z=end.z;
    g.quad(a.rightEdge,end,q,p,{walkColor(Zone::WestQuay),.56f,0,0,Surface::Concrete},
           {(b.s-a.s)/2.4f,.9f},{a.s/2.4f,0});
}

void paveSection(Geo g,const City& city,const Cell& cell,Span span,int detail,
                 PavingRow a,PavingRow b,float start,float end) {
    const Road& r=city.roads[span.road];
    int i=span.segment;
    float lo=a.s,hi=b.s;
    std::vector<V3> knots;
    if (city.branch(r) && !trimBranch(city,r,a,b,knots)) return;
    const auto held=[&](int node,float distance) {return city.nodes[node].roads.size()<3 ? 0.f : distance;};
    if (!g.mesh.layout) pave(g,cell,a,b,knots,r,!detail && !city.branch(r),{held(r.a,start),held(r.b,end)});
    const bool garage=city.apron(r);
    if (!g.mesh.layout) busLane(g,r,a,b,start,end);
    if (detail<2) {
        longitudinal(g,city,r,a,b,start,end,detail);
        if (lo<start+17) approachPaint(g,city,r,a,b,start,false,detail);
        if (hi>r.length()-end-17) approachPaint(g,city,r,a,b,end,true,detail);
        if (garage) {
            mergeArrow(g,r,a,b);
            scuffs(g,r,a,b,.6f,11.7f,.07f,-.21f,detail);
            scuffs(g,r,a,b,23.6f,43.f,.21f,-.59f,detail);
        }
    }
    if (r.oneWay) return;
    if (detail<2) repairs(g,r,span,a,b,start,end,garage,detail);
    if (r.deck!=Deck::Ground || r.kind==Street::Ridge) return;
    for (float side:{-1.f,1.f}) {
        // Stop the two inner walks at the open throat of the garage merge.
        bool receiving=!garage && side>0 && city.garage.road>=0 && r.b==city.roads[city.garage.road].b;
        float limit=garage ? 32.f : receiving ? r.length()-34 : r.length();
        if (hi>limit) {
            if (garage && side>0 && !g.mesh.layout) garageShoulder(g,r,a,b,city.garage.yaw);
            continue;
        }
        bool stop=(garage || receiving) && hi==r.arc[i+1] && i+2<int(r.arc.size()) && r.arc[i+2]>limit;
        bool resume=lo==0 && side>0 && city.garage.road>=0 && r.a==city.roads[city.garage.road].b;
        // At an expressway seam the ground-level walk ends at the first rail.
        if (r.wide()) {
            if (hi==r.length() && city.nodes[r.b].roads.size()==2) stop=true;
            if (lo==0 && city.nodes[r.a].roads.size()==2) resume=true;
        }
        roadCurb(g,city,cell,r,a,b,side,start,end,detail,garage,stop,resume);
    }
}

template<class Emit>
void spanGeometry(const City& city,const Road& r,int segment,bool layout,Emit emit,const PavingRow* previous=nullptr) {
    if (r.kind==Street::Track) return; // Paved by speedwayGeometry.
    float start=junctionSetback(city,r,r.a),end=junctionSetback(city,r,r.b);
    float lo=std::max(start,r.arc[segment]),hi=std::min(r.length()-end,r.arc[segment+1]);
    if (hi<=lo) return;
    PavingRow a=previous && previous->s==lo ? *previous : roadRow(city,r,lo);
    const PavingRow b=roadRow(city,r,hi);
    // Align the exposure curve to whole metres from the portal, even on
    // eight-metre expressway quads. Paint and asphalt share these cuts.
    if (a.shelter!=b.shelter && !layout) {
        const float origin=lo+hi<r.length() ? 0.f : r.length();
        for (float s=origin+std::floor(lo-origin)+1.f;s<hi-.001f;s+=1.f) {
            if (s<=lo+.001f) continue;
            PavingRow row=roadRow(city,r,s);
            if (a.shelter==row.shelter && row.shelter==b.shelter) break;
            emit(a,row,start,end);
            a=row;
        }
    }
    // A diagonal can miss a twisting strip by a quarter of the change
    // in edge height. Banked decks change at different rates on each side.
    // The ridge keeps its left crown where the right lane meets the level overlook.
    const bool ridge=r.kind==Street::Ridge;
    const float twist=ridge ? (b.left.z-b.center.z)-(a.left.z-a.center.z)
                            : (b.rightEdge.z-b.center.z)-(a.rightEdge.z-a.center.z);
    const bool fromStart=lo+hi<r.length();
    const bool approach=fromStart ? start>0 : end>0;
    int steps=1;
    if (!layout && r.kind==Street::Express && r.deck==Deck::Viaduct) {
        const float left=(b.left.z-b.center.z)-(a.left.z-a.center.z);
        steps=int(std::ceil(std::max(std::abs(twist),std::abs(left))/.018f));
        // On a short link the two crown tapers can meet inside one span.
        if (lo<r.length()*.5f && hi>r.length()*.5f) steps=std::max(steps,2);
    } else if (!city.branch(r) && std::abs(twist)>.002f) {
        // Keep the original edge chords wherever the lookout shares them.
        if (approach || (r.kind==Street::Avenue && r.deck==Deck::Viaduct) ||
            (ridge && !city.forkAlong(r,fromStart ? r.a : r.b)))
            steps=int(std::ceil((hi-a.s)*r.halfWidth/5.5f));
    }
    lo=a.s;
    for (int k=1;k<steps;++k) {
        PavingRow row=roadRow(city,r,lerp(lo,hi,float(k)/steps));
        emit(a,row,start,end);
        a=row;
    }
    emit(a,b,start,end);
}

// Keep the full profile where the walk tapers or meets graded terrain.
bool levelWalk(const City& city,const Road& r,const PavingRow& row) {
    for (float side:{-1.f,1.f}) {
        V3 edge=row.at(side);
        V3 back=edge+row.outward(side)*(r.edgeRadius()-r.halfWidth);
        V2 run=walkRun(city,edge,back);
        if (!len2(run) || city.landHeight(back.xy()+run)!=Shelf) return false;
    }
    return true;
}

// The crown, bank and both sidewalks must translate together. Leave the
// garage throat, junction tapers and changes of district finish intact.
bool levelStrip(const City& city,const Road& r,const PavingRow& a,const PavingRow& b,bool continuing) {
    V3 step=b.center-a.center;
    if (city.branch(r) || a.shelter!=b.shelter || len2(b.tangent-a.tangent)!=0 ||
        step.z!=0 || len2(cross(step,a.tangent))!=0 ||
        len2((b.left-a.left)-step)!=0 || len2((b.rightEdge-a.rightEdge)-step)!=0) return false;
    if (r.deck!=Deck::Ground || r.kind==Street::Ridge) return true;
    if (city.garage.road>=0 && r.b==city.roads[city.garage.road].b) return false;
    if (step.x && step.y) return false;
    if (zoneAt(a.left.xy())!=zoneAt(b.left.xy()) ||
        zoneAt(a.rightEdge.xy())!=zoneAt(b.rightEdge.xy())) return false;
    return (continuing || levelWalk(city,r,a)) && levelWalk(city,r,b);
}

// A cell owns its end rows even when its neighbor streams in at another detail.
void distantSpans(Geo g,const City& city,const Cell& cell) {
    Span pending;
    // Reuse the untrimmed end profile only on the same road and station.
    int previous=-1;
    PavingRow first{},last{};
    float start=0,end=0;
    auto flush=[&] {
        if (pending.road>=0) paveSection(g,city,cell,pending,2,first,last,start,end);
        pending={};
    };
    for (Span span:cell.spans) {
        const Road& r=city.roads[span.road];
        spanGeometry(city,r,span.segment,false,[&](const PavingRow& a,const PavingRow& b,float lo,float hi) {
            previous=span.road;
            const bool contiguous=pending.road==span.road && a.s==last.s;
            if (!levelStrip(city,r,a,b,contiguous)) {
                flush();
                last=b;
                return paveSection(g,city,cell,span,2,a,b,lo,hi);
            }
            if (!contiguous) {
                flush();
                pending=span;
                first=a;
                start=lo;
                end=hi;
            }
            last=b;
        },previous==span.road ? &last : nullptr);
    }
    flush();
}

// Adjacent sections emit their common row twice. Restrict sharing to this
// tile's pavement, retaining separate corners at hard creases and cutbacks.
void sharePavement(Mesh& mesh,const Cell& cell,size_t first,size_t index,size_t spanEnd) {
    auto& vertices=mesh.vertices;
    if (vertices.size()==first) return;
    std::vector<std::uint32_t> remap(vertices.size()-first);
    const V2 center=cellCenter(cell.x,cell.y);
    const V2 origin{std::floor(center.x/2.4f)*2.4f,std::floor(center.y/2.4f)*2.4f};
    // One ordinary section emits six asphalt vertices and sixteen for the
    // walks. A short search also catches repeated corners in junction fans.
    constexpr size_t window=24,asphaltWindow=4*window;
    constexpr float smoothLimit=.005f; // Less than 0.3 degrees between slab normals.
    // Keep the same slab search window when a driveway pushes the
    // shared asphalt row out of reach. Count those rows in the window.
    std::array<size_t,window+1> starts;
    starts.fill(first);
    size_t slot=0,next=first;
    for (size_t i=first;i<vertices.size();++i) {
        Vertex& v=vertices[i];
        // Match the close slab projection, keeping the original mapping on vertical caps.
        const bool walk=v.mat.surface==Surface::Concrete && v.n.z>.8f;
        if (walk) v.uv=(v.p.xy()-origin)/2.4f;
        size_t j=next;
        const bool asphalt=i<spanEnd && v.mat.surface==Surface::Asphalt;
        const size_t limit=asphalt ? next-std::min(next-first,asphaltWindow) : starts[slot];
        for (size_t k=next;k>limit;--k) {
            const Vertex& u=vertices[k-1];
            if (v.p.x!=u.p.x || v.p.y!=u.p.y || v.p.z!=u.p.z ||
                len2(v.uv-u.uv)!=0 || len2(v.n-u.n)>(walk ? smoothLimit*smoothLimit : 0.f) ||
                v.mat.surface!=u.mat.surface || v.mat.color!=u.mat.color ||
                v.mat.shelter!=u.mat.shelter || v.mat.rough!=u.mat.rough ||
                v.mat.metal!=u.mat.metal || v.mat.glow!=u.mat.glow) continue;
            j=k-1;
            if (walk) vertices[j].n=unit(u.n+v.n);
            break;
        }
        if (j==next || j<starts[slot]) {
            if (j==next) vertices[next++]=v;
            starts[slot]=next;
            if (++slot==starts.size()) slot=0;
        }
        remap[i-first]=std::uint32_t(j);
    }
    for (;index<mesh.indices.size();++index) mesh.indices[index]=remap[mesh.indices[index]-first];
    vertices.resize(next);
}

} // namespace

bool acceptsDriveway(const City& city,const Road& r,float s,float side,float width) {
    constexpr float margin=.12f;
    const float reach=width*.5f+curbEase+margin;
    const float lo=s-reach,hi=s+reach;
    const V2 along=unit(r.tangent(s).xy()),center=r.at(s).xy();
    // Include adjoining chords on bends. The inside edge can be shorter
    // than the station interval along the centerline.
    const int first=int(std::upper_bound(r.arc.begin(),r.arc.end(),lo)-r.arc.begin())-2;
    const int last=int(std::lower_bound(r.arc.begin(),r.arc.end(),hi)-r.arc.begin());
    for (int i=std::max(0,first);i<=last && i+1<int(r.arc.size());++i) {
        bool occupied=false;
        spanGeometry(city,r,i,false,[&](const PavingRow& a,const PavingRow& b,float start,float end) {
            const auto [inlet,approach,service]=curbHardware(r,a,b,side,start,end,city.apron(r));
            const float length=len(b.at(side)-a.at(side));
            auto overlaps=[&](float x,float y,float inner,float outer) {
                if (side<0) std::tie(x,y)=std::pair{1-y,1-x};
                // A cut must miss both the frame on the curved sidewalk
                // and the panel stations that carry its original footprint.
                if (lerp(a.s,b.s,x)<hi-margin && lerp(a.s,b.s,y)>lo+margin) return true;
                auto project=[&](float t,float d) {
                    const V3 p=a.at(side)+a.outward(side)*d,q=b.at(side)+b.outward(side)*d;
                    return dot(lerp(p,q,t).xy()-center,along);
                };
                return std::min(project(x,inner),project(x,outer))<reach &&
                       std::max(project(y,inner),project(y,outer))>-reach;
            };
            if (inlet && length>=.5f) {
                float half=grateHalf(length);
                occupied|=overlaps(.5f-half,.5f+half,0,Curb::channel);
            } else if (service>=0 && service<1) {
                const int count=slabCount(length);
                const int slab=int(service*count);
                const float x=float(slab)/count+slabScore/length,y=float(slab+1)/count;
                const float rim=Curb::channel+Curb::nose,back=r.edgeRadius()-r.halfWidth;
                occupied|=overlaps(lerp(x,y,.5f-lidHalf),lerp(x,y,.5f+lidHalf),
                                   lerp(rim,back,lidCenter-lidDepth),lerp(rim,back,lidCenter+lidDepth));
            }
        });
        if (occupied) return false;
    }
    return true;
}

void roadGeometry(Tile& out,const City& city,const Cell& cell,int detail) {
    Geo g{out.mesh};
    if (detail==2 && !g.mesh.layout) {
        const size_t first=g.mesh.vertices.size(),index=g.mesh.indices.size();
        distantSpans(g,city,cell);
        const size_t spanEnd=g.mesh.vertices.size();
        for (int node:cell.junctions) intersection(g,city,cell,node,detail);
        return sharePavement(g.mesh,cell,first,index,spanEnd);
    }
    // Keep only the full-resolution curb index, without paint or repairs.
    if (g.mesh.layout) detail=2;
    for (Span span:cell.spans)
        spanGeometry(city,city.roads[span.road],span.segment,g.mesh.layout!=nullptr,
                     [&](const PavingRow& a,const PavingRow& b,float start,float end) {
            paveSection(g,city,cell,span,detail,a,b,start,end);
        });
    for (int node:cell.junctions) intersection(g,city,cell,node,detail);
}

} // namespace night
