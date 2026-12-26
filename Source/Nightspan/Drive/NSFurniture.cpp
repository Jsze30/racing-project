#include "NSSpeedway.h"
#include "NSMesh.h"
#include "NSSkyport.h"

namespace night {
namespace {

constexpr Mat poleEnamel{0x364751,.33f,.44f};
constexpr Mat brassBand{0xd69c53,.36f,.52f};
constexpr Mat signalBlack{0x182027,.46f,.18f};
constexpr Mat poleSteel = steel(0x95a4aa,.39f);
constexpr Mat bareAluminium = steel(0xaab3b5,.54f);
constexpr V3 readAcross{0,1,0};
// Reach below the recessed terrain even where a crown fades out near a crossing.
constexpr float footing=-.38f;
constexpr float walkSetback=.95f;

bool incoming(const Road& r,int node) {
    return r.b==node || !r.oneWay;
}

constexpr float stopTop=2.83f,stopWidth=.09f;
constexpr float stopEye=8.6f; // Wire height of a light hung between two signposts.
constexpr float mastCap=.14f;

Frame stopPost(const City& city,const Road& r,int node) {
    // One metre before the upstream edge of the bar, just inboard of the lamp line.
    const float distance=junctionSetback(city,r,node)+.4f+1.f;
    const float side=node==r.b ? 1.f : -1.f;
    const float station=side>0 ? r.length()-distance : distance;
    const V2 forward=unit(r.tangent(station).xy())*side;
    const V3 edge=r.surface(station,side*r.halfWidth);
    const V3 base=edge+V3{right(forward)*(Curb::channel+.65f),Curb::top};
    return pose(base,heading(forward));
}

void stopSign(Geo post,float foot,int detail) {
    constexpr float height=2.5f,top=stopTop,width=stopWidth;
    post.box({0,0,(top+foot)*.5f},{width,width,top-foot},poleEnamel);

    // The flush white rim shares the field's perimeter. Leave the steel back unlit.
    constexpr V3 back{.014f,0,0};
    Geo plate=post.local({-.5f*width-back.x,0,height});
    constexpr Mat red=lit(0xe51817,.55f),white=lit(0xfffdf5,.9f);
    constexpr float corner=.41421356f; // tan(pi/8)
    constexpr V3 rim[]={{0,-corner,1},{0,corner,1},{0,1,corner},{0,1,-corner},
                        {0,corner,-1},{0,-corner,-1},{0,-1,-corner},{0,-1,corner}};
    constexpr float radius=.4f;
    const float field=detail ? radius : radius-.032f;
    auto cap=[&](V3 center,float size,V3 normal,Mat finish) {
        const auto first=plate.vertex(center+rim[0]*size,normal,{},finish);
        for (int i=1;i<8;++i) {
            const V3 p=rim[normal.x<0 ? i : 8-i]*size;
            const auto v=plate.vertex(center+p,normal,{},finish);
            if (i>1) plate.face(first,v-1,v);
        }
    };
    cap({},field,{-1,0,0},red);
    cap(back,radius,{1,0,0},poleSteel);
    if (detail) return;
    for (int i=0;i<8;++i) {
        const V3 a=rim[i],b=rim[(i+1)%8];
        plate.quad(a*radius,b*radius,b*field,a*field,white);
        plate.quad(a*radius,back+a*radius,back+b*radius,b*radius,poleSteel);
    }
    for (float z:{-.255f,.255f})
        plate.tube({-.006f,0,z},{back.x+width+.008f,0,z},.016f,poleSteel,6);
    plate.text({-.006f,0,-.015f},readAcross,Up,"STOP",.32f,lit(white.color,1.45f),.5f);
}

// Halfway between a deck's .45 m parapet and its fascia.
constexpr float ledge=(.45f+Road::walkWidth)*.5f;

// Every arm shares the mouth of the widest one. A rounded curb between narrow
// arms then swings back past a post set by their edges. Hold it on the walk.
V3 behindCurb(const City& city,int node,V3 p) {
    const Junction& j=city.nodes[node];
    const float cut=city.mouth(node);
    for (int first:j.roads) for (int second:j.roads) {
        const Road& a=city.roads[first];
        const Road& b=city.roads[second];
        const V2 x=a.outwardAxis(node),y=b.outwardAxis(node),delta=(p-j.p).xy();
        const V2 radius{cut-b.halfWidth-ledge,cut-a.halfWidth-ledge};
        if (std::min(radius.x,radius.y)<=0 || cross(x,y)<.9f || dot(delta,x)<=0 || dot(delta,y)<=0) continue;
        const V2 back{cut-dot(delta,x),cut-dot(delta,y)};
        const float outside=len(V2{back.x/radius.x,back.y/radius.y});
        if (outside>1.001f) p=j.p+V3{x*(cut-back.x/outside)+y*(cut-back.y/outside),0};
    }
    return p;
}

// The right-hand corner across the junction supports the cantilever. The
// crossing approach can use the same post for its lower, near-side repeater.
Frame farCorner(const City& city,int node,const Road& r,bool elevated) {
    const Junction& j=city.nodes[node];
    const V2 forward=-r.outwardAxis(node);
    float width=0, farWidth=r.halfWidth;
    bool through=false,turnRight=false;
    for (int id:j.roads) {
        const Road& other=city.roads[id];
        const V2 axis=other.outwardAxis(node);
        const float along=dot(forward,axis);
        if (std::abs(along)<.5f) width=std::max(width,other.halfWidth);
        // A local approach can open directly onto a divided viaduct.
        // Keep the post outside the pavement on the far side of the crossing.
        if (along>.9f) {
            farWidth=other.halfWidth;
            through=true;
        }
        if (elevated && dot(right(forward),axis)>.9f) turnRight=true;
    }
    if (elevated) {
        // Midpoint of the quarter-circle return. A missing arm leaves the
        // straight back of a T.
        const float cut=city.mouth(node);
        auto corner=[&](float edge) {return cut-(cut-edge-ledge)*std::sqrt(.5f);};
        const float x=through ? corner(width) : width+ledge;
        const float y=turnRight ? corner(farWidth) : farWidth+ledge;
        return pose(behindCurb(city,node,j.p+V3{forward*x+right(forward)*y,0}),heading(forward));
    }
    const float inset=2.1f+.10f*std::abs(width-farWidth);
    const V2 offset=forward*(width+inset)+right(forward)*(farWidth+inset);
    return pose(behindCurb(city,node,j.p+V3{offset,0}),heading(forward));
}

constexpr float aspectSpacing=.44f;
constexpr float lensRadius=.18f;
constexpr float hoodRadius=.21f;
constexpr float arrowWidth=.64f;
constexpr float mainHeight=5.95f;
constexpr float repeatHeight=3.05f;
constexpr float repeatGap=.91f;
constexpr float deckBracket=.22f;

bool elevatedSignal(const City& city,int node) {
    const auto& arms=city.nodes[node].roads;
    return std::all_of(arms.begin(),arms.end(),[&](int id){return city.roads[id].deck==Deck::Viaduct;});
}

// Use identical socket frames for streamed hardware and live aspects.
// Local +X follows traffic, so all glass faces point toward -X.
template<class Mount,class Head>
void signalLayout(const City& city,int node,Mount mount,Head head) {
    const Junction& j=city.nodes[node];
    const bool elevated=elevatedSignal(city,node);
    for (int id:j.roads) {
        const Road& r=city.roads[id];
        if (!incoming(r,node)) continue;
        Frame far=farCorner(city,node,r,elevated);
        const bool left=hasLeftTurn(city,node,id);
        const float outer=r.laneOffset(r.lanes-1);
        const float aim=elevated && left ? outer : .5f*(r.laneOffset()+outer);
        // A divided approach can narrow to a local street beyond the bar.
        const float post=dot(far.origin-j.p,far.y);
        float center=std::min(aim,post-.45f);
        const float gap=std::max(1.05f,center-r.laneOffset());
        Frame nearPost=far;
        nearPost.origin=behindCurb(city,node,far.origin-far.x*(2*dot(far.origin-j.p,far.x)));
        bool shared=false;
        for (int other:j.roads) {
            const Road& arm=city.roads[other];
            if (!incoming(arm,node)) continue;
            const V2 axis=arm.outwardAxis(node);
            // A centered ramp can meet a two-way street head-on. Keep the
            // arrow on its own half of the crossing, clear of the opposing mast.
            if (r.oneWay && left && dot(axis,far.x.xy())>.9f)
                center=std::max(center,arm.laneOffset());
            if (!shared && dot(-axis,far.y.xy())>.9f) {
                nearPost.origin=farCorner(city,node,arm,elevated).origin;
                shared=true;
            }
        }
        const float reach=post-center;
        mount(far,reach+(left ? gap : 0));
        if (!shared) mount(nearPost,0.f);
        const Frame main=far.compose(pose({-.35f,-reach,mainHeight},0));
        // Stack the repeaters over the narrow ledge. A 45 degree turn keeps
        // both hoods clear of the lane on curved and straight parapets.
        const float height=elevated ? 2.65f : repeatHeight;
        const Frame pivot=nearPost.compose(pose({0,0,height},elevated ? Pi*.25f : .45f));
        const Frame repeater=pivot.compose(pose({-.35f,elevated ? -deckBracket : 0,0},0));
        head(id,main,repeater,false);
        if (left) {
            const V3 offset=elevated ? Up*1.5f : V3{0,-repeatGap,0};
            head(id,main.compose(pose({0,-gap,0},0)),repeater.compose(pose(offset,0)),true);
        }
    }
}

void signalSupport(Geo g,float reach,int detail,bool elevated) {
    const float width=elevated ? .30f : .36f;
    const float top=reach>0 ? mainHeight+.2f : repeatHeight+.65f;
    if (g.fixture({width,width},elevated ? top+.025f : 3.7f)) return;
    g.cone({0,0,footing},{0,0,top},.118f,.082f,poleEnamel,detail ? 5 : 8,false);
    if (!detail) {
        g.cone({0,0,footing},{0,0,.78f},elevated ? .15f : .21f,.15f,steel(0x505b60),8);
        g.tube({0,0,.78f},{0,0,.86f},.15f,brassBand,8,false);
        g.tube({0,0,top-.06f},{0,0,top+.025f},.105f,poleSteel,8);
    }
    if (reach>0) {
        g.beam({0,0,mainHeight},{0,-reach-.18f,mainHeight},.15f,.18f,poleEnamel);
        if (!detail)
            g.beam({0,0,mainHeight-.95f},{0,-reach*.53f,mainHeight},.075f,.1f,poleSteel);
    }
}

// A single front cap, with shared boundary vertices and no hidden back faces.
void lens(Geo g,float x,float z,float radius,Mat m) {
    constexpr int sides=16;
    const auto first=g.vertex({x,radius,z},{-1,0,0},{},m);
    for (int i=1;i<sides;++i) {
        const float angle=-Tau*i/sides;
        auto v=g.vertex({x,radius*std::cos(angle),z+radius*std::sin(angle)},{-1,0,0},{},m);
        if (i>1) g.face(first,v-1,v);
    }
}

void housing(Geo g,int detail,bool left,float visorDepth) {
    if (g.mesh.layout) return;
    const float width=left ? .78f : .54f;
    g.box({.15f,0,0},{.30f,width,1.36f},signalBlack);
    if (detail) return;
    g.box({.067f,0,0},{.042f,width+.14f,1.46f},poleEnamel);
    for (float z:{-aspectSpacing,0.f,aspectSpacing}) {
        if (left) {
            // Wide arrow windows with a shallow hood clear the low cockpit view.
            g.quad({-.005f,-.35f,z-.20f},{-.005f,-.35f,z+.20f},
                   {-.005f,.35f,z+.20f},{-.005f,.35f,z-.20f},glass(0x101720));
            g.box({-.25f*visorDepth,0,z+hoodRadius},{.5f*visorDepth,.74f,.018f},signalBlack);
            continue;
        }
        lens(g,-.005f,z,lensRadius+.012f,glass(0x101720));
        // Rolled visor, longest at its crown and open underneath.
        constexpr float lip=.023f;
        V3 back{0,hoodRadius,z},front{-lip,hoodRadius,z};
        for (int i=1;i<=8;++i) {
            float a=Pi*i/8;
            V3 b{0,hoodRadius*std::cos(a),z+hoodRadius*std::sin(a)};
            V3 f=b-V3{lerp(lip,visorDepth,std::sin(a)),0,0};
            g.quad(back,b,f,front,signalBlack);
            back=b;
            front=f;
        }
    }
}

void guideArrow(Geo g,V3 center,V2 direction,float size,Mat ink,float breadth=1.f) {
    const V3 axis=V3{0,direction.x,direction.y}*size;
    const V3 side=V3{0,axis.z,-axis.y}*breadth;
    const V3 neck=center+axis*.04f;
    const V3 tail=center-axis*.5f;
    g.quad(tail-side*.125f,neck-side*.125f,neck+side*.125f,tail+side*.125f,ink);
    g.tri(neck-side*.38f,center+axis*.5f,neck+side*.38f,ink);
}

void liveAspect(Geo g,Light state,bool left,float transmission) {
    auto show=[&](float z,Mat ink) {
        if (transmission<1) {
            ink.color=mixColor(0x101720,ink.color,transmission);
            ink.glow*=transmission;
        }
        if (left) guideArrow(g,{-.014f,0,z},{-1,0},arrowWidth,ink,.76f);
        else lens(g,-.014f,z,lensRadius,ink);
    };
    switch (state) {
        case Light::Red:   show( aspectSpacing,lit(0xff1018,9)); break;
        case Light::Amber: show(0,lit(0xffad08,6.5f)); break;
        case Light::Green: show(-aspectSpacing,lit(0x0aff74,6)); break;
        case Light::Uncontrolled: break;
    }
}

// Test only indexed neighbors. A closest-centerline query can miss the
// expressway above a street or the other edge of a shared ramp throat.
bool clearSite(const City& city,const Road& owner,V3 base,float height,float margin) {
    if (launchRoom(base.xy(),margin)) return false;
    auto bucket=city.nearby.find(cellKey(cellCoord(base.x),cellCoord(base.y)));
    if (bucket==city.nearby.end()) return true;
    for (Span span:bucket->second) {
        const Road& r=city.roads[span.road];
        if (&r==&owner || r.deck==Deck::Tunnel) continue;
        const V3 a=r.path[span.segment],b=r.path[span.segment+1];
        const V2 d=(b-a).xy();
        const float t=sat(dot((base-a).xy(),d)/std::max(.0001f,len2(d)));
        const V3 p=lerp(a,b,t);
        const float clearance=r.halfWidth+margin;
        if (p.z>base.z-1.5f && p.z<base.z+height+2.5f &&
            len2((base-p).xy())<clearance*clearance) return false;
    }
    return true;
}

} // namespace

RGB lampTint(Zone zone) {
    switch (zone) {
        case Zone::Lantern: return 0xffbc79;
        case Zone::Kiln: return 0xffb264;
        case Zone::WestQuay: return 0xffd499;
        case Zone::Highbank: return 0xffc786;
        case Zone::Crown: return 0xffebcd;
        case Zone::Helix: return 0xfff2df;
        case Zone::Northline: return 0xffdfb7;
        case Zone::Breakwater: return 0xffefd6;
        case Zone::Skyport:
        case Zone::Speedway: return 0xe9f1ff;
    }
    return 0xffdfb7;
}

namespace {

// The folded lower edge catches light from the lenses. Keep the recess shallow
// so both panels are visible at the low viewing angle of an approaching car.
void lampHead(Geo g,V2 half,Mat finish,Mat lens,int detail) {
    const float x=half.x,y=half.y;
    auto panel=[&](float w,float a,float b,float z,Mat face) {
        g.quad({-w,b,z},{w,b,z},{w,a,z},{-w,a,z},face);
    };
    if (detail) {
        g.box({0,0,.12f},{2*x,2*y,.22f},finish);
        panel(x-.04f,-y+.08f,y-.08f,0,lens);
        return;
    }

    auto ring=[](float w,float length,float z) {
        return std::array<V3,4>{{{-w,-length,z},{w,-length,z},{w,length,z},{-w,length,z}}};
    };
    const auto crown=ring(x-.065f,y-.15f,.25f);
    const auto shoulder=ring(x,y,.12f);
    const auto lip=ring(x-.012f,y-.034f,0);
    const float w=x-.05f,end=y-.09f;
    constexpr float inset=.008f,split=.07f;
    const auto opening=ring(w,end,inset);
    Mat rim=poleSteel;
    if (lens.glow>0) {
        rim.color=mixColor(rim.color,lens.color,.56f);
        rim.glow=.34f;
    }
    for (int i=0;i<4;++i) {
        const int j=(i+1)%4;
        g.quad(shoulder[i],shoulder[j],crown[j],crown[i],finish);
        g.quad(lip[i],lip[j],shoulder[j],shoulder[i],rim);
        g.quad(lip[j],lip[i],opening[i],opening[j],rim);
    }
    g.quad(crown[0],crown[1],crown[2],crown[3],poleSteel);
    panel(w,-end,-split,inset,lens);
    panel(w,-split,split,inset,finish);
    panel(w,split,end,inset,lens);
}

// The two opposite approaches whose posts carry a suspended light, or -1.
std::array<int,2> crossingRoads(const City& city,int node) {
    const Junction& j=city.nodes[node];
    if (j.roads.size()<3) return {-1,-1};
    for (int id:j.roads) {
        const Road& road=city.roads[id];
        if (road.deck!=Deck::Ground || road.kind==Street::Ridge || road.oneWay || id==city.garage.road)
            return {-1,-1};
    }
    int first=-1,last=-1;
    for (int id:j.roads) {
        const Road& road=city.roads[id];
        if (first>=0 && road.halfWidth<=city.roads[first].halfWidth) continue;
        for (int other:j.roads) {
            const Road& opposite=city.roads[other];
            if (road.halfWidth!=opposite.halfWidth ||
                dot(road.outwardAxis(node),opposite.outwardAxis(node))>-.999f) continue;
            first=id;
            last=other;
            break;
        }
    }
    return {first,last};
}

void crossingMast(Geo g,float bottom,float eye,float base,float radius,int detail) {
    g.cone({0,0,bottom},{0,0,eye+.10f},base,radius,poleEnamel,detail ? 5 : 9);
    if (detail) return;
    g.tube({0,0,eye-.045f},{0,0,eye+.07f},radius+.018f,brassBand,8,false);
    g.tube({0,0,eye+.07f},{0,0,eye+mastCap},radius+.008f,poleSteel,8);
}

// Suspend one light over the gap between the last lamps on each approach.
// The old market shares the signposts. Avenues use the signal masts where present.
void crossingLight(Tile& out,const City& city,int node,int detail,bool stop) {
    const Junction& j=city.nodes[node];
    const auto ends=crossingRoads(city,node);
    if (ends[0]<0) return;
    const float eye=stop ? stopEye : 9.85f;
    const float lensZ=stop ? 7.25f : 8.15f;
    const V3 source=j.p+Up*lensZ;
    const V3 hanger=source+Up*.49f;
    const RGB tint=lampTint(zoneAt(j.p.xy()));
    Geo g{out.mesh};
    // The wire needs both signposts. The other mast stands without it.
    auto fallen=[&](int id) {
        return stop && !out.mesh.layout &&
               g.local(stopPost(city,city.roads[id],node)).fixture({},0,{},Fixture::StopSign);
    };
    const bool slack=fallen(ends[0]) || fallen(ends[1]);
    for (int id : ends) {
        if (fallen(id)) continue;
        const Road& road=city.roads[id];
        const Frame foot=stop ? stopPost(city,road,node) : farCorner(city,node,road,false);
        Geo pole=g.local(foot);
        const bool existing=stop || j.signal;
        if (!existing && pole.fixture({.30f,.30f},eye)) continue;
        if (out.mesh.layout) continue;
        const float bottom=stop ? stopTop : j.signal ? mainHeight+.20f : footing;
        const V3 anchor{foot.origin.xy(),j.p.z+eye};
        const float radius=stop ? .052f : .081f;
        crossingMast(g.local(foot.origin),bottom,anchor.z-foot.origin.z,existing ? radius : .14f,radius,detail);
        if (slack) continue;
        const int sections=detail ? 2 : 5;
        V3 end=hanger;
        for (int i=1;i<=sections;++i) {
            const float t=float(i)/sections;
            const V3 p=lerp(hanger,anchor,t)-Up*(.90f*t*(1-t));
            g.tube(end,p,.018f,signalBlack,4,false);
            end=p;
        }
    }
    if (out.mesh.layout || slack) return;
    Geo lamp=g.local(source,heading(city.roads[ends[0]].outwardAxis(node)));
    lamp.tube({0,0,.18f},{0,0,.52f},.052f,poleSteel,6);
    lampHead(lamp,{.30f,.66f},poleEnamel,lit(tint,5.5f),detail);
    if (detail) return;
    const float power=stop ? 4100.f : 7400.f;
    out.lights.push_back({source,tint,stop ? 16.f : 23.f,power,-Up,68,lensZ});
}

bool pairedMasts(const Road& r) {
    return r.kind==Street::Express || r.kind==Street::Avenue;
}

void lampPost(Geo g,Zone zone,int detail,float foot,Mat lens,Tile* power=nullptr,bool paired=false) {
    if (power && g.fixture({.31f,.31f},7.8f,{},Fixture::Streetlamp)) return;
    const V3 source{0,-2.09f,8};
    if (detail==2) {
        // A narrow, downward facing lens keeps the cadence across the bay.
        g.quad({-.19f,-1.56f,8},{.19f,-1.56f,8},{.19f,-2.62f,8},{-.19f,-2.62f,8},lens);
        return;
    }

    const Mat finish=zone==Zone::Lantern ? Mat{0x803e32,.34f,.4f} :
                     zone==Zone::Kiln || zone==Zone::WestQuay ? steel(0x79858a,.48f) :
                     Mat{0x526571,.33f,.44f};
    Mat arm=poleSteel;
    if (power) {
        arm.color=mixColor(arm.color,lens.color,.31f);
        arm.glow=.15f;
    }
    g.cone({0,0,foot},{0,0,detail ? 7.75f : 6.85f},.102f,detail ? .062f : .072f,
           finish,detail ? 4 : 8,false);
    g.tube({0,0,7.67f},{0,-1.64f,8.14f},.069f,arm,detail ? 4 : 7,false);
    lampHead(g.local(source),{.22f,.61f},finish,lens,detail);
    if (detail) return;

    g.cone({0,0,6.85f},{0,0,7.75f},.072f,.062f,arm,8,false);
    g.cone({0,0,foot},{0,0,.68f},.175f,.12f,poleSteel,8);
    g.tube({0,0,.67f},{0,0,.74f},.126f,brassBand,8,false);
    g.beam({0,0,7.18f},{0,-1.15f,7.99f},.048f,.057f,arm);
    if (!power) return;
    power->lights.push_back({g.frame.point(source-Up*.04f),lens.color,21,paired ? 10500.f : 14000.f,
                             g.frame.vector({0,-std::sin(radians(15)), -std::cos(radians(15))}),62,source.z-.04f});
}

// The capital ink occupies 61 of the atlas cell's 96 rows.
constexpr float highwayType=1.36f;
constexpr float highwayHeight=3.46f,streetHeight=1.48f;
constexpr float letterAspect=.58f;

float highwayWidth(std::string_view label) {
    return std::max(4.2f,letterAspect*highwayType*float(label.size())+1.f);
}

Mat guidePanel(Geo g,float width,float height,bool local,int detail) {
    const Mat field=local ? lit(0xffefce,.52f) : lit(0x103f37,.43f);
    const Mat ink=local ? signalBlack : lit(0xf5fff5,1.65f);
    // Printed on the front only. The back is bare extrusions, clamped to two uprights.
    const V3 side{0,.5f*width,0},rise=Up*(.5f*height);
    g.quad(-side-rise,rise-side,side+rise,side-rise,field);
    g.box({.065f,0,0},{.11f,width,height},bareAluminium);
    if (!detail) {
        const int seams=int(height/.35f);
        for (int i=1;i<seams;++i) g.box({.125f,0,height*(float(i)/seams-.5f)},{.016f,width,.022f},poleSteel);
        for (float sign:{-1.f,1.f}) {
            const float edge=sign*(width*.5f-.085f);
            g.box({-.01f,edge,0},{.024f,.035f,height-.14f},ink);
            g.box({-.01f,0,sign*(height*.5f-.085f)},{.024f,width-.20f,.035f},ink);
            g.box({.19f,edge*.73f,0},{.15f,.08f,height-.1f},poleSteel);
        }
        g.box({-.075f,0,height*.5f},{.37f,width,.08f},signalBlack);
        g.box({-.145f,0,height*.5f-.05f},{.075f,width-.32f,.035f},lit(0xffebcd,2));
    }
    return ink;
}

// A bypass node can contain both an off-ramp and a merge for opposite traffic.
const Road* exitHere(const City& city,int node,V2 forward) {
    for (int id:city.nodes[node].roads) {
        const Road& ramp=city.roads[id];
        if (ramp.kind==Street::Ramp && ramp.a==node && dot(forward,ramp.outwardAxis(node))>.8f)
            return &ramp;
    }
    return nullptr;
}

bool freightExit(const Junction& j) {
    return j.id=="FR" || j.id=="FL";
}

bool foundryExit(const Junction& j) {
    return j.id=="NR" || j.id=="NL";
}

// The streets of the Skyport and the Speedway are signed by what they serve.
std::string_view islandName(const City& city,const Road& to,int node) {
    const V3 p=city.nodes[node].p;
    if (to.name=="Halyard Bridge" || to.name=="Lodestar Bridge") return p.y<CityEdge ? "Skyport" : "City";
    if (to.name=="Gantline Bridge") return p.y<speedway::Low.y ? "Speedway" : "City";
    if (to.name=="Fairlead Causeway") return p.x<speedway::Low.x ? "Speedway" : "Skyport";
    if (to.name=="Grandstand Road") return "Grandstands";
    if (to.name=="Bowsprit Tunnel" || to.name=="Paddock Road") return "Paddock";
    if (to.name=="Departures" || to.name=="Arrivals" || to.name=="Perimeter Road") return to.name;
    if (to.name=="Departures Flyover") return "Departures";
    if (to.name=="City Flyover") return "City";
    if (to.name=="Airfield Road") return "Airfield";
    if (to.name=="Garage Row") return "Parking";
    if (to.name=="Skyport Loop") return p.z<10 ? "Departures" : "Parking";
    if (to.name=="West Concourse" || to.name=="East Concourse")
        return to.outwardAxis(node).y>0 ? "Arrivals" : p.y>skyport::placed(4000) ? "City" : "Airfield";
    return {};
}

std::string_view exitName(const City& city,const Road& ramp) {
    const V2 landing=city.nodes[ramp.b].p.xy();
    if (landing.y>CityEdge) {
        if (ramp.name=="Departures Flyover") return "Departures";
        // The first concourse on the way in leads to the terminal, the far one round to the runways.
        return ramp.outwardAxis(ramp.a).x*(landing.x-100)<0 ? "Arrivals" : "Airfield";
    }
    if (ramp.name=="Mint Street Exit") return "Mint St";
    if (ramp.name=="Station Road Exit") return "Station Rd";
    if (ramp.name=="Sterling Descent") return "Sterling St";
    if (ramp.name=="Highbank Cut") return ramp.name;
    if (ramp.name=="Outer Quay Descent") return "Outer Quay";
    const Junction& j=city.nodes[ramp.b];
    // Freight lies on the Kiln boundary. Distinguish it from the coast terminus.
    if (freightExit(j)) return "Freight";
    return zoneName(zoneAt(j.p.xy()));
}

std::string_view terminalName(const Junction& j) {
    const Zone zone=zoneAt(j.p.xy());
    // Rivet and Carriage continue through the lights into the district.
    if (j.roads.size()==4) return zoneName(zone);
    if (zone==Zone::Northline) return "Station";
    if (zone==Zone::Kiln) return "Kiln Coast";
    return zoneName(zone);
}

std::string_view nextExit(const City& city,int node,V2 forward) {
    for (std::size_t step=0;step<city.nodes.size();++step) {
        int next=-1;
        for (int id:city.nodes[node].roads) {
            const Road& r=city.roads[id];
            if (!r.wide() || dot(forward,r.outwardAxis(node))<.8f) continue;
            next=r.a==node ? r.b : r.a;
            if (r.kind==Street::Avenue) return terminalName(city.nodes[next]);
            forward=-r.outwardAxis(next);
            break;
        }
        if (next<0) break;
        node=next;
        if (const auto* exit=exitHere(city,node,forward)) return exitName(city,*exit);
    }
    return {};
}

void guideMast(Geo g,const Road& r,float end,float z,int detail) {
    const bool highway=r.kind==Street::Express;
    const float inset=r.halfWidth+.52f;
    const float foot=r.deck==Deck::Ground ? footing : -.08f;
    const float radius=highway ? .28f : .18f;
    if (g.fixture({2.4f*radius,2.4f*radius},z,{.42f,inset,0})) return;
    g.cone({.42f,inset,foot},{.42f,inset,z+.2f},radius,radius*.8f,poleEnamel,detail ? 5 : 8,false);
    g.beam({.42f,inset,z},{.42f,end,z},.60f,highway ? .42f : .25f,poleSteel);
    if (detail) return;
    g.beam({.42f,inset,5.2f},{.42f,lerp(inset,end,.38f),z},radius,radius,poleEnamel);
    g.box({.42f,inset,(.29f+foot)*.5f},{2.4f*radius,2.4f*radius,.29f-foot},poleSteel);
}

void highwaySigns(Geo g,const Road& r,std::string_view innerName,std::string_view outerName,
                  bool terminal,int detail) {
    if (innerName.empty() || outerName.empty()) return;
    const float inner=r.laneOffset(),outer=r.laneOffset(r.lanes-1);
    const float leftWidth=highwayWidth(innerName),rightWidth=highwayWidth(outerName);
    // Move the joint toward the shorter name without moving either lane arrow.
    const float split=.5f*(inner+outer)+clamp(.25f*(leftWidth-rightWidth),-.9f,.9f);
    const float left=split-.04f-leftWidth*.5f,rightEdge=split+.04f+rightWidth*.5f;
    // The Freight and Highbank Cut approaches put the support on the low side
    // of the bank. Keep five metres under the inner panel.
    const float z=terminal || r.name=="Kiln Expressway" || r.name=="West Lantern Viaduct" ? 7.5f : 7.18f;
    guideMast(g,r,left-.4f*leftWidth,z,detail);
    if (g.mesh.layout) return;
    auto panel=[&](std::string_view label,float center,float width,float lane,V2 direction) {
        Geo face=g.local({0,center,z});
        const Mat ink=guidePanel(face,width,highwayHeight,false,detail);
        face.text({-.027f,0,.86f},readAcross,Up,label,highwayType,ink,letterAspect);
        guideArrow(face,{-.025f,lane-center,-.62f},direction,1.70f,ink);
    };
    panel(innerName,left,leftWidth,inner,terminal ? V2{-1,0} : V2{0,1});
    panel(outerName,rightEdge,rightWidth,outer,terminal ? V2{1,0} : unit(V2{.75f,1}));
}

void advanceBoard(Geo g,const Road& r,std::string_view destination,std::string_view notice,int detail) {
    const float center=r.laneDivider(),width=std::max(highwayWidth(destination),highwayWidth(notice));
    constexpr float z=7.5f,step=highwayHeight*.25f;
    guideMast(g,r,center-width*.45f,z,detail);
    if (g.mesh.layout) return;
    auto row=[&](std::string_view label,float level,bool local) {
        Geo face=g.local({0,center,level});
        const Mat ink=guidePanel(face,width,2*step-.1f,local,detail);
        face.text({-.027f,0,0},readAcross,Up,label,highwayType,ink,letterAspect);
    };
    row(destination,z+step,false);
    row(notice,z-step,true);
}

bool terrace(const Road& r) {
    return r.kind==Street::Avenue && r.deck==Deck::Viaduct && !r.wide();
}

// Select destinations from the actual outgoing street and its direction.
// The island exit, for instance, is reached via different ramps on either shore.
std::string_view streetDestination(const City& city,const Road& from,const Road& to,int node) {
    const V2 d=to.outwardAxis(node);
    const V2 p=city.nodes[node].p.xy();
    if (const auto name=islandName(city,to,node); !name.empty()) return name;
    if (to.name=="Exchange Rise" || to.name=="Venn Viaduct") return to.name;
    if (to.name=="Sterling Street" && from.name=="Shore Street") return "Sterling St";
    if ((from.name=="Sterling Descent" || from.name=="Sterling Street") && to.name=="Shore Street")
        return d.y<0 ? "North Bank" : "Crown Approach";
    if (from.name=="Venn Viaduct") {
        if (to.name=="Outer Quay Road") return "Outer Quay";
        if (to.name=="North Bank Boulevard") return d.x<0 ? "Drift St" : "Crest Rd";
    }
    if (to.name=="Transbay Expressway") return "Transbay Expy";
    if (to.name=="Kiln Expressway") return "Kiln Expy";
    if (to.name=="Rivet Viaduct" || to.name=="Carriage Flyover") return to.name;
    if (from.name=="Rivet Viaduct" && to.name=="Survey Road") return d.y<0 ? "Freight St" : "Port Road";
    if (from.name=="Carriage Flyover" && to.name=="Carriage Way") return d.y<0 ? "Gantry Rd" : "North Bank";
    if (to.name=="Highbank Rise") return "Crown Gallery";
    if (to.name=="Highbank Climb" || to.name=="Outer Quay Rise") return "Sounding Bridge";
    if (from.name=="Outer Quay Descent" && to.name=="Outer Quay Road")
        return zoneName(d.y<0 ? Zone::Lantern : Zone::WestQuay);
    if ((from.name=="Highbank Descent" || from.name=="Highbank Cut") && to.name=="Highbank Pass")
        return to.a==node ? "Overlook" : zoneName(Zone::Crown);
    if (terrace(to)) {
        // At a stacked T the through arms share a name. Sign the landing
        // reached by each arm, even where the climb doubles back on itself.
        if (terrace(from)) {
            if (to.name=="Mint Incline" && (from.name=="Locker Incline" || from.name==to.name))
                return d.y<0 ? "North Bank" : "Crown Terrace";
            if (to.name=="Repeater Rise" && from.name==to.name)
                return to.a==node ? "Beacon Line" : "Gauge Viaduct";
            if (to.name=="Night Clerk Road") return "Night Clerk Rd";
            if (to.name=="Return Yard Road") return "Return Yard Rd";
            if (to.name=="Crown Terrace") return d.x<0 ? "Wick St" : "Crest Rd";
            if (to.name=="Wick Terrace") return d.x<0 ? "Lantern Rd" : "Ferry St";
            if (to.name=="Ladle Viaduct") return d.x<0 ? "Terminal Rd" : "Wick St";
            if (to.name=="Claybank Viaduct") return d.x<0 ? "Tideway" : "Survey Rd";
            if (to.name=="Gate Aqueduct") return d.x<0 ? "Winch Rd" : "Ballast Loop";
            if (to.name=="Gauge Viaduct") {
                const int end=to.a==node ? to.b : to.a;
                for (int id:city.nodes[end].roads) {
                    const Road& arm=city.roads[id];
                    if (arm.name=="Flint Rise" || arm.name=="Orbital Rise") return arm.name;
                    if (arm.name=="Transbay Expressway") return "Transbay Expy";
                    if (arm.name=="North Bank Boulevard") return "North Bank";
                }
            }
        }
        return to.name;
    }
    if (terrace(from)) {
        if (to.name=="Drift Street" && from.name=="Wick Terrace") return d.y<0 ? "Wick St" : "Winch Rd";
        if (to.name=="Shore Street" && from.name=="Ladle Viaduct") return d.y<0 ? "Crown" : "Ferry Terminal";
        if (to.name=="Tideway") return d.y<0 ? "Helix" : "Port Road";
        if (to.name=="Terminal Road") return "Terminal Rd";
        if (to.name=="Ferry Street") return "Ferry St";
        if (to.name=="Carriage Way") return to.name;
        if (to.name=="North Bank Boulevard" && from.name=="Gauge Viaduct") return "North Bank";
        if (to.name=="Survey Road" && from.name=="Orbital Rise") return d.y<0 ? "North Bank" : "Helix Approach";
        if (to.name=="Survey Road" && from.name=="Claybank Viaduct") return "Survey Rd";
        if (to.name=="North Bank Boulevard" && from.name=="Flint Rise")
            return d.x<0 ? "Crown" : "Carriage Way";
        if (to.name=="Port Road" && from.name=="Return Yard Road") return d.x<0 ? "Tideway" : "Foundry Ave";
        if (to.name=="Winch Road") return d.x<0 ? "Drift St" : "Quay Blvd";
        if (to.name=="Ballast Loop") return d.x<0 ? "Foundry Ave" : "Port Road";
        if (to.name=="Wick Street") return "Wick St";
        if (to.name=="Crest Road") return "Crest Rd";
        if (to.name=="Drift Street") return "Drift St";
        if (to.name=="North Bank Boulevard" && d.x>0) return "North Bank";
    }
    if (city.nodes[node].signal && to.name=="Gantry Road") return d.x<0 ? "Station" : "Foundry";
    if (city.nodes[node].signal && to.name=="Kiln Coast Road") return d.x<0 ? "Port Road" : zoneName(Zone::Helix);
    if (from.kind==Street::Ramp && to.name=="Freight Street") return d.x<0 ? "Foundry" : "Flint St";
    if (to.kind==Street::Ramp && from.kind!=Street::Ramp)
        return nextExit(city,to.b,-to.outwardAxis(to.b));
    if (to.kind==Street::Ridge && from.kind!=Street::Ridge)
        return to.name=="Highbank Pass" ? zoneName(Zone::Highbank) : std::string_view(to.name);
    if (to.name=="Highbank Overlook") return "Overlook";
    if (to.name=="Bay Tunnel") return zoneName(d.x>0 ? Zone::Helix : Zone::Crown);
    if (to.name=="West Quay Garage") return "Garage";
    if (to.name=="Ferry Street") {
        if (from.name=="Ferry Street" && (d.y<-.9f || (d.x<-.9f && from.outwardAxis(node).x>.9f)))
            return "High Bridge";
        return "Ferry Terminal";
    }
    if (to.name=="Terminal Road" && d.x<0 && from.name=="Ferry Street") return "High Bridge";
    // Both Seawall arms loop to the same point. Mark the central through road.
    if (p.y==1700 && to.name=="Breakwater Avenue") return "Breakwater Ave";
    if (p.y==1700 && to.name=="Seawall") return {};
    if (to.name=="Breakwater Avenue" && d.y<0) return "Seawall";
    if (to.name=="Seawall" && d.x<0) return to.name;
    if (to.name=="Port Road" && d.x<0) return to.name;
    if (to.name=="Quay Boulevard") {
        if (d.y<0 && p.y>=1275) return "Ferry Terminal";
        if (d.y>0 && p.y>=900 && p.y<=1275 && from.kind!=Street::Ramp) return "High Bridge";
        if (d.y>0 && p.y<900) return zoneName(p.y<180 ? Zone::Lantern : Zone::WestQuay);
        if (d.y<0) return zoneName(p.y>900 ? Zone::Lantern : Zone::Crown);
    }
    if (to.name=="Foundry Avenue") {
        // Both southbound Foundry and the eastbound ramp lead to Helix.
        if (foundryExit(city.nodes[node])) return d.y<0 ? "Station" : "Platform St";
        if (d.y<0 && p.y>=1275) return "Port Road";
        if (d.y>0 && p.y<1275) return zoneName(p.y<0 ? Zone::Helix : Zone::Kiln);
        if (d.y<0) return zoneName(p.y>180 ? Zone::Helix : Zone::Northline);
    }
    if (to.name=="North Bank Boulevard" && d.x*p.x<0)
        return zoneName(d.x>0 ? Zone::Helix : Zone::Crown);
    if (to.name=="Station Road" && d.y<0) return "Station";
    if (to.name=="Lantern Road" && d.x<0) return "Old Market";
    if (to.name=="Crown Approach" || to.name=="Helix Approach")
        return zoneName(d.x*p.x>0 ? Zone::Highbank : p.x<0 ? Zone::Crown : Zone::Helix);
    return {};
}

V2 turnArrow(const Road& to,int node,V2 forward) {
    // Garage and lookout tapers start parallel to the through road.
    // Read the side of the fork after the lanes have separated.
    const float run=std::min(40.f,to.length());
    const V2 chord=(node==to.a ? to.at(run)-to.path.front() :
                    to.at(to.length()-run)-to.path.back()).xy();
    const float side=cross(forward,unit(chord));
    if (std::abs(side)<.1f) return {0,1};
    if (std::abs(side)>.8f) return {std::copysign(1.f,side),0};
    return unit(V2{std::copysign(.75f,side),1});
}

void approachSign(Geo g,const City& city,const Road& r,int node,int detail) {
    const V2 forward=-r.outwardAxis(node);
    const auto& arms=city.nodes[node].roads;
    const bool upper=arms.size()>=3 && std::all_of(arms.begin(),arms.end(),
        [&](int id){return terrace(city.roads[id]);});
    std::pair<const Road*,std::string_view> primary{},secondary{},straight{};
    int best=0,runnerUp=0;
    for (int id:arms) {
        const Road& to=city.roads[id];
        if (&to==&r || (to.oneWay && to.a!=node) || dot(forward,to.outwardAxis(node))<-.85f) continue;
        const auto name=streetDestination(city,r,to,node);
        if (name.empty() || name==primary.second) continue;
        // Read top to bottom as straight, left, right on the upper decks.
        // The turns stay in the windshield longest.
        if (upper) {
            const float side=turnArrow(to,node,forward).x;
            if (side>0) primary={&to,name};
            else if (side<0) secondary={&to,name};
            else straight={&to,name};
            continue;
        }
        const bool priority=name=="High Bridge" || name=="Port Road" || name=="Seawall" ||
                            name=="Ferry Terminal" || name==zoneName(Zone::Highbank) || to.kind==Street::Ridge;
        const int rank=to.wide() || terrace(to) || name=="Garage" || name=="Overlook" ? 6 : priority ? 5 :
                       to.kind==Street::Ramp ? 4 : to.name!=r.name ? 3 : 1;
        if (rank<=runnerUp) continue;
        secondary={&to,name};
        runnerUp=rank;
        if (rank>best) {
            std::swap(primary,secondary);
            std::swap(best,runnerUp);
        }
    }
    if (upper) {
        if (!primary.first) std::swap(primary,secondary);
        if (!secondary.first) std::swap(secondary,straight);
    }
    if (!primary.first) return;
    const bool pair=secondary.first && (best>=5 || terrace(r) || r.name=="Outer Quay Descent" ||
                                        r.name=="Sterling Descent" || r.name=="Sterling Street" ||
                                        freightExit(city.nodes[node]) || foundryExit(city.nodes[node]));
    // The top row leaves the cockpit sooner. Give paired boards larger type.
    const float type=pair ? .99f : .88f;
    const auto count=std::max({primary.second.size(),pair ? secondary.second.size() : 0,straight.second.size()});
    const float width=letterAspect*type*float(count)+1.96f;
    const float lanes=.5f*(r.laneOffset()+r.laneOffset(r.lanes-1));
    // Keep the right edge clear of the windshield mirror in the inside lane.
    const float edge=upper ? r.laneOffset(r.lanes-1)-.9f : r.halfWidth+.4f;
    const float center=clamp(edge-width*.5f,0,lanes);
    constexpr float z=6.f,step=streetHeight+.1f;
    // Hang the extra row on the existing crossarm, including the single
    // mast at the foot of Locker where both exits take Mint Incline.
    const bool lowMount=pair && r.name=="Locker Incline" && primary.first->name==secondary.first->name;
    const float mount=z+(pair && !lowMount ? step*.5f : 0);
    guideMast(g,r,center-width*.45f,mount,detail);
    if (g.mesh.layout) return;
    if (straight.first || lowMount) {
        const float top=z+(straight.first ? 2 : 1)*step;
        for (float side:{-1.f,1.f})
            g.box({.19f,center+side*.34f*width,(top+mount)*.5f},{.18f,.10f,top-mount},poleSteel);
    }
    auto panel=[&](const auto& choice,float level) {
        const auto& [turn,label]=choice;
        const bool local=turn->kind==Street::Local || label=="Port Road" ||
                         label=="Ferry Terminal" || label=="Seawall";
        Geo face=g.local({0,center,level});
        const Mat ink=guidePanel(face,width,streetHeight,local,detail);
        const V2 direction=turnArrow(*turn,node,forward);
        const float side=direction.x>.5f ? 1.f : -1.f;
        face.text({-.027f,-side*.58f,0},readAcross,Up,label,type,ink,letterAspect);
        guideArrow(face,{-.025f,side*(width*.5f-.81f),0},direction,1.f,ink);
    };
    panel(primary,z);
    if (pair) panel(secondary,z+step);
    if (straight.first) panel(straight,z+2*step);
}

void garageFascia(Geo g,const Road& garage,int detail) {
    // Seat an open canopy on the rear apron curbs, clear of the showroom orbit.
    constexpr Mat marine=steel(0x456677);
    for (float x:{-17.35f,-8.85f}) {
        for (float y:{-4.35f,4.35f}) {
            solidBox(g,{x,y,2.82f},{.32f,.30f,5.3f},marine);
            if (g.mesh.layout || detail) continue;
            g.box({x,y,.63f},{.36f,.34f,.88f},poleSteel);
            g.box({x,y,1.12f},{.34f,.32f,.10f},brassBand);
            g.beam({x,y,4.24f},{x,.74f*y,5.37f},.14f,.18f,marine);
        }
    }
    if (g.mesh.layout) return;
    g.box({-13.1f,0,5.52f},{9.1f,9.2f,.46f},marine);
    g.box({-13.1f,0,6.43f},{9.4f,9.5f,.14f},poleSteel);
    g.box({-13.1f,0,6.04f},{9.f,9.1f,.64f},poleEnamel);
    // The short return faces the ferry queue. The main name faces arriving cars.
    for (float yaw:{0.f,-Pi*.5f}) {
        Geo face=g.local({-13.1f,0,5.78f},yaw);
        face.box({4.55f,0,0},{.22f,9.08f,1.16f},signalBlack);
        face.text({4.68f,0,0},-readAcross,Up,garage.name,.84f,lit(0xffebc6,1.65f));
        if (detail) continue;
        face.box({4.67f,0,-.51f},{.04f,9.08f,.045f},brassBand);
        face.box({4.43f,0,-.57f},{.30f,8.35f,.08f},marine);
        face.box({4.43f,0,-.62f},{.14f,7.94f,.04f},lit(0xffdda6,2));
    }
}

void ridgeMarker(Geo g) {
    if (g.fixture({.14f,.14f},1.17f)) return;
    g.cone({0,0,footing},{0,0,1.17f},.073f,.054f,{0xe1ddd3,.46f},5);
    g.box({0,0,.97f},{.122f,.127f,.245f},signalBlack);
    g.quad({-.065f,-.046f,.897f},{-.065f,-.046f,1.04f},
           {-.065f,.046f,1.04f},{-.065f,.046f,.897f},lit(0xffd384,1.1f));
}

bool signedApproach(const City& city,const Road& r,int node) {
    if (!incoming(r,node) || r.length()<55) return false;
    // The last lane choices are already signed upstream on the viaduct.
    if (r.kind==Street::Avenue && r.wide()) return false;
    const Junction& j=city.nodes[node];
    // Both ends of Signal Hill meet ordinary, unsignalized streets.
    if (!r.oneWay && r.kind!=Street::Ridge) {
        for (int id:j.roads) {
            const Road& arm=city.roads[id];
            if (arm.kind==Street::Ridge || terrace(arm) || arm.name=="Venn Viaduct") return true;
        }
    }
    return j.signal || r.kind==Street::Express || r.name=="Ferry Street" ||
           (r.name=="Breakwater Avenue" && j.p.y==1000) ||
           j.id=="P.W" || j.id=="P.E" || j.id=="P.PullIn" ||
           (r.name=="Quay Boulevard" && (j.p.y==600 || j.p.y==1100)) ||
           (r.kind==Street::Avenue && j.roads.size()>2 && j.p.y<=-900);
}

float advanceDistance(const City& city,const Road& r,int node) {
    // Keep the outer corner of the Breakwater board between the fan stays.
    if (r.deck==Deck::HighBridge) return 202;
    if (r.kind==Street::Express) return 200;
    // Leave four seconds at speed on the long Gauge and Gate approaches.
    if (terrace(r) && r.limit>=25) return 4*r.limit;
    // Keep the eastbound board behind the garage camera and the return
    // sign clear of the view from the apron to the Slip 2 clock.
    if (r.name=="Ferry Street" && city.garage.road>=0 &&
        node==city.roads[city.garage.road].b) return node==r.a ? 75.f : 104.f;
    // The lower cross street passes under the bypass between paired terminals.
    const float distance=std::min(65.f,.36f*r.length());
    // A board in front of a garage would hide it from this side.
    for (const Garage& garage:Garages) {
        if (&r!=&city.roads[std::size_t(garage.pad.road)]) continue;
        const float s=city.sample(garage.pad.p,garage.pad.road).s,door=node==r.b ? r.length()-s : s;
        if (std::abs(distance-door)<.5f*garage.outline.y) return door+garage.outline.y+8;
    }
    return distance;
}

// Reserve the same stations for the lamps and the streamed sign geometry.
void signSites(const City& city,const Road& r,int node,auto visit) {
    if (!signedApproach(city,r,node)) return;
    if (r.kind!=Street::Express) {
        visit(advanceDistance(city,r,node),5.5f,[&](Geo at,int detail) {
            approachSign(at,city,r,node,detail);
        });
        return;
    }
    const V2 forward=-r.outwardAxis(node);
    for (int id:city.nodes[node].roads) {
        const Road& approach=city.roads[id];
        if (approach.kind!=Street::Avenue || !approach.wide()) continue;
        // Measure back from the signal, including the short at-grade approach.
        const int end=approach.a==node ? approach.b : approach.a;
        visit(600-approach.length(),5.5f,[&](Geo at,int detail) {
            auto ahead=terminalName(city.nodes[end]);
            const V2 arrival=-approach.outwardAxis(end);
            for (int arm:city.nodes[end].roads) {
                const Road& to=city.roads[arm];
                if ((to.oneWay && to.a!=end) || dot(arrival,to.outwardAxis(end))<.8f) continue;
                if (to.name=="Rivet Street") ahead="Rivet St";
                else if (to.name=="Platform Street") ahead="Platform St";
                else if (to.name=="Mint Street") ahead="Mint St";
                else ahead=to.name;
                break;
            }
            advanceBoard(at,r,ahead,city.nodes[end].signal ? "Signals 600 m" : "Junction 600 m",detail);
        });
        // Sable crosses Carriage directly above the usual 200 m station.
        // Venn curves through a quarter turn on the long approach to the pass.
        const float distance=approach.name=="Carriage Flyover" ? 260.f : std::max(200.f,approach.length()+60.f);
        visit(distance-approach.length(),5.5f,[&](Geo at,int detail) {
            const V2 arrival=-approach.outwardAxis(end);
            std::string_view left,rightTurn;
            for (int arm:city.nodes[end].roads) {
                const Road& to=city.roads[arm];
                if (&to==&approach || (to.oneWay && to.a!=end)) continue;
                const V2 arrow=turnArrow(to,end,arrival);
                if (arrow.x==0) continue;
                (arrow.x<0 ? left : rightTurn)=streetDestination(city,approach,to,end);
            }
            highwaySigns(at,r,left,rightTurn,true,detail);
        });
        return;
    }
    const auto* exit=exitHere(city,node,forward);
    const auto* landing=exit ? &city.nodes[exit->b] : nullptr;
    if (landing && (freightExit(*landing) || foundryExit(*landing))) {
        visit(400,5.5f,[&](Geo at,int detail) {
            advanceBoard(at,r,freightExit(*landing) ? "Freight St" : "Foundry Ave","Exit 400 m",detail);
        });
    }
    auto split=[&](Geo at,int detail) {
        if (exit) highwaySigns(at,r,nextExit(city,node,forward),exitName(city,*exit),false,detail);
    };
    visit(advanceDistance(city,r,node),5.5f,split);
    visit(32,3.f,split);
}

// Lowered kerbs stay clear of posts.
bool atOpening(const Road& r,float s,float side,float margin) {
    return std::any_of(r.driveways.begin(),r.driveways.end(),[=](const auto& gap) {
        return gap.side==side && std::abs(s-gap.s)<gap.width*.5f+margin;
    });
}

void spanSigns(Geo g,const City& city,const Road& r,float a,float b,int detail) {
    for (int node:{r.a,r.b}) {
        signSites(city,r,node,[&](float distance,float,auto draw) {
            const bool forward=node==r.b;
            const float s=forward ? r.length()-distance : distance;
            if (s<a || s>=b) return;
            const float side=forward ? 1.f : -1.f;
            if (r.at(s).y>CityEdge && atOpening(r,s,side,1)) return;
            V3 origin=r.at(s);
            origin.z=r.surface(s,side*r.halfWidth).z;
            Geo at=g.local(origin,heading(r.tangent(s).xy()*side));
            V3 foot=at.frame.point({0,r.halfWidth+.55f,0});
            if (!clearSite(city,r,foot,8,1.f)) return;
            draw(at,detail);
        });
    }
}

void verge(Tile& out,const City& city,const Road& r,float s,float side,
           int index,int detail) {
    if (atOpening(r,s,side,5)) return;
    const bool ridge=r.kind==Street::Ridge;
    const bool walk=r.deck==Deck::Ground && !ridge;
    const float setback=walk ? walkSetback : .53f;
    V3 base=r.surface(s,side*r.halfWidth);
    const V2 forward=unit(r.tangent(s).xy())*side;
    base+=V3{right(forward)*setback,0};
    const int node=side>0 ? r.b : r.a;
    const float distance=side>0 ? r.length()-s : s;
    bool reserved=false;
    signSites(city,r,node,[&](float station,float margin,auto) {
        if (std::abs(distance-station)<margin) reserved=true;
    });
    if (reserved) return;
    if (r.deck==Deck::HighBridge && std::abs(std::abs(fromCrest(base))-150)<7) return;
    if (!clearSite(city,r,base,8.3f,2.4f)) return;

    Geo g{out.mesh,pose(base,heading(forward))};
    const Zone zone=zoneAt(base.xy());
    if (ridge && index%3!=0) {
        if (!detail) ridgeMarker(g);
        return;
    }
    lampPost(g,zone,detail,r.deck==Deck::Ground ? footing : -.08f,lit(lampTint(zone),7),&out,pairedMasts(r));
    if (detail || !walk) return;

    // Leave the first view out of the ferry garage open to the bridge.
    if (len2((base-city.garage.p).xy())<90*90) return;
    if (index%7==0) serviceCabinet(g.local({2.1f,.23f,0}),zone,index%3==1);
    else if ((zone==Zone::Kiln || zone==Zone::WestQuay || zone==Zone::Breakwater) && index%3==1)
        loadingRail(g.local({3.4f,0,0}),zone==Zone::Kiln);
}

void spanFurniture(Tile& out,const City& city,Span span,int detail) {
    const Road& r=city.roads[span.road];
    if (r.deck==Deck::Tunnel || span.road==city.garage.road ||
        (r.oneWay && r.deck==Deck::Ground)) return;
    const float a=r.arc[span.segment],b=r.arc[span.segment+1];
    if (detail<2) spanSigns({out.mesh},city,r,a,b,detail);

    // Half-open station intervals keep shared endpoints in exactly one cell.
    constexpr float pitch=24;
    const float reserve=r.kind==Street::Express ? 12 : 19;
    const int gaps=int(std::floor((r.length()-2*reserve)/pitch));
    const float start=.5f*(r.length()-pitch*gaps);
    int k=std::max(0,int(std::floor((a-start)/pitch)));
    for (;k<=gaps && start+k*pitch<b;++k) {
        const float station=start+k*pitch;
        if (station<a) continue;
        // The springing shoes span the parapet and the normal lamp line.
        if (r.sounding() && (std::abs(station-Road::archStart)<5 || std::abs(station-Road::archEnd)<5)) continue;
        const int index=k+int(mixBits(span.road)%42);
        float side=(index%2==0 || r.oneWay) ? 1.f : -1.f;
        if (r.kind==Street::Ramp && (city.nodes[r.a].signal ? r.length()-station : station)<85)
            continue;
        verge(out,city,r,station,side,index,detail);
        if (pairedMasts(r))
            verge(out,city,r,station,-side,index+3,detail);
    }
}

} // namespace

void rampPanel(Geo face,int detail) {
    const Mat ink=guidePanel(face,5.4f,1.66f,false,detail);
    face.text({-.027f,.66f,0},readAcross,Up,"RAMP",1.36f,ink,letterAspect);
    guideArrow(face,{-.025f,-1.79f,0},{0,1},1.14f,ink);
}

// A street lamp on open ground. Its light is painted, since only the nearest lamps are real and the streets need those.
void quayLamp(Geo g,int detail) {
    g.frame.origin.z-=Curb::top;
    if (g.fixture({.31f,.31f},7.8f,{},Fixture::Streetlamp)) return;
    const Zone zone=zoneAt(g.frame.origin.xy());
    lampPost(g,zone,detail,footing,lit(lampTint(zone),7));
    lightPool(g.local({0,-2.1f,Curb::top}),9.5f,lampTint(zone),.34f,detail ? 8 : 14);
}

void serviceCabinet(Geo g,Zone zone,bool refit) {
    if (g.fixture({.98f,.52f},1.43f,{},Fixture::ServiceCabinet,refit)) return;
    const Mat paint=zone==Zone::Kiln ? Mat{0x86735a,.48f,.28f} : Mat{0x667c7f,.4f,.33f};
    g.box({0,0,(.28f+footing)*.5f},{.98f,.52f,.28f-footing},{0x707477,.72f,0,0,Surface::Concrete});
    g.box({0,0,.83f},{.89f,.44f,1.15f},paint);
    g.box({0,0,1.405f},{.96f,.51f,.054f},poleSteel);
    g.box({0,-.23f,.83f},{.82f,.025f,1.025f},signalBlack);
    g.box({0,-.244f,.83f},{.79f,.022f,.996f},refit ? poleEnamel : paint);
    g.box({.31f,-.27f,.88f},{.034f,.04f,.142f},poleSteel);
    g.quad({-.32f,-.26f,1.11f},{-.06f,-.26f,1.11f},{-.06f,-.26f,1.21f},{-.32f,-.26f,1.21f},brassBand);
    for (int i=0;i<5;++i)
        g.box({0,-.26f,.47f+.045f*i},{.57f,.036f,.018f},signalBlack);

    // Crews can spot a feeder from either direction. Replacement doors came with inverse plates.
    for (float yaw:{0.f,Pi}) {
        Geo end=g.local({},yaw);
        end.quad({-.45f,-.175f,.755f},{-.45f,-.175f,1.245f},
                 {-.45f,.175f,1.245f},{-.45f,.175f,.755f},refit ? brassBand : signalBlack);
        const Mat bolt=refit ? signalBlack : brassBand;
        constexpr V3 left{-.455f,-.12f,.97f},right{-.455f,.12f,1.03f};
        constexpr V3 heel{-.455f,-.018f,.97f},neck{-.455f,.015f,1.03f};
        end.quad(left,{-.455f,0,1.19f},{-.455f,.11f,1.19f},neck,bolt);
        end.quad(left,neck,right,heel,bolt);
        end.tri(heel,right,{-.455f,-.08f,.81f},bolt);
    }
}

void loadingRail(Geo g,bool freight) {
    if (g.fixture({3.19f,.14f},.97f,{},Fixture::Barrier)) return;
    const Mat paint=freight ? Mat{0xdba33b,.40f,.26f} : poleSteel;
    for (float x:{-1.53f,1.53f}) {
        g.tube({x,0,footing},{x,0,.97f},.068f,paint,7);
        g.tube({x,0,.69f},{x,0,.82f},.072f,signalBlack,7,false);
        g.tube({x,0,.85f},{x,0,.94f},.072f,lit(0xffe9bb,.56f),7,false);
    }
    g.tube({-1.53f,0,.96f},{1.53f,0,.96f},.052f,paint,6,false);
    g.tube({-1.53f,0,.52f},{1.53f,0,.52f},.035f,paint,5,false);
}

void brokenLamp(Geo g,const Breakage& hit,int detail) {
    Geo site=g.local(hit.source.base,hit.source.yaw);
    constexpr float cut=Curb::top+.055f,reach=8.10f-cut;
    site.box({0,0,(cut+footing)*.5f},{.43f,.43f,cut-footing},poleSteel);
    if (!detail) {
        site.tube({0,0,cut},{0,0,cut+.022f},.123f,signalBlack,8);
        for (float x:{-.16f,.16f}) for (float y:{-.16f,.16f})
            site.box({x,y,cut+.016f},{.046f,.046f,.032f},brassBand);
    }

    // As the foot slides off the plate, roll the arm flat on its nearer side.
    // Local -Y crosses the curb onto the lower road surface.
    const float yaw=wrapAngle(heading(hit.direction)-hit.source.yaw);
    const V2 travel=dir(yaw);
    const float side=travel.x<0 ? -1.f : 1.f;
    const float force=sat(hit.speed/32.f);
    const float slide=lerp(.32f,.55f,force);
    const V2 head=travel*(slide+reach)-right(travel)*(side*2.09f);
    auto pavement=[](float y) {
        return Curb::top*smooth(Curb::channel-walkSetback-.08f,Curb::channel-walkSetback,y);
    };
    constexpr float heel=Curb::top+.175f;
    const float rest=Pi*.5f+std::asin((heel-pavement(head.y)-.22f)/reach);

    // Linearized inverted pendulum, followed by a low restitution bounce at the head.
    const float rate=std::sqrt(1.5f*Gravity/reach);
    const float omega=lerp(.53f,2.1f,force);
    const float contact=std::asinh(rest*rate/omega)/rate;
    const float elapsed=hit.age-contact;
    const float rebound=.11f*reach*std::sqrt(omega*omega+3*Gravity/reach);
    const float t=clamp(elapsed,0,2*rebound/Gravity);
    const float angle=elapsed<0 ? omega*std::sinh(rate*hit.age)/rate :
                      rest-t*(rebound-.5f*Gravity*t)/reach;
    const float turn=side<0 ? Pi : 0.f;
    const float twist=turn+wrapAngle(-yaw-turn)*(1-smooth(.1f,.95f,hit.age/contact));
    const float slip=1-sat(hit.age/.36f);
    const V3 pivot{travel*(slide*(1-slip*slip)),lerp(cut,heel,std::sin(angle))};
    Frame pole=pose(pivot,yaw,-angle).compose(pose({},twist));
    pole.origin-=pole.z*cut;
    Geo mast=site.local(pole);
    lampPost(mast,zoneAt(hit.source.base.xy()),detail ? 1 : 0,cut,elapsed<0 ? glass(0x53616a) : signalBlack);
    if (detail) return;

    Rng rng{mixBits(unsigned(std::lround(hit.source.base.x*31+hit.source.base.y*17+250000)))};
    if (hit.age<.32f) {
        for (int i=0;i<12;++i) {
            const V3 v{travel*2.f+dir(rng.range(0,Tau))*rng.range(1,5),rng.range(1,4)};
            const float life=rng.range(.11f,.32f);
            if (hit.age>=life) continue;
            const V3 tip=Up*(cut+.19f)+v*hit.age-Up*(.5f*Gravity*hit.age*hit.age);
            site.beam(tip-(v-Up*(Gravity*hit.age))*.026f,tip,.016f,.016f,
                      lit(i%3 ? 0xffac47 : 0xfff4bd,12*(1-hit.age/life)));
        }
    }
    if (elapsed<0) return;
    // Keep the fragments at first contact while the empty housing rebounds.
    for (int i=0;i<14;++i) {
        const float speed=rng.range(.6f,2.3f);
        const float flight=std::min(elapsed,2*speed/Gravity);
        const V2 axis=dir(rng.range(0,Tau));
        const V2 p=head+axis*(flight*rng.range(.8f,3.7f));
        const V3 center{p,pavement(p.y)+.009f+flight*(speed-.5f*Gravity*flight)};
        const V3 a{axis*rng.range(.035f,.102f),0},b{right(axis)*rng.range(.02f,.052f),0};
        site.tri(center-a,center+a,center+b,glass(i%2 ? 0xbadade : 0x70969e));
    }
}

void brokenStopSign(Geo g,const Breakage& hit,int detail) {
    Geo site=g.local(hit.source.base,hit.source.yaw);
    constexpr float cut=.055f,heel=cut+stopWidth*.5f;
    site.box({0,0,(cut+footing)*.5f},{stopWidth,stopWidth,cut-footing},poleEnamel);

    // Walk, curb and crossing ramp share one plan at every stop. Local -Y is the road.
    // Straight ahead, some junctions have a far walk and others open road. Split that step.
    auto pavement=[](V2 p) {
        const float curb=p.y<-.65f && p.y>-7.4f ? 1.f : 0.f;
        const float ramp=std::min((p.x-1.7f-.8f*std::max(0.f,p.y))/1.6f,p.x>5.9f ? .5f : 1.f);
        const float back=(p.y-1.4f)/1.3f*smooth(3,2,p.x);
        return -Curb::top*sat(std::max({curb,ramp,back}));
    };
    // The footing pins the heel. Turn the panel flat, then rest it on the highest ground below.
    const float yaw=wrapAngle(heading(hit.direction)-hit.source.yaw);
    const V2 travel=dir(yaw);
    const float turn=travel.x<0 ? Pi : 0.f;
    const float height=hit.source.height;
    const bool mast=height>stopTop+.01f;
    float rest=Pi;
    for (float s=.3f;s<height;s+=.2f) {
        const float half=mast && s>stopTop ? .072f : turn>0 && s>2.f ? .07f : stopWidth*.5f;
        const float wide=std::abs(s-2.5f)<.4f ? .39f : 0.f;
        for (float side:{-wide,0.f,wide})
            rest=std::min(rest,Pi*.5f+std::asin((heel-pavement(travel*s+right(travel)*side)-half)/s));
    }

    // The bumper drives the post down, up to a tip speed of 60 m/s.
    const float rate=std::sqrt(1.5f*Gravity/height);
    const float omega=clamp(hit.speed/.5f,1.5f,60.f/height);
    const float contact=std::asinh(rest*rate/omega)/rate;
    const float elapsed=hit.age-contact;
    const float rebound=.035f*height*std::sqrt(omega*omega+3*Gravity/height);
    const float t=clamp(elapsed,0,2*rebound/Gravity);
    const float angle=elapsed<0 ? omega*std::sinh(rate*hit.age)/rate :
                      rest-t*(rebound-.5f*Gravity*t)/height;
    const float twist=turn+wrapAngle(-yaw-turn)*(1-smooth(.1f,.95f,hit.age/contact));
    Frame pole=pose({0,0,lerp(cut,heel,std::sin(angle))},yaw,-angle).compose(pose({},twist));
    pole.origin-=pole.z*cut;
    Geo post=site.local(pole);
    stopSign(post,cut,detail);
    if (mast) crossingMast(post,stopTop,height-mastCap,.052f,.052f,detail);
}

void streetFurniture(Tile& out,const City& city,const Cell& cell,int detail) {
    for (Span span:cell.spans) spanFurniture(out,city,span,detail);
    if (detail>1) return;
    const Spawn& garage=city.garage;
    if (garage.road>=0 && cell.x==cellCoord(garage.p.x) && cell.y==cellCoord(garage.p.y))
        garageFascia({out.mesh,pose(garage.p,garage.yaw)},city.roads[garage.road],detail);
    for (int node:cell.junctions) {
        const bool stop=stopRequired(city,node);
        crossingLight(out,city,node,detail,stop);
        if (stop) {
            const auto ends=crossingRoads(city,node);
            for (int id:city.nodes[node].roads) {
                const Road& road=city.roads[id];
                if (!incoming(road,node)) continue;
                Geo post{out.mesh,stopPost(city,road,node)};
                // A post that carries the light falls with its mast.
                const float top=id==ends[0] || id==ends[1] ?
                    city.nodes[node].p.z+stopEye+mastCap-post.frame.origin.z : stopTop;
                if (!post.fixture({stopWidth,stopWidth},top,{},Fixture::StopSign)) stopSign(post,footing,detail);
            }
            continue;
        }
        if (!city.nodes[node].signal) continue;
        const bool elevated=elevatedSignal(city,node);
        signalLayout(city,node,
            [&](Frame post,float reach){signalSupport({out.mesh,post},reach,detail,elevated);},
            [&](int,Frame main,Frame repeater,bool left){
                // The close, steep sightline at the stop bar needs shorter visors.
                housing({out.mesh,main},detail,left,.14f);
                housing({out.mesh,repeater},detail,left,.05f);
                if ((left || elevated) && !out.mesh.layout) {
                    const float span=elevated ? deckBracket : repeatGap;
                    Geo{out.mesh,repeater}.box({.32f,span*.5f,0},{.10f,span,.13f},poleEnamel);
                }
            });
    }
}

void signalGeometry(Mesh& out,const City& city,V3 focus,double time) {
    for (int node=0;node<int(city.nodes.size());++node) {
        const Junction& j=city.nodes[node];
        const float reach=j.p.z>30.f ? 285.f : 170.f;
        if (!j.signal || len2(j.p-focus)>reach*reach) continue;
        signalLayout(city,node,[](Frame,float){},[&](int id,Frame main,Frame repeater,bool left) {
            // Directional optics keep crossing traffic's green out of the driver's sightline.
            // Use the overhead aim for both faces, including the angled curb repeater.
            const V2 sight=unit((main.origin-focus).xy());
            const float transmission=smooth(.80f,.90f,dot(sight,main.x.xy()));
            if (transmission==0) return;
            const Light state=signalAt(city,node,id,time,left);
            liveAspect({out,main},state,left,transmission);
            liveAspect({out,repeater},state,left,transmission);
        });
    }
}

} // namespace night
