#include "NSMesh.h"

namespace night {
namespace {

constexpr Mat castIron{0x39434a,.51f,.58f,0,Surface::Metal};
constexpr Mat zinc{0x98a5a6,.38f,.65f,0,Surface::Metal};
constexpr Mat recess{0x151c22,.72f};

// The alley frame stays horizontal. Each piece of equipment gets its own datum.
Geo atGrade(Geo g,const City& city,V2 p,float yaw=0) {
    V3 world=g.frame.point({p,0});
    world.z=city.landHeight(world.xy());
    return {g.mesh,pose(world,heading(g.frame.x.xy())+yaw)};
}

void alleyPaving(Geo g,const City& city,V2 size,V2 bay,float width,bool freight,Rng rng,int detail) {
    const RGB color=freight ? 0x888887 : 0x828a94;
    groundPatch(g,city,{},size,{color,.54f,0,0,Surface::Asphalt},5.f);
    const float side=bay.y>0 ? 1.f : -1.f;
    const float drain=-1.35f*side;
    groundPatch(g,city,{0,drain},{size.x,.17f},castIron,1.4f,.009f);
    if (detail) return;

    // Tire wear stretches farther along one wheel path than the other.
    const Mat worn{tint(color,.78f),.46f,0,0,Surface::Asphalt};
    for (float wheel:{-.76f,.76f}) {
        float run=rng.range(4.1f,10.2f);
        groundPatch(g,city,{(size.x-run)*.5f-.12f,wheel},{run,.19f},worn,5.f,.009f);
    }
    float grate=rng.range(3.7f,5.5f);
    groundPatch(g,city,{grate,drain},{1.12f,.33f},recess,1.f,.011f);
    for (int bar=-4;bar<=4;++bar)
        groundPatch(g,city,{grate+bar*.12f,drain},{.051f,.32f},zinc,1.f,.014f);
    const V2 hatch{rng.range(-2.8f,2.7f),rng.range(-.14f,.14f)};
    groundPatch(g,city,hatch,{.86f,.68f},recess,1.f,.009f);
    for (float end:{-1.f,1.f}) {
        groundPatch(g,city,hatch+V2{end*.205f,0},{.39f,.62f},castIron,.86f,.011f);
        groundPatch(g,city,hatch+V2{end*.13f,0},{.04f,.14f},recess,1.f,.014f);
    }

    const Mat paint{freight ? 0xe2a847u : 0xbdc5c0u,.59f,0,0,Surface::Marking};
    for (float end:{-1.f,1.f}) {
        const float x=bay.x+end*(width*.5f+.23f);
        groundPatch(g,city,{x,side*1.71f},{.078f,.85f},paint,1.f,.009f);
        groundPatch(g,city,{x-end*.209f,side*1.324f},{.34f,.078f},paint,1.f,.009f);
    }
}

// Look across the lane for the side wall of a real shop or flat. Stay
// behind both street corners and leave open yards free of overhead wires.
void serviceLine(Geo g,const City& city,Zone zone,float roof,bool freight,int detail) {
    const bool wash=zone==Zone::Lantern || zone==Zone::Northline;
    if (!wash && !freight) return;
    const V2 origin=g.frame.origin.xy(),across=g.frame.x.xy();
    const int cx=cellCoord(origin.x),cy=cellCoord(origin.y);
    float span=0,anchor=0;
    for (int y=cy-1;y<=cy+1;++y) for (int x=cx-1;x<=cx+1;++x) {
        auto cell=city.cells.find(cellKey(x,y));
        if (cell==city.cells.end()) continue;
        for (int id:cell->second.lots) {
            const Lot& wall=city.lots[id];
            if (wall.zone!=zone || wall.landmark!=Landmark::None || wall.height<9) continue;
            const V2 axis=dir(wall.yaw),delta=wall.base.xy()-origin;
            if (std::abs(dot(axis,across))>.04f) continue;
            const float normal=cross(axis,across);
            const float reach=(cross(axis,delta)-std::copysign(wall.size.y*.5f,normal))/normal;
            if (reach<5 || reach>8.4f || (span && reach>=span)) continue;
            if (std::abs(dot(delta-across*reach,axis))>wall.size.x*.5f-2.4f) continue;
            span=reach;
            anchor=wall.base.z-g.frame.origin.z+4.72f; // Solid lintel below the upstairs windows.
        }
    }
    if (!span) return;
    // The hoist sits on the solid return. Run the far eye through the
    // recessed cladding and keep the lowest hem above delivery vans.
    const float high=wash ? 5.94f : 5.25f;
    g.box({0,0,(roof+high)*.5f},{.102f,.102f,high-roof+.12f},castIron);
    auto line=[&](float t) {return V3{t*span,0,lerp(high,anchor,t)-1.12f*t*(1-t)};};
    for (int i=0;i<4;++i)
        g.tube(line(i*.25f),line((i+1)*.25f),wash ? .014f : .027f,recess,3,false);
    g.box(line(1)+V3{.38f,0,0},{.86f,.14f,.14f},castIron);
    if (!detail) {
        g.box({0,0,high},{.19f,.14f,.17f},zinc);
        g.box({0,0,roof+.17f},{.17f,.17f,.34f},castIron);
    }
    if (!wash) return;
    // Each folded length of laundry hangs on one straight run of rope.
    for (int i=0;i<3;++i) {
        const V3 start=line(.25f*(i+1)),finish=line(.25f*(i+2));
        const float width=i==1 ? .94f : .68f;
        const float drop=i==1 ? 1.12f : i ? .58f : .79f;
        const Mat linen{i==1 ? 0xd4cbb4u : i ? 0x956458u : 0x748a97u,.92f};
        const V3 a=lerp(start,finish,.07f),b=lerp(start,finish,.07f+width*4/span);
        const int folds=detail ? 1 : 4;
        auto hem=[&](int k) {
            float t=float(k)/folds;
            return lerp(a,b,t)+V3{.04f*t,.10f+(k%2)*.072f,-drop+.06f*t};
        };
        for (int k=0;k<folds;++k) {
            V3 l=lerp(a,b,float(k)/folds),r=lerp(a,b,float(k+1)/folds);
            V3 p=hem(k),q=hem(k+1);
            g.quad(l,r,q,p,linen);
            g.quad(p,q,r,l,linen);
        }
    }
}

// +X faces the passage. The cabinet and the taller return share a rain hood.
void serviceCabinet(Geo g,const City& city,Zone zone,float wing,float width,float h,Mat enamel,
                    bool lockers,Mat lamp,bool freight,int detail) {
    const float half=width*.5f,run=std::abs(wing),end=wing>0 ? 1.f : -1.f;
    const float roof=freight ? 3.58f : lockers ? 3.26f : 3.14f;
    Geo wall=atGrade(g,city,{0,end*(half+run*.5f)});
    const float rise=roof+g.frame.origin.z-wall.frame.origin.z;
    g.fixture({.54f,width},h);
    if (wall.fixture({.48f,run},rise)) return;
    if (detail==2) {
        g.box({0,wing*.5f,roof*.5f-.06f},{.54f,width+run,roof+.12f},enamel);
        return;
    }
    const bool market=zone==Zone::Lantern;
    const Mat finish=freight ? zinc : Mat{market ? 0x955c46u : zone==Zone::Northline ? 0xb09979u : 0x899397u,
                                     .82f,0,0,Surface::Concrete};
    wall.box({0,0,rise*.5f-.04f},{.48f,run,rise+.08f},finish);
    g.box({-.16f,0,(roof+h)*.5f},{.15f,width,roof-h},finish);
    g.box({.14f,wing*.5f,roof+.064f},{.94f,width+run+.26f,.13f},castIron);
    serviceLine(wall,city,zone,rise+.12f,freight,detail);
    const float bottom=detail ? -.06f : .07f;
    g.box({0,0,(h+bottom-.07f)*.5f},{.54f,width,h-.07f-bottom},enamel);
    if (!detail) g.box({0,0,.008f},{.50f,width-.04f,.14f},castIron);
    g.box({0,0,h-.04f},{.62f,width,.08f},castIron);
    auto facePanel=[](Geo face,float x,float y,float z,float w,float height,Mat m) {
        float l=y-w*.5f,r=y+w*.5f,b=z-height*.5f,t=z+height*.5f;
        face.quad({x,l,b},{x,r,b},{x,r,t},{x,l,t},m,{w/1.6f,height/1.6f});
    };
    auto panel=[&](float x,float y,float z,float w,float height,Mat m) {
        facePanel(g,x,y,z,w,height,m);
    };
    const float opening=run-.19f;
    Geo inside=g.local({0,-end*half,0},-end*Pi*.5f);
    facePanel(wall,.244f,0,1.21f,opening,2.14f,recess);
    facePanel(wall,.25f,0,1.21f,opening-.07f,2.06f,enamel);
    Geo outside=wall.local({0,end*run*.5f,0},end*Pi*.5f);
    if (market) {
        // Continue the six-foot flood line around the corner of the intake.
        facePanel(wall,.259f,0,1.84f,run,.12f,0x386989);
        facePanel(outside,.005f,0,1.84f,.48f,.12f,0x386989);
        if (lockers) {
            panel(.285f,0,1.84f,width,.12f,0x386989);
            facePanel(inside,.005f,0,1.84f,.54f,.12f,0x386989);
        }
    }
    // The extractor spans the shutter and the adjacent locker above head height.
    const float vent=roof-2.76f;
    facePanel(wall,.245f,0,rise-.24f-vent*.5f,opening,vent,recess);
    facePanel(g,-.08f,0,2.52f+vent*.5f,width-.18f,vent,recess);
    if (!detail) {
        const int vanes=freight ? 5 : 3;
        for (int i=0;i<vanes;++i) {
            float z=2.52f+vent*(i+.5f)/vanes;
            facePanel(wall,.255f,0,z+rise-roof,opening,.084f,castIron);
            facePanel(g,-.07f,0,z,width-.18f,.084f,castIron);
        }
        facePanel(wall,.256f,0,.32f,opening-.07f,.28f,castIron);
        facePanel(wall,.256f,0,2.06f,opening-.13f,.22f,recess);
        for (float z:{2.01f,2.08f,2.15f}) facePanel(wall,.262f,0,z,opening-.13f,.03f,zinc);
        if (freight) {
            // The co-op mark survives on the cold stores and ferry workshops.
            if (zone!=Zone::Breakwater) {
                constexpr Mat chalk{0xddd2b9,.67f,0,0,Surface::Marking};
                facePanel(wall,.259f,0,1.28f,.32f,.055f,chalk);
                facePanel(wall,.259f,.035f,1.55f,.25f,.055f,chalk);
                for (float y:{-.132f,.132f}) facePanel(wall,.259f,y,1.415f,.055f,.215f,chalk);
            }
            for (int i=0;i<7;++i) facePanel(wall,.254f,0,.54f+i*.21f,opening-.07f,.019f,castIron);
            wall.box({.272f,0,.61f},{.05f,opening*.52f,.05f},zinc);
        } else {
            wall.box({.275f,end*(opening*.5f-.12f),1.08f},{.061f,.04f,.32f},zinc);
            wall.box({.268f,0,2.35f},{.072f,.28f,.12f},castIron);
        }
        // Folded flashing and a knee brace under the cantilever.
        g.box({.607f,wing*.5f,roof+.046f},{.045f,width+run+.27f,.15f},enamel);
        wall.beam({.22f,end*(run*.5f-.05f),rise-.31f},{.56f,end*(run*.5f-.05f),rise},.066f,.06f,castIron);
    }
    panel(.274f,0,h-.15f,width-.18f,.073f,lamp);
    // The narrow end is what a driver sees first.
    auto endLight=[&](Geo face,float z) {
        if (!detail) facePanel(face,.004f,0,z,.38f,.15f,castIron);
        facePanel(face,.008f,0,z,.308f,.07f,lamp);
    };
    endLight(inside,market && lockers ? 1.56f : h-.315f);
    endLight(outside,2.17f);
    if (detail) return;
    panel(.273f,0,h*.5f-.065f,width-.10f,h-.36f,recess);
    for (float side:{-1.f,1.f}) {
        const float y=side*(half-.055f)*.5f;
        int rows=lockers ? (side<0 ? 3 : 4) : 1;
        float step=(h-.36f)/rows;
        for (int i=0;i<rows;++i) {
            float z=.115f+(i+.5f)*step;
            panel(.278f,y,z,half-.076f,step-.019f,enamel);
            panel(.282f,side*.092f,z,.085f,.036f,recess);
        }
        if (!lockers) {
            panel(.282f,y,.37f,half-.18f,.32f,recess);
            for (int slat=0;slat<5;++slat) {
                float z=.234f+.059f*slat;
                float span=(half-.18f)*.5f;
                g.quad({.301f,y-span,z},{.301f,y+span,z},{.28f,y+span,z+.039f},{.28f,y-span,z+.039f},zinc);
            }
            g.box({.294f,side*.073f,h*.5f-.08f},{.034f,.031f,.17f},zinc);
        }
    }
}

// Low impact rail or a district heating loop with a shutoff lever.
void serviceLoop(Geo g,const City& city,float span,bool pipe,int detail) {
    const float radius=pipe ? .085f : .051f;
    const float h=pipe ? .69f : .89f;
    if (g.fixture({span+2*radius,2*radius},h+radius) || detail==2) return;
    const Mat finish=pipe ? zinc : Mat{0xd79c40,.46f,.36f,0,Surface::Metal};
    const int sides=detail ? 4 : 6;
    for (float end:{-.5f,.5f}) {
        const float x=end*span;
        const float floor=city.landHeight(g.frame.point({x,0,0}).xy())-g.frame.origin.z;
        g.tube({x,0,floor-.01f},{x,0,h},radius,finish,sides,false);
        if (!detail) {
            g.cone({x,0,floor-.012f},{x,0,floor+.115f},radius*1.35f,radius,castIron,6,false);
            g.tube({x,0,h-.27f},{x,0,h-.17f},radius+.005f,pipe ? steel(0x955743) : recess,6,false);
        }
    }
    const float run=span*.5f+radius;
    g.tube({-run,0,h},{run,0,h},radius,finish,sides);
    if (!detail && pipe) {
        g.tube({-.085f,0,h},{.085f,0,h},.115f,steel(0xb98849),6);
        g.box({0,0,h+.13f},{.054f,.054f,.09f},castIron);
        g.box({.09f,0,h+.18f},{.26f,.049f,.036f},steel(0xc74631));
    }
}

void collectionBin(Geo g,RGB color,int detail) {
    if (g.fixture({.67f,.54f},1.04f) || detail==2) return;
    const Mat body{color,.62f};
    if (detail) {
        g.box({0,0,.50f},{.67f,.54f,1.08f},body);
        return;
    }
    for (float end:{-1.f,1.f}) {
        Geo shell=g.local({},end>0 ? 0.f : Pi);
        shell.quad({.29f,-.22f,-.03f},{.29f,.22f,-.03f},{.335f,.27f,.96f},{.335f,-.27f,.96f},body);
        shell.quad({.29f,.22f,-.03f},{-.29f,.22f,-.03f},{-.335f,.27f,.96f},{.335f,.27f,.96f},body);
        Geo face=shell.local({0,.22f,.64f},Pi*.5f);
        face.quad({.036f,-.105f,0},{.036f,.105f,0},{.044f,.105f,.15f},{.044f,-.105f,.15f},{0xd5d2ba,.71f});
        face.quad({.044f,-.09f,.095f},{.044f,.09f,.095f},{.046f,.09f,.135f},{.046f,-.09f,.135f},body);
    }
    g.box({0,0,.995f},{.71f,.59f,.09f},rubber());
    g.box({-.31f,0,1.044f},{.068f,.40f,.055f},zinc);
    g.box({.32f,0,.953f},{.13f,.24f,.064f},body);
}

void cableReel(Geo g,const City& city,int detail) {
    if (g.fixture({.84f,.54f},.84f) || detail==2) return;
    const Mat timber{0xb18456,.77f};
    if (detail) {
        g.tube({0,-.27f,.42f},{0,.27f,.42f},.42f,timber,8);
        return;
    }
    g.tube({0,-.24f,.42f},{0,.24f,.42f},.34f,rubber(),12,false);
    for (float side:{-1.f,1.f}) {
        Geo rim=atGrade(g,city,{0,side*.247f});
        rim.tube({0,-.026f,.424f},{0,.026f,.424f},.42f,timber,12);
        rim.tube({0,side*.024f,.424f},{0,side*.034f,.424f},.111f,castIron,8);
        rim.tube({0,side*.033f,.424f},{0,side*.038f,.424f},.06f,recess,6);
    }
}

void kickScooter(Geo g,const City& city,Mat paint,int detail) {
    Geo front=atGrade(g,city,{.43f,0});
    const bool layout=g.fixture({1.10f,.16f},.20f);
    atGrade(g,city,{.365f,0}).fixture({.17f,.086f},1.13f);
    if (layout || detail==2) return;
    const float dz=front.frame.origin.z-g.frame.origin.z;
    const float rear=city.landHeight(g.frame.point({-.43f,0,0}).xy())-g.frame.origin.z;
    g.beam({-.43f,0,rear+.106f},{.43f,0,dz+.106f},.16f,.067f,castIron);
    front.tube({0,0,.116f},{-.136f,0,1.108f},.042f,paint,detail ? 4 : 7,false);
    front.tube({-.136f,-.255f,1.108f},{-.136f,.255f,1.108f},.025f,recess,detail ? 4 : 6,false);
    for (float x:{-.43f,.43f}) {
        Geo wheel=atGrade(g,city,{x,0});
        wheel.tube({0,-.041f,.126f},{0,.041f,.126f},.12f,rubber(),detail ? 4 : 12);
        if (!detail) wheel.tube({0,-.047f,.126f},{0,.047f,.126f},.069f,zinc,8);
    }
    if (detail) return;
    g.beam({-.27f,0,rear+.147f},{.22f,0,dz+.147f},.146f,.03f,paint);
    const V2 foot{-.19f,.17f};
    float floor=city.landHeight(g.frame.point({foot,0}).xy())-g.frame.origin.z;
    g.beam({-.13f,0,.108f},{foot,floor+.006f},.022f,.022f,castIron);
    front.box({-.121f,0,1.036f},{.093f,.115f,.10f},castIron);
}

} // namespace

void alleyGeometry(Tile& out,const City& city,const Lot& lot,int detail) {
    Geo g{out.mesh,pose(lot.base,lot.yaw)};
    const auto key=[](float v){return mixBits(static_cast<unsigned>(std::lround(v*10)));};
    Rng rng{lot.seed^key(lot.base.x)^mixBits(key(lot.base.y))};
    const bool freight=lot.zone==Zone::Kiln || lot.zone==Zone::Breakwater || lot.zone==Zone::WestQuay;
    const bool lockers=!freight && rng.index(3)!=0;
    const bool pipe=freight ? rng.index(4)!=0 : rng.index(5)==0;
    const float side=rng.index(2) ? 1.f : -1.f;
    const float front=rng.range(2.5f,4.82f),rear=rng.range(-4.82f,-1.48f);
    const bool swap=rng.index(2)!=0;
    const V2 bay{swap ? front : rear,side*1.85f};
    const float width=lockers ? 1.64f : rng.range(1.12f,1.59f);
    const float height=lockers ? 2.12f : rng.range(1.38f,1.96f);
    const RGB paint=lot.zone==Zone::Helix ? 0x367377 : lot.zone==Zone::Lantern ? 0x98463b :
                    freight ? 0x547080 : 0x4a5363;
    const RGB light=lot.zone==Zone::Helix ? 0x8ce6ed : freight ? 0xffc575 : 0xffe8c6;
    const Mat lamp=lockers || rng.index(3) ? lit(light,2.1f) : Mat{0xb2b6aa,.44f};
    const Mat enamel{mixColor(paint,0xb5bebf,rng.range(.03f,.46f)),.48f,.36f,0,Surface::Metal};
    // Extend away from the staff position, into the unused end of the service strip.
    const float extra=std::min(freight ? 1.96f : lockers ? 1.58f : 1.22f,
                               lot.size.x*.5f-std::abs(bay.x)-width*.5f-.32f);
    const float wing=swap ? extra : -extra;
    if (!out.mesh.layout && detail<2)
        alleyPaving(g,city,lot.size,bay+V2{wing*.5f,0},width+extra,freight,rng,detail);
    serviceCabinet(atGrade(g,city,bay,-side*Pi*.5f),city,lot.zone,wing*side,width,height,
                   enamel,lockers,lamp,freight,detail);
    const float span=rng.range(1.42f,2.64f);
    const float offset=pipe ? -side : (rng.index(2) ? side : -side);
    serviceLoop(atGrade(g,city,{swap ? rear : front,offset*1.85f}),city,span,pipe,detail);

    const int item=rng.index(5);
    V2 p{rng.range(-4.86f,-2.f),-bay.y};
    if (swap) p.x=rng.range(1.95f,4.86f);
    if (freight && item<3) cableReel(atGrade(g,city,p),city,detail);
    else if (!freight && item<2) kickScooter(atGrade(g,city,p,rng.index(2) ? Pi : 0.f),city,enamel,detail);
    else {
        collectionBin(atGrade(g,city,p),rng.index(2) ? 0x326259 : 0x404b56,detail);
        if (item==4) collectionBin(atGrade(g,city,p+V2{.83f,0}),0x35658b,detail);
    }
}

} // namespace night
