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

void hatch(Geo g,const City& city,V2 p) {
    groundPatch(g,city,p,{.86f,.68f},recess,1.f,.009f);
    for (float end:{-1.f,1.f}) {
        groundPatch(g,city,p+V2{end*.205f,0},{.39f,.62f},castIron,.86f,.011f);
        groundPatch(g,city,p+V2{end*.13f,0},{.04f,.14f},recess,1.f,.014f);
    }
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
    const float along=rng.range(-2.8f,2.7f);
    hatch(g,city,{along,rng.range(-.14f,.14f)});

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

// Only the wider returns can open for collection. Keep the whole alley
// outside the launch approaches, including its half diagonal.
bool openHatch(const Lot& lot,float run) {
    if (run<1.32f) return false;
    const unsigned shift=mixBits(lot.seed);
    const bool active=(lot.zone==Zone::Lantern && shift%3==0)
        || (lot.zone==Zone::WestQuay && shift%4==0)
        || (lot.zone==Zone::Kiln && shift%5==0)
        || (lot.zone==Zone::Northline && lot.base.x<800 && shift%4!=0);
    if (!active) return false;
    for (const Jump& jump:Jumps) {
        const V2 d=lot.base.xy()-jump.toe.xy();
        if (len2(d-jump.direction*clamp(dot(d,jump.direction),0.f,jump.length))<197.f*197.f) return false;
    }
    return true;
}

void facePanel(Geo face,float x,float y,float z,float w,float height,Mat m) {
    float l=y-w*.5f,r=y+w*.5f,b=z-height*.5f,t=z+height*.5f;
    face.quad({x,l,b},{x,r,b},{x,r,t},{x,l,t},m,{w/1.6f,height/1.6f});
}

// Open on the end as well as the lane so drivers see into the rack on
// approach. Every hanging piece is rigged inside the original 48 cm return.
void collectionHatch(Geo wall,const Lot& lot,float run,float rise,float end,Mat finish,int detail) {
    const float half=run*.5f;
    const bool market=lot.zone==Zone::Lantern,tiles=lot.zone==Zone::Kiln;
    const Mat light=lit(tiles ? 0xff9452 : market ? 0xffcb80 : 0xd1e7ea,2.35f);
    if (detail) {
        // Beyond the approach, bake the stock down to its broad color shapes.
        wall.box({-.008f,0,rise*.5f-.04f},{.464f,run,rise+.08f},finish);
        facePanel(wall,.228f,0,1.57f,run-.14f,1.5f,recess);
        facePanel(wall.local({0,end*half,0},end*Pi*.5f),.005f,0,1.57f,.34f,1.5f,recess);
        facePanel(wall,.233f,0,2.29f,run-.14f,.06f,light);
        if (market) facePanel(wall,.233f,0,1.84f,run,.12f,0x386989);
    } else {
        wall.box({-.004f,0,.37f},{.472f,run,.90f},finish);
        wall.box({0,0,(rise+2.32f)*.5f},{.48f,run,rise-2.32f},finish);
        wall.box({-.205f,0,1.57f},{.07f,run,1.50f},recess);
        wall.box({.031f,-end*(half-.035f),1.57f},{.402f,.07f,1.50f},castIron);
        wall.box({.197f,end*(half-.035f),1.57f},{.07f,.07f,1.50f},castIron);
        wall.box({-.075f,0,2.29f},{.11f,run-.14f,.06f},light);
        if (market) {
            facePanel(wall,-.165f,0,1.84f,run-.14f,.12f,0x386989);
            for (float sign:{-1.f,1.f}) facePanel(wall,.237f,sign*(half-.035f),1.84f,.07f,.12f,0x386989);
        }
        facePanel(wall,.237f,0,.78f,run,.067f,zinc);
        facePanel(wall,.237f,0,.24f,run-.18f,.055f,castIron);
    }

    Rng stock{lot.seed};
    if (tiles) {
        // Kiln's black roof tiles dry on edge between the tray rails.
        const Mat clay{0x423c40,.25f,.16f},terracotta{0xa0593a,.79f};
        for (int row=0;row<2;++row) {
            const float shelf=.82f+row*.65f;
            const float start=-half+.16f;
            const int count=stock.index(3)+3;
            if (detail) {
                facePanel(wall,.233f,0,shelf+.045f,run-.14f,.09f,terracotta);
                facePanel(wall,.233f,start+.07f*count,shelf+.31f,.14f*count,.44f,clay);
                continue;
            }
            wall.box({.035f,0,shelf+.045f},{.39f,run-.14f,.09f},terracotta);
            for (int i=0;i<count;++i) {
                Geo tile=wall.local({.035f,start+.14f*i,shelf+.09f},0,0,.22f);
                tile.box({0,0,.21f},{.33f,.055f,.43f},clay);
                facePanel(tile,.17f,0,.40f,.055f,.04f,terracotta);
            }
            facePanel(wall,.235f,half-.22f,shelf+.045f,.18f,.068f,light);
        }
    } else if (market) {
        // Two bellied jars and a shorter dipping bowl, open at the lip.
        for (int i=-1;i<=1;++i) {
            const float h=i ? stock.range(.34f,.62f) : .17f;
            const Mat glaze=i ? Mat{stock.index(2) ? 0xb5633du : 0x52848au,.25f} : Mat{0xe8cfa0,.38f};
            const float y=i*run*.29f;
            if (detail) {
                facePanel(wall,.233f,y,.82f+h*.5f,.30f,h,glaze);
                continue;
            }
            Geo jar=wall.local({.034f,y,.82f});
            const float lip=i ? .092f : .166f;
            jar.cone({},{0,0,h*.65f},.103f,.17f,glaze,8,false);
            jar.cone({0,0,h*.65f},{0,0,h},.17f,lip,glaze,8,false);
            jar.cone({0,0,h},{0,0,h+.025f},lip,lip+.012f,glaze,8,false);
            auto rim=[&](int k) {return V3{dir((k%8)*Tau/8)*(lip+.012f),h+.025f};};
            for (int k=0;k<8;++k) jar.tri({0,0,h-.085f},rim(k),rim(k+1),recess);
        }
    } else if (lot.zone==Zone::WestQuay) {
        // Marker floats hang by their eyes, reflective collars at different heights.
        for (int i=-1;i<=1;++i) {
            const float y=i*run*.28f,z=stock.range(1.15f,1.59f);
            const Mat body=i ? Mat{0xe25530,.53f} : Mat{0xd4aa42,.46f};
            if (detail) {
                facePanel(wall,.233f,y,(z+2.26f)*.5f,.025f,2.26f-z,zinc);
                facePanel(wall,.238f,y,z,.27f,.51f,body);
                continue;
            }
            Geo buoy=wall.local({.035f,y,z});
            buoy.tube({0,0,.265f},{0,0,2.32f-z},.016f,zinc,3,false);
            buoy.cone({0,0,-.29f},{0,0,-.09f},0,.16f,body,7,false);
            buoy.tube({0,0,-.09f},{0,0,.01f},.16f,0xe7dec9,7,false);
            buoy.cone({0,0,.01f},{0,0,.21f},.16f,.103f,body,7,false);
            buoy.cone({0,0,.21f},{0,0,.30f},.103f,.018f,castIron,7,false);
        }
    } else {
        // The print shops west of the station hang pairs of wet proofs by
        // the unprinted margin. The bottom edge curls towards the passage.
        const Mat paper{0xe9d9b1,.85f},ink{stock.index(2) ? 0xb54732u : 0x286883u,.82f};
        const float span=half-.035f;
        for (float sign:{-1.f,1.f}) {
            if (detail) {
                facePanel(wall,.233f,sign*span*.5f,2.13f,span,.026f,zinc);
                facePanel(wall,.233f,sign*span*.5f,1.76f,.44f,.72f,paper);
                facePanel(wall,.238f,sign*span*.5f,1.78f,.26f,.30f,ink);
                continue;
            }
            wall.tube({.19f,0,2.09f},{.19f,sign*span,2.15f},.014f,zinc,3,false);
            Geo sheet=wall.local({.19f,sign*span*.5f,2.09f},0,0,-sign*std::atan(.06f/span));
            for (float edge:{-.22f,.22f}) {
                sheet.quad({0,-edge,-.59f},{0,edge,-.59f},{0,edge,0},{0,-edge,0},paper);
                sheet.quad({0,-edge,-.59f},{.035f,-edge,-.70f},{.035f,edge,-.70f},{0,edge,-.59f},paper);
            }
            sheet.box({0,0,.014f},{.032f,.062f,.09f},castIron);
            sheet.tri({.005f,-.17f,-.51f},{.005f,.17f,-.51f},{.005f,.10f,-.13f},ink);
            facePanel(sheet,.006f,0,-.54f,.34f,.022f,castIron);
            facePanel(sheet,.006f,-.10f,-.11f,.14f,.035f,ink);
        }
    }
}

// +X faces the passage. The cabinet and the taller return share a rain hood.
void serviceCabinet(Geo g,const City& city,const Lot& lot,float wing,float width,float h,Mat enamel,
                    bool lockers,Mat lamp,bool freight,int detail) {
    const float half=width*.5f,run=std::abs(wing),end=wing>0 ? 1.f : -1.f;
    const float roof=freight ? 3.58f : lockers ? 3.26f : 3.14f;
    Geo wall=atGrade(g,city,{0,end*(half+run*.5f)});
    const float rise=roof+g.frame.origin.z-wall.frame.origin.z;
    g.fixture({.54f,width},h);
    g.roof({.14f,wing*.5f,roof+.064f},{.94f,width+run+.26f,.13f});
    if (wall.fixture({.48f,run},rise)) return;
    if (detail==2) {
        g.box({0,wing*.5f,roof*.5f-.06f},{.54f,width+run,roof+.12f},enamel);
        return;
    }
    const Zone zone=lot.zone;
    const bool market=zone==Zone::Lantern;
    const Mat finish=freight ? zinc : Mat{market ? 0x955c46u : zone==Zone::Northline ? 0xb09979u : 0x899397u,
                                     .82f,0,0,Surface::Concrete};
    const bool open=openHatch(lot,run);
    // Leave a centimetre for the lamp on the exposed end.
    const float inset=open ? .012f : 0.f;
    if (open) collectionHatch(wall.local({0,-end*inset*.5f,0}),lot,run-inset,rise,end,finish,detail);
    else wall.box({0,0,rise*.5f-.04f},{.48f,run,rise+.08f},finish);
    g.box({-.16f,0,(roof+h)*.5f},{.15f,width,roof-h},finish);
    g.box({.14f,wing*.5f,roof+.064f},{.94f,width+run+.26f,.13f},castIron);
    serviceLine(wall,city,zone,rise+.12f,freight,detail);
    const float bottom=detail ? -.06f : .07f;
    g.box({0,0,(h+bottom-.07f)*.5f},{.54f,width,h-.07f-bottom},enamel);
    if (!detail) g.box({0,0,.008f},{.50f,width-.04f,.14f},castIron);
    g.box({0,0,h-.04f},{.62f,width,.08f},castIron);
    auto panel=[&](float x,float y,float z,float w,float height,Mat m) {
        facePanel(g,x,y,z,w,height,m);
    };
    const float opening=run-.19f;
    Geo inside=g.local({0,-end*half,0},-end*Pi*.5f);
    if (!open) {
        facePanel(wall,.244f,0,1.21f,opening,2.14f,recess);
        facePanel(wall,.25f,0,1.21f,opening-.07f,2.06f,enamel);
    }
    Geo outside=wall.local({0,end*(run*.5f-inset),0},end*Pi*.5f);
    if (market) {
        // Continue the six-foot flood line around the corner of the intake.
        if (!open) {
            facePanel(wall,.259f,0,1.84f,run,.12f,0x386989);
            facePanel(outside,.005f,0,1.84f,.48f,.12f,0x386989);
        }
        if (lockers) {
            panel(.285f,0,1.84f,width,.12f,0x386989);
            facePanel(inside,.005f,0,1.84f,.54f,.12f,0x386989);
        }
    }
    // The extractor spans the shutter and the adjacent locker above head height.
    const float vent=roof-2.76f;
    const float ventFace=open && detail ? .229f : .245f;
    facePanel(wall,ventFace,0,rise-.24f-vent*.5f,opening,vent,recess);
    facePanel(g,-.08f,0,2.52f+vent*.5f,width-.18f,vent,recess);
    if (!detail) {
        const int vanes=freight ? 5 : 3;
        for (int i=0;i<vanes;++i) {
            float z=2.52f+vent*(i+.5f)/vanes;
            facePanel(wall,.255f,0,z+rise-roof,opening,.084f,castIron);
            facePanel(g,-.07f,0,z,width-.18f,.084f,castIron);
        }
        if (!open) {
            facePanel(wall,.256f,0,.32f,opening-.07f,.28f,castIron);
            facePanel(wall,.256f,0,2.06f,opening-.13f,.22f,recess);
            for (float z:{2.01f,2.08f,2.15f}) facePanel(wall,.262f,0,z,opening-.13f,.03f,zinc);
        }
        // Keep the co-op stencil on the sill when the hatch is open.
        if (freight && zone!=Zone::Breakwater) {
            constexpr Mat chalk{0xddd2b9,.67f,0,0,Surface::Marking};
            const float x=open ? .237f : .259f;
            facePanel(wall,x,0,open ? .375f : 1.28f,.32f,.055f,chalk);
            facePanel(wall,x,.035f,open ? .645f : 1.55f,.25f,.055f,chalk);
            for (float y:{-.132f,.132f}) facePanel(wall,x,y,open ? .51f : 1.415f,.055f,.215f,chalk);
        }
        if (!open && freight) {
            for (int i=0;i<7;++i) facePanel(wall,.254f,0,.54f+i*.21f,opening-.07f,.019f,castIron);
            wall.box({.272f,0,.61f},{.05f,opening*.52f,.05f},zinc);
        } else if (!open) {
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
    endLight(outside,open ? 2.46f : 2.17f);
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
    if (g.fixture({span+2*radius,2*radius},h+radius,{},pipe ? Fixture::Solid : Fixture::Barrier) || detail==2) return;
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

} // namespace

void collectionBin(Geo g,RGB color,int detail) {
    if (g.fixture({.67f,.54f},1.04f,{},Fixture::Bin) || detail==2) return;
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
    if (g.fixture({.84f,.54f},.84f,{},Fixture::Reel) || detail==2) return;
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

namespace {

void kickScooter(Geo g,const City& city,Mat paint,int detail) {
    if (g.fixture({1.10f,.16f},1.13f,{},Fixture::Scooter) || detail==2) return;
    Geo front=atGrade(g,city,{.43f,0});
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

void cellsAround(const City& city,V2 at,auto visit) {
    const int cx=cellCoord(at.x),cy=cellCoord(at.y);
    for (int y=cy-1;y<=cy+1;++y) for (int x=cx-1;x<=cx+1;++x)
        if (const auto cell=city.cells.find(cellKey(x,y)); cell!=city.cells.end()) visit(cell->second);
}

bool onLane(const City& city,V2 p) {
    bool found=false;
    cellsAround(city,p,[&](const Cell& cell) {
        for (const Lot& way:cell.yards) {
            if (way.use!=Lot::Use::Alley || way.size.y<6) continue;
            const V2 delta=p-way.base.xy(),front=dir(way.yaw);
            found|=std::abs(dot(front,delta))<way.size.x*.5f && std::abs(cross(front,delta))<way.size.y*.5f;
        }
    });
    return found;
}

// What a cable over a lane may meet, and whether it can hang from there.
struct Anchor { const Footprint* body; bool holds; };
std::vector<Anchor> anchors(const City& city,V3 at) {
    std::vector<Anchor> found;
    const auto add=[&](const Footprint& f,bool holds) {
        const float top=f.base.z+f.height;
        if (f.base.z>at.z+7 || top<at.z+5 || len2((f.base-at).xy())>65*65) return;
        found.push_back({&f,holds && f.base.z<at.z+5 && top>at.z+8 && std::min(f.size.x,f.size.y)>2});
    };
    cellsAround(city,at.xy(),[&](const Cell& cell) {
        for (int id:cell.lots) add(city.lots[id],city.lots[id].landmark==Landmark::None);
        for (const Footprint& f:cell.fixtures) if (f.fixture==Fixture::Solid) add(f,true);
    });
    return found;
}

// Metres to the first house wall or road pillar in a direction, or none if it holds no cable.
float wallAhead(std::span<const Anchor> around,V2 from,V2 along) {
    float nearest=20;
    bool holds=false;
    for (const Anchor& a:around) {
        const Footprint& f=*a.body;
        const V2 delta=f.base.xy()-from,front=dir(f.yaw);
        V2 reach{dot(front,along),cross(front,along)},center{dot(front,delta),cross(front,delta)},half=f.size*.5f;
        if (std::abs(reach.y)>std::abs(reach.x)) {
            reach={reach.y,reach.x};
            center={center.y,center.x};
            half={half.y,half.x};
        }
        // The face that looks at the lane.
        const float turn=std::abs(reach.x),off=std::abs(cross(along,delta));
        const float wall=(center.x*(reach.x<0 ? -1.f : 1.f)-half.x)/turn;
        if (wall<2 || wall>=nearest || off>half.y*turn+half.x*std::abs(reach.y)+.5f) continue;
        nearest=wall;
        // A slim pillar may stand at any angle, a wall has to run along the lane.
        holds=a.holds && (turn>.9992f || half.x+half.y<4) && off<std::max(half.y-1,.4f*half.y);
    }
    return holds ? nearest : 0;
}

// How a district paves and lights the ways through its blocks.
struct LaneLook {
    RGB bed,edge,glow;
    float apart; // Metres from light to light.
    V3 size;
    bool lanterns=false,rails=false;
};
LaneLook laneLook(Zone zone) {
    switch (zone) {
    case Zone::Lantern: return {0x86796f,0xa99e8d,0xff9152,2.6f,{.52f,.52f,.62f},true};
    case Zone::Helix: return {0x7f8b91,0xc3cfcf,0x86e6ee,4.2f,{.10f,2.4f,.10f}};
    case Zone::Kiln: case Zone::Breakwater: case Zone::WestQuay: return {0x7e7b75,0x9a958a,0xffb45c,3.4f,{.22f,.46f,.14f},false,true};
    default: return {0x767c87,0xb3b6bd,0xffd9a6,4.2f,{.09f,2.2f,.09f}};
    }
}

// Light on the paving: a place along or across the way, each with its share.
void glowOn(Geo g,const City& city,std::span<const V2> along,std::span<const V2> across,RGB color) {
    const auto row=static_cast<std::uint32_t>(across.size());
    for (const V2& a:along) for (const V2& b:across) {
        const V2 p{a.x,b.x};
        const float z=city.landHeight(g.frame.point({p,0}).xy())-g.frame.origin.z+.03f;
        const auto i=g.vertex({p,z},Up,{},{color,.5f,0,a.y*b.y,Surface::Spill});
        if (&a==&along.front() || &b==&across.front()) continue;
        g.face(i-row-1,i-1,i);
        g.face(i-row-1,i,i-row);
    }
}

// Lights on a cable from wall to wall, with their glow on the paving below.
void lightsAcross(Geo g,const City& city,float left,float end,const LaneLook& look,Rng& rng,int detail) {
    // Reach a little into the walls, above vans and shop awnings.
    const float length=left+end;
    const auto rope=[&](float t) { return V3{0,lerp(-left-.3f,end+.3f,t),6.9f-.12f*length*t*(1-t)}; };
    const int parts=detail ? 2 : 6;
    for (int i=0;i<parts;++i) g.tube(rope(float(i)/float(parts)),rope(float(i+1)/float(parts)),.02f,recess,3,false);
    constexpr RGB paper[]{0xff7d45,0xffb35a,0xff5a4a};
    const int lights=std::max(2,int(std::lround(length/look.apart))-1);
    for (int i=1;i<=lights;++i) {
        const V3 p=rope(float(i)/float(lights+1))-Up*(look.size.z*.5f+.1f);
        const Mat light=lit(look.lanterns ? paper[rng.index(3)] : look.glow,1.15f);
        if (look.lanterns && !detail) g.ellipsoid(p,look.size*.5f,light,9,6);
        else g.box(p,look.size,light);
        if (!detail) g.box(p+Up*(look.size.z*.5f+.04f),{.12f,.12f,.1f},castIron);
    }
    constexpr V2 along[]{{-4.2f,0},{-2,.55f},{0,1},{2,.55f},{4.2f,0}};
    const float from=.3f-left,to=end-.3f;
    glowOn(g,city,along,std::array{V2{from,0},V2{lerp(from,to,.24f),.2f},V2{lerp(from,to,.76f),.2f},V2{to,0}},look.glow);
}

// The way between the houses of a block, flush with the ground beside it. Lines of light
// in its borders and lights on cables from wall to wall lead a driver through.
void laneGeometry(Tile& out,const City& city,const Lot& lane,int detail) {
    if (out.mesh.fixturesOnly()) return;
    const LaneLook look=laneLook(lane.zone);
    Geo g{out.mesh,pose(lane.base,lane.yaw)};
    Rng rng{lane.seed},bulbs{mixBits(lane.seed)};
    const V2 half=lane.size*.5f;
    groundPatch(g,city,{},lane.size,{look.bed,.5f,0,0,Surface::Asphalt},5.f,.008f);
    // An end that meets no other lane gets a border, and its light fades out beyond.
    const std::array free{!onLane(city,g.frame.point({-half.x-1,0,0}).xy()),!onLane(city,g.frame.point({half.x+1,0,0}).xy())};
    const int bays=std::clamp(int(std::lround(lane.size.x/8)),1,4);
    std::array<V2,7> rows;
    int count=0;
    if (free[0]) rows[count++]={-half.x-1,0};
    for (int i=0;i<=bays;++i) rows[count++]={(float(i)/float(bays)-.5f)*lane.size.x,1};
    if (free[1]) rows[count++]={half.x+1,0};
    constexpr V2 across[]{{-4.3f,0},{-3.3f,.22f},{-1.7f,.03f},{1.7f,.03f},{3.3f,.22f},{4.3f,0}};
    glowOn(g,city,std::span(rows).first(count),across,look.glow);
    if (detail==2) return;
    const Mat stone{look.edge,.58f,0,0,Surface::Concrete},line=lit(look.glow,1.8f);
    const float thick=detail ? .12f : .07f; // Still seen from the roads above.
    for (float side:{-1.f,1.f}) {
        const float edge=side*(half.y-.16f);
        groundPatch(g,city,{0,edge},{lane.size.x,.32f},stone,2.4f,.012f);
        if (look.lanterns || look.rails) for (int i=0;i<bays;++i)
            groundPatch(g,city,{((float(i)+.5f+.25f*side)/float(bays)-.5f)*lane.size.x,edge},{2.2f,thick},line,1.f,.016f);
        else groundPatch(g,city,{0,edge},{lane.size.x,thick},line,1.f,.016f);
        // The harbour railway once ran through the freight districts.
        if (look.rails) groundPatch(g,city,{0,side*.75f},{lane.size.x,.08f},zinc,1.4f,.012f);
    }
    if (!look.rails) groundPatch(g,city,{},{lane.size.x,.24f},castIron,1.4f,.012f);
    for (int end:{0,1}) if (free[end])
        groundPatch(g,city,{(end ? 1.f : -1.f)*(half.x-.25f),0},{.5f,lane.size.y},stone,2.4f,.014f);
    if (!detail) {
        for (int i=rng.index(3);i>=0;--i) {
            const V2 size{rng.range(1.4f,5.2f),rng.range(.8f,2.1f)};
            const float x=rng.range(-1,1)*(half.x-size.x*.5f),y=(rng.index(2) ? 1.f : -1.f)*rng.range(1.9f,half.y-1.4f);
            groundPatch(g,city,{x,y},size,{tint(look.bed,rng.range(.72f,1.16f)),.47f,0,0,Surface::Asphalt},5.f,.0095f);
        }
        const float along=rng.range(-1,1)*(half.x-1);
        hatch(g,city,{along,rng.index(2) ? 1.6f : -1.6f});
    }

    const auto around=anchors(city,lane.base);
    const int spans=lane.size.x>20 ? 2 : 1;
    for (int n=0;n<spans;++n) for (float shift:{0.f,2.5f,-2.5f,5.f,-5.f,7.5f,-7.5f}) {
        const float at=((float(n)+.5f)/float(spans)-.5f)*lane.size.x+shift;
        if (std::abs(at)>half.x) continue;
        const Geo c=atGrade(g,city,{at,0});
        const V2 from=c.frame.origin.xy(),beside=c.frame.y.xy();
        const float left=wallAhead(around,from,-beside),end=wallAhead(around,from,beside);
        if (!left || !end || left+end>32) continue;
        lightsAcross(c,city,left,end,look,bulbs,detail);
        break;
    }
}

} // namespace

void alleyGeometry(Tile& out,const City& city,const Lot& lot,int detail) {
    if (lot.size.y>6) return laneGeometry(out,city,lot,detail);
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
    if (!out.mesh.fixturesOnly() && detail<2)
        alleyPaving(g,city,lot.size,bay+V2{wing*.5f,0},width+extra,freight,rng,detail);
    serviceCabinet(atGrade(g,city,bay,-side*Pi*.5f),city,lot,wing*side,width,height,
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
