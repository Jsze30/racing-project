#include "NSMesh.h"

namespace night {

// Survey points on the road axis, owned by the cell under the crossing.
// Empty names mark service racks. Keep the ferry clock, the market gables,
// the view up to Orbit House and the approaches to the bypass open.
static constexpr std::pair<V2,std::string_view> Crossings[] = {
    {{-1653,-420},"CREST"},      {{-1194,-420},"EXCHANGE"}, {{-1984,-420},"MINT"},
    {{-2212,-420},""},           {{-1500,-569},"CROWN"},    {{-1500,-265},"BOURSE"},
    {{-1700,-781},""},           {{-1100,-323},"GLASS"},    {{-1784,-660},"STERLING"},
    {{-1300,-749},""},           {{-1195,-900},"NORTH BANK"},{{-2026,-900},""},
    {{-1900,-285},""},           {{-2100,-93},"DRIFT"},     {{-900,-99},"SHORE"},
    {{-1500,88},""},

    {{-1758,600},"LADLE HALL"},  {{-1394,600},""},          {{-1566,320},"WICK"},
    {{-1950,507},""},            {{-988,460},"BALLAST"},    {{-1200,777},""},
    {{-1500,830},"MACKEREL"},    {{-1857,740},""},          {{-1050,217},"SALT"},
    {{-2100,703},"ROPEWALK"},    {{-1500,1185},""},

    {{1200,-540},"ORBIT"},       {{1285,-420},"DRYDOCK"},   {{1676,-420},"HELIX"},
    {{2018,-420},""},            {{1833,-180},"CAMPUS"},    {{900,-519},"TIDEWAY"},
    {{1800,-760},"FLINT"},       {{1500,-998},"NORTH BANK"},{{1053,-900},""},
    {{1500,-145},"FOUNDRY"},     {{2100,59},""},

    {{1200,644},""},             {{1500,564},""},
    {{1625,1020},""},            {{900,-1597},"FANLIGHT"},  {{1500,-1308},""},
    {{1056,-1150},"PLATFORM"},   {{1183,-1800},"GANTRY"}
};

static constexpr Mat Web{0x485368,.43f,.54f,0,Surface::Metal};
static constexpr Mat Joint{0x1c2431,.58f,.24f};
static constexpr Mat Alloy=steel(0x9faeb9,.36f);
static constexpr Mat Warning=lit(0xff451f,7);

// Both ends of the structure are carried by the building, with a deep
// socket over the facade projections and paired knees below the bearing.
static void spanBearing(Geo g,float w,float top,Mat casing,RGB line,int detail,bool rooftop=false) {
    g.box({-.77f,0,(top-.84f)*.5f},{1.8f,2*w+.94f,top+.84f},casing);
    if (rooftop) {
        // The gallery continues across each podium to the recessed tower.
        g.box({2.53f,0,.99f},{5.32f,2*w+.36f,4.23f},Web);
        g.box({-.69f,0,-.97f},{1.77f,2*w+.72f,.46f},Joint);
        if (!detail)
            for (float y : {-w-.2f,w+.2f})
                g.box({2.55f,y,1.54f},{4.68f,.08f,1.41f},lit(0xffd38f,1.45f));
    }
    if (detail==2) return;
    g.box({-1.61f,0,(top-.84f)*.5f},{.29f,2*w+.99f,top+.93f},Joint);
    if (rooftop) return;
    g.box({-1.78f,0,-.68f},{1.82f,2*w+.66f,.33f},Web);
    for (float side : {-1.f,1.f}) {
        float y=side*(w-.09f);
        g.box({-.57f,y,-1.69f},{1.44f,.56f,2.03f},Web);
        g.beam({-1.16f,y,-2.43f},{-2.56f,y,-.78f},.38f,.36f,casing);
        if (detail) continue;
        g.box({-1.33f,y,-2.4f},{.18f,.7f,.48f},Alloy);
        g.box({-2.36f,y,-.91f},{.7f,.53f,.19f},Joint);
        g.box({-1.31f,side*(w+.48f),top*.49f},{.14f,.065f,top*.86f},lit(line,5));
        for (float dz : {-.14f,.14f})
            g.tube({-1.4f,y,-2.4f+dz},{-1.48f,y,-2.4f+dz},.061f,Joint,6);
    }
}

static void conduit(Geo g,float end,float y,float z,float drop,float radius) {
    V3 a{-end,y,z};
    for (int i=1;i<=8;++i) {
        float t=.25f*i-1;
        V3 b{end*t,y,z-drop*(1-t*t)};
        g.tube(a,b,radius,Joint,5,false);
        a=b;
    }
}

static void pipeRack(Geo g,float end,Zone zone,int detail) {
    const float run=end-1.55f;
    const Mat paint=zone==Zone::Kiln ? Mat{0xe5a038,.43f,.32f} : steel(0x906456);
    const int bays=std::max(4,2*int(std::round(run/4)));
    const float pitch=2*run/bays;
    for (float yaw : {0.f,Pi}) {
        Geo face=g.local({},yaw);
        spanBearing(face.local({end,0,0}),1.55f,1.72f,Web,0xff963e,detail);
        face.box({0,1.49f,-.32f},{2*run,.23f,.31f},paint);
        face.box({0,1.49f,1.27f},{2*run,.19f,.19f},Web);
        for (float x : {-run+1,run-1}) {
            face.box({x,1.49f,1.44f},{.45f,.29f,.2f},Joint);
            face.box({x,1.49f,1.63f},{.31f,.23f,.19f},Warning);
        }
        if (detail==2) continue;
        for (int i=0;i<bays;++i) {
            float x=i*pitch-run;
            float a=i%2 ? 1.27f : -.32f, b=i%2 ? -.32f : 1.27f;
            face.beam({x,1.49f,a},{x+pitch,1.49f,b},.15f,.17f,Web);
            if (detail) continue;
            face.box({x+pitch*.5f,1.49f,.46f},{.095f,.13f,1.58f},Alloy);
            face.box({x,1.615f,-.32f},{.55f,.04f,.23f},Joint);
            face.box({x,1.64f,-.32f},{.27f,.02f,.15f},lit(0xffb85b,1.7f));
        }
    }
    if (detail==2) {
        g.box({0,0,.41f},{2*run,2.44f,1.06f},Alloy);
        return;
    }
    for (int i=0;i<=bays;++i) {
        float x=i*pitch-run;
        g.box({x,0,-.26f},{.24f,2.98f,.2f},Web);
        if (!detail) {
            g.box({x,0,-.64f},{.13f,1.3f,.12f},Web);
            for (float y : {-.56f,.56f}) g.box({x,y,-.44f},{.1f,.09f,.4f},Alloy);
        }
    }
    // Insulated supply, return and dry air with compression flanges.
    for (int i=0;i<3;++i) {
        float y=i==0 ? -.74f : i==1 ? .32f : 1.07f;
        float r=i==0 ? .54f : i==1 ? .39f : .23f;
        V3 axis{0,y,r-.17f};
        g.tube(axis-V3{run,0,0},axis+V3{run,0,0},r,i==1 ? paint : Alloy,detail ? 8 : 12,false);
        if (detail) continue;
        for (int j=1;j<bays;j+=2) {
            V3 at=axis+V3{pitch*j-run,0,0};
            g.tube(at-V3{.14f,0,0},at+V3{.14f,0,0},r+.036f,Joint,12);
            g.tube(at-V3{.057f,0,0},at+V3{.057f,0,0},r+.056f,Web,12);
        }
    }
    if (detail) return;
    for (float y : {-.29f,0.f,.29f})
        g.tube({-run,y,-.48f},{run,y,-.48f},.115f,Joint,6,false);
    for (float y : {-1.04f,1.04f}) conduit(g,run,y,-.31f,.75f,.052f);
}

static RGB transitLine(Zone zone) {
    switch (zone) {
    case Zone::Crown: return 0xff348d;
    case Zone::Lantern: return 0xff5038;
    case Zone::Helix: return 0x43eced;
    case Zone::Northline: return 0xad82ff;
    default: return 0x61baff;
    }
}

// The front of each long elevation faces local +Y. Recess the luminous
// partition behind the handrail so the ceiling comes into view on approach.
static void ribbon(Geo g,float start,float finish,float y,float z0,float z1,Mat m) {
    g.quad({start,y,z1},{finish,y,z1},{finish,y,z0},{start,y,z0},m);
}

static void gallery(Geo g,float run,float w,int bays,Zone zone,RGB light,Mat casing,
                    std::uint32_t seed,int detail) {
    const bool market=zone==Zone::Lantern;
    const bool lab=zone==Zone::Helix;
    const float pitch=run*2/bays;
    const float back=w-.66f;
    Rng rooms{seed};
    for (int i=0;i<bays;++i) {
        float x=i*pitch-run;
        float x1=x+pitch;
        float glow=rooms.range(1.05f,2.35f);
        float blind=rooms.range(.12f,.43f);
        bool service=i%7==2 && bays>7;
        Mat pane=service ? glass(0x31405a) : lit(light,glow);
        ribbon(g,x,x1,back,.48f,2.53f,pane);
        if (i) g.box({x,w-.31f,1.5f},{.104f,.75f,2.09f},Joint);
        if (detail) continue;
        ribbon(g,x,x1,back+.02f,.48f,.89f,service ? Web : lit(light,glow*.24f));
        if (!service) {
            ribbon(g,x,x1,back+.028f,2.53f-blind,2.53f,lit(light,.55f));
            // Linear diffusers face down, visible through the deep window head.
            g.quad({x+.15f,w-.21f,2.49f},{x1-.15f,w-.21f,2.49f},
                   {x1-.15f,w-.47f,2.49f},{x+.15f,w-.47f,2.49f},lit(light,5.4f));
            ribbon(g,x+.15f,x1-.15f,w-.21f,2.49f,2.54f,lit(light,4));
            if (market || i%3==0)
                g.box({x+pitch*.52f,w-.39f,1.51f},{market ? .07f : .046f,.066f,2.08f},Web);
        }
        if (i) {
            g.box({x,w+.069f,1.5f},{.069f,.04f,2.11f},casing);
            g.box({x,w+.012f,.55f},{.19f,.18f,.3f},Web);
        }
    }
    if (!detail) {
        g.box({0,w-.09f,1.05f},{run*2,.075f,.075f},Alloy);
        g.box({0,w-.12f,.69f},{run*2,.058f,.046f},Joint);
        if (market) g.box({0,w-.15f,2.08f},{run*2,.07f,.07f},casing);
    }
    if (market) return;
    // Crown's exposed Warren truss gives way to swept ceramic ribs at the labs.
    for (int i=0;i<bays;i+=2) {
        float x=i*pitch-run;
        float lean=lab ? .76f : 2*pitch;
        bool flip=lab ? i<bays/2 : (i/2)%2==0;
        float low=x+(flip ? 0 : lean), high=x+(flip ? lean : 0);
        g.beam({low,w+.15f,.31f},{high,w+.15f,2.72f},.22f,lab ? .32f : .21f,casing);
        if (!detail) {
            if (lab || !i || !flip) g.box({low,w+.142f,.37f},{.44f,.29f,.26f},Alloy);
            if (lab || !i || flip) g.box({high,w+.142f,2.71f},{.46f,.29f,.27f},Alloy);
        }
    }
}

static void stopName(Geo g,std::string_view name,RGB line,int detail) {
    const float width=.61f*name.size()+1.85f;
    const float left=-.5f*width+.68f;
    g.box({0,.07f,0},{width,.26f,1.17f},Joint);
    g.text({.49f,.236f,0},{1,0,0},Up,name,1.04f,lit(0xfff2d8,5.6f),.58f);
    // A broken white square identifies the cooperative's night crossings.
    for (float sign : {-1.f,1.f}) {
        float x=left+sign*.33f;
        ribbon(g,x-.064f,x+.064f,.23f,-.39f,sign>0 ? .14f : .39f,lit(line,9));
        ribbon(g,left-.266f,left+(sign>0 ? .1f : .266f),.23f,.33f*sign-.06f,.33f*sign+.06f,lit(line,9));
    }
    if (!detail) {
        g.box({0,.158f,.605f},{width+.15f,.32f,.065f},Alloy);
        g.box({0,.16f,-.58f},{width+.06f,.13f,.069f},Web);
    }
}

static void underdeck(Tile& out,Geo g,float run,float w,int bays,RGB line,RGB light,int detail,float level) {
    const float pitch=run*2/bays;
    for (float side : {-1.f,1.f}) {
        float y=side*(w-.38f);
        g.box({0,y,-.64f},{run*2,.27f,.31f},Web);
        if (detail) continue;
        g.box({0,y,-.82f},{run*2,.42f,.075f},Alloy);
        g.tube({-run,side*.56f,-.63f},{run,side*.56f,-.63f},.092f,Web,7,false);
    }
    if (!detail) {
        for (int i=1;i<bays;++i) {
            float x=i*pitch-run;
            g.box({x,0,-.609f},{.17f,2*w-.82f,.21f},Web);
            if (i%2) continue;
            g.beam({x-pitch,-w+.43f,-.72f},{x,w-.43f,-.72f},.12f,.09f,Alloy);
            g.beam({x,w-.43f,-.72f},{x+pitch,-w+.43f,-.72f},.12f,.09f,Alloy);
        }
    }
    int count=run>10 ? 3 : 1;
    for (int i=0;i<count;++i) {
        float x=(i-count/2)*run*.53f;
        g.box({x,0,-.67f},{.59f,2*w-.7f,.35f},Joint);
        g.box({x,0,-.859f},{.39f,2*w-1.1f,.044f},lit(light,5.6f));
        if (!detail)
            for (float y : {-.4f,.4f}) g.box({x,y,-.87f},{.43f,.046f,.044f},Web);
    }
    if (!detail)
        out.lights.push_back({g.frame.point({0,0,-.93f}),mixColor(light,line,.32f),19,10800,{0,0,-1},57,level-.93f});
}

static void skywalk(Tile& out,Geo g,float end,Zone zone,std::string_view name,
                    std::uint32_t seed,int detail,bool rooftop,float level) {
    const bool market=zone==Zone::Lantern;
    const bool lab=zone==Zone::Helix;
    const float w=market ? 1.62f : lab ? 2.55f : 2.17f;
    const float run=end-1.55f;
    const RGB line=transitLine(zone);
    const RGB light=lab ? 0xbef7f4 : market ? 0xffbe78 : 0xffdfaf;
    const Mat casing=market ? lacquer(0xa53732) : lab ? Mat{0xc7dcda,.37f,.22f} : Alloy;
    const int bays=std::max(4,2*int(std::round(run/(market ? 1.52f : 2.28f))));
    float lip=market ? .38f : .19f;
    g.box({0,0,-.03f},{run*2,2*w,1.02f},Web);
    g.box({0,0,2.8f},{run*2,2*(w+lip),.54f},casing);
    for (float yaw : {0.f,Pi}) {
        Geo face=g.local({},yaw);
        spanBearing(face.local({end,0,0}),w,3.19f,casing,line,detail,rooftop);
        ribbon(face,-run,run,w+lip+.014f,2.66f,2.81f,lit(line,8.8f));
        if (detail==2) {
            ribbon(face,-run,run,w-.12f,.48f,2.53f,lit(light,1.03f));
            continue;
        }
        gallery(face,run,w,bays,zone,light,casing,seed,detail);
        face.box({0,w+.065f,.31f},{2*run,.21f,.22f},casing);
        face.box({0,w+.081f,-.43f},{2*run,.24f,.16f},Alloy);
        ribbon(face,-run,run,w+.21f,-.42f,-.36f,lit(line,5));
        stopName(face.local({0,w+.14f,-.045f}),name,line,detail);
        if (detail) continue;
        for (int i=0;i<bays;++i) {
            float x=(2.f*i+1)*run/bays-run;
            if (std::abs(x)<.31f*name.size()+1.52f) continue;
            for (int j=-1;j<=1;++j)
                ribbon(face,x-.49f,x+.49f,w+.016f,j*.113f-.1f,j*.113f-.032f,Joint);
        }
        if (market) {
            face.box({0,w+.34f,3.08f},{2*run,.19f,.12f},Joint);
            for (int i=0;i<bays;++i)
                face.box({(2.f*i+1)*run/bays-run,w+.19f,2.51f},{.085f,.42f,.13f},casing);
        }
    }
    if (detail==2) return;
    if (market) {
        for (float y : {-.74f,.74f}) {
            for (float x : {-run,run}) g.box({x,y,3.56f},{.12f,.14f,1.09f},Web);
            conduit(g,run,y,4.05f,.63f,.045f);
        }
    } else {
        for (float side : {-1.f,1.f}) {
            Geo vent=g.local({side*run*.64f,0,3.29f});
            vent.box({},{3.38f,2.12f,.49f},Web);
            vent.box({0,0,.27f},{3.55f,2.26f,.095f},casing);
            if (!detail)
                for (float y : {-1.07f,1.07f})
                    for (int i=-1;i<=1;++i)
                        vent.box({0,y,i*.11f},{2.83f,.059f,.046f},Joint);
        }
    }
    underdeck(out,g,run,w,bays,line,light,detail,level);
}

// Resolve the actual face on either side, including unequal setbacks. Only
// the local parcel buckets can contain a landing. Never bridge to a rear wall.
static float landing(const City& city,V3 center,V2 axis,Zone zone,bool rack) {
    float nearest=31;
    bool supported=false;
    // Front and side recesses follow the corresponding building kits.
    const bool housing=zone==Zone::Lantern || zone==Zone::Northline;
    const float inset=housing ? 1.18f : zone==Zone::Kiln ? .92f : .5f;
    const float trim=housing ? .24f : zone==Zone::Kiln ? .63f : .5f;
    const float margin=trim+(rack ? 2.2f : zone==Zone::Lantern ? 2.3f : 3.25f);
    const float required=zone==Zone::Crown ? 26 : zone==Zone::Helix ? 25.2f :
                         zone==Zone::Northline ? 19.8f : zone==Zone::Lantern ? 17.7f : 14.4f;
    V2 search=center.xy()+axis*32;
    for (int y=cellCoord(search.y-42);y<=cellCoord(search.y+42);++y) {
        for (int x=cellCoord(search.x-42);x<=cellCoord(search.x+42);++x) {
            auto it=city.cells.find(cellKey(x,y));
            if (it==city.cells.end()) continue;
            for (int id : it->second.lots) {
                const Lot& lot=city.lots[id];
                if (lot.landmark!=Landmark::None || lot.zone!=zone ||
                    std::abs(lot.base.z-center.z)>.1f || dot(dir(lot.yaw),axis)>-.9999f) continue;
                V2 delta=lot.base.xy()-center.xy();
                if (std::abs(cross(axis,delta))+margin>lot.size.y*.5f) continue;
                float face=dot(delta,axis)-lot.size.x*.5f+inset;
                if (face<6 || face>30 || face>=nearest) continue;
                // A low building still occludes any taller one behind it.
                nearest=face;
                supported=lot.height+.01f>=required;
            }
        }
    }
    return supported ? nearest : 0;
}

void reserveCrossings(const City& city,std::vector<Footprint>& out) {
    for (const auto& crossing : Crossings) {
        const Hit road = city.sample({crossing.first,6});
        if (road.valid()) out.push_back({road.p,{90,10},heading(right(road.tangent.xy()))});
    }
}

void elevatedTransit(Tile& out,const City& city,const Cell& cell,int detail) {
    for (const auto& [site,name] : Crossings) {
        if (cellCoord(site.x)!=cell.x || cellCoord(site.y)!=cell.y) continue;
        Hit road=city.sample({site,6});
        if (!road.valid() || road.distance>.1f || city.roads[road.road].deck!=Deck::Ground) continue;

        const Zone zone=zoneAt(site);
        const bool rack=name.empty();
        const V2 axis=right(unit(road.tangent.xy()));
        float left=landing(city,road.p,-axis,zone,rack);
        float rightEnd=landing(city,road.p,axis,zone,rack);
        if (!left || !rightEnd) continue;

        // Crest crosses on the roofs above two large illuminated signs.
        const bool rooftop=name=="CREST";
        float level=rooftop ? 16 : rack ? (zone==Zone::WestQuay ? 9.4f : 9.8f) :
                    zone==Zone::Helix ? 12.6f : zone==Zone::Crown ? 11.6f :
                    zone==Zone::Northline ? 11.575f : 12.f;
        V3 center=road.p+V3{axis*((rightEnd-left)*.5f),level};
        Geo g{out.mesh,pose(center,heading(axis))};
        float end=(left+rightEnd)*.5f+(rooftop ? 1.86f : 0);
        if (rack) pipeRack(g,end,zone,detail);
        else skywalk(out,g,end,zone,name,mixBits(cellKey(cell.x,cell.y)),detail,rooftop,level);
    }
}

} // namespace night
