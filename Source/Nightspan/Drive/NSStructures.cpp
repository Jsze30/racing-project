#include "NSMesh.h"

namespace night {
// Shared with the pavement cuts in NSRoadMesh.cpp.
float junctionSetback(const City& city,const Road& r,int node);

namespace {
constexpr Mat concrete{0x93999b,.72f,0,0,Surface::Concrete};
constexpr Mat soffit{0x505d68,.8f,0,0,Surface::Concrete};
constexpr Mat fascia{0x697982,.56f,0,0,Surface::Concrete};
constexpr Mat guard=steel(0xa2adb4,.39f);
constexpr Mat bearing=steel(0x343f4d,.46f);
constexpr Mat enamel{0x244453,.37f,.36f};
constexpr Mat towerStone{0xc4c8c6,.55f,0,.055f,Surface::Concrete};
constexpr Mat cable{0xc6cdd0,.45f,.37f,.14f};
constexpr RGB stripWhite=0xffe1bc;
constexpr float railWidth=.45f;

// Across a deck change, use the bisector of the two sampled chords, as on
// the road surface. A ramp at the same node is a branch, not a continuation.
V3 transverse(const Road& r,float s,const City* city) {
    V3 tangent=r.tangent(s);
    if (city && !r.oneWay && (s==0 || s==r.length())) {
        int node=s==0 ? r.a : r.b;
        for (int id:city->nodes[node].roads) {
            const Road& next=city->roads[id];
            if (&r==&next || next.oneWay) continue;
            V3 along=next.a==node ? next.tangent(0) : -next.tangent(next.length());
            if (s==0) along=-along;
            if (dot(tangent,along)>.999f) {
                tangent=unit(tangent+along);
                break;
            }
        }
    }
    return {right(unit(tangent.xy())),0};
}

// Traverse the section up the inside face, over the cap and down the outside.
// Both ends use the original pavement row, including its bank and crown.
auto sweep(Geo g,const Road& road,float a,float b,float side,float offset,const City* city=nullptr) {
    const V3 u=transverse(road,a,city)*side, v=transverse(road,b,city)*side;
    const V3 p{road.at(a).xy()+u.xy()*offset,road.surface(a,side*offset).z};
    const V3 q{road.at(b).xy()+v.xy()*offset,road.surface(b,side*offset).z};
    return [=](V2 from,V2 to,Mat mat) mutable {
        V3 pa=p+u*from.x+Up*from.y, pb=p+u*to.x+Up*to.y;
        V3 qa=q+v*from.x+Up*from.y, qb=q+v*to.x+Up*to.y;
        V2 repeat{(b-a)*.33f,len(to-from)*.33f};
        if (side>0) g.quad(pa,qa,qb,pb,mat,repeat,{a*.33f,0});
        else g.quad(qa,pa,pb,qb,mat,repeat,{-b*.33f,0});
    };
}

template<class Draw>
void stations(float a,float b,float spacing,float first,Draw draw) {
    int i=std::max(0,int(std::ceil((a-first)/spacing)));
    for (; first+i*spacing<b; ++i) draw(first+i*spacing);
}

// The candidate may sit above a second road or inside the shared fork.
// Use the span index rather than relying on junction names or ramp direction.
float clearance(const City& city,const Road& road,V3 p,bool below) {
    auto it=city.nearby.find(cellKey(cellCoord(p.x),cellCoord(p.y)));
    float gap=100;
    if (it==city.nearby.end()) return gap;
    for (Span span:it->second) {
        const Road& other=city.roads[span.road];
        if (&other==&road) continue;
        if (!below && other.kind==road.kind && !road.oneWay) continue;
        V3 a=other.path[span.segment], d=other.path[span.segment+1]-a;
        float t=sat(dot((p-a).xy(),d.xy())/std::max(.001f,len2(d.xy())));
        V3 delta=p-(a+d*t);
        if (below ? delta.z<1 : std::abs(delta.z)>1) continue;
        float walk=other.deck==Deck::Ground && other.kind!=Street::Ridge ? 2.15f : 0;
        gap=std::min(gap,len(delta.xy())-other.halfWidth-walk);
    }
    return gap;
}

bool trimRail(const City& city,const Road& road,float side,float& a,float& b) {
    if (road.kind==Street::Express && std::min(a,road.length()-b)>105) return true;
    if (road.deck==Deck::Ground && road.oneWay) return true;
    // Along the pass, only the south edge opens into the turnout.
    if (road.kind==Street::Ridge && side<0) return true;
    // Allow for the express barrier's back face, then both barriers once
    // the inside ramp rail begins alongside it.
    float margin=.04f;
    if (road.kind==Street::Express) margin+=railWidth;
    if (road.kind==Street::Ramp && side<0) margin=2*railWidth+.05f;
    auto exposed=[&](float s) {
        return clearance(city,road,road.surface(s,side*road.halfWidth),false)>margin;
    };
    bool start=exposed(a), end=exposed(b);
    if (start==end) return start;
    float lo=a,hi=b;
    for (int i=0;i<10;++i) {
        float s=(lo+hi)*.5f;
        if (exposed(s)==start) lo=s;
        else hi=s;
    }
    if (start) b=lo;
    else a=hi;
    return b-a>.015f;
}

void rail(Geo g,const City& city,const Road& road,float a,float b,float side,int detail) {
    const bool ridge=road.deck==Deck::Ground;
    const bool lookout=ridge && road.oneWay;
    if (lookout && side<0) return;
    if (road.kind==Street::Ramp) {
        if (city.nodes[road.a].signal) a=std::max(a,16.f);
        if (city.nodes[road.b].signal) b=std::min(b,road.length()-16);
        if (b-a<.015f) return;
    }
    if (!trimRail(city,road,side,a,b)) return;
    float w=road.halfWidth+(lookout ? 2.15f : 0);
    auto band=sweep(g,road,a,b,side,w,&city);
    const float h=ridge ? .38f : .75f;
    const float top=ridge ? .85f : 1.20f;
    const float base=ridge ? -.62f : -.12f;
    const Mat wall=ridge ? fascia : concrete;
    if (detail==2) {
        if (!ridge || lookout) {
            band({0,-.1f},{0,h},wall);
            band({railWidth,h},{railWidth,-.1f},fascia);
        }
        return;
    }
    if (!detail) {
        band({0,base},{0,.14f},soffit);
        band({0,.14f},{.12f,h-.045f},wall);
        band({.12f,h-.045f},{.16f,h},concrete);
    } else band({0,base},{.16f,h},wall);
    band({.16f,h},{railWidth,h},concrete);
    band({railWidth,h},{railWidth,base},fascia);
    if (detail) {
        band({.21f,top-.11f},{.21f,top},guard);
        band({.35f,top},{.35f,top-.11f},guard);
        return;
    }
    band({.21f,top-.11f},{.21f,top-.025f},guard);
    band({.21f,top-.025f},{.24f,top},steel(0xcad5d9));
    band({.24f,top},{.35f,top},guard);
    band({.35f,top},{.35f,top-.11f},guard);
    band({.35f,top-.11f},{.21f,top-.11f},bearing);
    stations(a,b,2.5f,1.25f,[&](float s) {
        Geo post=g.local(road.surface(s,side*w),heading(road.tangent(s).xy()));
        post.box({0,side*.28f,(top+h-.11f)*.5f},{.105f,.094f,top-h-.11f},bearing);
        if (std::fmod(s,10.f)<2) {
            post.box({0,side*.28f,h+.027f},{.24f,.19f,.055f},guard);
            post.box({0,side*.218f,top-.216f},{.115f,.058f,.14f},lit(0xffb24d,1.35f));
        }
    });
}

float depth(const Road& r) {
    if (r.deck==Deck::HighBridge) return 2.4f;
    if (r.deck==Deck::LowBridge) return 1.3f;
    return r.kind==Street::Ramp ? .95f : 1.65f;
}

void deck(Geo g,const City& city,const Road& road,float a,float b,int detail) {
    const float w=road.halfWidth, d=depth(road);
    const bool high=road.deck==Deck::HighBridge, low=road.deck==Deck::LowBridge;
    const float lip=high ? 2.65f : .52f;
    // A shared fork already has pavement above the structural flange.
    float z=0;
    if (road.kind==Street::Ramp) {
        float nearFork=road.path.front().z>road.path.back().z ? b : road.length()-a;
        if (nearFork<31) return;
        z=-.05f;
    } else if (road.deck==Deck::Viaduct) z=-.025f;
    for (float side:{-1.f,1.f}) {
        auto band=sweep(g,road,a,b,side,w,&city);
        if (detail==2) {
            if (high) band({0,z},{lip,z},fascia);
            band({lip,z},{lip,-d},high ? enamel : fascia);
            continue;
        }
        band({0,z},{lip,z},fascia);
        band({lip,z},{lip,-.37f},high ? guard : concrete);
        band({lip,-.37f},{lip-.18f,-.53f},bearing);
        float outer=low && !detail ? -.65f : -.15f*w;
        band({lip-.18f,-.53f},{outer,-.53f},soffit);
        if (low && !detail) {
            for (float y:{outer,outer-3.65f,outer-7.30f}) {
                band({y,-.53f},{y,-d},enamel);
                band({y,-d},{y-.68f,-d},bearing);
                band({y-.68f,-d},{y-.68f,-.53f},enamel);
            }
        } else {
            band({outer,-.53f},{outer-.17f*w,-d},high ? enamel : fascia);
        }
    }
    if (detail==2) return;
    // The underside spans the crown with a single sheet between banked edges.
    auto lower=[&](float s,float side) {
        float width=low && !detail ? w-.65f : w*.68f;
        V2 rightward=transverse(road,s,&city).xy();
        return V3{road.at(s).xy()+rightward*(side*width),
                  road.surface(s,side*w).z-(low && !detail ? .53f : d)};
    };
    g.quad(lower(a,1),lower(b,1),lower(b,-1),lower(a,-1),soffit,{(b-a)/3,w*.45f});
}

// A tapered crosshead distributes the two bearing loads into the shaft.
void pier(Geo g,const City& city,const Road& road,float s,int detail) {
    const bool ramp=road.kind==Street::Ramp, low=road.deck==Deck::LowBridge;
    const V3 p=road.at(s);
    const bool wet=waterAt(p.xy());
    float base=(wet ? -1.5f : terrainAt(p.xy())-.5f)-p.z;
    float seat=-depth(road)-.18f;
    if (seat-base<2.25f || clearance(city,road,p,true)<(ramp ? 2.f : 4.f)) return;
    Geo at=g.local(p,heading(road.tangent(s).xy()));
    float span=ramp ? 2.32f : 7.65f;
    float cap=seat-.95f;
    if (detail<2) {
        at.box({0,0,seat-.41f},{2.1f,2*span,.82f},fascia);
        for (float side:{-1.f,1.f}) {
            at.box({0,side*span*.79f,seat+.33f},{1.32f,1.28f,.66f},bearing);
            if (!detail && !low) {
                const float root=ramp ? .63f : 1.65f;
                const float z=std::max(base,cap-(ramp ? 1.1f : 2.2f));
                at.beam({0,side*root,z},{0,side*(span-1),cap+.2f},1.65f,.87f,concrete);
            }
        }
    }
    for (int i=0;i<(low ? 2 : 1);++i) {
        float y=low ? (i ? 5.9f : -5.9f) : 0;
        float width=low ? 1.85f : ramp ? 1.55f : 4.15f;
        float top=detail==2 ? seat+.4f : cap+.24f;
        at.box({0,y,(top+base)*.5f},{1.85f,width,top-base},concrete);
        if (!detail) {
            float foot=wet ? -p.z : base+.63f;
            at.box({0,y,foot},{2.32f,width+.6f,1.26f},soffit);
            if (wet) {
                at.box({0,y,foot+.82f},{2.52f,width+.81f,.38f},bearing);
                at.box({0,y,foot+1.10f},{2.42f,width+.71f,.18f},Mat{0xd6a344,.55f});
            }
            for (float x:{-.932f,.932f})
                at.box({x,y,(top+base)*.5f},{.022f,width*.35f,top-base},fascia);
        }
    }
}

// Split legs lean together above traffic, then splay again at the beacon crowns.
float legOffset(float z) {
    return z<=50 ? 16.45f-.145f*z : 9.2f+.055f*(z-50);
}

void towerLeg(Geo tower,float side,float base,int detail) {
    auto corner=[&](float z,float x,float y) {
        float thickness=lerp(1.94f,.94f,sat(z/90));
        return V3{x*thickness,(legOffset(z)+y*thickness)*side,z};
    };
    auto course=[&](float z0,float z1) {
        auto face=[&](V2 a,V2 b,Mat mat) {
            V3 p=corner(z0,a.x,a.y), q=corner(z0,b.x,b.y);
            V3 r=corner(z1,b.x,b.y), t=corner(z1,a.x,a.y);
            if (side>0) tower.quad(p,q,r,t,mat,{1,(z1-z0)/5});
            else tower.quad(q,p,t,r,mat,{1,(z1-z0)/5});
        };
        if (detail==2) {
            face({-1,-1},{1,-1},towerStone);
            face({1,-1},{1,1},towerStone);
            face({1,1},{-1,1},towerStone);
            face({-1,1},{-1,-1},towerStone);
            return;
        }
        for (float sign:{-1.f,1.f}) {
            face({-.78f*sign,-sign},{.78f*sign,-sign},towerStone);
            face({.78f*sign,-sign},{sign,-.78f*sign},concrete);
            face({sign,-.78f*sign},{sign,-.18f*sign},towerStone);
            face({sign,-.18f*sign},{sign,.18f*sign},enamel);
            face({sign,.18f*sign},{sign,.78f*sign},towerStone);
            face({sign,.78f*sign},{.78f*sign,sign},concrete);
        }
    };
    course(base,50);
    course(50,90);
    const float y=side*legOffset(90);
    tower.box({0,y,90.05f},{2.25f,2.25f,.44f},bearing);
    tower.tube({0,y,90.26f},{0,y,90.83f},.31f,lit(0xff3926,6),detail ? 4 : 8);
    if (detail==2) return;
    tower.box({0,side*legOffset(base),base+1.5f},{8,8,4},soffit);
    tower.box({0,side*legOffset(base),base+3.6f},{8.4f,8.4f,.4f},concrete);
    for (float x:{-1.f,1.f}) {
        tower.beam(corner(4,x*1.02f,0),corner(48,x*1.02f,0),.16f,.12f,lit(0xffd39b,1.3f));
        tower.beam(corner(52,x*1.02f,0),corner(88,x*1.02f,0),.12f,.10f,lit(0xffd39b,1.3f));
    }
}

void cableFan(Geo g,const Road& road,float s,float side,int detail) {
    const Frame tower=pose(road.at(s),heading(road.tangent(s).xy()));
    for (float sign:{-1.f,1.f}) {
        for (int i=detail==2 ? 2 : 1;i<=12;i+=detail==2 ? 2 : 1) {
            float station=s+sign*12*i;
            float z=46+i*3.38f;
            V3 head=tower.point({0,side*legOffset(z),z});
            V3 edge=road.surface(station,side*road.halfWidth);
            V3 foot=edge+V3{right(unit(road.tangent(station).xy()))*(side*2.08f),.27f};
            g.tube(foot,head,detail==2 ? .165f : .117f,cable,detail ? 4 : 7,false);
            if (detail==2) continue;
            g.box(foot-Up*.085f,{1.75f,.94f,.63f},enamel,heading(road.tangent(station).xy()));
            V3 axis=unit(head-foot);
            g.tube(foot,foot+axis*2.6f,.23f,guard,6,false);
            if (!detail) {
                g.tube(foot+axis*2.55f,foot+axis*2.82f,.25f,bearing,8);
                g.tube(foot+axis*2.82f,foot+axis*3.06f,.18f,lit(0xffbf6b,.85f),8,false);
            }
        }
    }
}

void pylon(Geo g,const Road& road,float s,int detail) {
    V3 p=road.at(s);
    Geo tower=g.local(p,heading(road.tangent(s).xy()));
    float base=(waterAt(p.xy()) ? -2.f : terrainAt(p.xy())-1)-p.z;
    for (float side:{-1.f,1.f}) {
        towerLeg(tower,side,base,detail);
        cableFan(g,road,s,side,detail);
    }
    tower.box({0,0,-3.55f},{5.8f,35.5f,3.25f},fascia);
    tower.box({0,0,49.8f},{2.32f,18.7f,2.8f},towerStone);
    if (detail==2) return;
    for (float side:{-1.f,1.f}) {
        tower.beam({0,side*11,38},{0,side*3.8f,49},1.9f,1.65f,towerStone);
        tower.box({0,side*15,-1.3f},{5.8f,4.65f,1.5f},concrete);
        tower.box({1.17f*side,0,49.8f},{.08f,15.8f,.94f},enamel);
        tower.box({1.22f*side,0,50.16f},{.08f,15.6f,.1f},lit(0xffd39b,1.3f));
    }
}

void supports(Geo g,const City& city,const Road& r,int first,int last,int detail) {
    const float a=r.arc[first], b=r.arc[last];
    if (r.deck==Deck::HighBridge) {
        // The two authored halves run westwards, with exact vertices at each tower.
        for (int i=first;i<last;++i)
            if (r.path[i].x==-600 || r.path[i].x==-900) pylon(g,r,r.arc[i],detail);
        stations(a,b,40,20,[&](float s) {
            if (std::abs(r.at(s).x+750)>316) pier(g,city,r,s,detail);
        });
    } else if (r.kind==Street::Ramp) {
        bool exit=r.path.front().z>r.path.back().z;
        stations(a,b,32,16,[&](float s) {
            if ((exit ? s : r.length()-s)>88) pier(g,city,r,s,detail);
        });
    } else {
        float pitch=r.deck==Deck::LowBridge ? 32 : 38;
        stations(a,b,pitch,pitch*.5f,[&](float s) {pier(g,city,r,s,detail);});
    }
    if (r.deck!=Deck::HighBridge && r.deck!=Deck::LowBridge) return;
    auto endShelf=[&](float s) {
        V3 p=r.at(s);
        Geo seat=g.local(p,heading(r.tangent(s).xy()));
        float d=depth(r);
        float grade=terrainAt(p.xy())-p.z-.5f;
        seat.box({0,0,-d-.37f},{2.7f,21.8f,1.02f},fascia);
        for (float side:{-1.f,1.f}) {
            seat.box({0,side*6.5f,(grade-d)*.5f},{2.3f,2.5f,-d-grade},concrete);
            if (detail==2) continue;
            seat.box({0,side*6.5f,-d+.03f},{2,2,.85f},bearing);
            seat.beam({0,side*6.5f,-d-3.1f},{0,side*9.9f,-d-.47f},1.85f,1.42f,concrete);
        }
    };
    // The crest is a deck joint, not an abutment in the shipping channel.
    if (first==0 && r.path.front().x!=-750) endShelf(0);
    if (last==int(r.path.size())-1 && r.path.back().x!=-750) endShelf(b);
}

// Two shallow vaults share an overhead spine. Keep the full pavement clear
// below it, since the driveable surface includes the center strip.
auto vault(float width) {
    return std::array<V2,7>{{{width,5.3f},{width*.87f,6.34f},{width*.69f,6.94f},
                              {width*.5f,7.12f},{width*.31f,6.94f},{width*.13f,6.34f},{0,5.3f}}};
}

void portal(Geo g,const Road& r,bool entering,int detail) {
    const float s=entering ? 0 : r.length();
    V3 p=r.at(s);
    Geo face=g.local(p,heading(r.tangent(s).xy()*(entering ? 1.f : -1.f)));
    const bool north=r.kind==Street::Express;
    const float width=r.halfWidth+.94f;
    const float height=north ? 8.72f : 6.67f-p.z;
    const auto roof=vault(width);
    for (float side:{-1.f,1.f}) {
        for (std::size_t i=1;i<roof.size();++i) {
            V2 a=roof[i-1],b=roof[i];
            V3 u{-.72f,side*a.x,a.y}, v{-.72f,side*b.x,b.y};
            if (side<0) std::swap(u,v);
            face.quad(u,v,{v.x,v.y,height},{u.x,u.y,height},concrete,{1,1.2f});
            face.quad(u,u+V3{.72f,0,0},v+V3{.72f,0,0},v,soffit);
            if (detail!=2)
                face.beam(u-V3{.12f,0,0},v-V3{.12f,0,0},.33f,.28f,guard);
        }
        float foot=north ? -10.6f : -.7f;
        face.box({-.37f,side*(width+.89f),(height+foot)*.5f},{1.48f,1.8f,height-foot},fascia);
        if (north) {
            V3 a={-1,side*(width+.65f),height-.42f},b={-14,side*(width+5),1};
            V3 c={b.x,b.y,foot},d={a.x,a.y,foot};
            if (side>0) face.quad(a,b,c,d,concrete,{4,5});
            else face.quad(b,a,d,c,concrete,{4,5});
            face.beam(a,b,.8f,.46f,guard);
        }
        if (detail==2) continue;
        face.box({-1.12f,side*(width+.36f),3.48f},{.18f,.42f,6.85f},enamel);
        face.box({-1.22f,side*(width+.36f),3.48f},{.04f,.12f,6.35f},lit(stripWhite,3));
        face.box({-.78f,side*width*.5f,7.79f},{.34f,width*.65f,.69f},bearing);
        face.box({-.96f,side*width*.5f,7.72f},{.045f,width*.57f,.13f},lit(stripWhite,3));
    }
    face.box({-.15f,0,height+.09f},{2.5f,2*width+4,.32f},soffit);
    if (north) face.box({.15f,0,-5.18f},{.74f,2*width,10.21f},fascia);
}

void walk(Geo g,const Road& r,float a,float b,float side) {
    auto band=sweep(g,r,a,b,side,0);
    float w=r.halfWidth;
    band({w,-.36f},{w,.17f},fascia);
    band({w,.17f},{w+.94f,.17f},concrete);
}

void serviceRecess(Geo g,const Road& r,float s,float side) {
    Geo door=g.local(r.at(s),heading(r.tangent(s).xy())+(side<0 ? Pi : 0));
    float w=r.halfWidth+.94f;
    door.box({0,w-.028f,1.38f},{1.55f,.08f,2.42f},bearing);
    door.box({0,w-.075f,1.29f},{1.3f,.025f,2.22f},enamel);
    for (float x:{-.72f,.72f})
        door.box({x,w-.114f,1.38f},{.12f,.16f,2.42f},guard);
    door.box({0,w-.113f,1.29f},{1.02f,.067f,.068f},guard);
    door.box({0,w-.106f,2.49f},{1.55f,.19f,.21f},guard);
    door.box({0,w-.213f,2.49f},{.91f,.056f,.095f},lit(0xb8ffdd,2.4f));
    door.box({1.15f,w-.094f,1.27f},{.49f,.18f,.72f},Mat{0x9b3830,.35f,.26f});
    door.box({1.15f,w-.194f,1.45f},{.31f,.03f,.09f},lit(0xfff0d3,.55f));
}

void lining(Geo g,const Road& r,float a,float b,float side,int detail) {
    const float w=r.halfWidth+.94f;
    auto band=sweep(g,r,a,b,side,0);
    auto roof=vault(w);
    const Mat tile{0xbac5c2,.31f,.07f,.18f};
    const Mat stripe=r.kind==Street::Express ? Mat{0xc89448,.42f,.13f,.16f} : Mat{0x267284,.42f,.13f,.16f};
    if (detail==2) {
        band({w,-.36f},roof.front(),fascia);
    } else {
        walk(g,r,a,b,side);
        band({w,.17f},{w,.42f},bearing);
        band({w,.42f},{w,1.65f},tile);
        band({w,1.65f},{w,1.87f},stripe);
        band({w,1.87f},{w,2.24f},tile);
        band({w,2.24f},roof.front(),soffit);
        if (!detail) {
            for (float z:{.83f,1.24f,2.24f})
                band({w-.008f,z},{w-.008f,z+.018f},fascia);
            band({w-.045f,2.27f},{w-.045f,2.37f},bearing);
            band({w-.052f,2.37f},{w-.052f,2.407f},guard);
            stations(a,b,1.5f,.75f,[&](float s) {
                auto joint=sweep(g,r,s-.009f,s+.009f,side,0);
                joint({w-.012f,.42f},{w-.012f,2.24f},fascia);
            });
            stations(a,b,96,48,[&](float s) {serviceRecess(g,r,s,side);});
        }
    }
    const std::size_t step=detail==2 ? 3 : 1;
    for (std::size_t i=step;i<roof.size();i+=step)
        band(roof[i-step],roof[i],i==3 || i==4 ? bearing : Mat{0x303c48,.64f,.08f,.055f});
    if (!detail) {
        stations(a,b,16,8,[&](float s) {
            Geo rib=g.local(r.at(s),heading(r.tangent(s).xy()));
            V3 p{0,side*(w-.05f),2.4f};
            for (V2 v:roof) {
                V3 q{0,side*v.x,v.y-.045f};
                rib.beam(p,q,.19f,.18f,fascia);
                p=q;
            }
        });
    }
    for (int lane=0;lane<r.lanes;++lane) {
        float y=r.laneOffset(lane);
        if (!detail) {
            band({y+.24f,6.19f},{y-.24f,6.19f},bearing);
            for (float edge:{y+.19f,y-.19f})
                band({edge+.026f,6.12f},{edge-.026f,6.12f},guard);
            stations(a,b,8,4,[&](float s) {
                Geo hook=g.local(r.at(s),heading(r.tangent(s).xy()));
                hook.box({0,side*y,6.69f},{.09f,.08f,1.06f},bearing);
                hook.box({0,side*y,6.2f},{.16f,.5f,.16f},guard);
            });
        }
        band({y+.127f,6.11f},{y-.127f,6.11f},lit(stripWhite,4.2f));
    }
}

void tunnel(Tile& out,const Road& r,float a,float b,int detail) {
    Geo g{out.mesh};
    if (a==0) portal(g,r,true,detail);
    if (b==r.length()) portal(g,r,false,detail);
    for (float side:{-1.f,1.f}) lining(g,r,a,b,side,detail);
    if (detail==2) return;
    auto spine=sweep(g,r,a,b,1,0);
    spine({.45f,5.55f},{.45f,5.12f},enamel);
    spine({.45f,5.12f},{-.45f,5.12f},bearing);
    spine({-.45f,5.12f},{-.45f,5.55f},enamel);
    if (detail) return;
    // Alternate strips to overlap the pools without doubling the light count.
    stations(a,b,12,6,[&](float s) {
        V3 across{right(unit(r.tangent(s).xy())),0};
        int lane=int(s/12)%r.lanes;
        float offset=r.laneOffset(lane);
        float center=(r.laneOffset(0)+r.laneOffset(r.lanes-1))*.5f;
        for (float side:{-1.f,1.f}) {
            V3 light=r.at(s)+Up*6.03f+across*(side*offset);
            V3 aim=unit(across*(side*(center-offset))-Up*6);
            out.lights.push_back({light,stripWhite,17,12300,aim,65});
        }
    });
}

void cutting(Geo g,const Road& r,float a,float b,int detail) {
    // The shelf remains level while the road descends. The open end is an
    // ordinary intersection, so terminate the wall behind its corner returns.
    bool start=r.path.front().z>r.path.back().z;
    const float setback=r.halfWidth+4.4f;
    if (start) a=std::max(a,setback);
    else b=std::min(b,r.length()-setback);
    if (b-a<.01f) return;
    for (float side:{-1.f,1.f}) {
        float w=r.halfWidth+.94f;
        walk(g,r,a,b,side);
        auto toe=[&](float s) {
            return r.at(s)+V3{right(unit(r.tangent(s).xy()))*(side*w),.17f};
        };
        V3 p=toe(a),q=toe(b);
        V3 highP{p.xy(),6.83f}, highQ{q.xy(),6.83f};
        V3 rim{right(unit(r.tangent(a).xy()))*(side*.48f),0};
        if (side<0) {
            std::swap(p,q);
            std::swap(highP,highQ);
        }
        g.quad(p,q,highQ,highP,concrete,{(b-a)*.25f,(6.83f-p.z)*.25f});
        g.quad(highP,highQ,highQ+rim,highP+rim,guard);
        g.quad(highP+rim,highQ+rim,highQ+rim-Up*1.15f,highP+rim-Up*1.15f,fascia);
        if (detail==2) continue;
        auto band=sweep(g,r,a,b,side,0);
        band({w-.025f,.17f},{w-.025f,.55f},soffit);
        band({w-.03f,.55f},{w-.03f,.62f},guard);
        if (detail) continue;
        stations(a,b,8,4,[&](float s) {
            V3 foot=toe(s);
            float height=6.83f-foot.z;
            Geo pier=g.local(foot,heading(r.tangent(s).xy()));
            pier.box({0,-side*.04f,height*.5f},{.26f,.18f,height},fascia);
            if (height>1.4f)
                pier.box({0,-side*.146f,.93f},{.15f,.06f,.19f},lit(0xffbc59,1.3f));
        });
    }
}

void lookoutDeck(Geo g,const Road& r,float a,float b,int detail) {
    auto ledge=sweep(g,r,a,b,1,r.halfWidth);
    ledge({0,-.22f},{0,.12f},fascia);
    ledge({0,.12f},{2.63f,.12f},concrete);
    ledge({2.63f,.12f},{2.63f,-2.2f},soffit);
    if (detail) return;
    ledge({.26f,.134f},{.34f,.134f},guard);
    stations(a,b,4,2,[&](float s) {
        Geo pad=g.local(r.surface(s,r.halfWidth),heading(r.tangent(s).xy()));
        pad.box({0,1.14f,.124f},{.026f,2.01f,.01f},fascia);
        if (std::abs(s-r.length()*.5f)>19 || std::fmod(s,8)>4) return;
        pad.box({0,2.08f,.29f},{.6f,.19f,.31f},bearing);
        pad.box({0,1.98f,.29f},{.47f,.035f,.056f},lit(0xffc883,1.9f));
    });
}

// Collapse only interior sections. Adjacent cells keep their exact end rows
// even when they render at different distances.
int nextRow(const Road& r,int first,int last,int detail) {
    float spacing=0;
    if (r.deck==Deck::Tunnel) spacing=detail==2 ? 32 : 8;
    else if (r.deck==Deck::Cutting) spacing=detail==2 ? 16 : 6;
    else if (detail) spacing=detail==2 ? 12 : 5;
    int next=first+1;
    while (next<last && r.arc[next+1]-r.arc[first]<=spacing) ++next;
    return next;
}

void buildRun(Tile& out,const City& city,const Road& r,int first,int last,int detail) {
    Geo g{out.mesh};
    const bool ridge=r.kind==Street::Ridge;
    const bool lookout=r.deck==Deck::Ground && r.oneWay;
    if (r.deck==Deck::Ground && !ridge && !lookout) return;
    if (ridge && detail==2) return;
    const float start=ridge ? junctionSetback(city,r,r.a) : 0;
    const float end=r.length()-(ridge ? junctionSetback(city,r,r.b) : 0);
    if (r.deck==Deck::HighBridge || r.deck==Deck::LowBridge || r.deck==Deck::Viaduct)
        supports(g,city,r,first,last,detail);
    for (int i=first;i<last;) {
        int next=nextRow(r,i,last,detail);
        float a=std::max(start,r.arc[i]),b=std::min(end,r.arc[next]);
        i=next;
        if (b<=a) continue;
        if (r.deck==Deck::Tunnel) {
            tunnel(out,r,a,b,detail);
            continue;
        }
        if (r.deck==Deck::Cutting) {
            cutting(g,r,a,b,detail);
            continue;
        }
        if (lookout) lookoutDeck(g,r,a,b,detail);
        if (r.deck!=Deck::Ground) deck(g,city,r,a,b,detail);
        for (float side:{-1.f,1.f}) rail(g,city,r,a,b,side,detail);
    }
}
} // namespace

void structureGeometry(Tile& out,const City& city,const Cell& cell,int detail) {
    for (std::size_t i=0;i<cell.spans.size();) {
        const Span start=cell.spans[i++];
        int end=start.segment+1;
        while (i<cell.spans.size() && cell.spans[i].road==start.road && cell.spans[i].segment==end) {
            ++end;
            ++i;
        }
        buildRun(out,city,city.roads[start.road],start.segment,end,detail);
    }
}
} // namespace night
