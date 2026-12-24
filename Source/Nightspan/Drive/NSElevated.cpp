#include "NSMesh.h"

namespace night {

// Survey points on the road axis, owned by the cell under the crossing.
// Empty names mark service racks. Keep the ferry clock, the market gables,
// the view up to Orbit House and the approaches to the bypass open.
static constexpr V2 OrbitWalk{1200,-540};
static constexpr float LabLevel=12.6f, LabWidth=2.55f, OrbitRecess=1.45f;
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

    {OrbitWalk,"ORBIT"},         {{1285,-420},"DRYDOCK"},   {{1676,-420},"HELIX"},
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
    const bool quay=zone==Zone::WestQuay;
    const Mat paint=quay ? lacquer(0x1c3038) : zone==Zone::Kiln ? Mat{0xe5a038,.43f,.32f} : steel(0x906456);
    const int bays=std::max(4,2*int(std::round(run/4)));
    const float pitch=2*run/bays;
    for (float yaw : {0.f,Pi}) {
        Geo face=g.local({},yaw);
        spanBearing(face.local({end,0,0}),1.55f,1.72f,Web,0xff963e,detail);
        face.box({0,1.49f,-.32f},{2*run,.23f,.31f},paint);
        face.box({0,1.49f,1.27f},{2*run,.19f,.19f},Web);
        for (float x : {-run+1,run-1}) {
            if (detail!=2) face.box({x,1.49f,1.44f},{.45f,.29f,.2f},Joint);
            face.box({x,1.49f,detail==2 ? 1.49f : 1.63f},{.31f,.23f,detail==2 ? .26f : .19f},Warning);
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
    // Tie the upper chords across the insulated mains. Quay inspection
    // hatches are hinged outboard, above the cable trays.
    for (int i=1;i<bays;i+=2) {
        float x=i*pitch-run;
        g.box({x,0,1.27f},{.16f,2.98f,.16f},Web);
        if (!quay) continue;
        for (float y : {-1.49f,1.49f}) {
            Geo hatch=g.local({x,y,.47f},y<0 ? Pi : 0);
            hatch.box({},{1.32f,.23f,1.44f},paint);
            hatch.box({0,.13f,.11f},{1.09f,.08f,.87f},steel(0xbd894f));
            hatch.box({0,.18f,.11f},{.93f,.05f,.73f},lit(0xffe7b9,1.55f));
            for (float dx : {-.24f,.24f}) hatch.box({dx,.22f,.11f},{.05f,.06f,.78f},Web);
        }
    }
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

// Enclosed vestibules are set into the first bay at each bearing. The
// recessed window and deep jambs keep the room visible on an oblique pass.
static void vestibule(Geo g,float pitch,Mat casing,RGB light,std::string_view name,int detail) {
    bool station=name=="FANLIGHT" || name=="PLATFORM";
    bool returns=name=="LADLE HALL";
    float half=pitch*.5f, opening=half*.79f;
    Mat surround=station ? lacquer(0x425887) : returns ? steel(0x596d72) : casing;
    Mat window=lit(station ? 0xffd58b : light,.76f);
    if (detail) {
        ribbon(g,-half,half,-.04f,.48f,2.53f,surround);
        ribbon(g,-opening,opening,0,1.15f,2.1f,window);
        return;
    }
    g.box({0,-.14f,.81f},{pitch,.4f,.68f},surround);
    g.box({0,-.14f,2.32f},{pitch,.4f,.45f},surround);
    for (float side : {-1.f,1.f})
        g.box({side*(half+opening)*.5f,-.14f,1.62f},{half-opening,.4f,.98f},surround);
    ribbon(g,-half,half,-.33f,1.13f,2.11f,window);
    g.box({0,.043f,1.13f},{pitch,.18f,.072f},Alloy);
    g.box({0,.09f,2.14f},{pitch,.29f,.09f},Joint);
    ribbon(g,-opening,opening,.24f,2.11f,2.16f,lit(light,3.6f));
    if (station) {
        // Counter grille and the narrow slot for paper tickets.
        for (int j=-2;j<=2;++j)
            g.box({opening*.36f*j,-.105f,1.64f},{.036f,.04f,.94f},steel(0xbd894f));
        g.box({0,.079f,.88f},{.83f,.063f,.2f},steel(0xbd894f));
        ribbon(g,-.35f,.35f,.114f,.83f,.91f,Joint);
    } else if (returns) {
        // Nested return tubs beside the auction hall shutters.
        g.box({0,-.126f,1.42f},{.76f,.31f,.54f},surround);
        for (int j=0;j<3;++j)
            g.box({0,-.126f,1.46f+.115f*j},{.85f,.35f,.046f},Alloy);
        ribbon(g,-.16f,.16f,.034f,1.51f,1.59f,Joint);
        ribbon(g,-.31f,-.21f,.035f,1.24f,1.36f,Mat{0xfff5df});
        ribbon(g,-.21f,-.18f,.035f,1.24f,1.32f,Mat{0xfff5df});
    } else {
        g.box({0,-.087f,1.61f},{.07f,.09f,.98f},Web);
        for (int j=-1;j<=1;++j)
            ribbon(g,-opening*.76f,opening*.76f,.065f,.78f+j*.114f,.84f+j*.114f,Joint);
    }
}

static void gallery(Geo g,float run,float w,int bays,Zone zone,RGB light,Mat casing,
                    std::string_view name,std::uint32_t seed,int detail) {
    const bool market=zone==Zone::Lantern;
    const bool lab=zone==Zone::Helix;
    const bool orbit=name=="ORBIT";
    const float pitch=run*2/bays;
    const float back=w-(orbit ? OrbitRecess : .66f);
    Rng rooms{seed};
    for (int i=0;i<bays;++i) {
        float x=i*pitch-run;
        float x1=x+pitch;
        float glow=rooms.range(.65f,1.58f);
        float blind=rooms.range(.12f,.43f);
        int fromEnd=std::min(i,bays-1-i);
        if (i) g.box({x,w-.31f,1.5f},{.104f,.75f,2.09f},Joint);
        if (!fromEnd) {
            vestibule(g.local({x+pitch*.5f,w,0}),pitch,casing,light,name,detail);
            continue;
        }
        // A clear bay lines up with its opposite across the full width.
        // Keep continuous frosted glazing for the lab's transfer corridor.
        bool clear=!orbit && bays>=8 && fromEnd==(market ? 1 : 2);
        if (!clear) ribbon(g,x,x1,back,.48f,2.53f,lit(light,glow));
        else ribbon(g,x,x1,w-.24f,.48f,1.02f,glass(0x31405a));
        if (detail) continue;
        if (!clear) {
            ribbon(g,x,x1,back+.02f,.48f,.89f,lit(light,glow*.24f));
            ribbon(g,x,x1,back+.028f,2.53f-blind,2.53f,lit(light,.55f));
            // Linear diffusers face down, visible through the deep window head.
            g.quad({x+.15f,w-.21f,2.49f},{x1-.15f,w-.21f,2.49f},
                   {x1-.15f,w-.47f,2.49f},{x+.15f,w-.47f,2.49f},lit(light,5.4f));
            ribbon(g,x+.15f,x1-.15f,w-.21f,2.49f,2.54f,lit(light,4));
            if (market || i%3==0)
                g.box({x+pitch*.52f,w-.39f,1.51f},{market ? .07f : .046f,.066f,2.08f},Web);
        }
        ribbon(g,x-.034f,x+.034f,w+.089f,.45f,2.55f,casing);
        g.box({x,w+.012f,.55f},{.19f,.18f,.3f},Web);
    }
    if (!detail) {
        g.box({0,w-.09f,1.05f},{run*2,.075f,.075f},Alloy);
        g.box({0,w-.12f,.69f},{run*2,.058f,.046f},Joint);
        if (market) g.box({0,w-.15f,2.08f},{run*2,.07f,.07f},casing);
    }
    if (market) {
        if (!detail) {
            for (float side : {-1.f,1.f}) {
                float x=side*(run-pitch);
                g.beam({x,w+.1f,1.02f},{x-side*pitch,w+.1f,2.62f},.12f,.14f,casing);
            }
        }
        return;
    }
    // Crown's exposed Warren truss gives way to swept ceramic ribs at the labs.
    for (int i=0;i<bays;i+=2) {
        float x=i*pitch-run;
        float lean=lab ? .76f : 2*pitch;
        if (lab) x+=pitch-lean*.5f;
        bool flip=lab ? i<bays/2 : (i/2)%2==0;
        float low=x+(flip ? 0 : lean), high=x+(flip ? lean : 0);
        g.beam({low,w+.15f,.31f},{high,w+.15f,2.72f},.22f,lab ? .32f : .21f,casing);
        if (detail) continue;
        // Single splice per node, shared by both diagonals of the truss.
        for (bool top : {false,true}) {
            if (!lab && i && top!=flip) continue;
            float at=top ? high : low, z=top ? 2.71f : .37f;
            g.box({at,w+.142f,z},{.46f,.29f,.27f},Alloy);
            if (lab) continue;
            float tip=top ? -.36f : .36f;
            float left=top ? -.23f : .23f;
            g.tri({at+left,w+.29f,z},{at-left,w+.29f,z},{at,w+.29f,z+tip},Web);
            for (float dx : {-.115f,.115f})
                ribbon(g,at+dx-.03f,at+dx+.03f,w+.298f,z-.03f,z+.03f,Joint);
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
    const float w=market ? 1.62f : lab ? LabWidth : 2.17f;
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
        gallery(face,run,w,bays,zone,light,casing,name,seed,detail);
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
    } else if (zone==Zone::Northline) {
        // Shallow glazed monitors over the old platform stairs. Fanlight
        // retains the long lantern, the outlying spans have paired hoods.
        const bool hall=name=="FANLIGHT";
        float half=run*(hall ? .68f : .27f);
        for (int i=0;i<(hall ? 1 : 2);++i) {
            Geo roof=g.local({hall ? 0.f : (i ? .54f : -.54f)*run,0,3.05f});
            roof.box({0,0,.11f},{2*half,2.54f,.22f},Web);
            roof.box({0,0,.49f},{2*half+.16f,2.76f,.12f},steel(0x425887));
            for (float side : {-1.f,1.f}) {
                Geo face=roof.local({},side<0 ? Pi : 0);
                ribbon(face,-half,half,1.21f,.22f,.43f,lit(light,1.55f));
                face.box({half-.06f,0,.32f},{.12f,2.52f,.24f},Web);
                if (!detail) {
                    int panels=std::max(2,int(std::round(half)));
                    for (int j=1;j<panels;++j)
                        face.box({half*(2.f*j/panels-1),1.25f,.33f},{.1f,.13f,.28f},Web);
                }
            }
        }
    } else {
        for (float side : {-1.f,1.f}) {
            Geo vent=g.local({side*run*.64f,0,3.29f});
            if (detail) {
                vent.box({0,0,.04f},{3.55f,2.26f,.55f},Web);
                continue;
            }
            vent.box({},{3.38f,2.12f,.49f},Web);
            vent.box({0,0,.27f},{3.55f,2.26f,.095f},casing);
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

// Return the supported half span and its road-level frame. Both the tile
// and the moving projection must disappear if either frontage is missing.
static float crossingFrame(const City& city,V2 site,Zone zone,bool rack,Frame& frame) {
    Hit road=city.sample({site,6});
    if (!road.valid() || road.distance>.1f || city.roads[road.road].deck!=Deck::Ground) return 0;
    const V2 axis=right(unit(road.tangent.xy()));
    float left=landing(city,road.p,-axis,zone,rack);
    float rightEnd=landing(city,road.p,axis,zone,rack);
    if (!left || !rightEnd) return 0;
    frame=pose(road.p+V3{axis*((rightEnd-left)*.5f),0},heading(axis));
    return (left+rightEnd)*.5f;
}

void elevatedTransit(Tile& out,const City& city,const Cell& cell,int detail) {
    for (const auto& [site,name] : Crossings) {
        if (cellCoord(site.x)!=cell.x || cellCoord(site.y)!=cell.y) continue;
        const Zone zone=zoneAt(site);
        const bool rack=name.empty();
        Frame frame;
        float end=crossingFrame(city,site,zone,rack,frame);
        if (!end) continue;

        // Crest crosses on the roofs above two large illuminated signs.
        const bool rooftop=name=="CREST";
        float level=rooftop ? 16 : rack ? (zone==Zone::WestQuay ? 9.4f : 9.8f) :
                    zone==Zone::Helix ? LabLevel : zone==Zone::Crown ? 11.6f :
                    zone==Zone::Northline ? 11.575f : 12.f;
        frame.origin.z+=level;
        Geo g{out.mesh,frame};
        if (rooftop) end+=1.86f;
        if (rack) pipeRack(g,end,zone,detail);
        else skywalk(out,g,end,zone,name,mixBits(cellKey(cell.x,cell.y)),detail,rooftop,level);
    }
}

void crossingMotion(Mesh& out,const City& city,V3 observer,double time,int detail) {
    const float radius=detail ? 64.f : 88.f;
    if (detail>=2 || len2(observer-V3{OrbitWalk,6+LabLevel})>radius*radius) return;
    Frame frame;
    // Leave room for the case ahead of the carrier at the bearing.
    float run=crossingFrame(city,OrbitWalk,Zone::Helix,false,frame)-2.45f;
    if (run<=0) return;

    // Transfer one gauge between the two enclosed rooms. The turn and
    // handoff happen behind a solid end bay, beyond the lit partition.
    const double leg=2*run/1.22+9;
    double t=std::remainder(time+leg*.25,2*leg);
    float distance=float(std::abs(t)*1.22);
    if (distance>=2*run) return;
    float side=dot(observer-frame.origin,frame.y)>0 ? 1.f : -1.f;
    // Only the near frosted screen can show the carrier's silhouette.
    Geo walk{out,frame};
    Geo g=walk.local({distance-run,side*(LabWidth-OrbitRecess+.39f),LabLevel+.48f},t<0 ? Pi : 0);
    constexpr Mat shade{0x12212a,.81f};
    float cycle=distance/1.22f;
    bool close=!detail && len2(observer-frame.origin)<52*52;
    float bob=-.027f*std::cos(2*Tau*cycle);
    for (float s : {-1.f,1.f}) {
        float step=cycle+(s>0 ? .5f : 0.f);
        step-=std::floor(step);
        float swing=sat((step-.54f)/.46f);
        V3 foot{.3294f-1.22f*(step-smooth(0,1,swing)),s*.09f,.09f+.12f*std::sin(Pi*swing)};
        V3 hip{0,s*.09f,.88f+bob};
        V3 axis=hip-foot;
        V3 bend=unit(V3{axis.z,0,-axis.x});
        V3 knee=(hip+foot)*.5f+bend*std::sqrt(std::max(0.f,.43f*.43f-.25f*len2(axis)));
        g.cone(foot,knee,.065f,.082f,shade,4,false);
        g.cone(knee,hip,.082f,.11f,shade,4,false);
        g.box(foot+V3{.051f,0,-.04f},{.25f,.12f,.1f},shade);
    }
    Geo coat=g.local({0,0,bob});
    coat.cone({0,0,.78f},{.033f,0,1.41f},.16f,.208f,shade,6);
    coat.ellipsoid({.103f,0,1.56f},{.145f,.124f,.19f},shade,close ? 6 : 5,close ? 4 : 3);
    for (float s : {-1.f,1.f}) {
        V3 elbow{.069f,s*.21f,1.035f};
        coat.cone({.041f,s*.156f,1.38f},elbow,.082f,.063f,shade,4,false);
        coat.cone(elbow,{.418f,s*.174f,1.025f},.065f,.056f,shade,4,false);
    }
    // Match the two tapered halves and signal collar on the buoy bench.
    Geo gauge=coat.local({.391f,0,1.034f});
    constexpr Mat orange=lit(0xff761b,1.46f);
    int sides=close ? 8 : 5;
    gauge.cone({},{0,0,.152f},.13f,.236f,orange,sides);
    gauge.cone({0,0,.152f},{0,0,.265f},.236f,.128f,orange,sides,false);
    gauge.tube({0,0,.26f},{0,0,.412f},.082f,Joint,6);
    if (close) gauge.tube({0,0,.313f},{0,0,.366f},.084f,lit(0xffe8c6,2.4f),6,false);
}

} // namespace night
