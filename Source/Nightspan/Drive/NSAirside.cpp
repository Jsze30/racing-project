#include "NSCoachwork.h"
#include "NSSkyport.h"

// Everything on the Skyport's paving that is not a road, a plane or the terminal itself.
// Frames start at the paving, x east and y south, unless a comment says otherwise.
namespace night {
namespace {
using namespace skyport;

constexpr Mat shellWhite{0xc6cfd3,.36f,.42f,0,Surface::Metal}, cladding{0x7f8d96,.45f,.42f,0,Surface::Metal};
constexpr Mat frame=steel(0x8d9ba3,.31f), dark=steel(0x26323b,.42f), tire=rubber(0x15181c);
constexpr Mat concrete{0x8d9496,.62f,0,0,Surface::Concrete}, epoxy{0xa9b2b4,.24f,.02f,.05f,Surface::Concrete};
constexpr Mat hazard{0xe3a92f,.5f,.1f,.10f,Surface::Marking}, white{0xe6e8e4,.32f,.18f};
constexpr Mat warm=lit(0xffd7a0,3.1f), cyan=lit(0x74e4ff,5.2f);
constexpr Mat amber=lit(0xffa62e,4.5f), red=lit(0xff3524,5.5f);
constexpr Mat pane{0x5f8494,1,0,.17f,Surface::Shade};
constexpr V3 North{-1,0,0}, South{1,0,0}, East{0,-1,0}, West{0,1,0}; // Reading directions on a wall that faces that way.

bool owns(const Cell& cell,V2 p) {return cellCoord(p.x)==cell.x && cellCoord(p.y)==cell.y;}
Geo at(Tile& out,V2 p,float yaw=0) {return {out.mesh,pose({p,Shelf},yaw)};}

// Loft a ring of points through n stations. Give the points clockwise from above, stations going up.
template<class Point> void loft(Geo g,int sides,int stations,bool closed,Point point,Mat m,float scale=.5f) {
    const auto base=std::uint32_t(g.mesh.vertices.size());
    const int stride=sides+1;
    for (int j=0;j<=stations;++j) for (int i=0;i<=sides;++i) {
        const V3 p=point(i,j);
        const V3 a=closed ? point((i+sides-1)%sides,j) : point(std::max(0,i-1),j);
        const V3 b=closed ? point((i+1)%sides,j) : point(std::min(sides,i+1),j);
        const V3 n=cross(b-a,point(i,std::min(stations,j+1))-point(i,std::max(0,j-1)));
        g.vertex(p,n,{len(b-a)*.5f*float(i)*scale,p.z*scale},m);
        if (!i || !j) continue;
        const auto v=base+std::uint32_t(j*stride+i),w=v-std::uint32_t(stride);
        g.face(w-1,w,v);
        g.face(w-1,v,v-1);
    }
}

} // namespace

// A soft pool of light on the paving. It adds to whatever is there, wet or dry.
void lightPool(Geo g,float radius,RGB color,float power,int sides) {
    const auto c=g.vertex({0,0,.03f},Up,{},glow(color,power));
    for (int i=0;i<=sides;++i) {
        const V2 d=dir(Tau*float(i)/float(sides));
        g.vertex({d*(radius*.42f),.03f},Up,{},glow(color,power*.55f));
        g.vertex({d*radius,.03f},Up,{},glow(color,0));
        if (!i) continue;
        const auto v=c+std::uint32_t(2*i-1);
        g.face(c,v,v+2);
        g.face(v,v+1,v+3);
        g.face(v,v+3,v+2);
    }
}

namespace {

void beacon(Geo g,V3 p,float radius,Mat m,int detail) {
    if (detail) g.box(p,{2*radius,2*radius,2*radius},m);
    else g.ellipsoid(p,{radius,radius,radius*1.2f},m,10,5);
}

// Control tower: three swept blades around a lit shaft, a glass cab and a ring of light above it.
void tower(Tile& out,int detail) {
    Geo g=at(out,Tower.center);
    if (out.mesh.layout) {
        for (int i=0;i<3;++i) g.local({},Tau*float(i)/3-.5f*Pi).fixture({6,5.4f},24,{11.6f,0,0});
        for (int i=0;i<4;++i) g.local({},Pi*float(i)/4).fixture({18.4f,7.6f},9);
        return;
    }
    constexpr float cab=78,glazing=84.5f;
    auto reach=[](float z) {return section(z,{{0,14.2f},{10,10.6f},{26,7.4f},{46,5.7f},{62,6.6f},{76.5f,11.6f}});};
    auto width=[](float z) {return section(z,{{0,2.7f},{26,1.9f},{50,1.35f},{76.5f,2.3f}});};
    const int n=detail==0 ? 26 : detail==1 ? 11 : 6;
    for (int i=0;i<3;++i) {
        Geo blade=g.local({},Tau*float(i)/3-.5f*Pi);
        for (int j=0;j<n;++j) {
            const float a=76.5f*float(j)/float(n),b=76.5f*float(j+1)/float(n);
            const float ra=reach(a),rb=reach(b),wa=width(a),wb=width(b);
            const float ta=1.1f+.8f*wa,tb=1.1f+.8f*wb;
            // The outer nose is folded to a crest, so each blade keeps a light and a dark face.
            const V3 lo[]{{ra-ta,-wa,a},{ra-.35f,-wa,a},{ra+.75f,0,a},{ra-.35f,wa,a},{ra-ta,wa,a}};
            const V3 hi[]{{rb-tb,-wb,b},{rb-.35f,-wb,b},{rb+.75f,0,b},{rb-.35f,wb,b},{rb-tb,wb,b}};
            for (int k=0;k<5;++k) {
                const int q=(k+1)%5;
                blade.quad(lo[k],lo[q],hi[q],hi[k],k==4 ? dark : shellWhite,{1.4f,(b-a)*.5f});
            }
            const V3 out0{ra+.80f,0,a},out1{rb+.80f,0,b},side{0,.11f,0};
            if (detail<2 || j%2==0) blade.quad(out0-side,out0+side,out1+side,out1-side,cyan);
        }
    }
    const int sides=detail==0 ? 28 : detail==1 ? 14 : 8;
    g.cone({0,0,0},{0,0,76},4.5f,3.7f,glass(0x16303d),sides,false);
    const int floors=detail==0 ? 18 : detail==1 ? 9 : 5;
    for (int i=0;i<floors;++i) {
        const float z=6+68.f*float(i)/float(floors),r=lerp(4.5f,3.7f,z/76)+.04f;
        const float h=detail==0 ? .85f : detail==1 ? 1.1f : 1.6f;
        g.cone({0,0,z},{0,0,z+h},r,r-.01f,lit(i%5==2 ? 0xffc27a : 0xffe3b8,i%5==2 ? .5f : .95f),sides,false);
        if (!detail) g.tube({0,0,z-.16f},{0,0,z},r+.09f,frame,sides,false);
    }
    // Ground floor: a glazed drum with offices under a thin canopy.
    if (detail<2) {
        const int rooms=detail ? 8 : 16;
        for (int i=0;i<rooms;++i) {
            const float a=Tau*(float(i)+.5f)/float(rooms);
            const V3 c{dir(a)*9.f,2.35f};
            g.interior(c,V3{-std::sin(a),std::cos(a),0}*-1.f,i%4==1 ? 13 : i%4,2*9.f*std::tan(Pi/float(rooms))-.18f,4.1f,2.2f);
        }
        g.cone({0,0,4.6f},{0,0,5.4f},11.2f,11.2f,shellWhite,sides);
        g.tube({0,0,4.92f},{0,0,5.06f},11.24f,cyan,sides,false);
        g.cone({0,0,5.4f},{0,0,9},8.6f,4.6f,cladding,sides,false);
        g.tube({0,0,0},{0,0,.32f},9.15f,concrete,sides,false);
    } else g.cone({0,0,0},{0,0,5.2f},9.2f,10.8f,lit(0xffdcab,.5f),8);
    // Dish, cab, visor and halo.
    g.cone({0,0,71.5f},{0,0,cab-.6f},4.2f,12.9f,shellWhite,sides,false);
    g.tube({0,0,cab-.6f},{0,0,cab},13.1f,frame,sides);
    g.tube({0,0,cab-.42f},{0,0,cab-.2f},13.16f,cyan,sides,false);
    if (detail==2) g.cone({0,0,cab},{0,0,glazing},12.3f,14.6f,lit(0x9fdcf0,.62f),sides,false);
    else {
        const int panes=detail ? 14 : 28;
        for (int i=0;i<panes;++i) {
            const V2 a=dir(Tau*float(i)/float(panes)),b=dir(Tau*float(i+1)/float(panes));
            g.quad({b*12.3f,cab+1.1f},{a*12.3f,cab+1.1f},{a*14.6f,glazing},{b*14.6f,glazing},pane);
            g.quad({b*12.3f,cab},{a*12.3f,cab},{a*12.3f,cab+1.1f},{b*12.3f,cab+1.1f},cladding);
            if (!detail || i%2==0) g.beam({a*12.35f,cab+1},{a*14.65f,glazing},.12f,.24f,frame);
            // Consoles look out through every pane.
            const V2 c=unit(a+b);
            g.local({c*10.9f,cab+1.02f},heading(c)).box({},{.9f,1.9f,.16f},dark);
            g.local({c*11.2f,cab+1.45f},heading(c)).quad({0,.75f,-.3f},{0,-.75f,-.3f},{.14f,-.75f,.34f},{.14f,.75f,.34f},
                                                         lit(i%3 ? 0x42d2ffu : 0x7dffb0u,1.5f));
        }
        g.tube({0,0,cab-.02f},{0,0,cab+.05f},12.2f,{0x59646a,.6f,0,.10f},sides);
        g.tube({0,0,cab},{0,0,glazing},3.2f,{0x9aa5a8,.5f,.1f,.10f},sides,false);
        g.tube({0,0,cab+4.6f},{0,0,cab+4.8f},3.3f,lit(0xffb870,1.6f),sides,false);
    }
    g.cone({0,0,glazing},{0,0,glazing+.7f},15.8f,15.4f,shellWhite,sides);
    g.tube({0,0,glazing+.24f},{0,0,glazing+.42f},15.84f,warm,sides,false);
    g.cone({0,0,glazing+.7f},{0,0,glazing+4.6f},9.4f,5.4f,cladding,sides);
    const V3 tilt=unit(V3{.17f,.09f,1});
    const V3 ring{0,0,glazing+9.6f};
    g.torus(ring,tilt,18.5f,.62f,shellWhite,detail==0 ? 72 : detail==1 ? 36 : 24,detail ? 4 : 10);
    g.torus(ring-Up*.42f,tilt,18.5f,.42f,cyan,detail==0 ? 72 : detail==1 ? 36 : 24,detail ? 4 : 8);
    const Frame slant=pose(ring,std::atan2(.09f,.17f),-std::acos(tilt.z));
    for (int i=0;i<6;++i) {
        const V2 d=dir(Tau*(float(i)+.5f)/6);
        if (detail<2 || i%2) g.tube({d*5.f,glazing+3.6f},slant.point({d*18.2f,0}),.2f,frame,detail ? 4 : 8,false);
    }
    g.cone({0,0,glazing+4.6f},{0,0,glazing+27},.55f,.14f,frame,detail ? 5 : 10);
    beacon(g,{0,0,glazing+27.4f},.75f,red,detail);
    if (detail) return;
    for (float z:{glazing+10,glazing+14,glazing+18}) for (int i=0;i<3;++i) {
        const V2 d=dir(Tau*float(i)/3+z);
        g.tube({0,0,z},{d*2.1f,z},.07f,frame,5);
        g.box({d*2.1f,z},{.34f,.34f,1.7f},white,heading(d));
    }
    g.text({0,-15.86f,glazing+.36f},North,Up,"SKYPORT CONTROL",.9f,lit(0xffffff,2));
    for (int i=0;i<4;++i) {
        const V2 d=dir(Pi*.25f+Pi*.5f*float(i));
        out.lights.push_back({g.frame.point({d*11.6f,4.4f}),0xffe0b4,15,4200,-Up,64});
    }
}

// Hangar arch, x from side to side.
V2 arch(float a) { // Angle from the east foot over the crown to the west foot.
    return {Hangars[0].half.x*std::cos(a),HangarEave+(HangarCrest-HangarEave)*std::sin(a)};
}

void workStand(Geo g,int detail) {
    if (g.fixture({5.2f,2.4f},4.4f)) return;
    if (g.mesh.fixturesOnly()) return;
    const Mat paint=steel(0xd9a028,.45f);
    g.box({.6f,0,3.3f},{4,2.4f,.14f},paint);
    for (float s:{-1.f,1.f}) {
        for (float x:{-1.2f,2.5f}) g.box({x,s*1.1f,1.7f},{.12f,.12f,3.4f},paint);
        if (detail) continue;
        for (float z:{3.85f,4.35f}) g.beam({-1.3f,s*1.15f,z},{2.6f,s*1.15f,z},.05f,.05f,paint);
        for (float x:{-1.3f,.65f,2.6f}) g.box({x,s*1.15f,3.85f},{.05f,.05f,1.05f},paint);
        g.beam({-2.6f,s*.6f,.1f},{-1.3f,s*.6f,3.3f},.08f,.2f,paint);
    }
    if (detail) return;
    for (int i=1;i<9;++i) g.box({-2.6f+1.3f*float(i)/9,0,.1f+3.2f*float(i)/9},{.26f,1.2f,.05f},frame);
}

// Read from either direction on Perimeter Road, just east of the 26 m driveway.
void hangarMarker(Geo g,int detail) {
    if (g.fixture({.6f,3.6f},5.8f) || g.mesh.fixturesOnly()) return;
    g.box({0,0,.22f},{.6f,3.6f,.44f},concrete);
    g.box({0,0,3.11f},{.48f,3.4f,5.34f},dark);
    g.box({0,0,5.73f},{.56f,3.52f,.14f},warm);
    for (V3 read:{East,West}) {
        const V3 face=cross(Up,read);
        g.text(face*.26f+Up*2.4f,read,Up,"HANGAR",.7f,lit(0xf4fbff,2));
        g.text(face*.26f+Up*1.25f,read,Up,"3",1.44f,lit(0xffc315,2));
        const V3 c=face*.26f+Up*4.15f;
        const V3 x=read*1.32f,z=Up*1.32f;
        g.quad(c-x-z,c-x+z,c+x+z,c+x-z,lit(0xffc315,1.9f));
        if (detail==2) continue;
        const auto point=[&](V2 p) {return c+face*.014f+read*((p.x-128)*.009f)+Up*((118.5f-p.y)*.009f);};
        g.tri(point(GarageRoof[0]),point(GarageRoof[1]),point(GarageRoof[2]),dark);
        for (const auto& [a,b]:GarageWalls) g.quad(point(a),point({b.x,a.y}),point(b),point({a.x,b.y}),dark);
    }
}

void hangarFloor(Geo g,float d,int detail,Mat yellow) {
    constexpr Mat approach{0xe4e3d6,.36f,0,.14f,Surface::Marking};
    Mat ivory=approach,ink{0x26323b,.4f,0,0,Surface::Marking},enamel{0xffc315,.4f,0,.46f,Surface::Marking};
    ivory.shelter=ink.shelter=enamel.shelter=255;
    const auto stripe=[&](float x,float y,float width,float length,Mat paint,float z=.032f) {
        const float a=x-width*.5f,b=x+width*.5f,u=y-length*.5f,v=y+length*.5f;
        g.quad({a,u,z},{b,u,z},{b,v,z},{a,v,z},paint,{width*.5f,length*.5f});
    };
    const float pad=GaragePads[HangarPad].pad.p.y-ShowFloor.y;
    for (float s:{-1.f,1.f}) {
        // Flush tie-down sockets leave the tow path and the swept wing tips clear.
        if (!detail) for (V2 p:{V2{6.4f,-8.8f},V2{11,0},V2{6.4f,8.8f}}) {
            Geo socket=g.local({s*p.x,p.y,0},heading({s*p.x,p.y}));
            socket.tube({0,0,.016f},{0,0,.024f},.17f,tire,16);
            socket.torus({0,0,.019f},Up,.17f,.019f,frame,16,5);
            socket.box({0,0,.028f},{.046f,.32f,.018f},frame);
        }
        stripe(s*5.6f,-d-18,.18f,36,approach,.018f);
        stripe(s*5.6f,-d+2,.18f,4,ivory);
        stripe(s*2.5f,pad,.15f,9,enamel);
        for (float t:{-1.f,1.f}) stripe(s*1.96f,pad+t*4.42f,.92f,.16f,enamel);
        for (int i=0;i<5;++i) stripe(s*3.05f,pad-3.6f+1.8f*float(i),.44f,.12f,ivory);
    }
    // Pick up the bordered lead-in already painted on the apron.
    stripe(0,.5f*(d+8),.75f,d-8,ink);
    stripe(0,.5f*(d+8),.32f,d-8,yellow,.04f);
    for (float y:{8.f,16.f,24.f}) stripe(0,y,3.6f,.18f,yellow,.042f);

    // Four arcs of the compass rose, with a gap on each axis for the tow line.
    const int steps=detail ? 12 : 24;
    for (int quadrant=0;quadrant<4;++quadrant) {
        const float start=.5f*Pi*float(quadrant);
        const auto radial=[&](int k) {return dir(start+lerp(.085f,.5f*Pi-.085f,float(k)/float(steps)));};
        for (int i=0;i<steps;++i) {
            const V2 a=radial(i),b=radial(i+1);
            g.quad({a*18,.032f},{a*18.15f,.032f},{b*18.15f,.032f},{b*18,.032f},ivory);
        }
        if (detail) continue;
        for (int i=1;i<9;++i) {
            const V2 a=dir(start+Pi*float(i)/18),b=right(a)*.065f;
            const float r=i%3 ? 18.68f : 19.22f;
            g.quad({a*18.32f-b,.032f},{a*r-b,.032f},{a*r+b,.032f},{a*18.32f+b,.032f},i%3 ? ivory : yellow);
        }
    }
}

void hangar(Tile& out,int id,int detail) {
    const Site& site=Hangars[std::size_t(id)];
    Geo g=at(out,site.center);
    const float w=site.half.x,d=site.half.y;
    constexpr float door=50,head=21; // Half width and height of the south opening.
    const V3 header{0,d-.2f,head+.35f},headerSize{2*door+30,1.6f,.7f};
    const bool garage=id==2;
    const float gate=garage ? 7.f : 6.5f;
    constexpr float lintel=5.6f; // Car door in the north wall.
    if (out.mesh.layout) {
        for (float s:{-1.f,1.f}) {
            g.fixture({1.4f,2*d},HangarEave+6,{s*(w-.7f),0,0});
            g.fixture({w-door,2.6f},head,{s*.5f*(w+door),d-.6f,0});
            g.fixture({w-gate,1.2f},HangarEave+6,{s*.5f*(w+gate),-d+.6f,0});
        }
        g.fixture({2*gate,1.2f},HangarEave,{0,-d+.6f,lintel});
        if (garage) g.roof(header,headerSize);
    }
    // Loose equipment is placed in every pass, so its solids and its pictures agree.
    if (detail<2) {
        workStand(g.local({-46,-18,0},.5f*Pi),detail);
        workStand(g.local({-46,2,0},.5f*Pi),detail);
        workStand(g.local({44,-26,0},-.5f*Pi),detail);
        if (garage) {
            tug(g.local({-43,-32,0},.45f*Pi),detail);
            generatorCart(g.local({-46,-10,0},.5f*Pi),detail);
            generatorCart(g.local({44,-20,0},-.5f*Pi),detail);
        }
    }
    if (g.mesh.fixturesOnly()) return;

    const int n=detail==0 ? 20 : detail==1 ? 12 : 6,ribs=detail==0 ? 10 : detail==1 ? 5 : 1;
    // Outer skin and a paler lining 0.9 m below it.
    for (int i=0;i<n;++i) {
        const V2 a=arch(Pi*float(i)/float(n)),b=arch(Pi*float(i+1)/float(n));
        const V2 na=unit(V2{a.x/(w*w),(a.y-HangarEave)/((HangarCrest-HangarEave)*(HangarCrest-HangarEave))});
        const V2 nb=unit(V2{b.x/(w*w),(b.y-HangarEave)/((HangarCrest-HangarEave)*(HangarCrest-HangarEave))});
        for (int j=0;j<ribs;++j) {
            const float y=lerp(-d,d,float(j)/float(ribs)),z=lerp(-d,d,float(j+1)/float(ribs));
            const float u=len(b-a)*.5f;
            const auto v=g.vertex({a.x,y,a.y},{na.x,0,na.y},{0,y*.5f},shellWhite);
            g.vertex({a.x,z,a.y},{na.x,0,na.y},{0,z*.5f},shellWhite);
            g.vertex({b.x,z,b.y},{nb.x,0,nb.y},{u,z*.5f},shellWhite);
            g.vertex({b.x,y,b.y},{nb.x,0,nb.y},{u,y*.5f},shellWhite);
            g.face(v,v+1,v+2);
            g.face(v,v+2,v+3);
            const V3 da{na.x*.9f,0,na.y*.9f},db{nb.x*.9f,0,nb.y*.9f};
            if (detail<2) g.quad(V3{b.x,y,b.y}-db,V3{b.x,z,b.y}-db,V3{a.x,z,a.y}-da,V3{a.x,y,a.y}-da,{0xbfc6c4,.6f,.05f,.10f});
        }
        // Lit outline of the mouth.
        const V3 p{a.x,d,a.y},q{b.x,d,b.y},da{na.x*1.1f,0,na.y*1.1f},db{nb.x*1.1f,0,nb.y*1.1f};
        g.quad(p-da,q-db,q,p,frame);
        const Mat line=lit(id==0 ? 0x74e4ffu : id==1 ? 0xffb45cu : 0xff6f8du,4.6f);
        g.quad(p-da*.62f+V3{0,.03f,0},q-db*.62f+V3{0,.03f,0},q-db*.36f+V3{0,.03f,0},p-da*.36f+V3{0,.03f,0},line);
        // Gable above the doors, glazed so the hall glows through it.
        const float mid=.5f*(a.x+b.x),foot=std::abs(mid)<door ? head : 0.f;
        g.quad({b.x,d-.5f,foot},{a.x,d-.5f,foot},{a.x,d-.5f,a.y},{b.x,d-.5f,b.y},
               foot>0 ? lit(0xffe2b8,detail==2 ? .5f : .38f) : cladding,{(a.x-b.x)*.5f,(a.y-foot)*.5f});
        // North wall, with the car door left open.
        if (garage && detail<2) {
            g.quad({b.x,-d,lintel},{a.x,-d,lintel},{a.x,-d,a.y},{b.x,-d,b.y},cladding,{(a.x-b.x)*.5f,(a.y-lintel)*.5f});
            g.quad({a.x,-d+1.2f,lintel},{b.x,-d+1.2f,lintel},{b.x,-d+1.2f,b.y},{a.x,-d+1.2f,a.y},shellWhite,{(a.x-b.x)*.5f,(a.y-lintel)*.5f});
        } else g.quad({a.x,-d,lintel},{b.x,-d,lintel},{b.x,-d,b.y},{a.x,-d,a.y},cladding,{(a.x-b.x)*.5f,(a.y-lintel)*.5f});
    }
    for (float s:{-1.f,1.f}) {
        const float x=s*w;
        g.quad({x,s*-d,0},{x,s*d,0},{x,s*d,HangarEave},{x,s*-d,HangarEave},cladding,{d,HangarEave*.5f});
        g.quad({x-s*1.4f,s*d,0},{x-s*1.4f,s*-d,0},{x-s*1.4f,s*-d,HangarEave},{x-s*1.4f,s*d,HangarEave},{0xb3bab9,.6f,.05f,.10f,Surface::Metal},{d,HangarEave*.5f});
        // Door leaves stacked beside the opening.
        for (int k=0;k<3;++k) {
            const float y=d-.45f+.5f*float(k),c=s*(door+9+1.1f*float(k));
            g.box({c,y,head*.5f},{17,.36f,head-.2f},k==2 ? shellWhite : cladding);
            if (detail) continue;
            for (int r=1;r<6;++r) g.box({c,y+.2f,head*float(r)/6},{17,.08f,.22f},frame);
        }
        if (garage) {
            g.box({s*(gate+.25f),-d+.35f,lintel*.5f},{.5f,1.7f,lintel},dark);
            g.box({s*(gate+.25f),-d-.52f,lintel*.5f},{.16f,.06f,lintel-.6f},amber);
            if (detail<2) {
                const float span=w-gate-.5f,mid=s*(w-.5f*span);
                g.box({mid,-d+.62f,lintel*.5f},{span,1.16f,lintel},dark);
                g.box({mid,-d+1.22f,4.8f},{span,.08f,.11f},warm);
            }
        } else g.box({s*gate,-d,lintel*.5f},{.5f,.9f,lintel},hazard);
        const float from=s<0 ? -gate : w,to=s<0 ? -w : gate;
        g.quad({from,-d,0},{to,-d,0},{to,-d,lintel},{from,-d,lintel},cladding,{(w-gate)*.5f,lintel*.5f});
        // Buttresses follow the trusses inside, each with a slot of light.
        for (int j=0;j<(detail==2 ? 0 : 11);++j) {
            const float y=lerp(-d+1.5f,d-3,float(j)/10);
            g.beam({x+s*1.1f,y,0},{x-s*.2f,y,HangarEave+3.4f},.7f,.9f,shellWhite);
            if (!detail) g.box({x+s*.06f,y+4.9f,4.6f},{.1f,.16f,6.4f},warm);
        }
    }
    g.box(header,headerSize,frame);
    g.box({0,-d,lintel+.3f},{2*gate+.5f,.9f,.6f},hazard);
    g.box({0,-d-.5f,lintel+.72f},{2*gate-1,.24f,.12f},warm);
    const std::string number=std::to_string(id+1);
    g.text({0,d-.28f,head+4.6f},South,Up,"HANGAR "+number,5.2f,lit(0xf4fbff,3.2f));
    if (garage) {
        g.box({0,-d+.35f,9.95f},{19,1.9f,7.1f},dark);
        g.text({0,-d-.64f,10.8f},North,Up,"HANGAR 3",3.35f,lit(0xf4fbff,2.4f));
        g.text({0,-d-.64f,7.74f},North,Up,"5.6 M CLEAR",1.12f,lit(0xffc315,1.8f));
        g.text({0,-d+1.35f,9.95f},South,Up,"HANGAR 3",3.55f,lit(0xf4fbff,2.4f));
        if (detail<2) {
            g.box({-45,-d+1.25f,9.85f},{9.8f,.10f,8.3f},dark);
            g.text({-45,-d+1.33f,9.85f},South,Up,number,8.2f,{0xffc548,.46f,.04f,.32f},.72f);
            g.box({0,-d+.82f,lintel+.4f},{2*gate,.74f,.8f},dark);
            g.box({0,-d+1.25f,lintel+.42f},{2*gate-1,.12f,.16f},warm);
            for (float s:{-1.f,1.f}) {
                const V3 p{s*4.4f,-d+1.4f,lintel+.35f};
                out.lights.push_back({g.frame.point(p),0xffdfae,15,5200,unit(V3{-.32f*s,1,-.8f}),58});
            }
            // A wash from the inside of the header carries the tow line to the apron at night.
            for (float x:{-24.f,0.f,24.f}) g.box({x,d-1.06f,head+.35f},{7,.12f,.21f},warm);
            out.lights.push_back({g.frame.point({0,d-1.25f,head+.28f}),0xffdfb4,46,32000,unit(V3{0,-.62f,-1}),52,0,.44f});
        }
    } else g.text({-25,-d-.3f,9.6f},North,Up,number,7,lit(0xe8f6ff,2.2f));
    if (detail==2) {
        if (!garage) g.quad({-door,d-4,.1f},{door,d-4,.1f},{door,d-4,head},{-door,d-4,head},lit(0xffdfb2,.42f));
        return;
    }

    Mat floor=epoxy,yellow=hazard,edge{0xc23a30,.5f,0,.08f,Surface::Marking};
    if (garage) {
        // Continue the apron's poured bays through the door with a dry, sealed finish.
        floor={0x626b71,.32f,-4.f-float(Cover::Count),0,Surface::Concrete};
        floor.shelter=yellow.shelter=edge.shelter=255;
        hangarFloor(g,d,detail,yellow);
    }
    g.quad({-w+1.4f,-d+.2f,.02f},{w-1.4f,-d+.2f,.02f},{w-1.4f,d,.02f},{-w+1.4f,d,.02f},floor,{w/2,d/2});
    for (float s:{-1.f,1.f}) {
        const float lane=s*(garage ? 36.f : 24.f);
        g.quad({lane-.15f,-d+4,.032f},{lane+.15f,-d+4,.032f},{lane+.15f,d,.032f},{lane-.15f,d,.032f},yellow,{.15f,40});
        g.quad({s*(w-9)-.1f,-d+2,.032f},{s*(w-9)+.1f,-d+2,.032f},{s*(w-9)+.1f,d-3,.032f},{s*(w-9)-.1f,d-3,.032f},edge,{.1f,40});
    }
    // Clerestory and cladding joints on the north side.
    for (float x=-45;x<45;x+=5) {
        g.quad({x,-d-.05f,14.2f},{x+5,-d-.05f,14.2f},{x+5,-d-.05f,17.4f},{x,-d-.05f,17.4f},lit(0xffe2b8,.62f));
        g.box({x,-d-.1f,15.8f},{.22f,.24f,3.4f},frame);
        if (garage) {
            const float y=-d+1.24f;
            g.quad({x+4.9f,y,14.2f},{x+.1f,y,14.2f},{x+.1f,y,17.4f},{x+4.9f,y,17.4f},lit(0xffe2b8,.78f));
            g.box({x,y+.09f,15.8f},{.20f,.24f,3.2f},dark);
            if (!detail) g.box({x+2.5f,y+.06f,15.8f},{.09f,.12f,3.2f},frame);
        }
    }
    if (garage) g.box({45,-d+1.33f,15.8f},{.20f,.24f,3.2f},dark);
    for (float z:{14.1f,17.5f}) {
        g.box({0,-d-.12f,z},{90.4f,.3f,.22f},frame);
        if (garage) g.box({0,-d+1.36f,z},{90.4f,.34f,.22f},dark);
    }
    for (float x=-60;x<=60;x+=10) if (std::abs(x)>gate+2) {
        g.box({x,-d-.1f,.5f*archAt(x)-.4f},{.3f,.26f,archAt(x)-.8f},shellWhite);
        if (garage) g.box({x,-d+1.32f,7},{.24f,.28f,14},frame);
        if (detail || (garage && std::abs(x+5)<gate)) continue;
        g.box({x+5,-d-.2f,6.4f},{.5f,.4f,.24f},dark);
        g.quad({x+4.6f,-d-.04f,6.3f},{x+3.8f,-d-.04f,.5f},{x+6.2f,-d-.04f,.5f},{x+5.4f,-d-.04f,6.3f},glow(0xffd9a8,.14f));
    }
    for (float x=-door+5;x<door;x+=5) g.box({x,d-.42f,.5f*(head+archAt(x))},{.16f,.2f,archAt(x)-head},frame);
    g.box({0,d-.42f,head+4.2f},{2*door,.2f,.16f},frame);
    // Arched trusses with high bay lights between them.
    const int bays=detail ? 5 : 10,steps=detail ? 8 : 16;
    for (int j=0;j<=bays;++j) {
        const float y=lerp(-d+1.5f,d-3,float(j)/float(bays));
        for (float s:{-1.f,1.f}) g.box({s*(w-2.6f),y,4},{.5f,.4f,8},frame);
        for (int i=0;i<steps;++i) {
            const V2 a=arch(Pi*float(i)/float(steps))*.985f,b=arch(Pi*float(i+1)/float(steps))*.985f;
            const V3 p{a.x*.975f,y,a.y-1.1f},q{b.x*.975f,y,b.y-1.1f},r{a.x*.94f,y,a.y-2.7f},s{b.x*.94f,y,b.y-2.7f};
            g.beam(p,q,.3f,.3f,frame);
            if (detail) continue;
            g.beam(r,s,.26f,.26f,frame);
            g.beam(i%2 ? p : r,i%2 ? s : q,.14f,.14f,frame);
        }
    }
    for (int j=0;j<bays;++j) for (int i=-2;i<=2;++i) {
        const float y=lerp(-d+1.5f,d-3,(float(j)+.5f)/float(bays)),x=21.f*float(i),z=archAt(x)-3.6f;
        if (garage && std::abs(i)!=1 && (j==bays/3 || j==bays-1-bays/3)) {
            const V3 center=y>0 ? HangarKey : HangarFill;
            const V3 source=i==0 ? center : V3{x,center.y,z-.35f};
            const RGB color=i!=0 ? 0xe2f2ffu : y>0 ? 0xffdfb9u : 0xadd7ffu;
            Geo lamp=g.local(source);
            lamp.box({0,0,.35f},{6.4f,1.6f,.26f},dark);
            for (float s:{-1.f,1.f}) {
                const float top=archAt(source.x+s*2.6f)-source.z-.8f;
                lamp.box({s*2.6f,0,.5f*(top+.4f)},{.09f,.09f,top-.4f},frame);
                lamp.box({0,s*.36f,.2f},{6,.52f,.04f},lit(color,5));
            }
            // Only the service aisles use pooled lights. The center pair stays fixed through launch.
            if (i!=0) out.lights.push_back({g.frame.point(source),color,50,28000,-Up,43,0,.42f});
            continue;
        }
        g.box({x,y,z},{2.6f,.9f,.18f},dark);
        g.quad({x+1.2f,y-.36f,z-.1f},{x-1.2f,y-.36f,z-.1f},{x-1.2f,y+.36f,z-.1f},{x+1.2f,y+.36f,z-.1f},lit(0xe8f4ff,5));
    }
    if (!garage) for (float x:{-34.f,0.f,34.f}) for (float y:{-26.f,22.f})
        out.lights.push_back({g.frame.point({x,y,17}),0xe6f1ff,34,24000,-Up,66,17});
    // Offices up the west side, parts racks down the east side.
    for (int i=0;i<(detail ? 3 : 6);++i) {
        const float y=-44+13.5f*float(i)*(detail ? 2 : 1);
        g.interior({-w+1.46f,y,5.6f},{0,-1,0},i%4,12.4f,2.9f,2.3f);
        g.box({-w+2.4f,y,3.9f},{2,13.2f,.24f},frame);
        if (garage) {
            for (float t:{-6.2f,-3.1f,0.f,3.1f,6.2f}) g.box({-w+1.56f,y+t,5.6f},{.2f,.15f,3.1f},dark);
            g.box({-w+1.62f,y,7.13f},{.48f,12.8f,.2f},dark);
            if (!detail) {
                for (float t:{-6.5f,-3.25f,0.f,3.25f,6.5f}) g.box({-w+3.35f,y+t,4.5f},{.08f,.08f,1},frame);
                g.box({-w+3.35f,y,4.54f},{.06f,13.2f,.06f},frame);
            }
        }
        g.box({w-2.6f,y,2.4f},{1.8f,11.4f,.1f},steel(0x2f63a8,.4f));
        g.box({w-2.6f,y,4.6f},{1.8f,11.4f,.1f},steel(0x2f63a8,.4f));
        if (detail) continue;
        g.beam({-w+3.35f,y-6.6f,5},{-w+3.35f,y+6.6f,5},.06f,.06f,frame);
        for (float t:{-5.6f,0.f,5.6f}) g.box({w-2.6f,y+t,2.5f},{1.7f,.12f,5},steel(0x2f63a8,.4f));
        Rng rng{unsigned(i*31+id*7+3)};
        constexpr RGB stock[]{0xc7a677,0x8f3f33,0x5f6d74,0xd8d3c4,0x3f6f62};
        for (int k=0;k<9;++k) {
            const float h=rng.range(.5f,1.5f),z=(k%3)*2.25f+(k%3 ? .2f : .05f);
            g.box({w-2.6f,y-4.8f+4.3f*float(k/3)+rng.range(-.6f,.6f),z+.5f*h},{1.3f,rng.range(1.f,2.4f),h},{stock[rng.index(5)],.65f,.05f,.05f});
        }
    }
}

// Airship shed: an arched frame with a tight membrane that glows like a lantern.
constexpr int ShedBays=20;
constexpr float ShedBay=2*AirshipHangar.half.x/ShedBays;
V2 shedArch(float a) {return {AirshipHangar.half.y*std::cos(a),64*std::pow(std::max(0.f,std::sin(a)),.86f)};}
bool shedGate(int bay) {return bay==4 || bay==14;}

void airshipShed(Tile& out,const Cell& cell,int detail) {
    const V2 c=AirshipHangar.center;
    Geo g=at(out,c);
    const int n=detail==0 ? 18 : detail==1 ? 10 : 8;
    const Mat skin{0xd6dcd8,.62f,.03f,.17f},lining{0xe6dcc4,.7f,0,.22f};
    // Point on the hull of the arch, clear of the poles where the power curve is vertical.
    auto rim=[&](int i,float scale) {
        const V2 p=i==0 || i==n ? V2{(i ? -1.f : 1.f)*AirshipHangar.half.y,0} : shedArch(Pi*float(i)/float(n));
        return p*scale;
    };
    for (int bay=0;bay<ShedBays;++bay) {
        const float a=-AirshipHangar.half.x+ShedBay*float(bay),b=a+ShedBay;
        if (!owns(cell,c+V2{.5f*(a+b),0})) continue;
        if (out.mesh.layout) {
            for (float s:{-1.f,1.f}) {
                if (!shedGate(bay)) g.fixture({ShedBay,3.8f},16,{.5f*(a+b),s*(AirshipHangar.half.y-1.4f),0});
                g.fixture({1.4f,3.8f},16,{b,s*(AirshipHangar.half.y-1.4f),0});
            }
            continue;
        }
        for (int i=0;i<n;++i) {
            const V2 p=rim(i,1),q=rim(i+1,1);
            const bool open=shedGate(bay) && (i<(detail ? 1 : 2) || i>=n-(detail ? 1 : 2));
            // Every other panel is clear, which gives the roof its banding.
            if (!open) g.quad({a,p.x,p.y},{a,q.x,q.y},{b,q.x,q.y},{b,p.x,p.y},
                              i==n/2 || i==n/2-1 ? lit(0xffe9c8,.55f) : skin);
            if (open || detail==2) continue;
            g.quad({b,p.x*.985f,p.y*.985f},{b,q.x*.985f,q.y*.985f},{a,q.x*.985f,q.y*.985f},{a,p.x*.985f,p.y*.985f},lining);
        }
        const int m=detail==0 ? 24 : detail==1 ? 10 : 8;
        for (int i=0;i<m && (detail<2 || bay%4==3);++i) {
            auto rib=[&](int k,float scale) {
                return (k==0 || k==m ? V2{(k ? -1.f : 1.f)*AirshipHangar.half.y,0} : shedArch(Pi*float(k)/float(m)))*scale;
            };
            const V2 p=rib(i,1.008f),q=rib(i+1,1.008f),r=rib(i,.94f),s=rib(i+1,.94f);
            const V2 u=rib(i,.98f),v=rib(i+1,.98f);
            g.beam({b,p.x,p.y},{b,q.x,q.y},.8f,.55f,shellWhite);
            if (detail) continue;
            g.beam({b,r.x,r.y},{b,s.x,s.y},.4f,.3f,frame);
            g.beam(i%2 ? V3{b,u.x,u.y} : V3{b,r.x,r.y},i%2 ? V3{b,s.x,s.y} : V3{b,v.x,v.y},.2f,.2f,frame);
            if (i>1 && i<m-2) g.beam({b-.5f,r.x*.995f,r.y*.995f},{b-.5f,s.x*.995f,s.y*.995f},.12f,.1f,warm);
        }
        if (detail<2) g.quad({a,-47,.02f},{b,-47,.02f},{b,47,.02f},{a,47,.02f},epoxy,{ShedBay/4,23});
        if (shedGate(bay) && detail<2) for (float s:{-1.f,1.f}) {
            const float y=s*(AirshipHangar.half.y+.6f);
            for (float x:{a+.8f,b-.8f}) g.box({x,y,3.2f},{.7f,.7f,6.4f},hazard);
            g.box({.5f*(a+b),y,6.7f},{ShedBay-.8f,.5f,.6f},hazard);
            g.box({.5f*(a+b),y+s*.3f,6.4f},{ShedBay-3,.12f,.14f},warm);
        }
        if (!detail && bay%4==1) for (float y:{-26.f,26.f})
            out.lights.push_back({g.frame.point({.5f*(a+b),y,22}),0xffe6c2,40,30000,-Up,64,22});
        if (bay==ShedBays/2) {
            g.text({a,-AirshipHangar.half.y-.35f,20},North,Up,"SKYPORT AIRWORKS",9,{0x1b2429,.4f});
            g.text({a,AirshipHangar.half.y+.35f,20},South,Up,"SKYPORT AIRWORKS",9,{0x1b2429,.4f});
        }
        // An unfinished hull: rings and longerons on trestles, long enough to drive under.
        auto girth=[](float x) {return 21.5f*section(x,{{-138,.06f},{-126,.42f},{-108,.82f},{-88,1},{-22,1},{-4,.86f},{8,.55f}});};
        constexpr float axis=31;
        if (detail==2 || bay>9) continue;
        const float x0=a+3,x1=std::min(a+3+ShedBay,8.f);
        if (x0>=8) continue;
        const int spokes=detail ? 10 : 18;
        g.torus({x0,0,axis},{1,0,0},girth(x0),.22f,frame,detail ? 14 : 36,detail ? 3 : 6);
        for (int i=0;i<spokes;++i) {
            const V2 e=dir(Tau*float(i)/float(spokes));
            g.tube({x0,e.x*girth(x0),axis+e.y*girth(x0)},{x1,e.x*girth(x1),axis+e.y*girth(x1)},.13f,frame,detail ? 3 : 5,false);
            // Fabric is already on over the crown.
            const V2 f=dir(Tau*float(i+1)/float(spokes));
            if (e.y>.35f && f.y>.35f && bay>4)
                g.quad({x0,e.x*girth(x0)*1.01f,axis+e.y*girth(x0)*1.01f},{x1,e.x*girth(x1)*1.01f,axis+e.y*girth(x1)*1.01f},
                       {x1,f.x*girth(x1)*1.01f,axis+f.y*girth(x1)*1.01f},{x0,f.x*girth(x0)*1.01f,axis+f.y*girth(x0)*1.01f},skin);
        }
    }
    for (int i=0;i<5;++i) for (float s:{-1.f,1.f}) {
        const V2 p{-118+28.f*float(i),s*11};
        if (!owns(cell,c+p) || detail==2) continue;
        Geo leg=g.local({p,0});
        if (leg.fixture({2.6f,2.6f},13) || g.mesh.fixturesOnly()) continue;
        for (float x:{-1.f,1.f}) for (float y:{-1.f,1.f}) leg.beam({1.2f*x,1.2f*y,0},{.5f*x,.5f*y,12.6f},.16f,.16f,hazard);
        for (float z:{3.f,6.5f,10.f}) leg.box({0,0,z},{2.f-.09f*z,2.f-.09f*z,.12f},hazard);
        leg.box({0,-s*.6f,12.9f},{3.4f,1.6f,.6f},tire);
    }
    // Rounded back wall, and two parked door leaves around the open east mouth.
    if (owns(cell,c-V2{AirshipHangar.half.x-1,0})) {
        const float x=-AirshipHangar.half.x;
        if (out.mesh.layout) {
            for (int i=0;i<6;++i) {
                const float u=Pi*(float(i)+.5f)/6;
                g.local({x-std::sin(u)*39,std::cos(u)*47,0},std::atan2(std::cos(u)*39,-std::sin(u)*47)).fixture({4.2f,24.5f},14);
            }
        } else if (!g.mesh.loose) {
            const int m=detail==0 ? 12 : detail==1 ? 6 : 4;
            for (int j=0;j<m;++j) for (int i=0;i<n;++i) {
                auto dome=[&](int k,int l) {
                    const float u=.5f*Pi*float(l)/float(m);
                    const V2 p=rim(k,std::cos(u));
                    return V3{x-40*std::sin(u),p.x,p.y};
                };
                g.quad(dome(i,j+1),dome(i+1,j+1),dome(i+1,j),dome(i,j),i==n/2 || i==n/2-1 ? lit(0xffe9c8,.55f) : skin);
            }
        }
    }
    if (owns(cell,c+V2{AirshipHangar.half.x-1,0})) {
        const float x=AirshipHangar.half.x;
        for (float s:{-1.f,1.f}) {
            if (out.mesh.layout) {
                g.fixture({34,2.2f},30,{x-17,s*(AirshipHangar.half.y+4),0});
                continue;
            }
            if (g.mesh.loose) continue;
            const int m=detail==0 ? 8 : 4;
            for (int i=0;i<m;++i) {
                const float u=.5f*Pi*.86f*float(i)/float(m),v=.5f*Pi*.86f*float(i+1)/float(m);
                auto leaf=[&](float w,float along) {
                    const V2 p=w==0 ? V2{AirshipHangar.half.y,0} : shedArch(w);
                    return V3{x-along,s*(p.x*1.04f+2.2f),p.y*1.04f};
                };
                const float narrow=34*(1-.6f*float(i)/float(m)),next=34*(1-.6f*float(i+1)/float(m));
                V3 q[]{leaf(u,0),leaf(u,narrow),leaf(v,next),leaf(v,0)};
                if (s>0) std::swap(q[1],q[3]);
                g.quad(q[0],q[1],q[2],q[3],shellWhite,{8,4});
            }
        }
        if (!g.mesh.fixturesOnly()) {
            // A bright hoop around the mouth.
            const int m=detail==0 ? 32 : 12;
            for (int i=0;i<m;++i) {
                auto hoop=[&](int k) {
                    const V2 p=k==0 || k==m ? V2{(k ? -1.f : 1.f)*AirshipHangar.half.y,0} : shedArch(Pi*float(k)/float(m));
                    return V3{x+.6f,p.x*.99f,p.y*.99f};
                };
                g.beam(hoop(i),hoop(i+1),.5f,.42f,cyan);
            }
        }
    }
}

void mooringMast(Tile& out,V2 p,int detail) {
    Geo g=at(out,p);
    if (out.mesh.layout) {
        g.fixture({9.4f,9.4f},12);
        g.local({0,8.2f,0}).fixture({6,3.6f},3.1f);
        return;
    }
    const float deck=MastTop-5.5f;
    auto leg=[&](int i,float z) {
        const float t=z/deck;
        return V3{dir(Tau*float(i)/3+.5f)*lerp(5.2f,1.5f,std::sqrt(t)),z};
    };
    const int tiers=detail ? 3 : 7;
    for (int j=0;j<tiers;++j) {
        const float a=deck*float(j)/float(tiers),b=deck*float(j+1)/float(tiers);
        for (int i=0;i<3;++i) {
            g.tube(leg(i,a),leg(i,b),.26f,shellWhite,detail==2 ? 3 : detail ? 5 : 9,false);
            if (detail==2) continue;
            g.tube(leg(i,b),leg((i+1)%3,b),.11f,frame,detail ? 3 : 6,false);
            g.tube(leg(i,j%2 ? a : b),leg((i+1)%3,j%2 ? b : a),.09f,frame,detail ? 3 : 6,false);
        }
    }
    const int sides=detail==2 ? 8 : detail ? 12 : 24;
    g.tube({0,0,.1f},{0,0,deck},.85f,glass(0x1b3946),detail ? 6 : 14,false);
    g.tube({0,0,deck},{0,0,deck+.35f},3.4f,cladding,sides);
    g.tube({0,0,deck+.06f},{0,0,deck+.24f},3.45f,cyan,sides,false);
    g.cone({0,0,deck+.35f},{0,0,MastTop-1.6f},1.5f,.8f,shellWhite,sides);
    g.tube({0,0,MastTop-1.6f},{0,0,MastTop-1.1f},1.25f,frame,sides);
    g.cone({0,0,MastTop-1.1f},{0,0,MastTop},.55f,.95f,dark,sides);
    g.torus({0,0,MastTop},Up,.95f,.12f,amber,sides,detail ? 3 : 6);
    beacon(g,{0,0,deck+1.6f},.01f,red,2);
    for (int i=0;i<3;++i) beacon(g,{dir(Tau*float(i)/3)*3.3f,deck+.7f},.24f,red,detail);
    if (detail<2) {
        Geo house=g.local({0,8.2f,0});
        house.box({0,0,1.5f},{6,3.6f,3},cladding);
        house.box({0,0,3.1f},{6.5f,4.1f,.2f},shellWhite);
        house.interior({0,1.83f,1.75f},South,14,4.6f,1.6f,2);
        house.box({0,1.95f,2.86f},{5,.12f,.1f},warm);
        for (int i=0;i<48;++i) {
            const V2 a=dir(Tau*float(i)/48),b=dir(Tau*(float(i)+.72f)/48);
            for (float r:{14.f,17.f}) g.quad({a*r,.03f},{a*(r+.45f),.03f},{b*(r+.45f),.03f},{b*r,.03f},hazard,{.4f,.5f});
        }
        out.lights.push_back({g.frame.point({4.5f,-4.5f,11}),0xe6f3ff,26,12000,-Up,64,11});
        out.lights.push_back({g.frame.point({-4.5f,4.5f,11}),0xe6f3ff,26,12000,-Up,64,11});
    }
    if (!detail) {
        for (int i=0;i<24;++i) {
            const V2 a=dir(Tau*float(i)/24)*3.3f,b=dir(Tau*float(i+1)/24)*3.3f;
            g.tube({a,deck+.35f},{a,deck+1.45f},.03f,frame,4,false);
            for (float z:{.9f,1.45f}) g.tube({a,deck+z},{b,deck+z},.03f,frame,4,false);
        }
        for (int i=0;i<3;++i) {
            const V3 f=leg(i,0);
            g.tube(f,f+Up*.5f,.8f,concrete,12);
            g.tube(f+Up*.5f,f+Up*.58f,.7f,cyan,12,false);
        }
    }
    lightPool(g,30,0xcfe4ff,.22f,detail==0 ? 24 : 12);
}

// High mast flood. Eight luminaires on a ring that winches down the pole.
void floodMast(Tile& out,V2 p,float height,int detail) {
    Geo g=at(out,p);
    if (g.fixture({1.1f,1.1f},height) || g.mesh.fixturesOnly()) return;
    const int sides=detail==0 ? 12 : detail==1 ? 6 : 3;
    g.cone({0,0,0},{0,0,height},.42f,.17f,frame,sides,false);
    for (int i=0;i<(detail==2 ? 4 : 8);++i) {
        const float a=Tau*float(i)/(detail==2 ? 4.f : 8.f);
        Geo head=g.local({dir(a)*1.7f,height-.7f},a,-.5f);
        if (detail<2) head.box({0,0,.1f},{1.05f,.8f,.22f},dark);
        head.quad({.5f,-.36f,-.02f},{-.5f,-.36f,-.02f},{-.5f,.36f,-.02f},{.5f,.36f,-.02f},lit(0xe9f3ff,7));
    }
    if (detail<2) g.torus({0,0,height-.45f},Up,1.6f,.08f,frame,detail ? 10 : 24,detail ? 3 : 6);
    beacon(g,{0,0,height+.3f},.2f,red,std::max(1,detail));
    if (!detail) {
        g.tube({0,0,0},{0,0,.45f},.78f,concrete,14);
        g.box({.42f,0,1.4f},{.25f,.4f,.9f},dark);
        g.tube({0,0,.9f},{0,0,1.5f},.44f,hazard,12,false);
    }
    lightPool(g,34,0xcfe2ff,.30f,detail==0 ? 28 : detail==1 ? 16 : 10);
    if (detail<2) for (float s:{-1.f,1.f})
        out.lights.push_back({g.frame.point({s*1.7f,0,height-.9f}),0xe4f0ff,60,90000,unit(V3{s*.34f,.28f,-1}),58,height-1});
}

// A walkway tube with a real floor and window band. Local +x runs along it from a to b.
void walkway(Geo world,V3 a,V3 b,float half,float height,int detail) {
    const float length=len(b-a),rise=std::asin((b.z-a.z)/length);
    Geo g=world.local(a,heading((b-a).xy()),rise);
    g.box({length*.5f,0,-.16f},{length,2*half,.32f},cladding);
    g.box({length*.5f,0,height+.1f},{length,2*half+.16f,.2f},shellWhite);
    for (float s:{-1.f,1.f}) {
        g.box({length*.5f,s*(half-.05f),.42f},{length,.1f,.84f},shellWhite);
        g.box({length*.5f,s*(half-.05f),height-.2f},{length,.1f,.4f},shellWhite);
        const V3 p{s<0 ? 0 : length,s*half,.84f},q{s<0 ? length : 0,s*half,.84f};
        g.quad(p,q,q+Up*(height-1.24f),p+Up*(height-1.24f),detail ? lit(0xffdfb0,.62f) : pane);
        g.quad(p+Up*(height-1.04f)+V3{0,s*.03f,0},q+Up*(height-1.04f)+V3{0,s*.03f,0},q+Up*(height-.96f)+V3{0,s*.03f,0},p+Up*(height-.96f)+V3{0,s*.03f,0},cyan);
        if (detail) continue;
        const int n=std::max(2,int(length/2.2f));
        for (int i=0;i<=n;++i) g.box({length*float(i)/float(n),s*half,height*.5f},{.12f,.14f,height},frame);
    }
    if (detail) return;
    g.quad({0,-half+.1f,.01f},{length,-half+.1f,.01f},{length,half-.1f,.01f},{0,half-.1f,.01f},{0x4d5a63,.8f,0,.16f});
    g.quad({length,-.3f,height-.02f},{0,-.3f,height-.02f},{0,.3f,height-.02f},{length,.3f,height-.02f},lit(0xffe6c0,3.4f));
}

void gateSign(Geo g,int number,int detail) {
    const std::string label="A"+std::to_string(number);
    g.box({0,0,0},{3.6f,3.6f,3.2f},dark);
    for (V3 read:{South,East,West}) {
        const V3 n=cross(Up,read);
        g.quad(n*1.82f-read*1.6f-Up*1.4f,n*1.82f+read*1.6f-Up*1.4f,n*1.82f+read*1.6f+Up*1.4f,n*1.82f-read*1.6f+Up*1.4f,lit(0xffb020,1.4f));
        g.text(n*1.85f,read,Up,label,2.7f,{0x0d1114,.6f});
    }
    if (!detail) g.box({0,0,-1.72f},{3.8f,3.8f,.16f},frame);
}

// Fixed pier, rotunda and telescopic bridge down to the forward left door of the parked plane.
void jetBridge(Tile& out,int id,int detail) {
    const Stand& stand=Stands[std::size_t(id)];
    const Airframe& plane=airframe(stand.craft);
    const Frame hull=pose({stand.nose-dir(stand.yaw)*plane.nose,Shelf},stand.yaw);
    const V3 door=hull.point(plane.door)-Up*Shelf;
    const float face=Terminal.center.y+Terminal.half.y,floor=Departures.z-Shelf;
    Geo g{out.mesh,{V3{0,0,Shelf}}};
    if (stand.craft==Craft::Swift) {
        // The low shuttle boards from the ground, under a glass canopy.
        const float x=door.x-3.2f;
        const float end=door.y+1.2f;
        for (int i=0;i<4;++i) for (float s:{-1.f,1.f}) {
            Geo post=g.local({x+s*1.6f,lerp(face+2,end,float(i)/3),0});
            if (post.fixture({.2f,.2f},3) || g.mesh.fixturesOnly()) continue;
            post.box({0,0,1.45f},{.13f,.13f,2.9f},frame);
        }
        Geo steps=g.local({door.x-1.05f,door.y,0});
        if (steps.fixture({1.9f,1.9f},door.z) || g.mesh.fixturesOnly()) return;
        for (int i=0;i<6;++i) steps.box({-.95f+.16f+.32f*float(i),0,door.z*float(i+1)/12},{.32f,1.7f,door.z*float(i+1)/6},i%2 ? cladding : shellWhite);
        for (float s:{-1.f,1.f}) steps.beam({-1,s*.85f,.95f},{.9f,s*.85f,door.z+.95f},.06f,.06f,frame);
        g.box({x,.5f*(face+end),3},{3.7f,end-face,.16f},shellWhite);
        g.box({x,.5f*(face+end),2.88f},{.3f,end-face-.4f,.06f},warm);
        for (float s:{-1.f,1.f}) g.box({x+s*1.86f,.5f*(face+end),3},{.05f,end-face,.08f},cyan);
        g.quad({x-1.5f,face,.03f},{x+1.5f,face,.03f},{x+1.5f,end,.03f},{x-1.5f,end,.03f},{0x3f6f86,.6f,0,.10f});
        gateSign(g.local({x,face+3.4f,6.2f}),id+1,detail);
        g.box({x,face+1.4f,6.2f},{.4f,1.6f,.4f},frame);
        return;
    }
    constexpr float bay=2*Terminal.half.x/40;
    const float west=Terminal.center.x-Terminal.half.x;
    const float px=west+bay*(std::floor((stand.nose.x-28-west)/bay)+.5f);
    const V3 hub=placed(px,4109,floor),cab=door+V3{-1.95f,0,-.05f};
    const V3 joint=lerp(hub,cab,.55f),foot=lerp(hub,cab,.80f);
    if (g.mesh.layout) {
        g.fixture({1.7f,1.7f},floor,{hub.xy(),0});
        g.local({foot.xy(),0},heading((cab-hub).xy())).fixture({2.2f,4.4f},foot.z);
        return;
    }
    if (g.mesh.loose) return;
    if (detail==2) {
        g.beam({px,face,floor+1.4f},hub+Up*1.4f,3.4f,3,shellWhite);
        g.beam(hub+Up*1.4f,cab+Up*1.4f,3.2f,2.9f,shellWhite);
        g.beam(hub+Up*1.6f,cab+Up*1.6f,3.3f,1.1f,lit(0xffdfb0,.62f));
        gateSign(g.local(hub+Up*5),id+1,2);
        return;
    }
    walkway(g,{px,face-.2f,floor},hub-V3{0,2.1f,0},1.7f,3,detail);
    const V3 along=unit(cab-hub);
    walkway(g,hub+along*2.1f,joint+along*1.2f,1.7f,2.95f,detail);
    walkway(g,joint-along*.6f+Up*.12f,cab-along*1.5f+Up*.12f,1.45f,2.6f,detail);
    const int sides=detail ? 10 : 22;
    g.tube(hub-Up*.4f,hub+Up*.84f,2.5f,shellWhite,sides);
    g.tube(hub+Up*.84f,hub+Up*2.6f,2.42f,detail ? lit(0xffdfb0,.62f) : lit(0xffe2b8,.4f),sides,false);
    g.tube(hub+Up*2.6f,hub+Up*3.3f,2.6f,shellWhite,sides);
    g.tube(hub+Up*2.7f,hub+Up*2.86f,2.64f,cyan,sides,false);
    g.tube({hub.xy(),0},hub-Up*.4f,.72f,shellWhite,sides,false);
    g.tube({hub.xy(),0},{hub.xy(),1.1f},.8f,hazard,sides,false);
    gateSign(g.local(hub+Up*5.2f),id+1,detail);
    // The cab turns square to the hull, with a soft bellows against the skin.
    Geo head=g.local(cab);
    head.box({-.2f,0,-.2f},{3,3.5f,.4f},cladding);
    head.box({-.2f,0,2.85f},{3.2f,3.6f,.3f},shellWhite);
    for (float s:{-1.f,1.f}) {
        head.box({-.2f,s*1.7f,.5f},{3,.12f,1},shellWhite);
        head.quad({s<0 ? -1.7f : 1.3f,s*1.75f,1},{s<0 ? 1.3f : -1.7f,s*1.75f,1},{s<0 ? 1.3f : -1.7f,s*1.75f,2.7f},{s<0 ? -1.7f : 1.3f,s*1.75f,2.7f},detail ? lit(0xffdfb0,.6f) : pane);
        for (int i=0;i<3;++i) head.box({1.36f+.16f*float(i),s*(1.5f-.05f*float(i)),1.35f},{.1f,.2f,2.7f},tire);
    }
    for (int i=0;i<3;++i) head.box({1.36f+.16f*float(i),0,2.72f},{.1f,3,.2f},tire);
    head.box({0,0,2.68f},{1.4f,1.4f,.05f},warm);
    beacon(head,{-.4f,0,3.2f},.16f,amber,1);
    Geo gear=g.local({foot.xy(),0},heading((cab-hub).xy()));
    const float top=foot.z-.3f;
    for (float s:{-1.f,1.f}) {
        gear.box({0,s*1.9f,.5f*(top+1)},{.42f,.42f,top-1},frame);
        gear.box({0,s*1.9f,.5f*(top+.8f)},{.3f,.3f,top-.6f},hazard);
        for (float t:{-.62f,.62f}) gear.tube({t,s*1.9f-.22f,.52f},{t,s*1.9f+.22f,.52f},.52f,tire,detail ? 8 : 16);
    }
    gear.box({0,0,1.02f},{1,4.2f,.4f},cladding);
    gear.box({0,0,top},{.6f,4.2f,.4f},frame);
    out.lights.push_back({g.frame.point(cab+V3{0,0,-.6f}),0xffe2b8,13,3000,-Up,66});
}

// Runway, threshold and approach lights sit flush, so nothing stands in the way of a fast car.
void stud(Geo g,V3 p,RGB color,float power,int detail) {
    const float r=detail==0 ? .15f : detail==1 ? .2f : .3f,h=detail==0 ? .06f : detail==1 ? .12f : .3f;
    const Mat m=lit(color,power);
    if (detail==2) { // Two crossed slips keep their length from every side.
        g.quad(p+V3{-r,0,0},p+V3{r,0,0},p+V3{r,0,h},p+V3{-r,0,h},m);
        g.quad(p+V3{0,-r,0},p+V3{0,r,0},p+V3{0,r,h},p+V3{0,-r,h},m);
        return;
    }
    const V3 c[]{p+V3{-r,-r,0},p+V3{r,-r,0},p+V3{r,r,0},p+V3{-r,r,0}};
    for (int i=0;i<4;++i) g.quad(c[i],c[(i+1)%4],lerp(c[(i+1)%4],p,.4f)+Up*h,lerp(c[i],p,.4f)+Up*h,m);
    g.quad(lerp(c[0],p,.4f)+Up*h,lerp(c[1],p,.4f)+Up*h,lerp(c[2],p,.4f)+Up*h,lerp(c[3],p,.4f)+Up*h,m);
}

// Flush lenses outside the painted borders. Each belongs to the same streamed cell as the paint below it.
void padLights(Tile& out,const Cell& cell,int detail) {
    if (out.mesh.fixturesOnly()) return;
    const V2 center=cellCenter(cell.x,cell.y);
    const auto edge=[&](const CraftPad& pad,int sides,float radius,float pitch,int count,RGB color) {
        const V2 offset=pad.p.xy()-center;
        if (std::max(std::abs(offset.x),std::abs(offset.y))>CellSize*.5f+radius*1.2f) return;
        for (int i=0;i<sides;++i) {
            const V2 normal=dir(pad.yaw+Tau*i/sides);
            for (int j=0;j<count;++j) {
                const float across=(float(j)-.5f*(count-1))*pitch;
                const V2 p=pad.p.xy()+normal*radius+right(normal)*across;
                if (!owns(cell,p)) continue;
                Geo lamp=at(out,p);
                // The two warm lamps bracket the way out, in line with the yellow chevrons.
                const RGB lens=!i && std::abs(across)<pitch ? 0xffc25eu : color;
                if (detail==2) {
                    lamp.quad({-.4f,0,.08f},{0,-.4f,.08f},{.4f,0,.08f},{0,.4f,.08f},lit(lens,9));
                    continue;
                }
                const int n=detail ? 6 : 12;
                const float r=detail ? .22f : .15f;
                lamp.cone({0,0,.014f},{0,0,.036f},.32f,r,frame,n,false);
                lamp.cone({0,0,.036f},{0,0,.056f},r,0,lit(lens,7),n,false);
                lightPool(lamp,1.65f,lens,.42f,n);
            }
        }
    };
    edge(Helipad,8,26.6f,5.5f,4,0x39ffa0);
    edge(DronePad,4,6.54f,6,2,0x55dfff);
}

void runwayLights(Tile& out,const Cell& cell,int detail) {
    Geo g{out.mesh,{V3{0,0,Shelf}}};
    const float lo=float(cell.x)*CellSize,hi=lo+CellSize;
    for (const Runway& way:Runways) {
        const float y=way.a.y,edge=.5f*Runway::width+.9f;
        if (cellCoord(y-edge-(way.planes ? 30 : 0))>cell.y || cellCoord(y+edge)<cell.y) continue;
        auto put=[&](V2 p,RGB color,float power) {
            if (owns(cell,p)) stud(g,{p,.012f},color,power,detail);
        };
        const float pitch=detail==2 ? 50.f : 25.f;
        for (int i=int(std::ceil((lo-way.a.x)/pitch));way.a.x+pitch*float(i)<hi;++i) {
            const float x=way.a.x+pitch*float(i),ahead=way.b.x-x;
            if (i<0 || ahead<-.1f) continue;
            // The last 600 m turn amber, the usual warning that the paving ends.
            const RGB rim=std::min(x-way.a.x,ahead)<600 ? 0xffc25eu : 0xfff3dcu;
            for (float s:{-1.f,1.f}) {
                const V2 p{x,y+s*edge};
                put(p,rim,9);
                if (way.planes || ahead<pitch || !owns(cell,p)) continue;
                // Low bars of light between the lamps lead a fast car down the empty runways.
                const V3 a{x+.2f*pitch,p.y,.012f},b=a+V3{.6f*pitch,0,0},top=Up*(detail==0 ? .1f : detail==1 ? .2f : .4f);
                g.quad(a,b,b+top,a+top,lit(rim==0xffc25eu ? rim : 0x48dcffu,5));
            }
        }
        for (float s:{-1.f,1.f}) {
            const float end=s<0 ? way.a.x : way.b.x;
            if (end>=lo-150 && end<=hi+150) {
                for (int i=-9;i<=9;++i) {
                    const float w=3.2f*float(i);
                    put({end+s*2.2f,y+w},0x35ff8a,9);
                    put({end+s*2.8f,y+w},0xff3a28,7);
                }
                // Approach bars, out over the paving of the end loop on the busy runway.
                if (!way.planes) continue;
                for (int k=1;k<=5;++k) for (int i=-2;i<=2;++i) put({end+s*30.f*float(k),y+1.7f*float(i)},0xf2f7ff,10);
                for (int i=-8;i<=8;++i) if (std::abs(i)>2) put({end+s*90,y+1.7f*float(i)},0xf2f7ff,10);
            }
            // Descent indicators are three hundred meters in from the approach bars.
            if (!way.planes) continue;
            const float x=end-s*300;
            for (int k=0;k<4;++k) {
                const V2 p{x,y-edge-12-6.f*float(k)};
                if (!owns(cell,p)) continue;
                Geo box=g.local({p,0});
                if (box.fixture({1.2f,1.4f},.7f) || g.mesh.fixturesOnly()) continue;
                box.box({0,0,.42f},{1.1f,1.3f,.5f},steel(0xd9872a,.5f));
                box.quad({s*.57f,-.5f,.25f},{s*.57f,.5f,.25f},{s*.57f,.5f,.6f},{s*.57f,-.5f,.6f},lit(k<2 ? 0xffffffu : 0xff3626u,9));
            }
        }
    }
    // Blue edges for the two long taxiways. The airfield draws the lamps along the centre lines.
    for (float y:{Taxiway,ApronLane}) {
        if (cellCoord(y-16)>cell.y || cellCoord(y+16)<cell.y) continue;
        const float pitch=detail==2 ? 60.f : 30.f;
        for (float x=std::ceil(lo/pitch)*pitch;x<hi;x+=pitch) {
            if (std::abs(x)>1640) continue;
            for (float s:{-1.f,1.f}) {
                const V2 p{x,y+s*14};
                if (owns(cell,p)) stud(g,{p,.012f},0x2f6bff,10,detail);
            }
        }
    }
}

// Vans share the bodies of the city's traffic, in Skyport colours.
void van(Geo g,int detail) {
    if (g.fixture({4.8f,1.9f},2.1f) || g.mesh.fixturesOnly()) return;
    trafficShell(g,{.id=15,.color=0xe4e6e0,.style=1},detail ? 3 : 1);
    g.box({.1f,0,2.13f},{.5f,1.1f,.1f},dark);
    for (float s:{-1.f,1.f}) beacon(g,{.1f,s*.4f,2.23f},.07f,amber,detail);
}

constexpr V2 ConeSize{.42f,.42f}, DollySize{3.3f,1.6f}, UnitSize{2.9f,2.2f};

void place(Geo g,Fixture kind,int variant,int detail) {
    const V2 size=kind==Fixture::Cone ? ConeSize : kind==Fixture::Dolly ? DollySize : UnitSize;
    const float height=kind==Fixture::Cone ? .78f : 1.75f;
    if (g.fixture(size,height,{},kind,variant) || g.mesh.fixturesOnly() || detail>breakaway(kind).detail) return;
    apronPiece(g,kind,variant,detail);
}

// Kit between two stands. The open middle of a passage always stays clear.
void apronBay(Tile& out,const Cell& cell,float x,int index,int detail) {
    const unsigned seed=mixBits(unsigned(index)*2654435u+17u);
    Rng rng{seed};
    auto on=[&](V2 p) {return owns(cell,p);};
    auto spot=[&](V2 p,float yaw) {return at(out,p,yaw);};
    const float south=.5f*Pi;
    switch (index%4) {
    case 0: {
        const V2 p=placed(x-3,4112);
        if (on(p)) tug(spot(p,south),detail);
        for (int i=0;i<4;++i) {
            const V2 q=placed(x-3,4108.2f-3.7f*float(i));
            if (on(q)) place(spot(q,south),Fixture::Dolly,int(rng.next()&3),detail);
        }
        for (int i=0;i<3;++i) {
            const V2 q=placed(x+4.2f,4100+4.4f*float(i));
            if (on(q)) place(spot(q,south),Fixture::Unit,i,detail);
        }
        break;
    }
    case 1: {
        const V2 p=placed(x+1,4113);
        if (on(p)) fuelTruck(spot(p,south),detail);
        const V2 q=placed(x-5,4108);
        if (on(q)) generatorCart(spot(q,south),detail);
        for (float s:{-1.f,1.f}) for (float t:{-1.f,1.f}) {
            const V2 r=p+V2{s*2.4f,t*6};
            if (on(r)) place(spot(r,0),Fixture::Cone,0,detail);
        }
        break;
    }
    case 2: {
        for (int i=0;i<6;++i) {
            const V2 q=placed(x-4+4.f*float(i%3),4102+5.2f*float(i/3));
            if (on(q)) place(spot(q,rng.range(-.05f,.05f)+south),Fixture::Unit,i,detail);
        }
        const V2 p=placed(x+2,4116);
        if (on(p)) beltLoader(spot(p,south),detail);
        break;
    }
    default: {
        const V2 p=placed(x-3.6f,4111),q=placed(x+3.8f,4108);
        if (on(p)) stairTruck(spot(p,south),detail);
        if (on(q)) van(spot(q,south),detail);
        const V2 r=placed(x+3.8f,4115);
        if (on(r)) tug(spot(r,south),detail);
        break;
    }
    }
}

void apron(Tile& out,const Cell& cell,int detail) {
    for (int i=0;i<=int(Stands.size());++i) {
        const float x=i==0 ? Stands[0].nose.x-47.5f : i==int(Stands.size()) ? Stands.back().nose.x+47.5f :
                      .5f*(Stands[std::size_t(i-1)].nose.x+Stands[std::size_t(i)].nose.x);
        // Two lanes come out from under the terminal at x -193.75 and 393.75.
        const float gap=std::abs(x+193.75f)<std::abs(x-393.75f) ? x+193.75f : x-393.75f;
        const bool lane=std::abs(gap)<20;
        const V2 mast=placed(lane ? x-gap+std::copysign(11.f,gap) : x+(i==0 ? -4.f : 0.f),4122);
        if (owns(cell,mast)) floodMast(out,mast,30,detail);
        if (!lane) apronBay(out,cell,x,i,detail);
    }
    for (std::size_t i=0;i<Stands.size();++i) {
        const Stand& stand=Stands[i];
        const Airframe& plane=airframe(stand.craft);
        if (owns(cell,placed(stand.nose.x,4112))) jetBridge(out,int(i),detail);
        // Cones off the wing tips and the nose.
        const float y=stand.nose.y+plane.nose;
        for (float s:{-1.f,1.f}) for (int k=0;k<3;++k) {
            const V2 p{stand.nose.x+s*(plane.halfSpan+1.6f),y+4+2.2f*float(k-1)};
            if (owns(cell,p)) place(at(out,p),Fixture::Cone,0,detail);
        }
        if (stand.flies) continue;
        const V2 p{stand.nose.x+7,stand.nose.y+plane.nose-plane.door.x-2};
        if (stand.craft!=Craft::Swift && owns(cell,p+V2{6,0})) beltLoader(at(out,p+V2{6,0},Pi*.96f),detail);
    }
}

// Stacked freight west of the hangars and beside the airship shed, with room to drive between the rows.
void freightYard(Tile& out,const Cell& cell,int detail) {
    constexpr RGB paints[]{0x2c5d73,0x9b4634,0xc9c6b8,0x3c6b58,0xb98231,0x4a5561};
    constexpr float length=12.2f;
    for (V2 corner:{placed(690,4072),placed(-760,4072)}) for (int row=0;row<4;++row) for (int i=0;i<9;++i) {
        // Pairs of rows stand back to back, and one crossing lane stays open.
        const V2 p=corner+V2{(length+.5f)*float(i)+(i>4 ? 11.f : 0.f),float(row/2)*17+float(row%2)*2.9f};
        const unsigned seed=mixBits(unsigned(row*17+i+(corner.x<0 ? 90 : 0))+7u);
        const int stack=int(seed%4);
        if (!stack || !owns(cell,p)) continue;
        Geo g=at(out,p);
        if (g.fixture({length,2.44f},2.6f*float(stack)) || g.mesh.fixturesOnly()) continue;
        for (int k=0;k<stack;++k)
            container(g.local({(k ? .12f : 0.f)*float(int(seed>>(8+k))%3-1),0,2.6f*float(k)},seed>>(12+k)&1 ? Pi : 0),length,paints[(seed>>(4+3*k))%6],31,{},"SKYPORT CARGO",mixBits(seed+unsigned(k)),detail);
    }
}

// Gantry boards over the roads, read by the traffic heading along their yaw.
void roadBoard(Tile& out,const City& city,const Board& board,int detail) {
    const Hit hit=city.sample(board.road);
    if (!hit.valid()) return;
    const Road& road=city.roads[hit.road];
    const V2 along=dir(board.yaw);
    Geo g{out.mesh,pose({board.road.xy(),hit.p.z},board.yaw)};
    // Posts stand clear of the walk, or on brackets outside the parapet of a deck.
    const float half=road.edgeRadius()+(road.deck==Deck::Ground ? .55f : .62f);
    const float lateral=dot(hit.p.xy()-board.road.xy(),right(along));
    const float beam=8.1f;
    if (g.mesh.layout) {
        for (float s:{-1.f,1.f}) g.fixture({.5f,.5f},beam,{0,lateral+s*half,0});
        return;
    }
    if (g.mesh.loose) return;
    for (float s:{-1.f,1.f}) {
        const float y=lateral+s*half;
        g.beam({0,y,-.6f},{0,y,beam+.4f},.42f,.36f,shellWhite);
        if (detail<2) g.quad({-.22f,y-.04f,.4f},{-.22f,y+.04f,.4f},{-.22f,y+.04f,beam},{-.22f,y-.04f,beam},cyan);
        if (road.deck!=Deck::Ground) g.box({0,y-s*.3f,-.45f},{.9f,1.1f,.35f},frame);
    }
    const V3 a{0,lateral-half,beam},b{0,lateral+half,beam};
    g.beam(a,b,.34f,.34f,shellWhite);
    g.beam(a-Up*1.5f,b-Up*1.5f,.24f,.24f,shellWhite);
    if (!detail) for (int i=0;i<12;++i) {
        const V3 p=lerp(a,b,float(i)/12),q=lerp(a,b,float(i+1)/12);
        g.beam(i%2 ? p : p-Up*1.5f,i%2 ? q-Up*1.5f : q,.1f,.1f,frame);
    }
    // Face towards the driver, over the lanes that run this way (right hand side).
    const bool parking=board.label=="Parking",exit=board.label=="City";
    const RGB field=parking ? 0x1557c8u : exit ? 0x0c7a4au : 0xffb81cu;
    const RGB ink=parking || exit ? 0xffffffu : 0x101418u;
    const float width=std::min(road.oneWay ? 2*road.halfWidth-1 : road.halfWidth-.5f,8.6f);
    const float y=lateral+(road.oneWay ? 0.f : .5f*road.halfWidth),z=beam-.75f;
    g.box({-.22f,y,z},{.3f,width+.3f,2.5f},dark);
    const V3 face{-.38f,y,z};
    g.quad(face+V3{0,-width*.5f,-1.1f},face+V3{0,width*.5f,-1.1f},face+V3{0,width*.5f,1.1f},face+V3{0,-width*.5f,1.1f},lit(field,parking || exit ? .75f : .85f));
    // The label starts beside a plain arrow that points down at the lane.
    const Mat letters=parking || exit ? lit(ink,1.9f) : Mat{ink,.6f};
    const float size=std::min(1.25f,(width-2.3f)/(.68f*float(board.label.size())));
    g.text(face+V3{-.03f,.75f,-.02f},{0,1,0},Up,board.label,size,letters);
    const V3 c=face+V3{-.03f,-width*.5f+1.05f,0};
    g.quad(c+V3{0,-.12f,-.1f},c+V3{0,.12f,-.1f},c+V3{0,.12f,.72f},c+V3{0,-.12f,.72f},letters);
    g.tri(c+V3{0,0,-.75f},c+V3{0,.5f,-.05f},c+V3{0,-.5f,-.05f},letters);
    if (detail<2) {
        g.box(face+V3{-.35f,0,1.35f},{.5f,width,.1f},frame);
        out.lights.push_back({g.frame.point(face+V3{-2.5f,0,-.9f}),field,14,1800,-Up,70});
    }
}

} // namespace

void apronPiece(Geo g,Fixture kind,int variant,int detail) {
    if (kind==Fixture::Cone) {
        const int sides=detail ? 6 : 14;
        g.box({0,0,.025f},{.42f,.42f,.05f},tire);
        g.cone({0,0,.05f},{0,0,.76f},.15f,.032f,{0xff5a1f,.5f,0,.16f},sides);
        for (float z:{.30f,.52f}) {
            const float a=lerp(.15f,.032f,(z-.05f)/.71f)+.006f,b=lerp(.15f,.032f,(z+.05f)/.71f)+.006f;
            g.cone({0,0,z},{0,0,z+.1f},a,b,{0xf2f4f0,.3f,0,.4f},sides,false);
        }
        return;
    }
    if (kind==Fixture::Dolly) {
        constexpr RGB canvas[]{0x2f6f8f,0x9a4a3a,0x4c5a62,0xb58a3c};
        g.box({0,0,.42f},{2.9f,1.5f,.12f},frame);
        g.beam({1.45f,0,.4f},{1.75f,0,.36f},.09f,.09f,dark);
        g.box({0,0,1.72f},{2.8f,1.56f,.07f},{canvas[variant&3],.75f,0,.03f});
        for (float x:{-1.36f,1.36f}) {
            g.box({x,0,1.08f},{.07f,1.5f,1.24f},{tint(canvas[variant&3],.8f),.75f,0,.03f});
        }
        for (float x:{1.f,-1.f}) for (float s:{-1.f,1.f}) g.tube({x,s*.62f-.14f,.22f},{x,s*.62f+.14f,.22f},.22f,tire,8);
        Rng rng{unsigned(variant)*97u+5u};
        constexpr RGB bags[]{0x8a3b34,0x2d4f66,0x333842,0xa77f3e,0x57704d,0xb7b2a6};
        for (int i=0;i<(detail ? 4 : 11);++i) {
            const V3 size{rng.range(.55f,.8f),rng.range(.36f,.5f),rng.range(.26f,.36f)};
            g.box({rng.range(-.9f,.9f),rng.range(-.4f,.4f),.66f+.3f*float(i%3)},size,{bags[rng.index(6)],.5f,.06f,.04f},rng.range(-.3f,.3f));
        }
        return;
    }
    // Aluminium air cargo unit with one chamfered shoulder.
    const Mat sheet{0xb9c2c5,.34f,.55f,0,Surface::Metal};
    constexpr float x=1.4f,y=1.05f,top=1.72f;
    const V3 low[]{{-x,-y,.1f},{x,-y,.1f},{x,y,.1f},{-x,y,.1f}},high[]{{-x,-y,top},{x-.55f,-y,top},{x-.55f,y,top},{-x,y,top}};
    const V3 knee[]{{x,-y,.95f},{x,y,.95f}};
    g.quad(low[0],low[1],knee[0],{-x,-y,.95f},sheet,{1.4f,.45f});
    g.quad({-x,-y,.95f},knee[0],high[1],high[0],sheet,{1.4f,.4f});
    g.quad(low[2],low[3],{-x,y,.95f},knee[1],sheet,{1.4f,.45f});
    g.quad(knee[1],{-x,y,.95f},high[3],high[2],sheet,{1.4f,.4f});
    g.quad(low[1],low[2],knee[1],knee[0],sheet,{1,.45f});
    g.quad(knee[0],knee[1],high[2],high[1],sheet,{1,.45f});
    g.quad(low[3],low[0],high[0],high[3],sheet,{1,.8f});
    g.quad(high[0],high[1],high[2],high[3],sheet,{1.2f,1});
    g.box({0,0,.05f},{2.9f,2.2f,.1f},frame);
    if (detail) return;
    for (float s:{-1.f,1.f}) {
        g.box({0,s*1.06f,.95f},{2.8f,.04f,.08f},frame);
        for (float u:{-1.36f,-.45f,.45f}) g.box({u,s*1.06f,.9f},{.07f,.05f,1.62f},frame);
        const std::string label="SKP "+std::to_string(2040+variant*37);
        g.text({-.1f,s*1.09f,1.25f},s<0 ? North : South,Up,label,.3f,{0x1a2a33,.6f});
    }
    g.quad({-1.42f,.7f,.4f},{-1.42f,-.7f,.4f},{-1.42f,-.7f,1.5f},{-1.42f,.7f,1.5f},{variant%2 ? 0x2f6f8fu : 0xb5642fu,.7f,0,.03f});
}

void airsideGeometry(Tile& out,const City& city,const Cell& cell,int detail) {
    if (owns(cell,Tower.center)) tower(out,detail);
    for (int i=0;i<int(Hangars.size());++i) if (owns(cell,Hangars[std::size_t(i)].center)) hangar(out,i,detail);
    constexpr V2 marker=Hangars[2].center+V2{14.5f,-Hangars[2].half.y-35};
    if (owns(cell,marker)) hangarMarker(at(out,marker),detail);
    airshipShed(out,cell,detail);
    for (V2 mast:Masts) if (owns(cell,mast)) mooringMast(out,mast,detail);
    apron(out,cell,detail);
    freightYard(out,cell,detail);
    for (const Board& board:Boards) if (owns(cell,board.road.xy())) roadBoard(out,city,board,detail);
    if (skyport::RotorcraftEnabled) padLights(out,cell,detail);
    runwayLights(out,cell,detail);
}

} // namespace night
