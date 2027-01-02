#include "NSMesh.h"

namespace night {
namespace {
constexpr Mat concrete=laid(Cover::Cast,0xa8a297,.76f);
constexpr Mat soffit=laid(Cover::Cast,0x6d685f,.82f);
constexpr Mat fascia=laid(Cover::Cast,0x89857b,.7f);
constexpr Mat guard=steel(0xa2adb4,.39f);
constexpr Mat bearing=steel(0x343f4d,.46f);
constexpr Mat enamel{0x244453,.37f,.36f};
constexpr Mat towerStone=laid(Cover::Cast,0x85c9ed,.55f,.77f);
constexpr Mat towerShadow=laid(Cover::Cast,0x557fa7,.61f,.38f);
constexpr Mat cable{0xa7c9de,.39f,.32f};
constexpr RGB channelBlue=0x38deff;
constexpr RGB kilnAmber=0xff8a37;
constexpr RGB stripWhite=0xffe1bc;
constexpr RGB skywayViolet=0x9a6bff;
constexpr Mat cobalt{0x164ebf,.4f,.16f,1.22f};
constexpr Mat gasket=rubber(0x171e29);
constexpr float railWidth=.45f;
constexpr float separatorMargin=railWidth+.04f;
constexpr float approachLimit=175.f;
constexpr float pilaster=.13f; // How far they stand out of the wall of a cutting.
constexpr float walkWidth=Road::walkWidth, walkRise=Road::walkRise;

// How badly tires have scraped a barrier here, from 0 to 1. Cars run wide in a bend and touch its outside again and again.
// Anywhere else only one now and then has been too close, with 50 to 150 m of clean wall before the next.
float scraped(const Road& road,float s,float side) {
    const float from=std::max(0.f,s-15),to=std::min(road.length(),s+15);
    if (to-from<1) return 0;
    const float wide=-side*cross(road.tangent(from).xy(),road.tangent(to).xy())/(to-from);
    auto marks=[&](float pitch,unsigned salt) {
        const int cell=int(s/pitch);
        Rng rng{mixBits(unsigned(road.a)*7919u+unsigned(road.b)*137u+unsigned(cell)*2654435761u+salt+unsigned(side>0))};
        const float center=(cell+rng.range(.35f,.65f))*pitch,half=pitch*rng.range(.04f,.13f);
        return smooth(half,half*.4f,std::abs(s-center))*rng.range(.35f,1);
    };
    return std::max(marks(105,11),smooth(1/450.f,1/160.f,wide)*marks(34,29));
}

// Follow the inside chord of the visible face. Signed thickness puts the
// volume behind it, without extending either end into a junction.
void wallFixture(Geo g,V3 p,V3 q,float thickness,float topP,float topQ) {
    const V2 along=q.xy()-p.xy();
    const float length=len(along);
    if (length<.001f) return;
    const Geo row=g.local({p.xy(),0},heading(along));
    // Bound the vertical overhang of a level footprint on a grade.
    const float rise=std::max(std::abs(p.z-q.z),std::abs(topP-topQ));
    const int count=std::max(1,int(std::ceil(rise/.15f)));
    for (int i=0;i<count;++i) {
        const float a=float(i)/count,b=float(i+1)/count;
        const float base=lerp(p.z,q.z,p.z<q.z ? a : b);
        const float top=lerp(topP,topQ,topP<topQ ? b : a);
        row.fixture({length/count,std::abs(thickness)},top-base,
                    {length*(a+b)*.5f,thickness*.5f,base});
    }
}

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

// Use the original pavement row, including its bank and crown.
V3 sweepPoint(const Road& road,float s,V3 outward,float offset,float side) {
    return {road.at(s).xy()+outward.xy()*offset,road.surface(s,side*offset).z};
}

// Traverse the section up the inside face, over the cap and down the outside.
// The far end lies further out by the given flare.
auto sweep(Geo g,const Road& road,float a,float b,float side,float offset,const City* city=nullptr,float flare=0) {
    const V3 u=transverse(road,a,city)*side, v=transverse(road,b,city)*side;
    const V3 p=sweepPoint(road,a,u,offset,side),q=sweepPoint(road,b,v,offset+flare,side);
    return [=](V2 from,V2 to,Mat mat,float endLift=0.f) mutable {
        V3 pa=p+u*from.x+Up*from.y, pb=p+u*to.x+Up*to.y;
        V3 qa=q+v*from.x+Up*from.y, qb=q+v*to.x+Up*(to.y+endLift);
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

// A full-width approach continues the pavement but trades the rail for a walk.
bool continuesAtGrade(const Road& road,const Road& other,int node) {
    return road.kind==Street::Express && other.kind==Street::Avenue && other.wide() &&
           other.deck==Deck::Ground && !other.oneWay && (other.a==node || other.b==node) &&
           dot(road.outwardAxis(node),other.outwardAxis(node))<-.999f;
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
        // The lookout's own rail closes in as far as its ends. The one along the pass takes over there.
        if (!below && other.lookout() && (dot((p-other.path.front()).xy(),other.outwardAxis(other.a))<0 ||
                                         dot((p-other.path.back()).xy(),other.outwardAxis(other.b))<0)) continue;
        if (!below && !road.oneWay) {
            if (other.kind==road.kind || continuesAtGrade(road,other,road.a) ||
                continuesAtGrade(road,other,road.b)) continue;
        }
        V3 a=other.path[span.segment], d=other.path[span.segment+1]-a;
        float t=sat(dot((p-a).xy(),d.xy())/std::max(.001f,len2(d.xy())));
        V3 delta=p-(a+d*t);
        if (below ? delta.z<1 : std::abs(delta.z)>1) continue;
        float distance=len(delta.xy())-other.edgeRadius();
        // The right rail turns out onto the branch. Let the two inside
        // faces meet there, keeping the full separator at the inner fork.
        if (!below && road.kind==Street::Express && other.kind==Street::Ramp &&
            cross(d.xy(),delta.xy())>0) distance+=separatorMargin;
        gap=std::min(gap,distance);
    }
    return gap;
}

bool trimRail(const City& city,const Road& road,float side,float& a,float& b) {
    // Lantern Rise joins the straight, constant-grade part of the on-ramp.
    // Clip before the post, wall and fixture passes, including distant chords.
    if (side<0 && road.name=="Outer Quay Rise") {
        const float x=road.at(a).x,y=road.at(b).x;
        if (x< -2140 && y> -2410) {
            if (x< -2410) b=lerp(a,b,(-2410-x)/(y-x));
            else if (y> -2140) a=lerp(a,b,(-2140-x)/(y-x));
            else return false;
        }
    }
    // An open kerb along a deck has no rail. It is longer than any one row.
    for (const auto& gap:road.driveways) {
        if ((road.deck==Deck::Ground && road.kind!=Street::Ridge) || gap.side!=side) continue;
        const float from=gap.s-gap.width*.5f,to=gap.s+gap.width*.5f;
        if (a>=from && b<=to) return false;
        if (a<from) b=std::min(b,from);
        else a=std::max(a,to);
    }
    if (road.kind==Street::Express && std::min(a,road.length()-b)>Road::forkReach) return true;
    if (road.lookout()) return true;
    // Along the pass, only the south edge opens into the turnout.
    if (road.kind==Street::Ridge && side<0) return true;
    // Allow for the express barrier's back face, then both barriers once
    // the inside ramp rail begins alongside it.
    float margin=road.kind==Street::Express ? separatorMargin : .04f;
    if (road.kind==Street::Ramp) margin=side<0 ? 2*railWidth+.05f : 0;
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

// Both ends of the stanchion are buried in the cast sill and top rail.
// Local Y faces outboard on either side of the deck.
void stanchion(Geo post,bool marker,bool anchor) {
    const float foot=anchor ? .115f : .072f;
    const V3 a{-foot,.233f,.73f},b{foot,.233f,.73f},c{.0525f,.233f,1.105f},d{-.0525f,.233f,1.105f};
    const V3 web{0,.094f,0};
    post.quad(a,b,c,d,bearing);
    post.quad(b,b+web,c+web,c,guard);
    post.quad(b+web,a+web,d+web,c+web,bearing);
    post.quad(a+web,a,d,d+web,guard);
    if (!marker) return;

    // Two angled lenses catch approaching traffic in either direction.
    const V3 left{-.056f,.234f,.905f},tip{0,.156f,.905f},rightLens{.056f,.234f,.905f};
    const V3 rise=Up*.13f;
    constexpr Mat amber=lit(0xffb24d,1.35f);
    post.quad(left,tip,tip+rise,left+rise,amber);
    post.quad(tip,rightLens,rightLens+rise,tip+rise,amber);
    post.tri(left+rise,tip+rise,rightLens+rise,guard);
    if (!anchor) return;

    // Removable saddle on the first post beyond each expansion joint.
    post.box({0,.28f,.764f},{.42f,.21f,.049f},guard);
    for (float x:{-.16f,.16f})
        post.box({x,.28f,.795f},{.048f,.048f,.023f},bearing,Pi*.25f);
}

// Fit reveals to the actual deck chord, including the bank at both ends.
// The casting rhythm follows road distance, independent of tile boundaries.
void parapet(Geo g,const City& city,const Road& road,float a,float b,float side,float pitch) {
    const V3 u=transverse(road,a,&city)*side,v=transverse(road,b,&city)*side;
    const V3 p=sweepPoint(road,a,u,road.edgeRadius(),side),q=sweepPoint(road,b,v,road.edgeRadius(),side);
    auto point=[&](float s,float offset,float z) {
        const float t=(s-a)/(b-a);
        return lerp(p,q,t)+lerp(u,v,t)*offset+Up*z;
    };
    auto face=[&](V3 l,V3 r,V3 hiR,V3 hiL,Mat mat,float s,float length) {
        V2 repeat{length*.33f,len(hiL-l)*.33f};
        if (side>0) g.quad(l,r,hiR,hiL,mat,repeat,{s*.33f,0});
        else g.quad(r,l,hiL,hiR,mat,repeat,{-(s+length)*.33f,0});
    };
    const int bay=std::max(1,int(std::ceil(a/pitch)));
    const bool joint=bay*pitch<b && b-a>.2f;
    const float center=clamp(bay*pitch,a+.085f,b-.085f);
    const bool expansion=bay%4==0;
    const float gap=expansion ? .043f : .015f;
    auto casting=[&](int index) {
        Mat finish=concrete;
        const auto batch=mixBits(road.a*173u+index);
        finish.color=tint(finish.color,.91f+.012f*(batch&15));
        return finish;
    };
    auto wall=[&](float l,float r,float x,float y,Mat mat) {
        const auto first=g.mesh.vertices.size();
        face(point(l,x,.14f),point(r,y,.14f),point(r,.12f+y,.705f),point(l,.12f+x,.705f),mat,l,r-l);
        // Wall.ush reads from the metal how far up the barrier a point is, and from the finish how much tires have marked it.
        if (mat.surface==Surface::Wall && g.mesh.vertices.size()==first+4)
            for (std::size_t i=0;i<4;++i) {
                Mat& corner=g.mesh.vertices[first+i].mat;
                corner.metal=i<2 ? -1.f : -.05f;
                corner.rough+=.2f*scraped(road,(i==0 || i==3)==(side>0) ? l : r,side);
            }
    };
    if (joint) {
        const float l=center-gap,r=center+gap;
        const Mat edge=expansion ? guard : fascia;
        wall(a,l-.021f,0,0,casting(bay));
        wall(l-.021f,l,0,.024f,edge);
        wall(l,r,.024f,.024f,gasket);
        wall(r,r+.021f,.024f,0,edge);
        wall(r+.021f,b,0,0,casting(bay+1));
        face(point(l-.021f,0,.14f),point(r+.021f,0,.14f),
             point(r,.024f,.14f),point(l,.024f,.14f),edge,l,r-l);
        face(point(l,.144f,.705f),point(r,.144f,.705f),
             point(r+.021f,.12f,.705f),point(l-.021f,.12f,.705f),bearing,l,r-l);
        if (expansion && road.wide()) {
            const V3 axis=q-p;
            Geo sleeve=g.local(point(center,.28f,1.145f),heading(axis.xy()),std::atan2(axis.z,len(axis.xy())));
            sleeve.box({},{.34f,.157f,.127f},bearing);
        }
    } else wall(a,b,0,0,casting(bay));

    // Recess a splayed drain into the toe beside alternate joints. The
    // throat drains into the deck, with a dark baffle behind the opening.
    auto toe=[&](float l,float r) {
        face(point(l,0,-.12f),point(r,0,-.12f),point(r,0,.14f),point(l,0,.14f),soffit,l,r-l);
    };
    if (!joint || bay%2 || b-a<1.45f) return toe(a,b);
    const float drain=center+(b-center>center-a ? .44f : -.44f);
    const float l=drain-.24f,r=drain+.24f;
    toe(a,l);
    toe(r,b);
    const V3 lo=point(l,0,.014f),hi=point(r,0,.014f);
    const V3 backL=point(l+.045f,.16f,.014f),backR=point(r-.045f,.16f,.014f);
    const V3 rise=Up*.126f;
    face(point(l,0,-.12f),point(r,0,-.12f),hi,lo,bearing,l,.48f);
    face(lo,backL,backL+rise,lo+rise,bearing,l,.16f);
    face(backL,backR,backR+rise,backL+rise,gasket,l,.39f);
    face(backR,hi,hi+rise,backR+rise,bearing,r,.16f);
    face(backL+rise,backR+rise,hi+rise,lo+rise,bearing,l,.48f);
    face(lo,hi,backR,backL,bearing,l,.48f);
}

void rail(Geo g,const City& city,const Road& road,float a,float b,float side,int detail) {
    const bool ridge=road.deck==Deck::Ground;
    const bool lookout=road.lookout();
    if (lookout && side<0) return;
    const float originalA=a,originalB=b;
    if (!trimRail(city,road,side,a,b)) return;
    // At both ends of the lookout's walk the rail closes in on the one along the pass, too gently to stop a car.
    auto offset=[&](float s) {
        return lookout ? lerp(road.halfWidth,road.edgeRadius(),sat(std::min(s,road.length()-s)/12)) : road.edgeRadius();
    };
    const float h=ridge ? .38f : .75f;
    const float top=ridge ? .85f : 1.20f;
    const float base=ridge ? -.62f : -.12f;
    const bool bridge=road.deck==Deck::HighBridge || road.deck==Deck::LowBridge;
    const float pitch=bridge || road.sounding() || road.kind==Street::Ramp ? 10.f : 12.5f;
    if (!detail) {
        stations(a,b,2.5f,1.25f,[&](float s) {
            if (!ridge && !g.mesh.layout) {
                Geo post=g.local(road.surface(s,side*offset(s)),heading(road.tangent(s).xy()*side));
                const bool marker=std::fmod(s,pitch)<2;
                return stanchion(post,marker,road.wide() && std::fmod(s,4*pitch)<2);
            }
            Geo post=g.local(road.surface(s,side*offset(s)),heading(road.tangent(s).xy()));
            solidBox(post,{0,side*.28f,(top+h-.11f)*.5f},{.105f,.094f,top-h-.11f},bearing);
            if (!g.mesh.layout && std::fmod(s,10.f)<2) {
                post.box({0,side*.28f,h+.027f},{.24f,.19f,.055f},guard);
                post.box({0,side*.218f,top-.216f},{.115f,.058f,.14f},lit(0xffb24d,1.35f));
            }
        });
    }
    if (g.mesh.layout) {
        const V3 u=transverse(road,a,&city)*side,v=transverse(road,b,&city)*side;
        const V3 p=sweepPoint(road,a,u,offset(a),side),q=sweepPoint(road,b,v,offset(b),side);
        wallFixture(g,p+Up*base,q+Up*base,side*railWidth,p.z+h,q.z+h);
        wallFixture(g,p+u*.21f+Up*(top-.11f),q+v*.21f+Up*(top-.11f),side*.14f,p.z+top,q.z+top);
        return;
    }
    auto band=sweep(g,road,a,b,side,offset(a),&city,offset(b)-offset(a));
    auto atApproach=[&](int node) {
        if (city.mouth(node)>0) return true;
        if (road.kind!=Street::Express) return false;
        for (int id:city.nodes[node].roads)
            if (continuesAtGrade(road,city.roads[id],node)) return true;
        return false;
    };
    const bool capStart=a>originalA || (a==junctionSetback(city,road,road.a) && atApproach(road.a));
    const bool capEnd=b<originalB || (b==road.length()-junctionSetback(city,road,road.b) && atApproach(road.b));
    // Close each rising part of the profile against its vertical back face.
    auto closeEnds=[&](V2 from,V2 to,float back,Mat mat) {
        auto cap=[&](float s,bool start) {
            const V3 u=transverse(road,s,&city)*side;
            const V3 p=sweepPoint(road,s,u,offset(s),side);
            auto point=[&](V2 v) {return p+u*v.x+Up*v.y;};
            const V3 low=point(from),high=point(to);
            const V3 outerLow=point({back,from.y}),outerHigh=point({back,to.y});
            if ((side>0)==start) g.quad(low,high,outerHigh,outerLow,mat);
            else g.quad(high,low,outerLow,outerHigh,mat);
        };
        if (capStart) cap(a,true);
        if (capEnd) {
            // Reflective terminal facing anyone coming back down the merge.
            if (side<0 && road.name=="Outer Quay Rise" && std::abs(road.at(b).x+2410)<.01f)
                mat=from.y>=.14f ? lit(0xffb24d,1.35f) : bearing;
            cap(b,false);
        }
    };
    auto inside=[&](V2 from,V2 to,float back,Mat mat) {
        band(from,to,mat);
        closeEnds(from,to,back,mat);
    };
    const Mat guide=bridge ? lit(road.deck==Deck::HighBridge ? channelBlue : kilnAmber,2.3f) : guard;
    const Mat wall=ridge ? fascia : concrete;
    if (detail==2) {
        if (bridge) {
            band({0,-.1f},{.21f,top-.11f},wall);
            band({.21f,top-.11f},{.21f,top},guide);
            band({railWidth,top},{railWidth,-.1f},fascia);
        } else if (!ridge || lookout) {
            inside({0,-.1f},{0,h},railWidth,wall);
            band({railWidth,h},{railWidth,-.1f},fascia);
        }
        return;
    }
    if (!detail && !ridge) {
        parapet(g,city,road,a,b,side,pitch);
        closeEnds({0,base},{0,.14f},railWidth,soffit);
        closeEnds({0,.14f},{.12f,h-.045f},railWidth,wall);
        inside({.12f,h-.045f},{.16f,h},railWidth,steel(0xb8c0c1,.31f));
    } else if (!detail) {
        inside({0,base},{0,.14f},railWidth,soffit);
        inside({0,.14f},{.12f,h-.045f},railWidth,wall);
        inside({.12f,h-.045f},{.16f,h},railWidth,concrete);
    } else inside({0,base},{.16f,h},railWidth,wall);
    band({.16f,h},{railWidth,h},concrete);
    band({railWidth,h},{railWidth,base},fascia);
    if (detail) {
        if (bridge) band({.21f,h},{.21f,top-.11f},bearing);
        inside({.21f,top-.11f},{.21f,top},.35f,guide);
        band({.35f,top},{.35f,top-.11f},guard);
        return;
    }
    inside({.21f,top-.11f},{.21f,top-.025f},.35f,guide);
    inside({.21f,top-.025f},{.24f,top},.35f,steel(0xcad5d9));
    band({.24f,top},{.35f,top},guard);
    band({.35f,top},{.35f,top-.11f},guard);
    band({.35f,top-.11f},{.21f,top-.11f},bearing);
}

// The Skyport's decks and their bridges carry a lit edge, blue on the expressway and violet on departures.
bool skyway(const Road& r) {return std::max(r.path.front().y,r.path.back().y)>=CityEdge;}

float depth(const Road& r,float s) {return r.girder(r.at(s).z);}

void deck(Geo g,const City& city,const Road& road,float a,float b,int detail) {
    const float w=road.halfWidth, d=depth(road,a), endDepth=depth(road,b);
    const bool high=road.deck==Deck::HighBridge, low=road.deck==Deck::LowBridge;
    const bool bridge=high || low, glows=bridge || skyway(road);
    const RGB light=low ? kilnAmber : road.kind==Street::Express ? channelBlue : skywayViolet;
    const float lip=high ? 2.65f : low ? 2.f : Road::flangeWidth;
    // A shared fork already has pavement above the structural flange.
    const float z=-road.flangeDrop();
    if (road.kind==Street::Ramp) {
        const float nearFork=city.mouth(road.a)==0 ? b : road.length()-a;
        if (nearFork<Road::rampFlangeStart) return;
    }
    for (float side:{-1.f,1.f}) {
        auto band=sweep(g,road,a,b,side,w,&city);
        // The diffuser replaces the outer face of the edge girder. Keep its
        // endpoints identical across tiles, including the bank at the crest.
        band({0,z},{lip,z},fascia);
        if (glows) band({lip,z},{lip,-.37f},lit(light,5.4f));
        if (detail==2) {
            band({lip,glows ? -.37f : z},{bridge ? lip : -.32f*w,-d},high ? towerShadow : fascia,d-endDepth);
            continue;
        }
        if (!glows) band({lip,z},{lip,-.37f},concrete);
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
            band({outer,-.53f},{outer-.17f*w,-d},high ? towerShadow : fascia,d-endDepth);
        }
    }
    if (detail==2 && bridge) return;
    auto lower=[&](float s,float side,float drop) {
        const float width=low && !detail ? w-.65f : w*.68f;
        return V3{road.at(s).xy()+transverse(road,s,&city).xy()*(side*width),
                  road.surface(s,side*w).z-(low && !detail ? .53f : drop)};
    };
    Mat ceiling=soffit;
    if (road.name=="Departures") ceiling.glow=.9f; // Arrivals drive below it, by the light of the strips.
    g.quad(lower(a,1,d),lower(b,1,endDepth),lower(b,-1,endDepth),lower(a,-1,d),
           ceiling,{(b-a)/3,w*.45f},{detail==2 ? a/3 : 0,0});
}

// The shafts terminate in the ground and crosshead, the shoes in the deck,
// and the transverse ties inside the two shafts. Keep their four exposed faces.
void pierMember(Geo at,V3 center,V3 size,Mat finish,int detail,bool tie=false) {
    if (detail!=2 || at.mesh.layout) return solidBox(at,center,size,finish);
    const V3 x{size.x*.5f,0,0},y{0,size.y*.5f,0},z{0,0,size.z*.5f};
    const V3 a=center-x-y,b=center+x-y,c=center+x+y,d=center-x+y;
    if (tie) {
        at.quad(a+z,b+z,c+z,d+z,finish);
        at.quad(d-z,c-z,b-z,a-z,finish);
    } else {
        at.quad(a-z,b-z,b+z,a+z,finish);
        at.quad(c-z,d-z,d+z,c+z,finish);
    }
    at.quad(b-z,c-z,c+z,b+z,finish);
    at.quad(d-z,a-z,a+z,d+z,finish);
}

// Where one can walk up to a pier its foot is painted, it has its number, and now and then a lamp.
void pierMarks(Geo at,float y,V2 size,float foot,float s,Zone zone,int detail) {
    constexpr RGB paints[]{0x2f5f8c,0xa8352b,0x34718f,0xd6a344,0xd6a344,0x1f7f86,0x74587c,0x4f6f52,0x2f5f8c,0xb4372c};
    const unsigned seed=mixBits(unsigned(std::lround(s))*73856093u^unsigned(std::lround(at.frame.origin.x))*19349663u);
    const Mat paint{paints[std::size_t(zone)],.7f,0,.03f,Surface::Concrete};
    at.box({0,y,foot+.62f},{size.x+.04f,size.y+.04f,1.24f},paint);
    if (zone==Zone::Kiln || zone==Zone::Breakwater) at.box({0,y,foot+.62f},{size.x+.06f,size.y+.06f,.36f},{0x1b1e20,.75f});
    const int number=int(s/38)%90+10;
    const char line[]{zoneName(zone)[0],' ',char('0'+number/10),char('0'+number%10)};
    for (float x:{-1.f,1.f}) {
        const V3 wall{x*(size.x*.5f+.04f),y,foot};
        if (detail==0) at.text(wall+Up*2.3f,cross(V3{x,0,0},Up),Up,{line,4},std::min(1.f,size.y*.3f),{0xe9e4d6,.7f});
        if (seed%3) continue;
        at.box(wall+V3{x*.14f,0,4.4f},{.3f,.7f,.2f},lit(0xffe2b4,3));
        lightPool(at.local({x*(size.x*.5f+2.4f),y,foot-1.1f}),6,0xffd9a6,.7f,detail ? 6 : 10);
    }
}

// Rain shadow, drips and parked cars wear the ground under a raised road: old asphalt in the city, gravel in the
// harbour and on the hills. It ties together what stands on it. Streets, raised paving and yards lie above it.
void shelteredGround(Geo g,const City& city,const Road& road,float from,float to,int detail) {
    constexpr float lift=.004f,margin=5;
    const float half=road.halfWidth+margin;
    const std::size_t step=detail==2 ? 4 : 1; // From afar only the two edges count.
    const float across[]{-half,-road.halfWidth,0,road.halfWidth,half};
    const int rows=std::max(1,int(std::ceil((to-from)/(detail==2 ? 16.f : 6.f))));
    const V3 middle=road.at((from+to)*.5f);
    const V2 corner{cellCoord(middle.x)*CellSize,cellCoord(middle.y)*CellSize};
    struct Shade {V2 a,b; float half;};
    std::vector<Shade> others; // No kerb of one deck runs across the ground of another.
    if (detail<2) for (int j=-1;j<=1;++j) for (int i=-1;i<=1;++i) {
        const auto cell=city.cells.find(cellKey(cellCoord(middle.x)+i,cellCoord(middle.y)+j));
        if (cell==city.cells.end()) continue;
        for (Span span:cell->second.spans) {
            const Road& other=city.roads[span.road];
            if (&other!=&road && other.deck==Deck::Viaduct)
                others.push_back({other.path[span.segment].xy(),other.path[span.segment+1].xy(),other.halfWidth+margin});
        }
    }
    const auto finish=[&](V2 p) {
        const Zone zone=zoneAt(p);
        if (zone==Zone::Kiln || zone==Zone::Breakwater) return forecourt(p); // The concrete of the port runs on.
        const bool gravel=zone==Zone::Highbank || p.y<-1190;
        const float wear=.84f+.3f*patchy(p,9);
        return gravel ? Mat{tint(0x6a6256,wear),.94f,0,0,Surface::Rock} : Mat{tint(0xa6a8a6,wear),.72f,0,0,Surface::Asphalt};
    };
    std::array<V3,5> before{};
    for (int row=0;row<=rows;++row) {
        const float s=lerp(from,to,float(row)/float(rows));
        const V3 deck=road.at(s);
        const V2 side=right(unit(road.tangent(s).xy()));
        std::array<V3,5> now;
        for (std::size_t i=0;i<5;i+=step) {
            const V2 p=deck.xy()+side*across[i];
            now[i]={p,p.y>CityEdge || deck.z-depth(road,s)-Shelf<.8f ? -10.f : city.landHeight(p)};
        }
        for (std::size_t i=step;row && i<5;i+=step) {
            const V3 q[]{before[i-step],now[i-step],now[i],before[i]};
            const float low=std::min({q[0].z,q[1].z,q[2].z,q[3].z}),high=std::max({q[0].z,q[1].z,q[2].z,q[3].z});
            if (low<5 || high-low>.7f) continue;
            const V2 mid=(q[0].xy()+q[2].xy())*.5f;
            const auto cell=city.cells.find(cellKey(cellCoord(mid.x),cellCoord(mid.y)));
            if (cell!=city.cells.end() && cell->second.onPromenade(mid)) continue; // Closed blocks have flagstones of their own.
            const Mat ground=finish(mid);
            const bool plain=ground.surface!=Surface::Asphalt;
            if (high-low>.01f) { // On a slope the patch follows the land exactly.
                const V2 along=q[1].xy()-q[0].xy();
                groundPatch(g.local({mid,0},heading(along)),city,{},{len(along)+.1f,across[i]-across[i-step]},ground,plain ? 2.f : 4.f,lift);
                continue;
            }
            const auto first=std::uint32_t(g.mesh.vertices.size());
            for (int k=0;k<4;++k) {
                const std::size_t column=k<2 ? i-step : i;
                Mat m=plain ? ground : finish(q[k].xy());
                if (m.surface!=ground.surface) m=ground;
                // Water drips from both edges of the deck, and it stays dry in between.
                if (ground.surface!=Surface::Concrete && (column==1 || column==3)) m.color=tint(m.color,.8f);
                if (column==2) m.shelter=230;
                g.vertex(q[k]+Up*lift,Up,(q[k].xy()-corner)*(plain ? .5f : .25f),m);
            }
            g.face(first,first+1,first+2);
            g.face(first,first+2,first+3);
            if (detail==2 || plain || (i!=1 && i!=4)) continue;
            const V3 a=i==1 ? q[0] : q[3],b=i==1 ? q[1] : q[2];
            const V2 at=(a.xy()+b.xy())*.5f;
            if (std::any_of(others.begin(),others.end(),[&](const Shade& o) {
                const V2 d=o.b-o.a;
                return len2(at-o.a-d*sat(dot(at-o.a,d)/len2(d)))<o.half*o.half;
            })) continue;
            const V3 in{side*(i==1 ? .3f : -.3f),0},up=Up*.0055f;
            const Mat kerb{0xa9a599,.62f,0,0,Surface::Concrete};
            if (i==1) g.quad(a+up,b+up,b+in+up,a+in+up,kerb,{3,.3f});
            else g.quad(a+in+up,b+in+up,b+up,a+up,kerb,{3,.3f});
        }
        before=now;
    }
}

// A portal leaves the whole lower street open. Elsewhere keep both legs
// under the box, falling back to a single stem beside a lower shoulder.
void framePier(Geo g,const City& city,const Road& road,float s,float portal,int detail,bool bowstring=false) {
    const V3 p=road.at(s);
    const V2 axis=unit(road.tangent(s).xy());
    Geo at=g.local(p,heading(axis));
    const bool narrow=road.kind==Street::Ramp;
    const float head=road.halfWidth*.68f;
    const float drop=depth(road,s);
    const float seat=-drop-.55f;
    const float cap=seat-(portal ? 1.95f : narrow ? 1.12f : 1.5f);
    float spread=portal ? portal : narrow ? 0.f : head*.43f;
    auto site=[&](float y) {return p+V3{right(axis)*y,0};};
    if (spread && (clearance(city,road,site(spread),true)<3.25f ||
                   clearance(city,road,site(-spread),true)<3.25f)) {
        if (portal) return;
        spread=0;
    }
    // Match the outboard shoes on Sounding. The lower bowstrings transfer
    // through the crosshead to the regular pair of inboard shafts.
    const float shoe=bowstring ? 13.5f : portal;
    const float reach=shoe ? shoe+1.75f : head;
    solidBox(at,{0,0,(seat+cap)*.5f},{3.2f,2*reach,seat-cap},fascia);
    for (float side:{-1.f,1.f}) {
        if (shoe && road.sounding()) {
            const float spring=road.surface(s,side*road.halfWidth).z-p.z;
            const float length=bowstring ? 3.1f : 5.6f;
            const float width=bowstring ? 2.35f : 3.2f;
            solidBox(at,{0,side*shoe,(seat+spring-.36f)*.5f},{length-.2f,width-.1f,spring-seat-.36f},concrete);
            solidBox(at,{0,side*shoe,spring-.18f},{length,width,.36f},bearing);
        }
        // The underside is one straight chord across the two banked edges.
        const float z=lerp(road.surface(s,-road.halfWidth).z,road.surface(s,road.halfWidth).z,
                           .5f+side*.37f)-p.z-drop+.16f;
        pierMember(at,{0,side*head*.74f,(seat+z)*.5f},{2.2f,1.24f,z-seat},bearing,detail);
        if (!detail && !g.mesh.layout)
            at.box({0,side*reach*.5f,seat-.14f},{3.32f,reach,.24f},concrete);
    }
    float floor=-p.z;
    for (int i=0;i<(spread ? 2 : 1);++i) {
        const float y=i ? spread : -spread;
        const V2 foot=site(y).xy();
        const bool wet=waterAt(foot);
        const float base=terrainAt(foot)-p.z-1.5f;
        floor=std::max(floor,base);
        const float width=portal ? 3.35f : narrow ? 2.1f : spread ? 2.45f : 4.15f;
        const float thick=narrow ? 2.25f : 2.86f;
        pierMember(at,{0,y,(base+cap)*.5f},{thick,width,cap-base},concrete,detail);
        const float plinth=wet ? -p.z : base+1.5f;
        solidBox(at,{0,y,plinth},{thick+.58f,width+.58f,2.25f},soffit);
        if (detail==2 || g.mesh.layout) continue;
        for (float x:{-.5f,.5f})
            at.box({x*thick,y,(cap+plinth)*.5f},{.06f,width*.36f,cap-plinth},fascia);
        if (wet) {
            at.box({0,y,plinth+1.16f},{thick+.8f,width+.8f,.36f},bearing);
            at.box({0,y,plinth+1.42f},{thick+.68f,width+.68f,.16f},Mat{0xd6a344,.55f});
        } else if (road.deck==Deck::Viaduct) pierMarks(at,y,{thick,width},plinth+1.125f,s,zoneAt(foot),detail);
    }
    if (portal || !spread) return;
    for (float tie=cap-18;tie>floor+8;tie-=22) {
        pierMember(at,{0,0,tie},{1.9f,2*spread,1.18f},fascia,detail,true);
        if (!detail && !g.mesh.layout)
            for (float y:{-spread,spread})
                at.beam({0,y,tie-3},{0,0,tie},1.32f,.72f,concrete);
    }
}

// A tapered crosshead distributes the two bearing loads into the shaft.
void pier(Geo g,const City& city,const Road& road,float s,int detail) {
    const bool ramp=road.kind==Street::Ramp, low=road.deck==Deck::LowBridge;
    const V3 p=road.at(s);
    const bool wet=waterAt(p.xy());
    float base=(wet ? -1.5f : terrainAt(p.xy())-.5f)-p.z;
    float seat=-depth(road,s)-.18f;
    if (seat-base<2.25f || clearance(city,road,p,true)<(ramp ? 2.f : 4.f)) return;
    if (road.deck!=Deck::LowBridge && seat-base>24)
        return framePier(g,city,road,s,0,detail);
    Geo at=g.local(p,heading(road.tangent(s).xy()));
    float span=ramp ? 2.32f : 7.65f;
    float cap=seat-.95f;
    if (detail<2) {
        solidBox(at,{0,0,seat-.41f},{2.1f,2*span,.82f},fascia);
        for (float side:{-1.f,1.f}) {
            solidBox(at,{0,side*span*.79f,seat+.33f},{1.32f,1.28f,.66f},bearing);
            if (!detail && !low && !g.mesh.layout) {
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
        const Mat shaft=low ? Mat{0xce8852,.72f,0,.42f,Surface::Concrete} :
                         road.deck==Deck::HighBridge ? towerShadow : concrete;
        const V3 center{0,y,(top+base)*.5f},size{1.85f,width,top-base};
        // Only the viaduct has a continuous distant soffit covering the shaft.
        if (road.deck==Deck::Viaduct) pierMember(at,center,size,shaft,detail);
        else solidBox(at,center,size,shaft);
        if (!detail) {
            float foot=wet ? -p.z : base+.63f;
            solidBox(at,{0,y,foot},{2.32f,width+.6f,1.26f},soffit);
            if (g.mesh.layout) continue;
            if (wet) {
                at.box({0,y,foot+.82f},{2.52f,width+.81f,.38f},bearing);
                at.box({0,y,foot+1.10f},{2.42f,width+.71f,.18f},Mat{0xd6a344,.55f});
            }
            for (float x:{-.932f,.932f})
                at.box({x,y,(top+base)*.5f},{.022f,width*.35f,top-base},fascia);
        }
        // Painters have been at the piers one can walk up to.
        const unsigned seed=mixBits(unsigned(std::lround(p.x))*73856093u^unsigned(std::lround(p.y))*19349663u);
        if (road.deck!=Deck::Viaduct || wet || g.mesh.layout || detail==2 || top-base<6) continue;
        if (ramp || seed%3==0) pierMarks(at,y,{1.85f,width},base+1.26f,s,zoneAt(p.xy()),detail);
        else for (float x:{-1.f,1.f}) mural(at.local({x*.96f,y,base+1.4f},x>0 ? 0 : Pi),width*.94f,std::min(4.6f,top-base-2.6f),seed>>2,detail);
    }
}

// Where a flyover runs along above a road, stand a portal over both walks.
void straddle(Geo g,const City& city,const Road& road,float s,int detail) {
    const V3 across{right(unit(road.tangent(s).xy())),0};
    for (float reach=17;reach<=25;reach+=2) {
        if (clearance(city,road,road.at(s)+across*reach,true)<3.25f ||
            clearance(city,road,road.at(s)-across*reach,true)<3.25f) continue;
        return framePier(g,city,road,s,reach,detail);
    }
}

// Departures ride above arrivals. One blade stands in the median and one behind the far walk,
// so the crosshead reaches over the terminal's lanes and leaves the kerb open.
void kerbBent(Geo g,const Road& road,float s,int detail) {
    constexpr float outer=-14.7f,reach=10.4f,tip=-15.9f;
    const V3 p=road.at(s);
    Geo at=g.local(p,heading(road.tangent(s).xy()));
    const float seat=-depth(road,s),cap=seat-.95f,ground=Shelf-p.z,lane=6-p.z;
    if (at.mesh.layout) {
        at.fixture({2.3f,reach-tip},seat-cap,{0,(reach+tip)*.5f,cap});
        at.fixture({5.2f,1.5f},.82f,{0,0,lane-.1f});
        for (float y:{0.f,outer}) at.fixture({2.1f,1.1f},cap-ground,{0,y,ground});
        return;
    }
    // Both ends of the crosshead thin out toward the edge of the deck.
    for (float side:{-1.f,1.f}) {
        const V3 x{1.15f*side,0,0};
        auto face=[&](V3 a,V3 b,V3 c,V3 d,Mat m) {side>0 ? at.quad(a,b,c,d,m) : at.quad(b,a,d,c,m);};
        face({x.x,outer-.6f,cap},{x.x,1.2f,cap},{x.x,1.2f,seat},{x.x,outer-.6f,seat},concrete);
        face({x.x,1.2f,cap},{x.x,reach,seat-.34f},{x.x,reach,seat},{x.x,1.2f,seat},concrete);
        face({x.x,tip,seat-.34f},{x.x,outer-.6f,cap},{x.x,outer-.6f,seat},{x.x,tip,seat},concrete);
    }
    auto under=[&](float a,float za,float b,float zb,Mat m) {
        at.quad({-1.15f,a,za},{-1.15f,b,zb},{1.15f,b,zb},{1.15f,a,za},m);
    };
    under(tip,seat-.34f,outer-.6f,cap,fascia);
    under(outer-.6f,cap,1.2f,cap,fascia);
    under(1.2f,cap,reach,seat-.34f,fascia);
    at.quad({-1.15f,reach,seat-.34f},{-1.15f,reach,seat},{1.15f,reach,seat},{1.15f,reach,seat-.34f},lit(skywayViolet,3));
    for (float y:{0.f,outer}) {
        pierMember(at,{0,y,(ground+cap)*.5f},{2.1f,1.1f,cap-ground},concrete,detail);
        if (detail==2) continue;
        for (float x:{-1.06f,1.06f}) at.box({x,y,(lane+1.2f+cap)*.5f},{.03f,.16f,cap-lane-1.2f},lit(skywayViolet,3.2f));
    }
    if (detail==2) return;
    at.box({0,0,lane+.31f},{5.2f,1.5f,.82f},concrete);
    at.box({0,0,lane+.74f},{5.3f,1.6f,.06f},guard);
    for (float side:{-1.f,1.f}) {
        at.box({side*2.62f,0,lane+.36f},{.04f,1.1f,.42f},lit(0xffb24d,2.2f));
        if (!detail) at.box({side*2.3f,0,lane+1.02f},{.09f,.34f,.5f},lit(0xffb24d,1.6f));
    }
}

// Daylight for the lanes below departures, set flush between the bents.
void kerbLights(Tile& out,const Road& road,float a,float b,int detail) {
    if (out.mesh.layout || detail==2) return;
    stations(a,b,20,10,[&](float s) {
        Geo at=Geo{out.mesh}.local(road.at(s)-Up*depth(road,s),heading(road.tangent(s).xy()));
        for (float y:{-5.2f,5.2f}) {
            at.box({0,y,-.05f},{7.4f,.42f,.12f},bearing);
            at.quad({-3.6f,y-.15f,-.115f},{-3.6f,y+.15f,-.115f},{3.6f,y+.15f,-.115f},{3.6f,y-.15f,-.115f},lit(0xe9f1ff,6));
            if (!detail) out.lights.push_back({at.frame.point({0,y,-.2f}),0xe9f1ff,17,7200,{0,0,-1},70,5.6f});
        }
    });
}

// Split legs lean together above traffic, then splay again at the beacon crowns.
float legOffset(float z) {
    return z<=50 ? 16.45f-.145f*z : 9.2f+.055f*(z-50);
}

float legHalfWidth(float z) {
    return lerp(1.94f,.94f,sat(z/90));
}

void towerLeg(Geo tower,float side,float base,int detail) {
    solidBox(tower,{0,side*legOffset(base),base+1.5f},{8,8,4},soffit);
    solidBox(tower,{0,side*legOffset(base),base+3.6f},{8.4f,8.4f,.4f},towerStone);
    if (tower.mesh.layout) {
        // The legs lean inward between the foundation and the deck. Keep each
        // slice at its own offset and stop above vehicle clearance.
        for (float z=base;z<3.65f;z+=1) {
            const float height=std::min(1.f,3.65f-z),mid=z+height*.5f;
            const float width=2*legHalfWidth(mid);
            tower.fixture({width,width},height,{0,side*legOffset(mid),z});
        }
        return;
    }
    auto corner=[&](float z,float x,float y) {
        float thickness=legHalfWidth(z);
        return V3{x*thickness,(legOffset(z)+y*thickness)*side,z};
    };
    auto course=[&](float z0,float z1,Mat stone,Mat trim) {
        auto face=[&](V2 a,V2 b,Mat mat) {
            V3 p=corner(z0,a.x,a.y), q=corner(z0,b.x,b.y);
            V3 r=corner(z1,b.x,b.y), t=corner(z1,a.x,a.y);
            const V2 repeat{len(q-p)/2.4f,(z1-z0)/2.4f};
            if (side>0) tower.quad(p,q,r,t,mat,repeat);
            else tower.quad(q,p,t,r,mat,repeat);
        };
        if (detail==2) {
            face({-1,-1},{1,-1},stone);
            face({1,-1},{1,1},stone);
            face({1,1},{-1,1},stone);
            face({-1,1},{-1,-1},stone);
            return;
        }
        for (float sign:{-1.f,1.f}) {
            face({-.78f*sign,-sign},{.78f*sign,-sign},stone);
            face({.78f*sign,-sign},{sign,-.78f*sign},trim);
            face({sign,-.78f*sign},{sign,-.18f*sign},stone);
            face({sign,-.18f*sign},{sign,.18f*sign},enamel);
            face({sign,.18f*sign},{sign,.78f*sign},stone);
            face({sign,.78f*sign},{.78f*sign,sign},trim);
        }
    };
    course(base,0,towerShadow,lit(channelBlue,1.6f));
    constexpr Mat floodlit{0x8db5c9,.56f,.05f,.46f,Surface::Concrete};
    constexpr Mat reveal{0x5dbfde,.33f,.42f,1.25f,Surface::Metal};
    if (!detail) {
        course(0,3.2f,fascia,bearing);
        course(3.2f,3.65f,bearing,guard);
        course(3.65f,14.6f,floodlit,reveal);
        course(14.6f,15.1f,enamel,guard);
    }
    course(detail ? 0 : 15.1f,50,floodlit,reveal);
    course(50,87,Mat{0x80b9e3,.52f,0,.69f,Surface::Concrete},lit(channelBlue,2.1f));
    course(87,90,lit(0xffdcab,3.4f),guard);
    const float y=side*legOffset(90);
    tower.box({0,y,90.05f},{2.25f,2.25f,.44f},bearing);
    tower.tube({0,y,90.26f},{0,y,90.93f},.36f,lit(0xff3926,9),detail ? 4 : 8);
    if (detail==2) return;
    for (float x:{-1.f,1.f})
        tower.box({x*3.85f,side*legOffset(base),base+4.06f},{.56f,1.08f,.55f},lit(kilnAmber,4));
    if (detail) return;
    for (float sign:{-1.f,1.f}) {
        float across=side*legOffset(3.4f);
        tower.box({sign*2.15f,across,3.4f},{.58f,2.76f,.39f},bearing);
        for (float offset:{-.86f,.86f}) {
            V3 lamp{sign*2.28f,across+offset,3.66f};
            tower.box(lamp,{.3f,.68f,.19f},guard);
            tower.box(lamp+Up*.105f,{.24f,.56f,.035f},lit(0xcceeff,3.2f));
        }
    }
}

// Floods wash one side of the sheathing. Leave the opposite face in shadow
// and let the wet specular highlight move as the driver passes underneath.
void stay(Geo g,V3 start,V3 end,V3 inward,float radius,bool outer,int detail) {
    const auto first=g.mesh.vertices.size();
    g.tube(start,end,radius,cable,detail ? 4 : 6,false);
    const V3 light=unit(inward-Up*.46f);
    for (auto i=first;i<g.mesh.vertices.size();++i) {
        Vertex& v=g.mesh.vertices[i];
        const float wash=sat(dot(v.n,light));
        v.mat.glow=.045f+wash*(outer ? .68f : .4f);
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
            V3 foot=edge+V3{right(unit(road.tangent(station).xy()))*(side*2.08f),detail==2 ? -.12f : .27f};
            if (g.mesh.layout) {
                g.mesh.layout->stays.emplace_back(foot,head);
                continue;
            }
            // Give the outer stay enough coverage to hold the fan silhouette.
            const bool edgeStay=i==12;
            float radius=edgeStay ? .21f : detail==2 ? .18f : .135f;
            V3 axis=unit(head-foot);
            const float socket=detail==2 ? 0 : detail ? 2.6f : 3.12f;
            const float reach=detail ? 0 : (legHalfWidth(z)+.95f)/std::abs(dot(axis,tower.x));
            V3 ferrule=head-axis*reach;
            stay(g,foot+axis*socket,ferrule,-side*tower.y,radius,edgeStay,detail);
            if (detail==2) continue;
            g.box(foot-Up*.085f,{1.75f,.94f,.63f},enamel,heading(road.tangent(station).xy()));
            if (detail) {
                g.cone(foot,foot+axis*socket,.33f,radius,guard,4,false);
                continue;
            }
            // Continuous tapered socket, compression ring, amber return and boot.
            auto sleeve=[&](float a,float b,float r0,float r1,Mat finish) {
                g.cone(foot+axis*a,foot+axis*b,r0,r1,finish,6,false);
            };
            sleeve(0,2.31f,.34f,.255f,guard);
            sleeve(2.31f,2.43f,.255f,.335f,bearing);
            sleeve(2.43f,2.69f,.335f,.335f,steel(0xc2c9c8,.24f));
            sleeve(2.69f,2.79f,.335f,.335f,lit(0xffb854,1.24f));
            sleeve(2.79f,socket,.335f,radius,gasket);
            g.cone(ferrule,head,radius,.39f,bearing,6,false);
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
    solidBox(tower,{0,0,-3.55f},{5.8f,35.5f,3.25f},fascia);
    if (g.mesh.layout) return;
    tower.box({0,0,49.8f},{2.32f,18.7f,2.8f},towerShadow);
    for (float side:{-1.f,1.f}) {
        tower.beam({0,side*11,38},{0,side*3.8f,49},1.9f,1.65f,towerStone);
        // One headlight for each minute between the surge and the last sailing.
        for (int i=-5;i<=5;++i) {
            V3 center{(detail==2 ? 1.17f : 1.24f)*side,1.38f*i,49.8f};
            V3 y{0,.41f*side,0}, z{0,0,.53f};
            tower.quad(center-y-z,center+y-z,center+y+z,center-y+z,lit(stripWhite,5));
        }
        if (detail==2) continue;
        tower.box({0,side*15,-1.3f},{5.8f,4.65f,1.5f},concrete);
        tower.box({1.18f*side,0,49.8f},{.1f,15.8f,1.52f},bearing);
    }
}

// The old railway piles set the rhythm of the three freight trusses.
// Each pair of panels shares one overhead tie, clear of the road lamps.
void freightTruss(Geo g,const Road& r,float start,int span,int detail) {
    constexpr Mat oxide{0xc36138,.54f,.43f,.58f,Surface::Metal};
    constexpr Mat web{0xe6a263,.47f,.39f,.65f,Surface::Metal};
    const float edge=r.halfWidth+1.5f;
    // Sample shared ends from the same station, even when adjacent spans belong to different tiles.
    const auto station=[&](float x) {return start+(64.f*span+x);};
    const auto row=[&](float s) {return pose(r.at(s),heading(r.tangent(s).xy()));};
    const auto height=[](float x) {return 10.8f+.14f*std::min(x,64-x);};
    for (float x:{0.f,16.f,32.f,48.f}) {
        const float s=station(x+8);
        const Frame from=row(station(x)),mid=row(s),to=row(station(x+16));
        for (float side:{-1.f,1.f}) {
            const float y=side*edge;
            const V3 a=from.point({0,y,height(x)}),b=to.point({0,y,height(x+16)});
            // The flange continues horizontally from the rim of the crowned pavement.
            const float rim=r.surface(s,side*r.halfWidth).z-mid.origin.z;
            const V3 bottom=mid.point({0,y,rim+(detail==2 ? -.25f : .1f)});
            if (detail==2) {
                // Keep every web joint on the top chord through bends.
                g.tube(a,b,.47f,oxide,4,false);
                g.tube(a,bottom,.33f,web,4,false);
                g.tube(bottom,b,.33f,web,4,false);
                continue;
            }
            g.beam(a,b,.74f,.79f,oxide);
            g.beam(a,bottom,.48f,.55f,web);
            g.beam(bottom,b,.48f,.55f,web);
            Geo shoe=g.local(mid);
            shoe.box({0,y,rim+.11f},{1.63f,.80f,.94f},bearing);
            if (!detail) {
                g.beam(bottom,(a+b)*.5f,.19f,.25f,oxide);
                shoe.box({0,y,rim+.63f},{.78f,.62f,.12f},lit(kilnAmber,3));
            }
        }
    }
    for (float x:{0.f,32.f,64.f}) {
        if (x==64 && span!=2) continue;
        const float s=station(x),z=height(x);
        const Frame at=row(s);
        Geo tie=g.local(at);
        tie.box({0,0,z},{.63f,2*edge,.74f},oxide);
        for (float side:{-1.f,1.f}) {
            const float rim=r.surface(s,side*r.halfWidth).z-at.origin.z;
            const float base=rim-.31f,top=z+.07f;
            tie.box({0,side*edge,(base+top)*.5f},{.87f,.8f,top-base},web);
            if (detail==2) continue;
            // Seat the brace in the outer girder and lap the foot of the upright.
            tie.beam({0,side*(r.halfWidth-.99f),rim-.84f},{0,side*edge,rim-.48f},1.34f,.84f,oxide);
            tie.beam({0,side*edge,z-2.05f},{0,side*(edge-3.25f),z},.42f,.42f,oxide);
            tie.box({0,side*edge,z},{1.14f,.98f,1.1f},bearing);
            tie.box({0,side*5.6f,z-.44f},{.41f,4.1f,.19f},lit(0xffcd88,3.5f));
        }
    }
}

void supports(Geo g,const City& city,const Road& r,int first,int last,int detail) {
    const float a=r.arc[first], b=r.arc[last];
    if (r.deck==Deck::HighBridge) {
        // Every span has exact vertices at its towers. The Skyport's two start from a pier on the shore.
        for (int i=first;i<last;++i)
            if (std::abs(fromCrest(r.path[i]))==150) pylon(g,r,r.arc[i],detail);
        stations(a,b,40,skyway(r) ? 0 : 20,[&](float s) {
            if (std::abs(fromCrest(r.at(s)))>316) pier(g,city,r,s,detail);
        });
    } else if (r.gallery()) {
        // Straddle Transbay and both North Bank crossings. These are arc
        // distances from the west port, independent of tile boundaries.
        for (float s:{56.f,622.f,1615.f})
            if (s>=a && s<b) framePier(g,city,r,s,s==622 ? 18.f : 20.f,detail);
        if (a<=89 && b>89) pier(g,city,r,89,detail);
        stations(a,b,38,19,[&](float s) {
            if (s==57 || s==95 || s==589 || s==627 || (s>=1577 && s<=1653)) return;
            pier(g,city,r,s,detail);
        });
    } else if (r.name=="Saltglass Way") {
        // The ferries and the airborne couriers use the same channel.
        // Assign the moved shafts to their actual cells, even across a seam.
        for (float s : {1147.f,1215.f})
            if (s>=a && s<b) pier(g,city,r,s,detail);
        stations(a,b,38,19,[&](float s) {
            if (s!=1007 && s!=1159 && s!=1197 && s!=1995 && s!=2185)
                pier(g,city,r,s,detail);
        });
    } else if (r.name=="Departures") {
        stations(a,b,40,0,[&](float s) {kerbBent(g,r,s,detail);});
        if (b==r.length()) kerbBent(g,r,b,detail);
    } else if (r.kind==Street::Ramp) {
        const bool exit=city.mouth(r.a)==0;
        stations(a,b,32,16,[&](float s) {
            if ((exit ? s : r.length()-s)<=88) return;
            pier(g,city,r,s,detail);
            if (skyway(r) && clearance(city,r,r.at(s),true)<2) straddle(g,city,r,s,detail);
        });
    } else {
        float pitch=r.deck==Deck::LowBridge ? 32 : 38;
        stations(a,b,pitch,pitch*.5f,[&](float s) {
            // The summit junction girder supports the last Repeater bay.
            if (r.name=="Repeater Rise" && r.length()-s<9.f) return;
            if (r.sounding()) {
                // Leave the air lanes and the tied arch's navigation span open.
                if (s>Road::archStart && s<Road::archEnd) return;
                if (s==Road::archStart || s==Road::archEnd) return framePier(g,city,r,s,13.5f,detail);
                for (float center:{551.f,779.f,1691.f,1881.f}) {
                    if (s==center) return;
                    if (std::abs(s-center)==38) return framePier(g,city,r,s,0,detail,true);
                }
            }
            pier(g,city,r,s,detail);
        });
        if (r.deck==Deck::LowBridge && !g.mesh.layout) {
            const float start=r.length()*.5f-96;
            for (int i=0;i<3;++i) {
                float s=start+64*i;
                if (s>=a && s<b) freightTruss(g,r,start,i,detail);
            }
        }
    }
    if ((r.deck!=Deck::HighBridge && r.deck!=Deck::LowBridge) || skyway(r)) return;
    auto endShelf=[&](float s) {
        V3 p=r.at(s);
        Geo seat=g.local(p,heading(r.tangent(s).xy()));
        float d=depth(r,s);
        float grade=terrainAt(p.xy())-p.z-.5f;
        solidBox(seat,{0,0,-d-.37f},{2.7f,21.8f,1.02f},fascia);
        for (float side:{-1.f,1.f}) {
            solidBox(seat,{0,side*6.5f,(grade-d)*.5f},{2.3f,2.5f,-d-grade},concrete);
            if (detail==2 || g.mesh.layout) continue;
            seat.box({0,side*6.5f,-d+.03f},{2,2,.85f},bearing);
            seat.beam({0,side*6.5f,-d-3.1f},{0,side*9.9f,-d-.47f},1.85f,1.42f,concrete);
        }
    };
    // The crest is a deck joint, not an abutment in the shipping channel.
    if (first==0 && r.path.front().x!=-750) endShelf(0);
    if (last==int(r.path.size())-1 && r.path.back().x!=-750) endShelf(b);
}

// Retain each ground approach until there is room for a free-standing pier.
// Use the original rows so the end wall stays fixed across detail changes.
void abutment(Geo g,const City& city,const Road& r,int first,int last,bool start) {
    const int node=start ? r.a : r.b;
    const auto& arms=city.nodes[node].roads;
    if (std::none_of(arms.begin(),arms.end(),[&](int id) {return city.roads[id].deck==Deck::Ground;})) return;
    const float inset=junctionSetback(city,r,node);
    const float width=r.halfWidth*.8f;
    const int step=start ? 1 : -1;
    const int endIndex=int(r.arc.size())-1;
    for (int i=start ? 0 : endIndex;i!=(start ? endIndex : 0);i+=step) {
        const float a=start ? std::max(r.arc[i],inset) : std::min(r.arc[i],r.length()-inset);
        const float b=r.arc[i+step];
        if ((b-a)*step<=0) continue;
        const V3 end=r.path[i+step];
        const bool stop=end.z-terrainAt(end.xy())>=depth(r,b)+1.3f || (start ? b : r.length()-b)>=approachLimit;
        const int segment=std::min(i,i+step);
        if (segment>=first && segment<last) {
            for (float side:{-1.f,1.f}) {
                const V3 p=r.surface(a,side*width)-Up*.44f,q=r.surface(b,side*width)-Up*.44f;
                auto toe=[](V3 v) {return V3{v.xy(),std::min(v.z-.2f,terrainAt(v.xy())-1.5f)};};
                if (g.mesh.layout) wallFixture(g,toe(p),toe(q),-side*step*.55f,p.z,q.z);
                else if (side*step>0) g.quad(p,q,toe(q),toe(p),concrete);
                else g.quad(q,p,toe(p),toe(q),concrete);
            }
            if (stop) {
                Geo seat=g.local(end,heading(r.tangent(b).xy()));
                const float base=terrainAt(end.xy())-end.z-1.5f;
                solidBox(seat,{0,0,(base-.6f)*.5f},{1.8f,width*2,-base-.6f},fascia);
            }
        }
        if (stop) break;
    }
}

// Follow the pavement's indexed returns, including the straight back of a T.
// Each curb is stored in the junction cell, even across a tile boundary.
void junctionDeck(Geo g,const City& city,const Cell& cell,int node,int detail) {
    const Junction& j=city.nodes[node];
    if (j.roads.size()<3) return;
    for (int id:j.roads)
        if (city.roads[id].deck!=Deck::Viaduct) return;
    const float mouth=city.mouth(node);
    if (!mouth) return;
    const Road& first=city.roads[j.roads.front()];
    const float s=first.a==node ? 0 : first.length();
    pier(g,city,first,s,detail);
    const float d=depth(first,s);
    const V3 bottom=j.p-Up*d;
    for (int id:j.roads) {
        const Road& arm=city.roads[id];
        const V3 axis{arm.outwardAxis(node),0};
        const V3 cut=j.p+axis*mouth;
        const V3 across{right(axis.xy())*(arm.halfWidth+walkWidth),0};
        solidBox(g.local(j.p,heading(axis.xy())),{mouth*.5f,0,-d-.36f},{mouth,2.6f,1.1f},fascia);
        if (g.mesh.layout) continue;
        g.tri(bottom,cut+across-Up*d,cut-across-Up*d,soffit);
        g.quad(cut-across-Up*d,cut+across-Up*d,cut+across-Up*.05f,cut-across-Up*.05f,fascia);
    }
    for (const Curb& c:cell.curbs) {
        if (len2(c.a-j.p)>4*mouth*mouth || std::abs(c.a.z-j.p.z)>1) continue;
        if (g.mesh.layout) {
            wallFixture(g,c.a,c.b,railWidth,c.a.z+1.2f,c.b.z+1.2f);
            continue;
        }
        auto lower=[&](V3 v) {return V3{v.xy(),bottom.z};};
        g.tri(bottom,lower(c.backA),lower(c.backB),soffit);
        g.quad(c.backA-Up*.35f,c.backB-Up*.35f,lower(c.backB),lower(c.backA),fascia);
        const V3 u=unit(c.backA-c.a),v=unit(c.backB-c.b);
        const V3 p=c.a+u*railWidth,q=c.b+v*railWidth;
        const V3 top=Up*.75f;
        g.quad(c.a,c.b,c.b+top,c.a+top,concrete);
        g.quad(c.a+top,c.b+top,q+top,p+top,concrete);
        g.quad(p+top,q+top,q,p,fascia);
        if (detail==2) continue;
        const V3 a=c.a+u*.28f,b=c.b+v*.28f;
        g.beam(a+Up*1.145f,b+Up*1.145f,.14f,.11f,guard);
        if (!detail) g.box(a+Up*.92f,{.1f,.1f,.34f},bearing);
    }
}

// Two shallow vaults share an overhead spine. Keep the full pavement clear
// below it, since the driveable surface includes the center strip.
auto vault(float width) {
    return std::array<V2,7>{{{width,5.3f},{width*.87f,6.34f},{width*.69f,6.94f},
                              {width*.5f,7.12f},{width*.31f,6.94f},{width*.13f,6.34f},{0,5.3f}}};
}

// A recessed black plenum behind pitched stainless blades. Local +Y goes
// into the wall, so the underside of each blade faces the approaching driver.
void louvres(Geo vent,float width,int rows) {
    const float half=.5f*width;
    constexpr Mat vane{0x93a7ae,.36f,.58f,.22f,Surface::Metal};
    vent.box({0,-.045f,0},{width,.13f,.18f*rows+.14f},gasket);
    for (int row=0;row<rows;++row) {
        float z=.18f*(row-.5f*rows)+.035f;
        vent.quad({-half,-.115f,z},{half,-.115f,z},
                  {half,-.247f,z+.09f},{-half,-.247f,z+.09f},vane,{width,.15f});
    }
    for (float x:{-half,0.f,half})
        vent.quad({x-.046f,-.25f,-.09f*rows},{x+.046f,-.25f,-.09f*rows},
                  {x+.046f,-.25f,.09f*rows},{x-.046f,-.25f,.09f*rows},guard);
}

// Two lifted leaves sit behind the header. Their guide shoes are set into the
// wall, flush with the pilasters of the cutting. A car slides past them in
// both directions: the lining's solid face leads out to the cutting's.
void floodGate(Geo face,float width,float height,float side,int detail) {
    const float track=side*(width-.5f*pilaster);
    if (face.mesh.layout) {
        wallFixture(face,{2,side*width,-.2f},{0,side*(width-pilaster),-.2f},-side*pilaster,4.5f,4.5f);
        return;
    }
    face.box({-1.12f,track,height*.5f},{1.12f,pilaster,height},bearing);
    face.box({-1.7f,track,3.75f},{.12f,.08f,7.5f},guard);
    const float y=side*width*.5f;
    const float bottom=7.4f;
    const float rise=height-bottom-.24f;
    const Mat plate{0x45697c,.5f,.46f,.38f,Surface::Metal};
    face.box({-1.08f,y,bottom+rise*.5f},{.8f,width-.08f,rise},plate);
    face.box({-1.13f,y,bottom-.07f},{.74f,width-.12f,.17f},gasket);
    face.box({-1.51f,y,bottom+.16f},{.17f,width-.06f,.31f},Mat{0xe49635,.43f,.32f,.61f});
    if (detail) return;
    for (int i=-2;i<=2;++i) {
        face.box({-1.55f,y+i*width*.188f,bottom+1.19f},{.21f,.18f,1.81f},guard);
    }
    for (float sign:{-1.f,1.f}) {
        face.beam({-1.57f,y+sign*width*.38f,bottom+.37f},
                  {-1.57f,y,bottom+2.05f},.15f,.18f,bearing);
        face.box({-1.61f,y+sign*width*.38f,bottom+.4f},{.22f,.46f,.46f},plate);
    }
    for (float z:{.67f,3.42f,6.17f}) {
        face.box({-1.74f,track,z},{.35f,.17f,.68f},plate);
        face.box({-1.93f,track,z},{.06f,.1f,.15f},lit(kilnAmber,2.5f));
    }
}

void portal(Tile& out,const Road& r,bool entering,int detail) {
    const float s=entering ? 0 : r.length();
    V3 p=r.at(s);
    Geo face{out.mesh,pose(p,heading(r.tangent(s).xy()*(entering ? 1.f : -1.f)))};
    const bool north=r.kind==Street::Express;
    const float width=r.halfWidth+walkWidth;
    const float height=north ? 8.72f : 6.67f-p.z;
    const auto roof=vault(width);
    for (float side:{-1.f,1.f}) {
        const float foot=north ? -10.6f : -.7f;
        solidBox(face,{-.37f,side*(width+.89f),(height+foot)*.5f},{1.48f,1.8f,height-foot},fascia);
        if (north) {
            V3 a={-1,side*(width+.65f),height-.42f},b={-14,side*(width+5),1};
            V3 c={b.x,b.y,foot},d={a.x,a.y,foot};
            if (face.mesh.layout) {
                wallFixture(face,d,c,-side*.18f,a.z,b.z);
                continue;
            }
            if (side>0) face.quad(a,b,c,d,concrete,{4,5});
            else face.quad(b,a,d,c,concrete,{4,5});
            face.beam(a,b,.8f,.46f,guard);
            face.box({-1.12f,side*(width+.36f),3.48f},{.18f,.42f,6.85f},enamel);
            face.box({-1.22f,side*(width+.36f),3.48f},{.04f,.19f,6.35f},lit(stripWhite,3));
        } else floodGate(face,width,height,side,detail);
        if (face.mesh.layout) continue;
        for (std::size_t i=1;i<roof.size();++i) {
            V2 a=roof[i-1],b=roof[i];
            V3 u{-.72f,side*a.x,a.y}, v{-.72f,side*b.x,b.y};
            if (side<0) std::swap(u,v);
            face.quad(u,v,{v.x,v.y,height},{u.x,u.y,height},concrete,{1,1.2f});
            face.quad(u,u+V3{.72f,0,0},v+V3{.72f,0,0},v,soffit);
            if (detail!=2)
                face.beam(u-V3{.12f,0,0},v-V3{.12f,0,0},.33f,.28f,towerShadow);
        }
        const float y=side*width*.5f;
        face.box({-1.21f,y,7.15f},{1.05f,3.5f,.37f},bearing);
        for (float dy:{-1.05f,0.f,1.05f})
            face.box({-1.63f,y+dy,6.96f},{.33f,.86f,.14f},lit(0xc4ecff,4.3f));
        if (!detail)
            out.lights.push_back({face.frame.point({-1.63f,y,6.84f}),0xc4ecff,17,8500,
                                  face.frame.vector({-.28f,0,-.96f}),58,6.84f});
    }
    if (face.mesh.layout) return;
    const float signZ=height-.81f;
    const float x=north ? -.94f : -1.76f;
    face.box({x+.23f,0,signZ},{.54f,2*width,1.22f},bearing);
    face.box({x-.07f,0,signZ},{.11f,10.4f,1.12f},cobalt);
    if (detail!=2)
        face.text({x-.14f,0,signZ},{0,1,0},Up,r.name,.94f,lit(0xf0f8ff,2.6f));
    if (!detail) {
        for (float side:{-1.f,1.f}) {
            float center=(width+5.2f)*.5f;
            louvres(face.local({x-.04f,side*center,signZ},-.5f*Pi),width-6.2f,5);
            face.box({x-.1f,side*(width-.26f),signZ},{.22f,.23f,.95f},enamel);
            for (float z:{-.26f,.26f})
                face.box({x-.23f,side*(width-.26f),signZ+z},{.05f,.17f,.15f},lit(kilnAmber,2));
        }
    }
    face.box({-.15f,0,height+.09f},{2.5f,2*width+4,.32f},soffit);
    if (north) face.box({.15f,0,-5.18f},{.74f,2*width,10.21f},fascia);
}

void walk(Geo g,const Road& r,float a,float b,float side,int detail) {
    auto band=sweep(g,r,a,b,side,0);
    float w=r.halfWidth;
    band({w,-.36f},{w,.09f},fascia);
    band({w,.09f},{w,walkRise},lit(0xffcc76,1.25f));
    if (!detail) {
        band({w,walkRise},{w+.13f,walkRise},Mat{0xf2b959,.52f,.04f,.43f,Surface::Marking});
        band({w+.13f,walkRise},{w+walkWidth,walkRise},concrete);
    } else band({w,walkRise},{w+walkWidth,walkRise},concrete);
}

void serviceRecess(Geo g,const Road& r,float s,float side,int detail) {
    Geo door=g.local(r.at(s),heading(r.tangent(s).xy())+(side<0 ? Pi : 0));
    float w=r.halfWidth+walkWidth;
    // Matching bay numbers on both walls count from the western portal.
    const int bay=int(s/96)+1;
    const std::string label=(r.kind==Street::Express ? "N" : "B")+std::to_string(bay);
    door.box({0,w-.44f,3.45f},{.19f,.92f,1.07f},cobalt);
    for (float sign:{-1.f,1.f})
        door.text({-.11f*sign,w-.44f,3.45f},{0,sign,0},Up,label,.57f,lit(0xe3f2ff,2.7f),.49f);
    door.box({0,w-.04f,1.35f},{1.55f,.1f,2.53f},gasket);
    door.box({0,w-.105f,1.31f},{1.22f,.048f,2.18f},Mat{0x4e7e92,.46f,.25f,.35f,Surface::Metal});
    door.box({0,w-.106f,2.58f},{1.62f,.29f,.23f},guard);
    door.box({0,w-.264f,2.58f},{1.23f,.056f,.1f},lit(0xb8ffdd,3.5f));
    if (detail) return;
    door.box({0,w-.44f,4.03f},{.36f,.97f,.1f},bearing);
    door.box({0,w-.44f,2.87f},{.25f,.97f,.09f},guard);
    door.box({0,w-.83f,2.87f},{.26f,.16f,.1f},lit(0xb8ffdd,2.15f));
    for (float x:{-.72f,.72f})
        door.box({x,w-.114f,1.31f},{.12f,.16f,2.36f},guard);
    door.box({0,w-.15f,1.25f},{1.02f,.067f,.068f},guard);
    door.box({0,w-.14f,.39f},{1.14f,.036f,.28f},guard);
    door.box({0,w-.145f,1.89f},{.52f,.06f,.65f},gasket);
    door.box({0,w-.18f,1.89f},{.4f,.025f,.53f},lit(0xb4decf,.68f));
    door.box({1.17f,w-.094f,1.27f},{.56f,.21f,.85f},Mat{0xd43629,.35f,.26f,.48f});
    door.text({1.17f,w-.21f,1.4f},{-1,0,0},Up,"SOS",.23f,lit(0xfff0d3,1.7f));
    door.box({1.17f,w-.21f,1.12f},{.27f,.045f,.065f},guard);
}

void wallEquipment(Geo g,const Road& r,float s,float side) {
    if (r.length()-s<5) return;
    const int bay=int(s/16);
    if (bay%6==3) return; // The numbered access doors occupy these bays.
    Geo wall=g.local(r.at(s),heading(r.tangent(s).xy())+(side<0 ? Pi : 0));
    const float w=r.halfWidth+walkWidth;
    if (bay%6==0) {
        // Paired extraction grilles above the service walk.
        for (float x:{-2.19f,2.19f}) louvres(wall.local({x,w,3.81f}),4.06f,8);
    } else if ((bay%2==0)==(side>0)) {
        // Shorter inlets near the mouths give way to larger banks at depth.
        bool deep=std::min(s,r.length()-s)>.28f*r.length();
        louvres(wall.local({0,w,3.64f}),deep ? 6.4f : 4.2f,deep ? 6 : 4);
    } else if (bay%6==2 || bay%6==5) {
        // Feeder cabinet and conduit risers.
        wall.box({0,w-.13f,3.37f},{2.05f,.31f,1.36f},bearing);
        for (float sign:{-1.f,1.f}) {
            wall.box({sign*.49f,w-.3f,3.37f},{.93f,.06f,1.25f},fascia);
            wall.tube({sign*.69f,w-.14f,4.05f},{sign*.69f,w-.14f,5.53f},.075f,guard,5,false);
        }
        wall.box({-.55f,w-.345f,3.69f},{.38f,.035f,.087f},lit(0xffbd68,1.46f));
    }
}

// Place each indicator between the longitudinal strip and the original
// spine clearance. Only the lanes approaching the display see green.
void laneSignal(Geo signal) {
    constexpr Mat green=lit(0x66ffb4,2.55f);
    signal.box({0,0,0},{.29f,1.05f,.78f},gasket);
    signal.quad({-.15f,-.07f,.27f},{-.15f,.07f,.27f},
                {-.15f,.07f,.01f},{-.15f,-.07f,.01f},green);
    signal.tri({-.15f,-.32f,.01f},{-.15f,.32f,.01f},{-.15f,0,-.29f},green);
}

void crossLights(Geo g,const Road& r,float s,float side) {
    if (r.length()-s<6) return;
    Geo bar=g.local(r.at(s),heading(r.tangent(s).xy())+(side<0 ? Pi : 0));
    const float w=r.halfWidth+walkWidth;
    const int section=int(s/32);
    const bool service=section%3==1;
    // A steel channel hangs from the two track housings. The warm outer
    // tube identifies a service recess without changing the light budget.
    bar.box({0,.5f*w,6.055f},{.42f,w*.76f,.23f},bearing);
    const float first=r.laneOffset(0), last=r.laneOffset(r.lanes-1);
    auto tube=[&](float from,float to,bool warm) {
        Mat lamp=warm ? lit(0xffb463,2.55f) : lit(0xc7e6ee,2.25f);
        bar.tube({0,from,5.93f},{0,to,5.93f},.076f,lamp,4);
    };
    if (section%6==0) {
        tube(first+.64f,last-.64f,false);
        for (int lane=0;lane<r.lanes;++lane)
            laneSignal(bar.local({0,r.laneOffset(lane),5.55f}));
    } else {
        const float split=.5f*(first+last);
        tube(w*.13f,split-.14f,false);
        tube(split+.14f,w*.87f,service);
    }
}

constexpr Mat bayStripe{0x1699bd,.42f,.13f,.65f};

void lining(Geo g,const Road& r,float a,float b,float side,int detail) {
    const float w=r.halfWidth+walkWidth;
    auto roof=vault(w);
    if (g.mesh.layout) {
        const V3 p=r.at(a)+transverse(r,a,nullptr)*(side*w);
        const V3 q=r.at(b)+transverse(r,b,nullptr)*(side*w);
        wallFixture(g,p+Up*walkRise,q+Up*walkRise,side*.1f,p.z+roof.front().y,q.z+roof.front().y);
        return;
    }
    auto band=sweep(g,r,a,b,side,0);
    const Mat tile{0xbac5c2,.31f,.07f,.34f,Surface::Concrete};
    const Mat stripe=r.kind==Street::Express ? Mat{0xe4a451,.42f,.13f,.57f} : bayStripe;
    const Mat upper{0x607788,.67f,0,.28f,Surface::Concrete};
    if (detail==2) {
        band({w,-.36f},{w,2.24f},tile);
        band({w,2.24f},roof.front(),upper);
    } else {
        walk(g,r,a,b,side,detail);
        band({w,.42f},{w,1.65f},tile);
        band({w,1.65f},{w,1.87f},stripe);
        band({w,1.87f},{w,2.24f},tile);
        band({w,2.24f},{w,4.78f},upper);
        // The upper return is recessed behind the extractor banks.
        band({w,4.78f},{w+.12f,4.82f},guard);
        band({w+.12f,4.82f},roof.front(),Mat{0x344657,.7f,.07f,.14f,Surface::Concrete});
    }
    const std::size_t step=detail==2 ? 3 : 1;
    for (std::size_t i=step;i<roof.size();i+=step)
        band(roof[i-step],roof[i],i==3 || i==4 ? bearing : Mat{0x495868,.64f,.08f,.22f,Surface::Concrete});
}

void liningTrim(Geo g,const Road& r,float a,float b,float side,int detail) {
    const float w=r.halfWidth+walkWidth;
    auto band=sweep(g,r,a,b,side,0);
    if (detail!=2) band({w,walkRise},{w,.42f},bearing);
    if (!detail) {
        for (float z:{.83f,1.24f,2.24f})
            band({w-.008f,z},{w-.008f,z+.018f},fascia);
        band({w-.045f,2.27f},{w-.045f,2.37f},bearing);
        band({w-.052f,2.37f},{w-.052f,2.407f},guard);
    }
    for (int lane=0;lane<r.lanes;++lane) {
        float y=r.laneOffset(lane);
        if (!detail) {
            band({y+.24f,6.19f},{y-.24f,6.19f},bearing);
            for (float edge:{y+.19f,y-.19f})
                band({edge+.026f,6.12f},{edge-.026f,6.12f},guard);
        }
        band({y+.127f,6.11f},{y-.127f,6.11f},lit(stripWhite,4.2f));
    }
}

void liningEquipment(Geo g,const Road& r,float a,float b,float side,int detail) {
    stations(a,b,96,48,[&](float s) {serviceRecess(g,r,s,side,detail);});
    if (detail) return;
    const float w=r.halfWidth+walkWidth;
    const auto roof=vault(w);
    stations(a,b,16,16,[&](float s) {wallEquipment(g,r,s,side);});
    stations(a,b,32,16,[&](float s) {crossLights(g,r,s,side);});
    stations(a,b,1.5f,.75f,[&](float s) {
        auto joint=sweep(g,r,s-.009f,s+.009f,side,0);
        joint({w-.012f,.42f},{w-.012f,2.24f},fascia);
    });
    stations(a,b,16,8,[&](float s) {
        Geo rib=g.local(r.at(s),heading(r.tangent(s).xy()));
        V3 p{0,side*(w-.05f),2.4f};
        for (V2 v:roof) {
            V3 q{0,side*v.x,v.y-.045f};
            rib.beam(p,q,.19f,.18f,fascia);
            p=q;
        }
    });
    stations(a,b,8,4,[&](float s) {
        Geo hook=g.local(r.at(s),heading(r.tangent(s).xy()));
        for (int lane=0;lane<r.lanes;++lane) {
            const float y=side*r.laneOffset(lane);
            hook.tube({0,y,6.3f},{0,y,7.17f},.064f,bearing,4,false);
            hook.box({0,y,6.22f},{.16f,.5f,.16f},guard);
        }
    });
}

void tunnel(Tile& out,const Road& r,float a,float b,int detail) {
    Geo g{out.mesh};
    if (a==0) portal(out,r,true,detail);
    if (b==r.length()) portal(out,r,false,detail);
    for (float side:{-1.f,1.f}) {
        if (g.mesh.layout || detail==2) lining(g,r,a,b,side,detail);
        if (g.mesh.layout) continue;
        if (detail==2) liningTrim(g,r,a,b,side,detail);
        else liningEquipment(g,r,a,b,side,detail);
    }
    if (g.mesh.layout || detail==2) return;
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
            out.lights.push_back({light,stripWhite,17,12300,aim,65,6.03f});
        }
    });
}

// The cut is cast down from the level quay. Its recessed face leaves room for
// tie heads and rainwater leaders behind the edge of the maintenance walk.
constexpr float cutFace=.24f, cutLip=.036f, cutHead=Shelf-.18f, liftHeight=2.15f;

void retainingBay(Geo wall,float height,int bay,int detail) {
    // Origin on the walk edge at the head of the exposed concrete. +Y is into the wall.
    if (height<.65f) return;
    constexpr Mat joint{0x414f54,.83f,0,0,Surface::Concrete};
    constexpr Mat zinc{0x94a7a8,.41f,.49f,0,Surface::Metal};
    const bool drain=bay%4==1;
    const float foot=-height-.03f;
    auto plate=[&](float x,float y,float z,float width,float rise,Mat mat) {
        wall.quad({x-width*.5f,y,z},{x+width*.5f,y,z},
                  {x+width*.5f,y,z+rise},{x-width*.5f,y,z+rise},mat,{width*.35f,rise*.35f});
    };
    plate(0,cutFace-.014f,foot,.072f,-foot,joint);
    if (drain) {
        wall.tube({0,.143f,foot},{0,.143f,.03f},.084f,zinc,6,false);
        if (detail) return;
        for (float z=-.24f;z>foot+.15f;z-=liftHeight)
            wall.box({0,.15f,z},{.235f,.21f,.067f},bearing);
        wall.box({0,.15f,foot+.15f},{.38f,.22f,.35f},enamel);
        for (float z:{.09f,.17f,.25f}) plate(0,.028f,foot+z,.29f,.043f,gasket);
        return;
    }
    // The tie rods follow the lifts of the pour, independent of road grade.
    for (float z=-.95f;z>foot+.38f;z-=liftHeight) {
        plate(0,.21f,z-.245f,.52f,.49f,bearing);
        if (detail) continue;
        wall.box({0,.184f,z},{.4f,.122f,.37f},zinc);
        wall.tube({0,.126f,z},{0,.05f,z},.114f,bearing,6);
    }
    if (detail || height<1.8f) return;
    Rng rng{mixBits(static_cast<unsigned>(bay))};
    if (bay%8==3) {
        // Inspection cover for the collector behind the wall.
        const float z=foot+.77f;
        wall.box({1.43f,.18f,z},{1.29f,.14f,1.18f},gasket);
        plate(1.43f,.098f,z-.525f,1.16f,1.05f,enamel);
        for (float dz:{-.37f,.37f}) wall.box({.86f,.088f,z+dz},{.14f,.093f,.16f},zinc);
        wall.box({1.86f,.078f,z},{.075f,.065f,.31f},guard);
        for (int i=0;i<4;++i) plate(1.34f,.079f,z+.15f+.066f*i,.56f,.039f,gasket);
    } else if (rng.value()<.65f) {
        // Salt and runoff collect along one shoulder of a leaking construction joint.
        const float x=rng.value()<.5f ? -.31f : .31f;
        for (int i=0;i<3;++i) {
            const float edge=x+(i-1)*.13f, drop=rng.range(.16f,.91f)*height;
            const float half=rng.range(.035f,.064f),y=cutFace-.009f;
            wall.quad({edge-half*.3f,y,-drop},{edge+half*.3f,y,-drop*.83f},
                      {edge+half,y,0},{edge-half,y,0},
                      Mat{i==1 ? 0x616d6bU : 0x747e7aU,.53f,0,0,Surface::Concrete},{.08f,drop*.42f});
        }
    }
}

void retainingWall(Geo g,const Road& r,float a,float b,float side,V3 p,V3 q,V3 rim,int detail) {
    // Fold the tunnel's tiled splash wall into the coping at the shallow end.
    // Keep the coping in front of the shelf, which stops 1 m outside the road.
    const V3 out=unit(rim);
    const V2 u=side>0 ? V2{a,b} : V2{-b,-a};
    const V2 base{p.z-walkRise,q.z-walkRise};
    const V2 toe=base+V2{.62f,.62f};
    const V2 sill{std::min(6.71f,base.x+2.24f),std::min(6.71f,base.y+2.24f)};
    const V2 head{std::max(cutHead,sill.x),std::max(cutHead,sill.y)};
    const V2 face{std::min(cutFace,cutLip+.5f*(head.x-sill.x)),
                  std::min(cutFace,cutLip+.5f*(head.y-sill.y))};
    const V2 lip{cutLip,cutLip};
    V3 left=V3{p.xy(),toe.x}+out*cutLip,rightEdge=V3{q.xy(),toe.y}+out*cutLip;
    auto course=[&](V2 depth,V2 z,Mat mat) {
        V3 l=V3{p.xy(),z.x}+out*depth.x,h=V3{q.xy(),z.y}+out*depth.y;
        if (len2(l-left)>0 || len2(h-rightEdge)>0)
            g.panel(left,rightEdge,h,l,mat,{u.x*.32f,left.z*.32f},{u.y*.32f,rightEdge.z*.32f},
                    {u.y*.32f,z.y*.32f},{u.x*.32f,z.x*.32f});
        left=l;
        rightEdge=h;
    };
    constexpr Mat ceramic{0xb2bfba,.41f,.04f,.12f,Surface::Concrete};
    course(lip,lerp(toe,sill,(1.65f-.62f)/(2.24f-.62f)),ceramic);
    course(lip,lerp(toe,sill,(1.87f-.62f)/(2.24f-.62f)),bayStripe);
    course(lip,sill,ceramic);
    course(face,sill,guard);
    // Each lift is level, so a seam dies into the sloping sill on the uphill end.
    const int lifts=int((cutHead+.057f-std::min(sill.x,sill.y))/liftHeight);
    for (int i=lifts;i>0;--i) {
        const float z=cutHead-i*liftHeight;
        const Mat pour=i%2 ? laid(Cover::Cast,0x9a9488,.78f) : concrete;
        course(face,{std::max(sill.x,z),std::max(sill.y,z)},pour);
        course(face,{std::max(sill.x,z+.057f),std::max(sill.y,z+.057f)},soffit);
    }
    course(face,head,concrete);
    course(lip,head,soffit);
    course(lip,{std::max(head.x,5.78f),std::max(head.y,5.78f)},bearing);
    course(lip,{6.71f,6.71f},fascia);
    course({},{6.83f,6.83f},guard);
    if (std::min(sill.x,sill.y)>=cutHead) return;
    stations(a,b,8,8,[&](float s) {
        if (r.length()-s<2) return;
        const V3 foot=r.at(s);
        const V3 at=V3{foot.xy(),cutHead}+out*(r.halfWidth+walkWidth);
        retainingBay(g.local(at,heading(r.tangent(s).xy())+(side<0 ? Pi : 0)),
                     cutHead-foot.z-2.24f,int(s/8)+(side<0 ? 2 : 0),detail);
    });
}

void cutting(Geo g,const Road& r,float a,float b,int detail) {
    // The shelf remains level while the road descends. The open end is an
    // ordinary intersection, so terminate the wall behind its corner returns.
    bool start=r.path.front().z>r.path.back().z;
    const float setback=r.cutSetback();
    if (start) a=std::max(a,setback);
    else b=std::min(b,r.length()-setback);
    if (b-a<.01f) return;
    for (float side:{-1.f,1.f}) {
        const float w=r.halfWidth+walkWidth;
        auto toe=[&](float s) {
            return r.at(s)+V3{right(unit(r.tangent(s).xy()))*(side*w),walkRise};
        };
        V3 p=toe(a),q=toe(b);
        V3 highP{p.xy(),6.83f}, highQ{q.xy(),6.83f};
        V3 rim{right(unit(r.tangent(a).xy()))*(side*.48f),0};
        if (!detail && !g.mesh.layout) {
            stations(a,b,8,4,[&](float s) {
                V3 foot=toe(s);
                float height=highP.z-foot.z;
                Geo pier=g.local(foot,heading(r.tangent(s).xy()));
                pier.box({0,-side*.04f,height*.5f},{.26f,.18f,height},fascia);
                if (height>1.4f)
                    pier.box({0,-side*.146f,.93f},{.15f,.06f,.19f},lit(0xffbc59,1.3f));
                // Return the existing pilaster to the recessed face between the two ledges.
                const float bottom=2.24f-walkRise-.02f,top=cutHead-foot.z;
                if (top<=bottom) return;
                for (float sign:{-1.f,1.f}) {
                    const float x=sign*.112f;
                    V3 front{x,side*.045f,bottom},back{x,side*cutFace,bottom};
                    if (sign!=side) std::swap(front,back);
                    pier.quad(front,back,back+Up*(top-bottom),front+Up*(top-bottom),soffit);
                }
            });
        }
        if (g.mesh.layout) {
            // The back of the rim reaches the land even at the shallow end.
            p.z=std::min(p.z,highP.z-1.15f);
            q.z=std::min(q.z,highQ.z-1.15f);
            // Its face lies flush with the front of the pilasters, so that a car slides past them.
            const V3 front=rim*(-pilaster/len(rim));
            wallFixture(g,p+front,q+front,side*(len(rim)+pilaster),highP.z,highQ.z);
            continue;
        }
        walk(g,r,a,b,side,detail);
        if (side<0) {
            std::swap(p,q);
            std::swap(highP,highQ);
        }
        if (detail==2) g.quad(p,q,highQ,highP,concrete,{(b-a)*.25f,(6.83f-p.z)*.25f});
        else retainingWall(g,r,a,b,side,p,q,rim,detail);
        g.quad(highP,highQ,highQ+rim,highP+rim,guard);
        g.quad(highP+rim,highQ+rim,highQ+rim-Up*1.15f,highP+rim-Up*1.15f,fascia);
        if (detail==2) continue;
        auto band=sweep(g,r,a,b,side,0);
        band({w-.025f,walkRise},{w-.025f,.55f},soffit);
        band({w-.025f,.55f},{w+cutLip,.62f},guard);
    }
}

void lookoutDeck(Geo g,const Road& r,float a,float b,int detail) {
    auto ledge=sweep(g,r,a,b,1,r.halfWidth);
    constexpr float top=Road::lookoutRise;
    ledge({0,-.22f},{0,top},fascia);
    ledge({0,top},{2.63f,top},concrete);
    ledge({2.63f,top},{2.63f,-2.2f},soffit);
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

// Beyond the approaches, extend a straight chord through successive
// rows only while both deck edges and the soffit stay within millimetres.
int straightRun(const City& city,const Road& r,int first,int next,int last) {
    const float a=r.arc[first],b=r.arc[next],w=r.halfWidth;
    if (a<=Road::forkReach || next==last || b<=a) return next;
    const V3 left=r.surface(a,-w),rightEdge=r.surface(a,w);
    const V3 l=r.surface(b,-w),h=r.surface(b,w);
    const float d=depth(r,a),drop=depth(r,b);
    // A ramp's varying depth changes the fascia slope and texture scale.
    const bool express=r.kind==Street::Express;
    if (!express && d!=drop) return next;
    // A straight viaduct can still pass through a rail opening. Preserve
    // every original trim interval, including the first one in the run.
    auto uncut=[&](float from,float to) {
        for (float side:{-1.f,1.f}) {
            float begin=from,finish=to;
            if (!trimRail(city,r,side,begin,finish) || begin!=from || finish!=to) return false;
        }
        return true;
    };
    const int firstEnd=next;
    const float tolerance=express ? .003f : .001f;
    while (next<last) {
        const int end=nextRow(r,next,last,2);
        const float s=r.arc[end],t=(s-a)/(b-a);
        if (r.length()-s<=Road::forkReach) break;
        const V3 u=r.surface(s,-w),v=r.surface(s,w);
        const float endDepth=depth(r,s);
        if (len2(u-lerp(left,l,t))>tolerance*tolerance ||
            len2(v-lerp(rightEdge,h,t))>tolerance*tolerance ||
            std::abs((v.z-u.z)-(rightEdge.z-left.z))>tolerance ||
            std::abs(endDepth-lerp(d,drop,t))>tolerance) break;
        if (!express) {
            if (endDepth!=d) break;
            if (next==firstEnd && !uncut(a,b)) break;
            if (!uncut(r.arc[next],s)) break;
        }
        next=end;
    }
    return next;
}

// One two-way amber reflector on the crown between the yellow lines.
// The white lane-divider studs belong to the pavement builder.
void medianReflector(Geo g,const Road& r,float s) {
    if (r.length()-s<1) return;
    V3 tangent=r.tangent(s);
    Geo marker=g.local(r.at(s),heading(tangent.xy()),std::asin(clamp(tangent.z,-1,1)));
    for (float sign:{-1.f,1.f}) {
        const float x=sign*.071f,y=sign*.094f;
        marker.quad({x,-y,0},{x,y,0},{0,y*.8f,.032f},{0,-y*.8f,.032f},lit(0xffb13d,1.1f));
    }
}

// Adjacent sweep panels share a row. Weld just that seam, keeping the
// original triangles, texture phase and hard edges of each rail and girder.
void joinRows(Mesh& mesh,std::size_t previous,std::size_t first,std::size_t index) {
    auto& vertices=mesh.vertices;
    // At most three deck bands and three rail bands per side, plus end caps.
    std::array<std::uint32_t,64> links;
    if (first==previous || vertices.size()-first>links.size()) return;
    auto next=first;
    for (auto i=first;i<vertices.size();++i) {
        const Vertex& v=vertices[i];
        auto j=previous;
        for (;j<first;++j) {
            Vertex& u=vertices[j];
            if (len2(u.p-v.p)>1e-12f || len2(u.uv-v.uv)>1e-7f || dot(u.n,v.n)<.995f) continue;
            if (u.mat.color!=v.mat.color || u.mat.surface!=v.mat.surface || u.mat.glow!=v.mat.glow ||
                u.mat.rough!=v.mat.rough || u.mat.metal!=v.mat.metal || u.mat.shelter!=v.mat.shelter) continue;
            if (u.mat.glow>0) {
                if (len2(u.n-v.n)>0) continue;
            } else u.n=unit(u.n+v.n);
            break;
        }
        if (j==first) {
            j=next++;
            vertices[j]=v;
        }
        links[i-first]=static_cast<std::uint32_t>(j);
    }
    vertices.resize(next);
    for (auto i=index;i<mesh.indices.size();++i)
        mesh.indices[i]=links[mesh.indices[i]-first];
}

void buildRun(Tile& out,const City& city,const Road& r,int first,int last,int detail) {
    Geo g{out.mesh};
    const bool ridge=r.kind==Street::Ridge;
    const bool lookout=r.lookout();
    if (r.kind==Street::Track) return;
    if (r.deck==Deck::Ground && !ridge && !lookout) return;
    if (ridge && detail==2) return;
    const bool cut=ridge || r.deck==Deck::Viaduct;
    const float start=cut ? junctionSetback(city,r,r.a) : 0;
    const float end=r.length()-(cut ? junctionSetback(city,r,r.b) : 0);
    if (r.deck==Deck::Viaduct) {
        if (r.arc[first]<approachLimit) abutment(g,city,r,first,last,true);
        if (r.length()-r.arc[last]<approachLimit) abutment(g,city,r,first,last,false);
    }
    const bool elevated=r.deck==Deck::HighBridge || r.deck==Deck::LowBridge || r.deck==Deck::Viaduct;
    if (elevated) supports(g,city,r,first,last,detail);
    if (r.deck==Deck::Viaduct && !g.mesh.layout) shelteredGround(g,city,r,r.arc[first],r.arc[last],detail);
    if (r.name=="Departures") kerbLights(out,r,r.arc[first],r.arc[last],detail);
    if (!g.mesh.layout && !detail && (r.deck==Deck::HighBridge || r.deck==Deck::LowBridge || r.deck==Deck::Tunnel))
        stations(r.arc[first],r.arc[last],12,6,[&](float s) {medianReflector(g,r,s);});
    // Keep adjacent lining rows together so they can share the seam vertices.
    // The portals, ribs and equipment still use their original station spacing.
    if (r.deck==Deck::Tunnel && !g.mesh.layout && detail!=2) {
        for (float side:{-1.f,1.f}) for (auto strip:{lining,liningTrim}) {
            auto previous=g.mesh.vertices.size();
            for (int i=first;i<last;) {
                const int next=nextRow(r,i,last,detail);
                const auto row=g.mesh.vertices.size(),index=g.mesh.indices.size();
                strip(g,r,r.arc[i],r.arc[next],side,detail);
                joinRows(g.mesh,previous,row,index);
                previous=row;
                i=next;
            }
        }
    }
    const bool join=detail==2 && !g.mesh.layout && elevated;
    auto previous=g.mesh.vertices.size();
    for (int i=first;i<last;) {
        int next=nextRow(r,i,last,detail);
        if (join && r.deck==Deck::Viaduct) next=straightRun(city,r,i,next,last);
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
        const auto row=g.mesh.vertices.size(),index=g.mesh.indices.size();
        if (!g.mesh.layout) {
            if (lookout) lookoutDeck(g,r,a,b,detail);
            if (r.deck!=Deck::Ground) deck(g,city,r,a,b,detail);
        }
        for (float side:{-1.f,1.f}) rail(g,city,r,a,b,side,detail);
        if (join) {
            joinRows(g.mesh,previous,row,index);
            previous=row;
        }
    }
}
} // namespace

void structureGeometry(Tile& out,const City& city,const Cell& cell,int detail) {
    for (int node:cell.junctions) junctionDeck(Geo{out.mesh},city,cell,node,detail);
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
