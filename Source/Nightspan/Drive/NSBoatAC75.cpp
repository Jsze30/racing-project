#include "NSBoatyard.h"

namespace night {
namespace {
using namespace yard;

// The class rule gives her size: 20.6 m of hull and 5 m of beam under a mast of 26.5 m, a main of two skins, and a foil
// on an arm at either side of which only the leeward one is down.
constexpr Mat Skin{0x24282d,.34f,.25f}, Cloth{0x2b3036,.55f,.12f}, Film{0x3c434a,.50f,.12f}, Pale{0xe8eae8,.40f}, Grip{0x2c3034,.92f}, Pit{0x0c0e10,.9f};
constexpr float Stern=-9.1f, Tip=10.2f, Step=1.6f, Floor=.29f;
constexpr float Pits[]{-5.65f,-4.25f,-2.85f,-1.45f};
constexpr float Lane=1.50f, Half=.33f, Long=.56f; // Where the crew sits: the middle of the trench and half the size of one hole.
constexpr float Crank=.38f, Axle=.83f, Throw=.17f; // From the pit centre and floor.

float along(float u) {return 1-std::pow(1-u,1.35f);}
float beam(float x) {return section(x,{{Stern,2.02f},{-6,2.38f},{-1.5f,2.50f},{2.5f,2.22f},{5.5f,1.55f},{8,.78f},{9.6f,.24f},{Tip,.05f}});}
float sheer(float x) {return section(x,{{Stern,1.24f},{-3,1.30f},{4,1.38f},{Tip,1.46f}});}
float belly(float x) {return section(x,{{Stern,.40f},{-6,.18f},{-1,.06f},{3.5f,.08f},{6.5f,.26f},{9,.58f},{Tip,.86f}});}
float bustle(float x) {return section(x,{{Stern,.06f},{-6.5f,.34f},{0,.46f},{4,.40f},{7.5f,.16f},{Tip,.02f}});}
// Flat bottom with a slim keel body on the middle line, a hard turn and upright sides.
V3 shell(float u,float v) {
    const float x=lerp(Stern,lerp(9.75f,Tip,v),along(u)),b=beam(x),z=belly(x),s=sheer(x),k=z-bustle(x);
    const std::array<V3,7> cut{V3{0,0,k},{0,.10f*b,k+.02f},{0,.17f*b,k+.62f*(z-k)},{0,.30f*b,z},{0,.74f*b,z+.05f},{0,.975f*b,lerp(z,s,.34f)},{0,b,s}};
    const V3 p=curve(cut,v);
    return {x,p.y,p.z};
}
float deck(float x,float y) {const float w=y/beam(x); return sheer(x)+.05f*(1-w*w);}
V3 on(float x,float y,float up=.012f) {return {x,y,deck(x,y)+up};}

void hullShell(Geo g,Mat paint,int detail) {
    const int n=steps(detail,44);
    const auto part=[&](Mat m,int across,float a,float b,V3 out) {plate(g,m,n,across,[&](float u,float v) {return shell(u,lerp(a,b,v));},out);};
    constexpr float line=.80f;
    part(Skin,steps(detail,14,3),0,.66f,{0,.2f,-1});
    part(Skin,steps(detail,5),.66f,line,{0,1,-.3f});
    if (detail<2) part(Pale,1,line,line+.014f,{0,1,0});
    part(paint,steps(detail,3),detail<2 ? line+.014f : line,1,{0,1,0});
    for (float u:{0.f,1.f}) {
        const auto end=[&](Mat m,int across,float a,float b) {plate(g,m,1,across,[&](float s,float v) {const V3 p=shell(u,lerp(a,b,v)); return V3{p.x,p.y*s,p.z};},{u>0 ? 1.f : -1.f,0,0});};
        end(Skin,steps(detail,16,4),0,line);
        end(paint,1,line,1);
    }
}

void decks(Geo g,Mat paint,int detail) {
    const float from=Pits[0]-.85f,to=Pits[3]+.85f;
    const auto lay=[&](Mat m,float a,float b,float y0,float y1,int nu,int nv,float up=0) { // Y0 in metres, and to the edge if Y1 is below zero.
        plate(g,m,nu,nv,[&](float u,float v) {const float x=lerp(a,b,u),y=lerp(std::min(y0,beam(x)),y1<0 ? beam(x) : std::min(y1,beam(x)),v); return V3{x,y,deck(x,y)+up};},Up);
    };
    const int across=steps(detail,4);
    lay(paint,Stern,from,0,-1,steps(detail,5),across);
    lay(paint,to,Tip,0,-1,steps(detail,22,5),across);
    const float in=Lane-Half,outer=Lane+Half;
    lay(paint,from,to,0,in,steps(detail,8,2),across);
    lay(paint,from,to,outer,-1,steps(detail,12,2),1);
    // Between the holes of the crew, and what one sees inside.
    float last=from;
    for (float x:Pits) {
        lay(Skin,last,x-Long,in,outer,1,1);
        last=x+Long;
    }
    lay(Skin,last,to,in,outer,1,1);
    g.quad({from,in,Floor},{to,in,Floor},{to,outer,Floor},{from,outer,Floor},Pit);
    for (float y:{in,outer}) plate(g,Pit,detail ? 1 : 6,1,[&](float u,float v) {const float x=lerp(from,to,u); return V3{x,y,lerp(Floor,deck(x,y),v)};},{0,y>Lane ? -1.f : 1.f,0});
    // Rough patches where one walks.
    const float up=detail==0 ? .010f : detail==1 ? .025f : .045f;
    lay(Grip,-8.7f,-6.75f,.30f,1.65f,steps(detail,3),1,up);
    lay(Grip,-6.2f,-.9f,.22f,.98f,steps(detail,5),1,up);
    lay(Grip,2.7f,6.6f,.18f,.78f,steps(detail,5),1,up);
    if (detail>1) return;
    // A cowl ahead of each hole throws the wind over the heads, and a soft rim runs around it.
    for (float x:Pits) {
        const V3 p=on(x+Long,Lane,-.02f);
        sweep(g,{{p+V3{-.02f,0,.05f},Half+.05f,.17f},{p+V3{.12f,0,.05f},Half+.03f,.15f},{p+V3{.34f,0,.03f},.24f,.08f},{p+V3{.52f,0,-.01f},.10f,.02f}},Skin,detail ? 8 : 16,detail ? 1 : 3,.25f);
        const float a=x-Long,b=x+Long;
        pipe(g,{on(b,in-.02f),on(a+.1f,in-.02f),on(a,in+.08f),on(a,outer-.08f),on(a+.1f,outer+.02f),on(b,outer+.02f)},.032f,Skin,detail ? 4 : 7,detail ? 1 : 3);
        if (detail || x==Pits[0]) continue;
        // A low saddle beside the hydraulic grinder. Both are bolted to the trench floor.
        const V3 seat{x-.18f,Lane,Floor},base{x+Crank,Lane,Floor};
        g.tube(seat,seat+Up*.36f,.040f,Skin,8);
        cushion(g,seat+Up*.36f,{.29f,.31f,.09f},.035f,Grip,1);
        g.cone(base,base+Up*Axle,.10f,.055f,Skin,8);
        for (float s:{-1.f,1.f}) {
            const V3 end=base+V3{0,s*.13f,Axle},pin=end+Up*(s*Throw);
            g.tube(base+Up*Axle,end,.020f,Brushed,8);
            g.beam(end,pin,.03f,.018f,Brushed);
            g.tube(pin,pin+V3{0,s*.12f,0},.017f,Black,8);
        }
    }
    // Tracks for the sails, hatches.
    bar(g,[](float t) {const float y=1.70f*t; return on(-8.62f+.10f*t*t,y,.045f);},steps(detail,8),.030f,.030f,Brushed,detail ? 3 : 6);
    bar(g,[](float t) {const float y=1.25f*t; return on(2.45f-.16f*t*t,y,.045f);},steps(detail,8),.026f,.026f,Brushed,detail ? 3 : 6);
    if (detail) return;
    for (float x:{-7.6f,3.2f,5.2f,7.2f}) cushion(g,on(x,beam(x)-.14f,.02f),{.16f,.05f,.04f},.015f,Brushed,1);
    plate(g,Black,1,1,[](float u,float v) {return on(lerp(7.3f,8.0f,u),lerp(0.f,.30f,v),.016f);},Up);
    // Ropes led aft under the deck come out beside the mast.
    constexpr RGB lines[]{0xd8322a,0xe6e6dc,0x2f7fd0};
    for (int i=0;i<3;++i) {
        const float y=.34f+.10f*float(i);
        pipe(g,{on(1.35f,y,.03f),on(.55f,y+.04f,.03f),on(-.35f,y+.10f,.03f),on(-.75f,y+.10f,-.03f)},.012f,Mat{lines[i],.85f},5,3);
        cushion(g,on(1.35f,y,.03f),{.10f,.05f,.05f},.015f,Black,1);
    }
}

// An arm on its hinge. It is drawn hanging straight down and leans out by its cant.
void foil(Watercraft& out,float side,float cant,Mat paint,int detail) {
    Mesh arm;
    Geo g=Geo{arm}.local({},0,0,-cant);
    g.tube({-.42f,0,0},{.42f,0,0},.27f,Skin,steps(detail,20,4));
    blade(g,{{{.36f,0,-.10f},.74f,.17f,{0,1,0}},{{.34f,.06f,-1.4f},.70f,.15f,{0,1,0}},{{.30f,.08f,-2.9f},.62f,.12f,{0,1,0}},{{.26f,0,-4.20f},.56f,.10f,{0,1,0}}},Skin,detail,3);
    // A bulb where the wing meets it. Tips bend down, the flap runs along the tail.
    const int s=detail ? 7 : 14;
    if (detail<2) sweep(g,{{{.98f,0,-4.22f},.01f,.01f},{{.78f,0,-4.22f},.09f,.08f},{{.30f,0,-4.22f},.15f,.13f},{{-.35f,0,-4.22f},.11f,.09f},{{-.95f,0,-4.22f},.01f,.01f}},paint,s,detail ? 1 : 4);
    blade(g,{{{-.16f,-1.70f,-4.44f},.20f,.022f,{0,0,1}},{{.10f,-.95f,-4.31f},.40f,.05f,{0,0,1}},{{.22f,0,-4.24f},.52f,.07f,{0,0,1}},{{.10f,.95f,-4.31f},.40f,.05f,{0,0,1}},{{-.16f,1.70f,-4.44f},.20f,.022f,{0,0,1}}},Brushed,detail,3);
    if (detail==0) bar(g,[](float t) {const float a=2*t-1; return V3{lerp(-.18f,-.30f,std::abs(a)),1.6f*a,lerp(-4.235f,-4.425f,a*a)};},16,.007f,.007f,Black,4);
    if (side<0) {
        for (auto& v:arm.vertices) v.p.y=-v.p.y,v.n.y=-v.n.y;
        for (std::size_t i=0;i<arm.indices.size();i+=3) std::swap(arm.indices[i+1],arm.indices[i+2]);
    }
    out.parts.push_back({Watercraft::Moves::Foil,{.85f,side*2.36f,.62f},std::move(arm),side});
}

// The main in the frame of the mast: S from the mast to the leech, T from the foot to the head. This is its starboard skin.
constexpr float Head=25.6f, Rake=.45f; // Above the deck at the mast.
float chord(float t) {return section(t,{{0,7.9f},{.3f,7.0f},{.6f,5.7f},{.85f,4.1f},{1,2.7f}});}
float low(float s) {return .16f+.72f*smooth(0,.34f,s);}
V3 mainSail(float s,float t) {
    const float thick=lerp(.165f,.075f,t);
    return {-.08f-Rake*t-chord(t)*s,thick*(std::pow(1-s,1.25f)*(1+2.6f*s))+.006f,lerp(low(s),Head-.55f*s*s,t)};
}
void rig(Watercraft& out,Geo hullSide,Mat paint,int detail) {
    Mesh right,all;
    Geo g{right};
    const int nu=steps(detail,14,3),tall=steps(detail,34,6);
    // The colours climb towards the leech, with a white line on top.
    const auto field=[](float s) {return .235f+.17f*s;};
    const auto panel=[&](Mat m,int rows,const auto& a,const auto& b) {plate(g,m,nu,rows,[&](float u,float v) {return mainSail(u,lerp(a(u),b(u),v));},{0,1,0});};
    const auto at=[](float t) {return [t](float) {return t;};};
    panel(paint,steps(detail,10,2),at(0),field);
    panel(Pale,1,field,[&](float s) {return field(s)+.012f+.010f*s;});
    panel(Cloth,steps(detail,18,3),[&](float s) {return field(s)+.012f+.010f*s;},at(.84f));
    panel(paint,steps(detail,6),at(.84f),at(1));
    // Head and foot close the two skins, and so does the leech.
    for (float t:{0.f,1.f}) plate(g,Film,nu,1,[&](float u,float v) {const V3 p=mainSail(u,t); return V3{p.x,p.y*v,p.z};},{0,0,2*t-1});
    plate(g,Film,tall,1,[](float u,float v) {const V3 p=mainSail(1,u); return V3{p.x,p.y*v,p.z};},{-1,0,0});
    if (detail<2) {
        const float lift=detail ? .030f : .011f;
        for (float t:{.26f,.39f,.52f,.65f,.78f,.95f}) {
            if (detail && t>.2f && t<.3f) continue;
            plate(g,t<.2f || t>.84f ? Pale : Film,nu,1,[&](float u,float v) {return mainSail(lerp(.01f,.995f,u),t+.012f*u+(detail ? .0045f : .0026f)*(v-.5f))+V3{0,lift,0};},{0,1,0});
        }
    }
    if (!detail) {
        // Seams of the cloth fan out from the clew.
        for (float a:{.25f,.5f,.75f}) plate(g,Film,2,18,[&](float u,float v) {return mainSail(a+.0016f*(u-.5f),lerp(.44f,.83f,v))+V3{0,.008f,0};},{0,1,0});
        // Port Sable's ship on the numbers row.
        const auto write=[&](std::string_view line,float x,float z,float size,Mat m) {
            for (float side:{1.f,-1.f}) lettering(Geo{all},line,x,size,m,side,[&](float a,float b) {
                const float t=(z+b-.6f)/(Head-.6f),s=sat((-.08f-Rake*t-a)/chord(t));
                return V3{a,mainSail(s,t).y,z+b};
            },.014f);
        };
        write("SABLE",-3.75f,3.6f,2.0f,Pale);
        write("RACING",-3.70f,1.85f,.95f,Pale);
        write("TRP 54",-3.1f,14.9f,1.25f,Pale);
        write("+",-2.35f,23.1f,1.7f,Pale);
    }
    Geo mast{all};
    mirrorBody(mast,right);
    // A rotating spar of carbon, its spreaders swept back, wind vanes and a light at the head.
    blade(mast,{{{.30f,0,-.02f},.62f,.36f,{0,1,0}},{{.30f-.5f*Rake,0,.5f*Head},.58f,.30f,{0,1,0}},{{.24f-Rake,0,Head+.25f},.42f,.17f,{0,1,0}}},Skin,detail,5);
    if (detail<2) {
        for (float s:{-1.f,1.f}) for (float t:{.36f,.66f}) blade(mast,{{{.20f-Rake*t,s*.10f,t*Head},.22f,.045f,{0,0,1}},{{-.02f-Rake*t,s*(1.45f-.7f*t),t*Head+.04f},.13f,.025f,{0,0,1}}},Skin,std::max(1,detail));
        mast.tube({-.10f-Rake,0,Head+.2f},{.35f-Rake,0,Head+1.0f},.012f,Skin,4);
        mast.beam({.15f-Rake,0,Head+1.0f},{.55f-Rake,0,Head+1.0f},.02f,.02f,Black);
    }
    out.parts.push_back({Watercraft::Moves::Boom,{Step,0,deck(Step,0)},std::move(all)});

    // Jib on the forestay. It fills to starboard and stays put, as its luff cannot leave the stay.
    Geo g0=hullSide;
    const V3 tack{9.62f,0,sheer(9.6f)+.20f},top{2.02f,0,21.4f};
    const auto jib=[&](float s,float t) {
        const V3 l=lerp(tack,top,t);
        const float c=lerp(6.75f,.30f,t)+.55f*t*(1-t);
        return V3{l.x-c*s,.085f*c*4*s*(1-s)*(1-.35f*s),l.z+.30f*s*(1-t)};
    };
    const auto cut=[](float s) {return .20f+.17f*s;};
    const auto cloths=[&](Mat m,int rows,const auto& a,const auto& b) {cloth(g0,m,steps(detail,12,3),rows,[&](float u,float v) {return jib(u,lerp(a(u),b(u),v));},{0,1,0},detail>1 ? .03f : .008f);};
    cloths(paint,steps(detail,6),at(0),cut);
    cloths(Pale,1,cut,[&](float s) {return cut(s)+.014f;});
    cloths(Cloth,steps(detail,16,3),[&](float s) {return cut(s)+.014f;},at(1));
    if (detail<2) {
        for (float t:{.3f,.5f,.7f}) cloth(g0,Film,steps(detail,8),1,[&](float u,float v) {return jib(lerp(.03f,.98f,u),t+(detail ? .005f : .003f)*(v-.5f));},{0,1,0},detail ? .03f : .017f);
        g0.tube(tack-Up*.18f,top+V3{-.28f,0,.72f},.022f,Skin,detail ? 3 : 6,false);
    }
}

void fittings(Watercraft& out,Geo half,Geo g,Mat paint,int detail) {
    // The rudder reaches down through the stern to a wing of its own.
    Mesh deep;
    Geo r{deep};
    r.tube({0,0,.25f},{0,0,.95f},.10f,Skin,steps(detail,12,4));
    blade(r,{{{.24f,0,.30f},.56f,.075f,{0,1,0}},{{.20f,0,-1.8f},.48f,.062f,{0,1,0}},{{.17f,0,-3.95f},.38f,.050f,{0,1,0}}},Skin,detail,2);
    blade(r,{{{-.10f,-1.45f,-3.98f},.16f,.018f,{0,0,1}},{{.17f,0,-3.95f},.36f,.045f,{0,0,1}},{{-.10f,1.45f,-3.98f},.16f,.018f,{0,0,1}}},Brushed,detail,3);
    if (detail<2) sweep(r,{{{.42f,0,-3.95f},.005f,.005f},{{.22f,0,-3.95f},.06f,.06f},{{-.35f,0,-3.95f},.05f,.05f},{{-.62f,0,-3.95f},.005f,.005f}},paint,detail ? 5 : 10,detail ? 1 : 3);
    out.parts.push_back({Watercraft::Moves::Rudder,{-8.55f,0,.30f},std::move(deep)});
    foil(out,-1,radians(7),paint,detail);
    foil(out,1,radians(136),paint,detail);
    // Housings of the arms swell out of the topsides.
    sweep(half,{{{1.75f,2.12f,.70f},.02f,.08f},{{1.35f,2.24f,.68f},.15f,.40f},{{.85f,2.30f,.66f},.20f,.50f},{{.35f,2.30f,.66f},.17f,.42f},{{-.15f,2.38f,.68f},.02f,.08f}},Skin,steps(detail,14,4),detail ? 1 : 3,.2f);
    // Bowsprit with its stay.
    sweep(g,{{{9.5f,0,1.30f},.10f,.12f},{{10.6f,0,1.36f},.07f,.08f},{{11.56f,0,1.42f},.035f,.035f}},Skin,steps(detail,12,4),detail ? 1 : 3);
    if (detail<2) {
        g.tube({11.45f,0,1.40f},{10.02f,0,.92f},.014f,Brushed,detail ? 3 : 6,false);
        half.tube({1.05f,2.28f,deck(1.05f,2.25f)-.02f},{Step-.16f,.12f,22.f},.016f,Skin,detail ? 3 : 5,false);
        g.tube({Step,0,deck(Step,0)-.05f},{Step,0,deck(Step,0)+.12f},.42f,Skin,detail ? 8 : 24);
        for (float s:{-1.f,1.f}) g.tube({-8.95f,s*.55f,sheer(Stern)},{-9.02f,s*.62f,sheer(Stern)+.95f},.014f,Black,4); // Aerials.
        cushion(g,{-8.75f,0,sheer(Stern)+.12f},{.32f,.42f,.16f},.05f,Skin,detail ? 0 : 1);
        g.tube({-8.98f,0,sheer(Stern)+.02f},{-8.98f,0,sheer(Stern)+.30f},.030f,lit(0xfff0d0,4),detail ? 4 : 8);
    }
    // Eight aboard, four to a side. The helmsman of the starboard side has her now.
    const auto sailor=[&](bool steers,float side) {
        Crew c;
        c.helmet=true;
        c.suit=0x1b1f25;
        c.vest=paint.color;
        if (steers) {
            c.hip={-.06f,0,.955f};
            c.chest={0,0,1.445f};
            c.hand={V3{.49f,-.20f,1.10f},V3{.49f,.20f,1.10f}};
            c.foot={V3{-.16f,-.13f,0},V3{.05f,.13f,0}};
        } else {
            // Lean into the handles, keeping the helmets below the helmsman's line of sight.
            c.hip={-.13f,0,.51f};
            c.chest={.08f,0,.935f};
            c.hand={V3{Crank+.05f,-.19f,Axle-side*Throw},V3{Crank+.05f,.19f,Axle+side*Throw}};
            c.foot={V3{.09f,-.13f,0},V3{.15f,.13f,0}};
        }
        return c;
    };
    for (float s:{-1.f,1.f}) for (float x:Pits) {
        const V3 p{x-.05f,s*Lane,Floor};
        if (s>0 && x==Pits[0]) helmsman(out,p,sailor(true,s),detail);
        else if (detail<2) crew(g.local(p),sailor(x==Pits[0],s),detail+1);
        else g.ellipsoid(p+V3{.03f,0,x==Pits[0] ? 1.52f : .98f},{.15f,.20f,.26f},paint,4,2);
    }
    for (float s:{-1.f,1.f}) {
        const V3 hub{Pits[0]+.47f,s*Lane,Floor+1.10f};
        Mesh wheel;
        if (detail<2) helmWheel(Geo{wheel},{},0,.20f,Black,detail);
        else Geo{wheel}.box({-.03f,0,0},{.02f,.34f,.34f},Black);
        if (detail<2) g.tube(hub,hub+V3{.16f,0,-.14f},.035f,Skin,detail ? 4 : 8);
        out.parts.push_back({Watercraft::Moves::Wheel,hub,std::move(wheel),s});
    }
    if (detail) return;
    // Names on the transom and the topsides.
    const bool pale=(paint.color>>8&255)>120;
    const Mat ink=pale ? Mat{0x1b2027,.5f} : Pale;
    g.text({Stern-.014f,0,.985f},{0,1,0},Up,"THE RACING PROJECT",.32f,ink,.54f);
    const auto side=[](float x,float up) {
        const float z=.93f+up;
        float a=0,b=1;
        for (int i=0;i<20;++i) {const float m=.5f*(a+b); (shell(m,.93f).x<x ? a : b)=m;}
        const float u=.5f*(a+b);
        float c=.76f,d=1;
        for (int i=0;i<18;++i) {const float m=.5f*(c+d); (shell(u,m).z<z ? c : d)=m;}
        return shell(u,.5f*(c+d));
    };
    for (float s:{-1.f,1.f}) {
        lettering(g,"PORT SABLE",4.6f,.44f,ink,s,side);
        lettering(g,"THE RACING PROJECT CUP",-4.6f,.34f,ink,s,side);
        lettering(g,"TRP 54",8.0f,.17f,ink,s,[&](float x,float up) {return side(x,up-.02f);},.010f,.66f);
        // Under the flat of the bottom, for those she flies past.
        const auto flat=[](float x,float y) {return V3{x,y,belly(x)+.05f*(std::abs(y)/beam(x)-.30f)/.44f-.030f};};
        constexpr std::string_view word="FATHOMFOLD";
        for (std::size_t i=0;i<word.size();++i) {
            const float x=-2.6f+s*.60f*(float(i)-4.5f),y=s*1.28f;
            g.text(flat(x,y),unit(flat(x+.1f,y)-flat(x-.1f,y))*s,{0,s,0},word.substr(i,1),.92f,Pale,.62f);
        }
        // Eyes and drains in the transom.
        g.torus({Stern-.022f,s*1.72f,.98f},{0,1,0},.035f,.011f,Brushed,12,6);
        g.tube({Stern+.01f,s*1.50f,.72f},{Stern-.016f,s*1.50f,.72f},.032f,Brushed,12);
        g.tube({Stern-.016f,s*1.50f,.72f},{Stern-.024f,s*1.50f,.72f},.020f,Black,10);
        V3 p=side(8.9f,.28f);
        sideLight(g,{p.x,s*(p.y+.01f),p.z},s*.45f,s<0 ? 0xff3424 : 0x3cf08c,0);
        plotter(g.local({Pits[0]+.60f,s*Lane,Floor+1.24f},Pi,.35f),{.30f,.16f},s>0 ? 2 : 1,0);
    }
}

} // namespace

void ac75(Watercraft& out,Mat paint,int detail) {
    Geo g{out.body};
    Mesh right;
    Geo half{right};
    hullShell(half,paint,detail);
    decks(half,paint,detail);
    fittings(out,half,g,paint,detail);
    mirrorBody(g,right);
    rig(out,g,paint,detail);
}

} // namespace night
