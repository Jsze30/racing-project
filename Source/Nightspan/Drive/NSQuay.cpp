#include "NSMesh.h"

namespace night {
namespace {

// The inspection shed and launch apron share the garage datum. The surrounding
// caisson is 26 cm below it. Only the cantilever reaches across the apron.
constexpr float yard=-.26f;
constexpr float pad=-.035f;
constexpr float roofLift=.56f; // Clear the crescent over the bridge from the chase camera.
constexpr V3 across{1,0,0}, along{0,1,0};
constexpr Mat iron{0x486579,.38f,.54f,.08f,Surface::Metal};
constexpr Mat enamel{0x213442,.37f,.31f,.055f};
constexpr Mat alloy=steel(0x9cabb0,.31f);
constexpr Mat gasket=rubber(0x141d27);
constexpr Mat oxide{0x9f502b,.72f,.16f};
constexpr Mat safety{0xffad39,.43f,.16f,.24f,Surface::Marking};
constexpr Mat cast{0x92979a,.54f,0,0,Surface::Concrete};
constexpr Mat ice=lit(0x55edff,8);
constexpr Mat heat=lit(0xffab50,7);
constexpr Mat rose=lit(0xff2679,11);

// Keep the same full extents and local orientation for both passes.
// Sheet metal, warning vinyl and inset lenses only need one two-sided face.
void sheet(Geo g,V3 center,V3 width,V3 height,Mat finish) {
    V3 a=width*.5f,b=height*.5f;
    g.quad(center-a-b,center+a-b,center+a+b,center-a+b,finish);
}

void cable(Geo g,V3 a,V3 b,float drop,float radius,Mat m,int steps=10) {
    V3 last=a;
    for (int i=1;i<=steps;++i) {
        float t=float(i)/steps;
        V3 next=lerp(a,b,t)-Up*(4*drop*t*(1-t));
        g.tube(last,next,radius,m,5,false);
        last=next;
    }
}

void hazard(Geo g,float width,float height) {
    sheet(g,{},across*width,Up*height,gasket);
    int n=std::max(1,int(width/(height*1.2f)));
    float pitch=width/(n+.5f);
    for (int i=0;i<n;++i) {
        float x=i*pitch-width*.5f;
        g.quad({x,-.004f,-height*.5f},{x+.49f*pitch,-.004f,-height*.5f},
               {x+1.03f*pitch,-.004f,height*.5f},{x+.54f*pitch,-.004f,height*.5f},safety);
    }
}

void columnTrim(Geo g) {
    hazard(g.local({0,-.453f,.51f}),.78f,.24f);
    g.box({0,-.25f,2.29f},{.45f,.095f,2.68f},enamel);
    g.box({0,-.31f,2.92f},{.3f,.047f,1.18f},gasket);
    for (float x:{-.086f,0.f,.086f})
        g.box({x,-.34f,2.92f},{.046f,.029f,1.07f},heat);
    for (float x:{-.182f,.182f}) {
        for (float z:{1.1f,2.21f,3.51f}) {
            g.tube({x,-.29f,z},{x,-.32f,z},.029f,alloy,6);
            g.tri({x-.018f,-.3f,z},{x+.009f,-.3f,z},{x-.012f,-.3f,z-.106f},oxide);
        }
    }
    // Overlapping service stamps on a vitreous enamel circuit plate.
    g.box({0,-.31f,1.74f},{.316f,.041f,.56f},Mat{0xe1cfaa,.45f,.18f,.3f});
    g.text({0,-.34f,1.88f},-across,Up,"LV",.183f,enamel);
    g.text({0,-.34f,1.714f},-across,Up,"380",.119f,enamel);
    sheet(g,{.047f,-.339f,1.548f},{.23f,0,.031f},{-.014f,0,.104f},lacquer(0xbf4125));
    sheet(g,{-.077f,-.344f,1.53f},{.124f,0,-.019f},{.014f,0,.088f},safety);
}

void knee(Geo g,int detail) {
    float foot=pad-roofLift;
    solidBox(g,{0,0,(5.76f+foot)*.5f},{.44f,.48f,5.76f-foot},iron);
    if (detail==2) return;
    solidBox(g,{0,0,foot+.415f},{.89f,.86f,.85f},cast);
    solidBox(g,{0,0,foot+.885f},{.76f,.74f,.115f},oxide);
    if (g.fixture({.21f,.21f},6.34f-foot,{0,.45f,foot})) return;
    g.beam({0,.04f,4.18f},{0,-1.06f,5.76f},.29f,.32f,iron);
    g.beam({0,.13f,3.9f},{0,2.7f,5.76f},.24f,.3f,iron);
    g.box({0,-.25f,3.87f},{.16f,.06f,2.72f},gasket);
    g.box({0,-.29f,3.87f},{.072f,.038f,2.56f},ice);
    if (detail) return;
    for (float x:{-.31f,.31f}) {
        g.box({x*.69f,0,3.31f},{.07f,.62f,4.78f},alloy);
        for (float y:{-.29f,.29f})
            g.tube({x,y,foot+.93f},{x,y,foot+1.01f},.045f,alloy,6);
    }
    columnTrim(g.local({0,0,foot},-Pi*.5f));
    hazard(g.local({0,-.436f,foot+.55f}),.82f,.24f);
    for (float z:{1.06f,2.08f,4.68f})
        g.box({0,.4f,z},{.48f,.25f,.072f},steel(0x62767d));
    g.tube({0,.45f,foot},{0,.45f,6.34f},.105f,steel(0x8a7867),10,false);
    g.box({0,-.254f,1.54f},{.35f,.045f,.62f},safety);
    g.text({0,-.28f,1.54f},-across,Up,"W",.41f,enamel);
}

void arch(Geo g,int detail) {
    // Drain toward the stiff spine above the two service-side columns.
    g.beam({0,-4.6f,6.54f},{0,10.4f,6.24f},.21f,.15f,iron);
    g.box({0,2.9f,5.74f},{.25f,15,.18f},iron);
    if (detail==2) return;
    for (int i=0;i<15;++i) {
        float y=i-4.6f;
        float top=6.54f-.02f*i;
        g.beam({0,y,i%2 ? top : 5.74f},{0,y+1,i%2 ? 5.74f : top-.02f},.11f,.102f,alloy);
        if (detail) continue;
        g.box({0,y,5.74f},{.29f,.23f,.25f},steel(0x526d78));
        g.tube({-.168f,y,5.74f},{.168f,y,5.74f},.046f,alloy,6);
    }
    for (float y:{-2.47f,1.05f,4.57f,8.09f}) {
        g.box({0,y,5.61f},{.24f,3.28f,.11f},enamel);
        g.box({0,y,5.552f},{.178f,3.08f,.04f},y>6 ? heat : ice);
        if (!detail) {
            for (float end:{-1.56f,1.56f})
                g.box({0,y+end,5.58f},{.264f,.088f,.16f},alloy);
        }
    }
}

void inspectionRoof(Tile& out,Geo g,int detail) {
    for (float x:{-6.5f,6.5f}) {
        knee(g.local({x,7.18f,0}),detail);
        if (!g.mesh.layout) arch(g.local({x,0,0}),detail);
    }
    if (g.mesh.layout) return;
    g.box({0,7.18f,5.79f},{13.4f,.58f,.45f},iron);
    g.box({0,-4.6f,6.17f},{13.42f,.22f,.92f},enamel);
    g.box({0,-4.72f,5.89f},{13.32f,.06f,.084f},ice);
    if (detail==2) {
        g.box({0,2.9f,6.43f},{13.36f,15,.17f},iron);
        return;
    }

    // Perforated truss bays stay open. One thin additive skin per fluted
    // skylight transmits the sky behind the folded zinc standing seams.
    for (float x:{-3.25f,0.f,3.25f}) {
        if (!detail || x==0) arch(g.local({x,0,0}),detail);
    }
    for (int i=0;i<20;++i) {
        float y=-4.6f+.75f*i,z=6.64f-.015f*i;
        Mat skin=i%5==0 ? iron : Mat{0x6ac3ee,.4f,0,.28f,Surface::Spill};
        g.quad({-6.59f,y,z},{6.59f,y,z},{6.59f,y+.75f,z-.015f},{-6.59f,y+.75f,z-.015f},skin);
        if (!detail || i%5==0)
            g.box({0,y,z-.02f},{13.27f,.074f,.122f},alloy);
    }
    g.box({0,10.35f,6.25f},{13.36f,.24f,.34f},iron);
    g.box({0,7.17f,6.3f},{13.42f,.44f,.26f},steel(0x335160));
    g.box({0,7.17f,5.54f},{12.9f,.13f,.076f},heat);
    if (detail) return;
    for (float y:{-3.55f,3.55f}) {
        g.box({0,y,5.74f},{13.28f,.126f,.11f},alloy);
        for (int i=-2;i<2;++i) {
            float x=(i+.5f)*3.25f;
            g.box({x,y,5.58f},{2.63f,.24f,.23f},enamel);
            g.box({x,y,5.46f},{2.42f,.178f,.035f},lit(0xffdeae,6));
        }
    }
    for (float x:{-6.5f,6.5f}) {
        cable(g,{x,7.1f,5.74f},{x,9.98f,5.74f},.53f,.042f,gasket);
        cable(g,{x,-4.6f,6.31f},{x,7.1f,6.26f},.52f,.034f,gasket);
    }
    out.lights.push_back({g.frame.point({0,1.05f,5.39f}),0x75deff,13,5400,{0,0,-1},65});
    out.lights.push_back({g.frame.point({4.88f,3.55f,5.35f}),0xffad61,14,6400,unit(V3{.36f,.15f,-1}),63});
}

// The night shift inherits six key rings. The hooks sit proud of the old
// tool board so the cut keys cast separate shadows across the enamel.
void shiftKeys(Geo g) {
    constexpr Mat nickel{0xe6ce93,.32f,.51f,.38f,Surface::Metal};
    constexpr Mat ivory{0xf0dfbc,.57f,0,.41f};
    g.box({0,0,0},{1.72f,.082f,.84f},enamel);
    sheet(g,{0,-.045f,0},across*1.64f,Up*.76f,Mat{0x27606b,.4f,.18f,.24f});
    sheet(g,{0,-.051f,.246f},across*1.55f,Up*.18f,ivory);
    g.text({0,-.057f,.246f},-across,Up,"NIGHT   17 OCT",.145f,enamel);
    for (int i=0;i<6;++i) {
        float x=.65f-.26f*i;
        g.tube({x,-.04f,.084f},{x,-.162f,.084f},.019f,nickel,6);
        Geo key=g.local({x,-.126f,.048f},0,radians(i%2 ? 7.f : -11.f));
        key.torus({},along,.055f,.011f,alloy,8,3);
        key.box({-.041f,0,-.123f},{.102f,.028f,.171f},i==0 ? oxide : ivory);
        sheet(key,{-.041f,-.017f,-.172f},across*.078f,Up*.029f,i==0 ? ivory : iron);
        key.box({.039f,-.01f,-.074f},{.068f,.035f,.084f},gasket);
        sheet(key,{.039f,-.017f,-.183f},across*.03f,Up*.14f,nickel);
        for (float z:{-.194f,-.234f})
            sheet(key,{.064f,-.017f,z},across*.022f,Up*.021f,nickel);
    }
}

// A split-tail ferry pennant hangs from the lintel, outside the lift posts.
void pennant(Geo g) {
    constexpr Mat duck{0x176272,.77f,0,.23f};
    constexpr Mat thread{0xffecd0,.76f,0,.55f};
    g.tube({-.57f,0,0},{.57f,0,0},.041f,alloy,8);
    sheet(g,{0,0,-.46f},across*.72f,Up*.92f,duck);
    for (float s:{-1.f,1.f}) {
        float x=s*.36f;
        g.box({s*.51f,0,.068f},{.064f,.075f,.19f},iron);
        V3 tip{s*.49f,s*.11f,-1.25f},corner{x,0,-.92f};
        if (s<0) {
            g.quad({x,0,0},{s*.46f,0,0},tip,corner,duck);
            g.tri({0,0,-.92f},corner,tip,duck);
        } else {
            g.quad(corner,tip,{s*.46f,0,0},{x,0,0},duck);
            g.tri({0,0,-.92f},tip,corner,duck);
        }
    }
    sheet(g,{0,-.005f,-.105f},across*.72f,Up*.043f,safety);
    // The missing corner is the cooperative's offer of a spare seat.
    g.quad({-.19f,-.006f,-.59f},{.19f,-.006f,-.59f},{.19f,-.006f,-.21f},{-.076f,-.006f,-.21f},thread);
    g.tri({-.19f,-.006f,-.59f},{-.076f,-.006f,-.21f},{-.19f,-.006f,-.32f},thread);
    g.text({0,-.007f,-.767f},-across,Up,"814",.257f,thread,.7f);
}

// A wheel rack, an empty two-post lift and a tool chest. Keep the
// opening hollow so the near post travels across the bench in the orbit.
void pitEquipment(Geo g) {
    solidBox(g,{0,4.58f,.51f},{5.8f,.75f,1.02f},enamel);
    solidBox(g,{0,4.55f,1.04f},{5.91f,.88f,.095f},alloy);
    for (float x:{-1.45f,1.45f}) {
        solidBox(g,{x,2,1.53f},{.31f,.32f,3.05f},lacquer(0xd34a24));
        solidBox(g,{x,2,.49f},{.46f,.49f,.32f},safety);
    }
    if (g.fixture({.84f,3.13f},1.71f,{-3.05f,2.1f,.1775f})) return;
    for (int i=-2;i<=2;++i) {
        float x=1.1f*i;
        g.box({x,4.19f,.53f},{1.016f,.044f,.88f},i==1 ? Mat{0xb7321d} : iron);
        for (int j=0;j<4;++j)
            sheet(g,{x,4.158f,.29f+.177f*j},across*.84f,Up*.038f,alloy);
    }
    g.box({0,4.86f,1.78f},{4.92f,.14f,1.29f},oxide);
    for (int i=0;i<11;++i) {
        float x=1.97f-.185f*i,h=.24f+.028f*i;
        g.tube({x,4.8f,2.18f},{x,4.7f,2.18f},.019f,alloy,6);
        g.box({x,4.736f,2.14f-h*.5f},{.046f,.06f,h},alloy);
        g.torus({x,4.735f,2.14f},along,.055f,.02f,alloy,8,3);
        for (float s:{-1.f,1.f})
            sheet(g,{x+s*.038f,4.735f,2.116f-h},-across*.033f,{s*.052f,0,-.1f},alloy);
    }
    shiftKeys(g.local({-.91f,4.75f,1.79f}));
    g.box({0,4.56f,2.5f},{5.85f,.8f,.128f},iron);
    g.box({0,4.29f,2.42f},{5.46f,.11f,.05f},heat);
    g.box({0,4.84f,3.43f},{5.85f,.38f,.18f},iron);

    for (float s:{-1.f,1.f}) {
        float x=s*1.45f;
        g.box({x,2,.09f},{.66f,.82f,.18f},alloy);
        g.box({x,1.83f,1.7f},{.138f,.044f,2.64f},iron);
        for (float y:{1.f,3.f}) {
            V3 end{x*.42f,y,.45f};
            V3 joint=lerp(V3{x,2,.45f},end,.62f);
            g.beam({x,2,.45f},joint,.17f,.15f,safety);
            g.beam(joint,end,.121f,.108f,alloy);
            g.tube(end,end+Up*.11f,.076f,iron,8,false);
            g.tube(end+Up*.11f,end+Up*.167f,.115f,gasket,8);
        }
        cable(g,{x,2,2.91f},{s*2.81f,4.72f,3.4f},.57f,.034f,gasket);
    }
    g.box({0,2,3.06f},{3.26f,.33f,.22f},iron);
    g.box({0,1.818f,3.05f},{2.58f,.06f,.07f},heat);
    for (float y:{.61f,3.62f})
        g.box({-2.94f,y,1.1f},{.08f,.08f,2.2f},alloy);
    for (float z:{.22f,1.14f}) {
        g.box({-3.05f,2.1f,z},{.84f,3.13f,.085f},iron);
        for (int i=0;i<6;++i) {
            V3 p{-3.04f,.95f+i*.37f,z+.39f};
            g.torus(p,along,.24f,.109f,rubber(),12,6);
            g.torus(p,along,.338f,.014f,Mat{0xc6a15c},12,3);
        }
    }
}

// The wheel runs straighten between the lift posts. Break the rubber film
// at the steel sill, where the shop floor stands above the concrete apron.
void liftApproach(Geo g) {
    constexpr Mat worn{0x726f68,.76f,0,0,Surface::Concrete};
    g.quad({-2.34f,-.44f,.004f},{2.34f,-.44f,.004f},
           {2.34f,-.04f,.071f},{-2.34f,-.04f,.071f},iron);
    for (float side:{-1.f,1.f}) {
        float x=.81f*side;
        sheet(g,{x,1.73f,.075f},across*.19f,along*3.43f,steel(0x695e54,.62f));
        for (int i=0;i<6;++i) {
            float y=-.39f+.058f*i;
            sheet(g,{x,y,.016f+(y+.39f)*.1675f},across*.62f,along*.021f,alloy);
        }
        float run=side>0 ? 5.93f : 6.91f;
        auto edge=[&](float t,float s) {
            float bend=t*t;
            return V3{x+.51f*bend+s*(.107f-.082f*bend),-.47f-run*t,.01f};
        };
        for (int i=0;i<8;++i) {
            float a=i*.125f,b=a+.125f;
            g.quad(edge(a,-1),edge(b,-1),edge(b,1),edge(a,1),worn);
            if (i<5)
                g.quad(edge(a,1.24f),edge(b,1.24f),edge(b,1.51f),edge(a,1.51f),worn);
        }
    }
}

void inspectionBay(Tile& out,Geo g,int detail) {
    solidBox(g,{0,5.17f,1.83f},{7.8f,.32f,3.67f},iron);
    for (float x:{-3.76f,3.76f})
        solidBox(g,{x,2.51f,1.83f},{.31f,5.08f,3.68f},iron);
    if (detail<2) for (float x:{-3.64f,3.64f})
        solidBox(g,{x,-.069f,1.81f},{.17f,.174f,3.6f},safety);
    if (!detail) {
        pitEquipment(g.local({0,0,.07f}));
        for (float x:{-3.64f,3.64f})
            solidBox(g,{x,-.49f,.51f},{.32f,.36f,1.02f},enamel);
    }
    if (g.mesh.layout) return;
    g.box({0,2.35f,4.23f},{7.92f,5.96f,1.13f},enamel);
    sheet(g,{0,4.997f,1.86f},across*7.34f,Up*3.62f,lit(0xf38b40,1.75f));
    g.box({0,-.68f,4.65f},{7.82f,.135f,.095f},rose);
    if (detail==2) return;
    g.text({.32f,-.659f,4.13f},-across,Up,"MOTOR CO-OP",.72f,lit(0xff6297,6),.48f);
    g.box({0,0,3.59f},{7.59f,.56f,.27f},alloy);
    g.box({0,-.15f,3.44f},{6.97f,.15f,.064f},heat);
    g.box({0,2.56f,.015f},{7.31f,5.2f,.11f},steel(0x837361,.32f));
    for (float x:{-3.64f,3.64f})
        g.box({x,-.164f,2.42f},{.11f,.042f,1.74f},heat);
    if (detail) return;
    liftApproach(g);
    for (float x:{-3.64f,3.64f}) {
        g.box({x,-.48f,.96f},{.34f,.39f,.13f},safety);
        hazard(g.local({x,-.68f,.56f}),.29f,.18f);
        for (int i=0;i<12;++i)
            g.box({x,4.83f-.39f*i,2.01f},{.26f,.064f,3.21f},steel(0xb2794e));
    }
    for (float x:{-2.1f,2.1f})
        sheet(g,{x,2.45f,.078f},across*.1f,along*4.84f,safety);
    for (int i=0;i<3;++i) {
        float x=-2.6f+2.6f*i;
        g.box({x,2.62f,3.58f},{.22f,4.55f,.16f},enamel);
        g.box({x,2.62f,3.48f},{.18f,4.39f,.06f},lit(0xffdda3,5));
    }
    g.box({0,-.13f,4.83f},{8.07f,1.25f,.12f},alloy);
    pennant(g.local({2.11f,.19f,3.37f}));
    out.lights.push_back({g.frame.point({0,-.22f,3.26f}),0xff832e,11,4900});
}

// A foot-ferry screw on its balancing stand. The swept blades turn out of
// the plane of the hub, with a narrow polished edge along each casting.
void propeller(Geo g) {
    if (g.fixture({1.64f,.27f},1.64f,{0,0,-.82f})) {
        g.fixture({1.3f,.73f},1.09f,{0,.32f,-1.09f});
        g.fixture({.314f,.76f},.314f,{0,.07f,-.157f});
        return;
    }
    constexpr Mat bronze{0xb47139,.43f,.58f,.25f,Surface::Metal};
    constexpr Mat edge{0xf2c17d,.29f,.63f,.55f};
    for (float side:{-1.f,1.f}) {
        g.beam({side*.53f,.32f,-.99f},{0,.32f,0},.12f,.13f,oxide);
        g.box({side*.53f,.32f,-1.03f},{.24f,.73f,.12f},iron);
    }
    g.tube({0,.45f,0},{0,-.22f,0},.157f,bronze,12);
    g.cone({0,-.22f,0},{0,-.29f,0},.157f,.092f,edge,12,false);
    g.tube({0,-.29f,0},{0,-.31f,0},.092f,gasket,12);
    for (int i=0;i<4;++i) {
        Geo blade=g.local({},0,.3f+i*Pi*.5f);
        V3 a{.11f,-.09f,.08f},b{.11f,.09f,-.08f};
        auto section=[&](V3 lead,V3 trail) {
            blade.quad(a,b,trail,lead,bronze);
            blade.quad(a,lead,lead+Up*.034f,a+Up*.034f,edge);
            a=lead;
            b=trail;
        };
        section({.35f,-.14f,.18f},{.35f,.11f,-.14f});
        section({.55f,-.12f,.29f},{.55f,.12f,-.14f});
        section({.71f,-.07f,.32f},{.71f,.13f,-.07f});
        section({.81f,.01f,.26f},{.81f,.12f,.034f});
        blade.tri(a,b,{.852f,.075f,.16f},edge);
    }
}

// The grab line hangs slack between the four bands on the cork float.
void lifeRing(Geo g) {
    constexpr Mat canvas{0xe8d6aa,.73f,0,.31f};
    g.box({0,.4f,.36f},{.074f,.8f,.094f},iron);
    g.beam({0,.14f,.36f},{0,.79f,.012f},.052f,.052f,iron);
    g.torus({},along,.426f,.098f,Mat{0xd85428,.62f,0,.32f},24,6);
    V3 last{};
    for (int i=0;i<=16;++i) {
        float angle=Pi*(.25f+i*.125f);
        const Frame turn=pose({},0,angle);
        if (i%4==0 && i<16) {
            Geo strap=g.local(turn);
            strap.box({.432f,0,0},{.213f,.201f,.133f},canvas);
            strap.box({.56f,0,0},{.076f,.067f,.103f},oxide);
        }
        float slack=std::sin(i*Pi*.25f);
        V3 p=turn.x*(.567f+.068f*slack*slack)-Up*(.056f*slack*slack);
        if (i) g.tube(last,p,.016f,canvas,5,false);
        last=p;
    }
}

void benchVise(Geo g) {
    g.tube({},{0,0,.095f},.139f,iron,10);
    g.box({0,-.058f,.144f},{.15f,.435f,.116f},iron);
    for (float y:{.077f,-.15f}) {
        g.box({0,y,.216f},{.184f,.113f,.17f},iron);
        g.box({0,y,.302f},{.208f,.124f,.046f},alloy);
    }
    g.tube({0,-.27f,.144f},{0,-.35f,.144f},.052f,oxide,8);
    g.tube({-.18f,-.311f,.077f},{.108f,-.311f,.184f},.016f,alloy,6);
    // A folded shop rag hangs over the lip, just clear of the top drawer.
    constexpr Mat rag{0x588388,.86f};
    sheet(g,{-.75f,-.064f,.006f},across*.32f,{.042f,.48f,0},rag);
    g.quad({-.931f,-.304f,.006f},{-.87f,-.344f,-.116f},
           {-.56f,-.329f,-.157f},{-.611f,-.304f,.006f},rag);
}

void ferryBay(Geo g,int detail) {
    // The old inspection shutter stops just above the stand. Light from
    // the frosted shop partition silhouettes the screw through the opening.
    if (!g.mesh.layout) {
        sheet(g,{0,2.38f,1.32f},across*5.15f,Up*1.8f,lit(0xd8864a,.62f));
        sheet(g,{0,1.18f,.013f},across*5.16f,along*2.37f,steel(0x64584c));
    }
    if (detail) return;
    propeller(g.local({-.42f,.92f,1.10f},radians(32)));
    Geo chest=g.local({-2.19f,1.22f,.014f},Pi*.5f);
    solidBox(chest,{0,0,.48f},{1.53f,.67f,.96f},Mat{0xba5031,.42f,.23f,.27f});
    solidBox(chest,{0,0,.97f},{1.62f,.74f,.082f},alloy);
    if (g.mesh.layout) return;
    for (int i=-2;i<=2;++i)
        sheet(g,{i*.94f,2.365f,1.32f},across*.061f,Up*1.81f,enamel);
    sheet(g,{0,2.35f,1.73f},across*5.15f,Up*.055f,enamel);
    for (int i=0;i<4;++i)
        sheet(chest,{0,-.345f,.27f+i*.19f},across*1.34f,Up*.045f,alloy);
    lifeRing(g.local({.94f,1.56f,1.34f}));
    benchVise(chest.local({.34f,-.071f,1.011f}));
    // Hose reel on the return wall, above the drawers.
    constexpr Mat hose{0xdd9c48,.62f,0,.33f};
    chest.tube({-.28f,.41f,1.57f},{-.28f,.21f,1.57f},.31f,enamel,12);
    chest.torus({-.28f,.19f,1.57f},along,.23f,.054f,hose,12,4);
    chest.tube({-.05f,.19f,1.57f},{-.05f,.19f,1.12f},.034f,hose,6,false);
    chest.box({-.05f,.19f,1.15f},{.084f,.077f,.16f},alloy);
}

void shutter(Geo g,int detail,float lift) {
    if (!detail) {
        for (float x:{-2.65f,2.65f}) {
            solidBox(g,{x,-.093f,1.94f},{.145f,.21f,3.88f},alloy);
            solidBox(g,{x,-.13f,.51f},{.269f,.31f,1.04f},safety);
        }
    }
    if (g.fixture({5.18f,.03f},3.76f-lift,{0,-.011f,lift})) return;
    sheet(g,{0,-.011f,(3.76f+lift)*.5f},across*5.18f,Up*(3.76f-lift),iron);
    g.box({0,-.28f,4.02f},{5.74f,.64f,.19f},enamel);
    g.box({0,-.47f,3.91f},{4.85f,.14f,.06f},heat);
    if (detail) return;
    g.box({0,-.085f,lift+.077f},{5.18f,.17f,.15f},gasket);
    for (int i=1;i<26;++i) {
        float z=.14f*i;
        if (z>lift && (lift>0 || z<2 || z>2.66f))
            sheet(g,{0,-.024f,z},across*5.15f,Up*.025f,steel(0x192a36));
    }
}

void closedBay(Geo g,int detail,Mat pane) {
    shutter(g,detail,0);
    if (g.mesh.layout) return;
    sheet(g,{0,-.025f,2.34f},across*4.88f,Up*.61f,pane);
    if (detail) return;
    sheet(g,{0,-.03f,.315f},across*5.15f,Up*.31f,iron);
    for (float x:{-1.45f,1.45f})
        g.box({x,-.061f,.39f},{.42f,.09f,.064f},alloy);
    for (int i=-3;i<=3;++i)
        g.box({.61f*i,-.053f,2.34f},{.046f,.094f,.68f},gasket);
    // The co-op's chipped square is paint on individual shutter slats.
    constexpr Mat chalk{0xddd2b9,.67f,0,.24f,Surface::Marking};
    sheet(g,{-1.42f,-.031f,.91f},across*.70f,Up*.114f,chalk);
    sheet(g,{-1.34f,-.031f,1.47f},across*.54f,Up*.114f,chalk);
    for (float x:{-1.71f,-1.13f}) {
        for (float z:{1.05f,1.19f,1.33f})
            sheet(g,{x,-.031f,z},across*.12f,Up*.114f,chalk);
    }
}

void cooperative(Tile& out,Geo g,int detail) {
    inspectionBay(out,g.local({12.49f,14.76f,pad},radians(-52)),detail);
    if (!g.mesh.layout) g.box({-5.27f,10.91f,4.79f},{22.74f,.25f,.19f},ice);
    if (detail==2) {
        g.box({-5.27f,16.2f,2.47f},{22.6f,10.4f,5.09f},enamel);
        return;
    }
    // Keep the 2.4 m recess entirely behind the original shutter line.
    solidBox(g,{-5.27f,17.4f,2.47f},{22.6f,8,5.09f},enamel);
    solidBox(g,{-12.58f,12.2f,2.47f},{7.98f,2.4f,5.09f},enamel);
    solidBox(g,{1.31f,12.2f,2.47f},{9.44f,2.4f,5.09f},enamel);
    solidBox(g,{-6,12.2f,3.61f},{5.18f,2.4f,2.81f},enamel);
    closedBay(g.local({-13,11,pad}),detail,lit(0x8cb6c5,.38f));
    closedBay(g.local({1,11,pad}),detail,lit(0xffb462,1.1f));
    Geo center=g.local({-6,11,pad});
    shutter(center,detail,2.24f);
    ferryBay(center,detail);
    if (!g.mesh.layout) {
        g.box({-5.27f,16.06f,5.08f},{23.06f,11.27f,.2f},iron);
        g.box({-6,10.7f,4.38f},{5.74f,.6f,.60f},enamel);
        g.text({-6,10.38f,4.38f},-across,Up,"WEST QUAY",.52f,lit(0xb4f8ff,2.4f),.85f);
    }
    if (detail) return;
    for (float x:{-16.36f,-9.5f,-2.5f,4.57f}) {
        if (g.fixture({.186f,.186f},5.09f-pad,{x,10.73f,pad})) continue;
        g.tube({x,10.73f,pad},{x,10.73f,5.09f},.093f,alloy,10,false);
        for (float z:{.38f,2.82f,4.11f})
            g.box({x,10.826f,z},{.27f,.386f,.066f},oxide);
    }
    if (g.mesh.layout) return;
    for (int i=0;i<2;++i)
        cable(g,{-16.36f,10.71f,4.78f},{-9.5f,10.71f,4.78f},.41f+i*.14f,.046f,gasket);
}

// The screen hangs from a pair of old slipway guide posts. A rear catwalk
// and ladder give it a different silhouette on the return from Ferry Street.
void portScreen(Tile& out,Geo g,int detail) {
    solidBox(g,{0,0,7.62f},{.61f,5.66f,10.88f},enamel);
    if (!g.mesh.layout) g.poster({-.319f,0,7.62f},along,1,5.24f,10.48f,5.4f);
    for (float s:{-1.f,1.f}) {
        float y=s*1.86f;
        solidBox(g,{.52f,y,6.35f},{.48f,.38f,12.75f},iron);
        if (detail==2) continue;
        solidBox(g,{.46f,y,.36f},{1.48f,1.04f,.74f},cast);
        if (!detail) solidBox(g,{1.95f,y,.058f},{.67f,.75f,.168f},oxide);
        if (g.fixture({.86f,.18f},1.7f,{1.61f,y,pad})) continue;
        g.box({.49f,y,.77f},{1.25f,.87f,.1f},oxide);
        g.box({-.32f,s*2.737f,7.62f},{.116f,.098f,10.83f},alloy);
        g.box({0,s*2.84f,7.62f},{.29f,.052f,10.62f},ice);
        if (detail) continue;
        g.beam({.53f,y,3.39f},{1.97f,y,pad},.18f,.23f,iron);
        for (int i=0;i<12;++i) {
            float z=2.58f+.91f*i;
            g.tube({-.386f,s*2.732f,z},{-.367f,s*2.732f,z},.036f,gasket,6);
            g.box({.49f,y,z},{.58f,.44f,.087f},alloy);
        }
    }
    if (detail==2) return;
    // Keep clearance under the hanging sign between its two plinths.
    solidBox(g,{0,0,2.08f},{.95f,5.91f,.23f},iron);
    solidBox(g,{-.54f,0,2.04f},{.16f,3.49f,.64f},enamel);
    if (g.fixture({.612f,.134f},13.89f,{1.205f,2.75f,-.065f})) return;
    g.box({0,0,13.13f},{1.03f,5.95f,.149f},iron);
    g.box({-.46f,0,1.97f},{.12f,5.51f,.089f},ice);
    g.text({-.64f,0,2.04f},along,Up,"WEST QUAY",.537f,lit(0xe2fbff,3));
    for (int i=0;i<5;++i) {
        float y=i%2 ? -1.87f : 1.87f;
        g.beam({.48f,y,.89f+i*2.31f},{.48f,-y,3.2f+i*2.31f},.16f,.14f,iron);
    }
    if (detail) return;
    for (float z:{2.36f,7.61f,12.72f}) {
        g.box({1.13f,0,z},{.92f,5.43f,.104f},iron);
        for (float y:{-2.64f,-.89f,.89f,2.64f})
            g.box({1.544f,y,z+.52f},{.06f,.062f,1.06f},safety);
        for (float h:{.56f,1.06f})
            g.box({1.544f,0,z+h},{.07f,5.35f,.068f},safety);
    }
    for (float x:{.93f,1.48f}) g.box({x,2.75f,6.88f},{.062f,.134f,13.89f},alloy);
    for (int i=0;i<44;++i)
        g.tube({.93f,2.759f,.24f+i*.31f},{1.48f,2.759f,.24f+i*.31f},.032f,iron,6,false);
    for (float z:{.32f,.74f})
        cable(g,{.54f,-1.86f,2.26f},{.54f,1.86f,2.26f},z,.041f,gasket);
    out.lights.push_back({g.frame.point({-.57f,-1.6f,2.02f}),0x2fdaff,12,3950});
}

void reader(Geo g,int detail) {
    solidBox(g,{0,0,.13f},{.76f,.71f,.3f},cast);
    solidBox(g,{0,0,.88f},{.51f,.49f,1.25f},safety);
    solidBox(g,{0,0,1.43f},{.54f,.55f,.57f},enamel);
    if (g.mesh.layout) return;
    g.box({0,0,1.74f},{.47f,.48f,.082f},ice);
    if (detail) return;
    g.box({0,0,1.81f},{.6f,.61f,.083f},iron);
    g.box({0,-.28f,1.45f},{.39f,.038f,.32f},gasket);
    sheet(g,{0,-.306f,1.45f},across*.33f,Up*.26f,lit(0x13577a,2));
    g.text({0,-.312f,1.45f},-across,Up,"GO",.19f,ice);
    g.box({0,-.264f,1.03f},{.39f,.067f,.081f},gasket);
    sheet(g,{0,-.301f,1.04f},across*.29f,Up*.019f,heat);
    hazard(g.local({0,-.252f,.61f}),.469f,.178f);
    g.box({-.262f,0,1.44f},{.045f,.34f,.31f},alloy);
    g.tube({-.275f,0,1.44f},{-.32f,0,1.44f},.12f,gasket,10);
    g.tube({-.308f,0,1.44f},{-.325f,0,1.44f},.079f,glass(0x466080),10);
    for (int i=0;i<5;++i)
        sheet(g,{-.261f,0,.57f+.057f*i},-along*.32f,Up*.031f,enamel);
    g.box({-.26f,.045f,.96f},{.017f,.25f,.14f},Mat{0xffe5b7});
    g.text({-.272f,.045f,.96f},along,Up,"814",.101f,enamel);
}

void crashRail(Geo g,float length,int bays,int detail) {
    solidBox(g,{length*.5f,0,.29f},{length,.294f,.61f},cast);
    solidBox(g,{length*.5f,0,.82f},{length,.142f,.106f},alloy);
    if (g.mesh.layout) return;
    for (int i=0;i<=bays;++i) {
        float x=.091f+(length-.182f)*i/bays;
        g.box({x,0,.665f},{.102f,.109f,.36f},iron);
        if (detail) continue;
        g.box({x,0,.827f},{.14f,.18f,.144f},oxide);
        g.tube({x,-.11f,.827f},{x,-.086f,.827f},.035f,alloy,6);
        if (i==bays) continue;
        sheet(g,{x+.119f,-.154f,.297f},across*.033f,Up*.581f,gasket);
        sheet(g,{x+.16f,-.155f,.39f},across*.034f,Up*.306f,oxide);
        g.box({x+.69f,-.157f,.4f},{.84f,.077f,.207f},enamel);
        sheet(g,{x+.69f,-.199f,.4f},across*.753f,Up*.083f,i%3 ? ice : heat);
    }
}

void mergeRail(Geo g,const City& city) {
    const Road& apron=city.roads[city.garage.road];
    const float radius=apron.edgeRadius();
    V3 out{right(dir(city.garage.yaw)),0};
    const V3 back=out*.3f,top=Up*.86f,foot=Up*yard;
    V3 a=apron.surface(32,radius);
    a.z=city.garage.p.z;
    if (!g.mesh.layout) g.quad(a+foot,a+top,a+back+top,a+back+foot,cast);
    auto panel=[&](V3 b,bool chevron) {
        b.z=a.z;
        if (g.mesh.layout) {
            // The rear face offsets along the garage axis, even on the bend.
            // Project its depth onto the panel normal to keep the traffic face flush.
            V2 run=(b-a).xy();
            float depth=std::abs(cross(unit(run),back.xy()));
            g.local((a+b+back)*.5f+foot,heading(run)).fixture({len(run),depth},top.z-foot.z);
            a=b;
            return;
        }
        g.quad(a+foot,b+foot,b+top,a+top,cast);
        g.quad(a+top,b+top,b+back+top,a+back+top,alloy);
        g.quad(a+back+top,b+back+top,b+back+foot,a+back+foot,cast);
        if (chevron) {
            // Reflective inserts lie flush along the traffic face.
            auto at=[&](float t,float h) { return lerp(a,b,t)+Up*h-out*.009f; };
            g.quad(at(.04f,.09f),at(.96f,.09f),at(.96f,.81f),at(.04f,.81f),enamel);
            for (float side:{-1.f,1.f})
                sheet(g,at(.5f,.45f+.15f*side)-out*.008f,(b-a)*.29f,
                      Up*.3f-(b-a)*(.43f*side),heat);
        }
        a=b;
    };
    int bay=0;
    for (float s:apron.arc) {
        if (s<=32) continue;
        V3 edge=s==apron.length() ? apron.path.back()+out*radius : apron.surface(s,radius);
        ++bay;
        panel(edge,bay>=5 && bay<=14 && (bay-5)%3==0);
    }
    // Round the parapet onto the narrower Ferry footway. The crescent is paving.
    for (int id:city.nodes[apron.b].roads) {
        const Road& ferry=city.roads[id];
        if (ferry.a!=apron.b) continue;
        V3 center=apron.path.back(),walk=center+out*ferry.edgeRadius();
        if (!g.mesh.layout) g.quad(a,walk,walk+Up*Curb::top,a+Up*Curb::top,cast);
        float angle=std::acos(ferry.edgeRadius()/radius);
        for (int i=1;i<=6;++i) {
            V3 b=center+rotateZ(out,-angle*i/6)*radius;
            if (!g.mesh.layout) g.tri(walk+Up*Curb::top,b+Up*Curb::top,a+Up*Curb::top,cast);
            panel(b,false);
        }
        break;
    }
    if (!g.mesh.layout) g.quad(a+foot,a+back+foot,a+back+top,a+top,cast);
}

void servicePad(Geo g,V3 rim,V3 edge,int detail) {
    // Step down from the back of the road kerb. Carry the pad under the
    // workshop and around the turn before dropping to the lower freight yard.
    const V3 edges[]={{-18,4.56f,pad},rim,edge,{56,edge.y,pad},{56,23.94f,pad},{-18,23.94f,pad}};
    auto surface=[&](V3 a,V3 b,V3 c,V3 d,V2 repeat,V2 offset={}) {
        if (Cell* cell=g.mesh.layout) {
            cell->ground.push_back({g.frame.point(a),g.frame.point(b),g.frame.point(c)});
            cell->ground.push_back({g.frame.point(a),g.frame.point(c),g.frame.point(d)});
        } else g.quad(a,b,c,d,cast,repeat,offset);
    };
    surface(edges[0],rim,edge,{-18,edge.y,pad},{20.88f,.66f});
    surface({-18,edge.y,pad},edges[3],edges[4],edges[5],{30.83f,7.41f},{0,.66f});
    if (g.mesh.layout) return;
    for (int i=0;i<6;++i) {
        V3 a=edges[i],b=edges[(i+1)%6],drop=Up*(pad-yard+.025f);
        g.quad(a-drop,b-drop,b,a,cast,{len(b-a)/2.4f,.11f});
    }
    if (detail) return;
    for (int i=0;i<14;++i) {
        float x=-15.5f+i*5;
        float start=(x<rim.x ? rim.y : edge.y)+.045f;
        sheet(g,{x,(start+23.815f)*.5f,pad+.005f},across*.021f,along*(23.815f-start),enamel);
    }
    for (float y:{8.55f,12.55f,16.55f,20.55f})
        sheet(g,{19,y,pad+.006f},across*73.9f,along*.022f,enamel);
    // The storm channel ends at the card reader, just before the old toll line.
    for (int i=0;i<7;++i) {
        float x=-5.24f+2*i;
        sheet(g,{x,4.81f,pad+.009f},across*1.987f,along*.33f,steel(0x5e717b));
        for (int j=0;j<16;++j)
            sheet(g,{x-.92f+.122f*j,4.81f,pad+.014f},across*.058f,along*.24f,gasket);
    }
    for (float x:{8.f,15.f,22.f}) {
        sheet(g,{x,8.09f,pad+.014f},across*.1f,along*2.72f,safety);
        sheet(g,{x,9.505f,pad+.014f},across*1.21f,along*.11f,safety);
    }
}

void launchApron(Geo g,const Road& apron,int detail) {
    auto corner=[&](float offset) {
        V3 p=apron.surface(32,offset)-g.frame.origin;
        return V3{dot(p,g.frame.x),dot(p,g.frame.y),pad};
    };
    V3 edge=corner(apron.edgeRadius());
    servicePad(g,corner(apron.halfWidth+Curb::channel+Curb::nose),edge,detail);
    if (detail==2) return;
    crashRail(g.local({9.43f,6.39f,pad}),12.19f,5,detail);
    crashRail(g.local({23.4f,6.39f,pad}),edge.x-23.42f,4,detail);
    reader(g.local({8.85f,6.85f,pad},-.75f),detail);
    reader(g.local({22.53f,6.85f,pad},-.52f),detail);
    if (detail) return;
    for (float x:{8.85f,22.53f}) {
        for (float s:{-1.f,1.f}) {
            Geo bollard=g.local({x+.63f*s,7.26f,pad});
            if (bollard.fixture({.21f,.21f},.981f,{0,0,.129f})) continue;
            bollard.box({0,0,.07f},{.38f,.37f,.14f},iron);
            bollard.tube({0,0,.129f},{0,0,1.11f},.105f,safety,8);
            for (float z:{.65f,.92f})
                bollard.tube({0,0,z},{0,0,z+.124f},.112f,gasket,8,false);
        }
    }
    if (g.mesh.layout) return;
    for (int i=0;i<13;++i) {
        float x=2.6f+2.3f*i;
        float y=5.07f+.69f*(1-smooth(1,10,i));
        float size=.69f-.024f*i;
        Geo marker=g.local({x,y,pad});
        marker.box({0,0,.048f},{size,.184f,.101f},gasket);
        marker.box({0,0,.104f},{size*.87f,.144f,.052f},i<12 ? ice : heat);
        marker.box({-.5f*size,0,.061f},{.044f,.147f,.081f},alloy);
    }
    for (int i=0;i<21;++i) {
        float x=9.54f+i*1.01f;
        g.quad({x,5.32f,pad+.012f},{x+.25f,5.32f,pad+.012f},
               {x+.76f,6.08f,pad+.012f},{x+.51f,6.08f,pad+.012f},safety);
    }
}

// Insulated containers stacked in the marshalling lanes. The freezer plant
// and paired bars on the end doors read first along the eastbound tangent.
void coldStore(Geo g,RGB color,int detail) {
    Mat paint{color,.47f,.29f,.16f,Surface::Metal};
    solidBox(g,{0,0,1.28f},{11.98f,2.41f,2.58f},paint);
    if (detail==2) return;
    if (!detail) solidBox(g,{6.116f,0,1.36f},{.29f,1.99f,2.23f},alloy);
    if (g.mesh.layout) return;
    sheet(g,{-6,0,1.29f},-along*2.25f,Up*2.39f,enamel);
    for (float s:{-1.f,1.f}) {
        sheet(g,{-6.016f,s*.56f,1.29f},-along*1.065f,Up*2.27f,paint);
        g.box({-6.05f,s*.66f,1.29f},{.06f,.06f,2.38f},alloy);
        g.box({0,-1.217f,1.29f+1.21f*s},{12.15f,.084f,.12f},iron);
    }
    g.box({-6.053f,0,2.44f},{.068f,1.63f,.067f},heat);
    if (detail) return;
    for (int i=0;i<26;++i) {
        float x=-5.54f+.44f*i;
        sheet(g,{x,-1.217f,1.3f},across*.078f,Up*2.2f,steel(tint(color,.56f)));
        sheet(g,{x+.066f,-1.218f,1.3f},across*.04f,Up*2.2f,steel(tint(color,1.42f)));
    }
    g.box({0,-1.256f,1.42f},{6.77f,.081f,1.04f},enamel);
    g.text({0,-1.31f,1.42f},-across,Up,"RIMEHOOK ICE",.79f,lit(0xd2eafa,1.25f));
    for (float s:{-1.f,1.f}) {
        for (float z:{.36f,1.25f,2.22f})
            g.box({-6.047f,s*1.069f,z},{.109f,.32f,.089f},alloy);
        g.box({-6.081f,s*.47f,.92f},{.074f,.54f,.077f},oxide);
        g.box({-6.036f,s*.26f,1.31f},{.062f,.051f,2.27f},iron);
    }
    sheet(g,{-6.028f,-.91f,1.73f},-along*.28f,Up*.28f,Mat{0xe5d8bf});
    sheet(g,{-6.03f,.88f,2},-along*.37f,Up*.16f,safety);
    for (int i=0;i<9;++i)
        sheet(g,{6.27f,0,1.42f+.096f*i},along*1.74f,Up*.051f,gasket);
}

void transferHoist(Geo g,int detail) {
    constexpr Mat gantry{0xc76b30,.5f,.27f,.19f,Surface::Metal};
    for (float x:{-8.6f,8.6f})
        solidBox(g,{x,0,.37f},{1.02f,8.67f,.79f},iron);
    if (g.mesh.layout) return;
    g.box({0,0,9.57f},{21.75f,1.64f,1.13f},gantry);
    for (float x:{-8.6f,8.6f}) {
        for (float s:{-1.f,1.f})
            g.beam({x,0,9.35f},{x,s*3.52f,.31f},.56f,.69f,gantry);
        g.box({x,0,10.25f},{.41f,.41f,.31f},lit(0xff3036,8));
        if (detail==2) continue;
        g.box({x,0,4.31f},{.37f,4.24f,.31f},iron);
        g.box({x,-.95f,8.96f},{1.83f,.62f,.22f},lit(0xffdf9e,6));
        g.box({x,0,.045f},{.34f,34,.122f},iron);
        if (detail) continue;
        for (float y:{-3.67f,-2.83f,2.83f,3.67f})
            g.tube({x-.61f,y,.48f},{x+.61f,y,.48f},.36f,gasket,10);
        for (float s:{-1.f,1.f})
            g.beam({x,s*1.01f,6.87f},{x*.73f,s*.62f,9.31f},.31f,.29f,iron);
    }
    if (detail==2) return;
    g.box({3.3f,0,8.68f},{4.83f,2.09f,.74f},iron);
    g.box({3.3f,0,6.54f},{5.97f,2.27f,.32f},safety);
    for (float x:{1.27f,5.33f}) {
        for (float y:{-.85f,.85f})
            g.box({x,y,7.51f},{.055f,.055f,1.68f},gasket);
    }
    g.box({-6.79f,-.65f,8.08f},{2.41f,2.19f,1.96f},enamel);
    sheet(g,{-6.79f,-1.76f,8.21f},across*2.24f,Up*1.09f,lit(0xffb75f,3));
    if (detail) return;
    g.box({0,-1.19f,9.09f},{21.8f,.84f,.117f},iron);
    for (float h:{9.66f,10.18f})
        g.box({0,-1.56f,h},{21.69f,.069f,.069f},safety);
    for (int i=-8;i<=8;++i) {
        float x=i*1.35f;
        g.box({x,-1.56f,9.63f},{.069f,.069f,1.13f},safety);
        g.box({x,-.84f,9.61f},{.128f,.118f,.97f},oxide);
    }
    hazard(g.local({3.3f,-1.15f,6.54f}),5.81f,.26f);
    cable(g,{-8.6f,0,9.07f},{1.26f,0,8.77f},2.47f,.09f,gasket);
    for (int i=-1;i<=1;++i)
        g.box({-6.79f+i*.59f,-1.78f,8.21f},{.076f,.12f,1.15f},iron);
}

void marshallingYard(Geo g,int detail) {
    transferHoist(g.local({94,23.6f,yard}),detail);
    coldStore(g.local({66,13,yard}),0x637b88,detail);
    coldStore(g.local({97.3f,23.6f,yard}),0x954b3e,detail);
    coldStore(g.local({121,16,yard}),0x587081,detail);
    coldStore(g.local({121,16,yard+2.58f}),0xb1a892,detail);
    coldStore(g.local({42,19,pad}),0x6e838e,detail);
    if (detail==2) return;
    coldStore(g.local({43.8f,22,pad}),0x9b5335,detail);
    coldStore(g.local({62,34,yard}),0xc3b8a3,detail);
    coldStore(g.local({77,38,yard}),0x395977,detail);
    coldStore(g.local({111.5f,41,yard},Pi*.5f),0x49627a,detail);
    coldStore(g.local({115,41,yard},Pi*.5f),0xab7043,detail);
    for (float x:{58.f,80.f,108.f}) {
        Geo fence=g.local({x,5.9f,yard});
        solidBox(fence,{9.5f,0,.35f},{19,.49f,.74f},cast);
        solidBox(fence,{9.5f,0,1.73f},{19,.08f,.081f},iron);
        if (g.mesh.layout) continue;
        for (int i=0;i<6;++i) {
            float at=.15f+i*3.74f;
            fence.box({at,0,1.23f},{.14f,.15f,1.11f},iron);
            fence.box({at,0,1.8f},{.21f,.19f,.13f},heat);
            if (detail) continue;
            if (i<5) {
                fence.beam({at,0,.68f},{at+3.74f,0,1.72f},.046f,.047f,alloy);
                fence.beam({at,0,1.72f},{at+3.74f,0,.68f},.046f,.047f,alloy);
            }
            hazard(fence.local({at+.51f,-.258f,.4f}),1.14f,.25f);
        }
    }
    for (float x:{58.f,90.f,122.f}) {
        Geo post=g.local({x,47,yard});
        solidBox(post,{0,0,4.35f},{.22f,.25f,8.77f},iron);
        if (g.mesh.layout) continue;
        post.box({0,0,8.78f},{2.41f,.26f,.24f},alloy);
        for (float s:{-1.f,1.f}) {
            post.box({s*.85f,-.18f,8.77f},{.79f,.64f,.44f},enamel);
            post.box({s*.85f,-.43f,8.61f},{.69f,.19f,.19f},lit(0xb5e9ff,6));
        }
        if (!detail && x>58) {
            cable(post,{0,0,8.63f},{-32,0,8.63f},2.51f,.053f,gasket,15);
            cable(post,{0,0,8.36f},{-32,0,8.36f},2.73f,.042f,gasket,15);
        }
    }
}

// The tide leaves a dull fringe above the weed and a polished strip at its foot.
// Tie the ends of each strip to the next caisson.
void tideStain(Geo wall,float width,float tide,Rng rng) {
    constexpr Mat film{0x243a37,.16f,0,0,Surface::Concrete};
    constexpr Mat weed{0x30433a,.36f,0,0,Surface::Concrete};
    constexpr Mat salt{0x626963,.61f,0,0,Surface::Concrete};
    constexpr Mat slick{0x293e38,.15f,0,0,Surface::Concrete};
    for (int i=0;i<=12;++i) {
        float x=width*i/12;
        float wash=rng.range(.12f,.38f);
        float fringe=tide-rng.range(.04f,.47f);
        float crest=tide+rng.range(.01f,.21f);
        if (i==0 || i==12) {
            wash=.21f;
            fringe=tide-.24f;
            crest=tide+.07f;
        }
        auto sample=[&](float z,Mat m) {
            return wall.vertex({x,-.008f,z},-along,{x*.32f,z*.32f},m);
        };
        auto base=sample(-.04f,film);
        sample(wash,film);
        sample(fringe,weed);
        sample(crest,salt);
        if (!i) continue;
        for (int j=0;j<3;++j) {
            auto k=base+j;
            wall.face(k-4,k,k+1);
            wall.face(k-4,k+1,k-3);
        }
    }
    for (int i=0;i<5;++i) {
        float x=i*width/5+rng.range(.07f,width/5-.45f);
        float wet=rng.range(.48f,tide-.16f);
        for (float w:{rng.range(.063f,.25f),.042f}) {
            float low=rng.range(.09f,.25f);
            wall.quad({x,-.014f,low},{x+w*.61f,-.014f,low+.09f},
                      {x+w,-.014f,wet},{x-.016f,-.014f,wet+.032f},slick);
            wet*=.79f;
            x+=w+.053f;
        }
    }
}

void berthDrain(Geo g,Rng rng) {
    // The grille sits under a projecting lintel. Runoff darkens the concrete
    // all the way to the basin, with a narrower iron stain under each jamb.
    constexpr Mat rust{0x705645,.49f,0,0,Surface::Concrete};
    for (int i=-2;i<=2;++i) {
        float x=i*.15f;
        float depth=i==0 ? 2.48f : rng.range(.29f,1.22f);
        float half=rng.range(.018f,.059f);
        Mat runoff{tint(0x626b65,rng.range(.92f,1.09f)),.23f,0,0,Surface::Concrete};
        if (!i) runoff={0x404e48,.19f,0,0,Surface::Concrete};
        g.quad({x-half,-.018f,-depth},{x+half*.39f,-.018f,-depth+.048f},
               {x+half,-.018f,0},{x-.071f,-.018f,0},runoff,{.08f,depth*.5f});
    }
    sheet(g,{0,-.035f,.18f},across*.84f,Up*.36f,gasket);
    for (float s:{-1.f,1.f}) {
        float x=s*.36f;
        g.tri({x,-.023f,rng.range(-.84f,-.32f)},{x+.043f,-.023f,0},{x-.041f,-.023f,0},rust);
        g.box({s*.4f,-.064f,.18f},{.065f,.14f,.37f},iron);
    }
    for (int i=-2;i<=2;++i)
        sheet(g,{i*.135f,-.082f,.18f},across*.032f,Up*.36f,steel(0x596464,.45f));
    g.box({0,-.079f,.375f},{.99f,.18f,.09f},cast);
    g.box({0,-.053f,.008f},{.87f,.13f,.045f},steel(0x785a44,.51f));
}

void berthFender(Geo g,Rng rng) {
    // Keep the wear grooves between the original steel straps.
    constexpr Mat worn{0x3f4849,.41f,0,0,Surface::Rubber};
    for (float s:{-1.f,1.f}) {
        sheet(g,{s*.179f,-.435f,3.22f},across*.042f,Up*3.01f,gasket);
        for (float z:{1.65f,4.8f})
            g.tube({s*.217f,-.489f,z},{s*.217f,-.522f,z},.046f,alloy,6);
    }
    for (int i=0;i<3;++i) {
        float x=(i-1)*.081f;
        float z=rng.range(2.66f,3.3f);
        g.tri({x-.035f,-.437f,z-.71f},{x+.028f,-.437f,z-.39f},
              {x+.017f,-.437f,z+rng.range(.44f,1.31f)},worn);
    }
    constexpr Mat wet{0x1b2b2c,.23f,0,0,Surface::Rubber};
    float line=rng.range(1.f,1.21f);
    g.quad({-.275f,-.436f,.1f},{.275f,-.436f,.1f},{.275f,-.436f,line},{-.275f,-.436f,line+.055f},wet);
}

constexpr V2 ferryBerth{-766,1090};

// Use the actual submerged edges emitted by terrainGeometry. This keeps
// the face trim and fenders on the same course as the clipped shoreline.
void ferryWall(Mesh& mesh) {
    const auto end=mesh.indices.size();
    for (std::size_t i=0;i<end;i+=3) {
        const Vertex& first=mesh.vertices[mesh.indices[i]];
        if (first.p.z>=0 || first.n.x<.99f) continue;
        V3 a=first.p,b=mesh.vertices[mesh.indices[i+1]].p,c=mesh.vertices[mesh.indices[i+2]].p;
        if (b.z!=a.z || c.z<=0 || b.y-a.y<5) continue;
        float width=len(b-a);
        Geo wall{mesh,pose({a.xy(),0},heading((b-a).xy()))};
        Rng rng{mixBits(unsigned(std::lround(a.y*10)))};
        tideStain(wall,width,c.z,Rng{rng.next()});
        berthFender(wall.local({width*.5f,0,0}),Rng{rng.next()});
        // The formwork left a shallow bevel and a shadow below each lift.
        for (float z:{2.46f,3.93f}) {
            wall.quad({0,0,z-.043f},{width,0,z-.043f},{width,-.028f,z},{0,-.028f,z},
                      {0x545b59,.71f});
            wall.quad({0,-.028f,z},{width,-.028f,z},{width,0,z+.025f},{0,0,z+.025f},
                      {0x898c83,.59f});
        }
        sheet(wall,{.039f,-.005f,3.33f},across*.065f,Up*4.12f,{0x444b49,.69f});
        // Keep the outfalls clear of the gangway and its floating landing.
        float outlet=width*.23f;
        Geo drain=wall.local({outlet,0,2.46f});
        if (std::abs(drain.frame.origin.y-ferryBerth.y)>4 && int(a.y/16)%2==0)
            berthDrain(drain,Rng{rng.next()});
    }
}

// Tidemark follows the filled-in piers. Leave a clear walk between each
// court and the raised sidewalk, and keep the working seawall unobstructed.
bool clearCourt(const City& city,const Frame& court,float half) {
    for (float x:{-half,0.f,half}) {
        for (float y:{-5.f,0.f,5.f}) {
            V2 p=court.point({x,y,0}).xy();
            if (waterAt(p) || terrainAt(p)!=6) return false;
        }
    }
    int cx=cellCoord(court.origin.x),cy=cellCoord(court.origin.y);
    for (int y=cy-1;y<=cy+1;++y) for (int x=cx-1;x<=cx+1;++x) {
        auto it=city.cells.find(cellKey(x,y));
        if (it==city.cells.end()) continue;
        for (int id:it->second.lots) {
            const Lot& lot=city.lots[id];
            V3 d=lot.base-court.origin;
            V2 front=dir(lot.yaw);
            float c=std::abs(dot(front,court.x.xy())),s=std::abs(dot(front,court.y.xy()));
            if (std::abs(dot(d,court.x))<half+4+.5f*(c*lot.size.x+s*lot.size.y) &&
                std::abs(dot(d,court.y))<9+.5f*(s*lot.size.x+c*lot.size.y)) return false;
        }
        for (Span span:it->second.spans) {
            const Road& road=city.roads[span.road];
            if (road.deck==Deck::Tunnel) continue;
            V3 a=road.path[span.segment],b=road.path[span.segment+1];
            V3 d=(a+b)*.5f-court.origin,r=(b-a)*.5f;
            float margin=road.edgeRadius()+3.f;
            if (std::abs(dot(d,court.x))<half+margin+std::abs(dot(r,court.x)) &&
                std::abs(dot(d,court.y))<5+margin+std::abs(dot(r,court.y))) return false;
        }
    }
    return true;
}

constexpr Mat surveyBlue=lit(0x51d4f1,1.18f);
constexpr Mat brass{0xc38449,.34f,.52f,.18f,Surface::Metal};
constexpr Mat cedar{0xc38253,.47f,0,.13f};
constexpr Mat opal=lit(0xffcc87,3.6f);

void pierStones(Geo g,float half,int detail,Rng rng) {
    constexpr Mat slate{0x657075,.37f,0,.1f,Surface::Concrete};
    constexpr Mat stoneAverage{0x939795,.34f,0,.14f,Surface::Concrete};
    float start=rng.range(-half+1,half-13);
    g.box({0,0,-.036f},{2*half,10,.072f},detail ? stoneAverage : slate);
    if (!detail) {
        for (int row=0;row<6;++row) {
            float y=-4.5f+row*1.5f;
            float x=-half+.5f;
            while (x<half-.5f) {
                float end=std::min(half-.5f,x+(row%2 && x==-half+.5f ? 1.25f : 2.5f));
                float value=rng.range(.88f,1.07f);
                Mat stone{tint(row==1 || row==4 ? 0x8b8179 : 0x9da5a3,value),
                          rng.range(.23f,.44f),0,.14f,Surface::Concrete};
                g.quad({x+.014f,y,.009f},{end-.014f,y,.009f},{end-.014f,y+1.47f,.009f},
                       {x+.014f,y+1.47f,.009f},stone,{(end-x)*.4f,.6f},{rng.value(),rng.value()});
                x=end;
            }
        }
    }
    // Eleven divisions, one per minute between the surge and the last sailing.
    sheet(g,{start+6,-4.74f,.008f},across*12.4f,along*.23f,enamel);
    sheet(g,{start+6,-4.74f,.014f},across*12,along*.082f,surveyBlue);
    if (detail) return;
    for (int i=0;i<=11;++i) {
        float x=start+12.f*i/11;
        sheet(g,{x,-4.74f,.019f},across*.091f,along*(i%11 ? .32f : .49f),brass);
    }
}

void plantedPier(Geo g,bool flowering,Rng rng,int detail) {
    if (detail<2) solidBox(g,{0,0,.29f},{5.4f,2.47f,.58f},cast);
    if (!detail) solidBox(g,{0,0,.604f},{5.56f,2.6f,.099f},iron);
    constexpr Mat bark{0x705039,.72f,0,.12f};
    RGB leaf=flowering ? mixColor(0xb3565e,0xe29384,rng.value()) :
                         mixColor(0x32786c,0x91ad65,rng.value());
    V3 fork{rng.range(-.3f,.3f),0,rng.range(1.65f,2.3f)};
    if (g.fixture({.4f,.4f},fork.z-.51f,{0,0,.51f})) return;
    float height=rng.range(3.75f,4.96f),phase=rng.range(0,Tau);
    if (detail==2) {
        V3 center{.18f,-.33f,height-.36f};
        g.cone({0,0,-.05f},center,.2f,.095f,bark,3,false);
        for (int i=0;i<2;++i) g.bough(center,{dir(phase+Pi*.5f*float(i))*2.6f,0},Up*1.7f,
                                      (flowering ? Picture::Bloom : Picture::Crown)+i,mixColor(leaf,0xffffff,.72f));
        return;
    }
    for (float side:{-1.f,1.f})
        sheet(g,{side*2.71f,0,.43f},along*1.95f,Up*.08f,opal);
    g.cone({0,0,.51f},fork,.2f,.115f,bark,detail ? 3 : 7,false);
    for (int i=0;i<6;++i) {
        V2 ray=dir(phase+2.4f*i);
        float spread=i==5 ? .22f : rng.range(1.11f,1.57f);
        V3 end{ray*spread+V2{.18f,-.33f},height-.96f+i*.23f};
        float size=rng.range(.98f,1.33f);
        Rng cluster{rng.next()};
        if (detail && (i==3 || i==4)) continue;
        if (detail) {
            g.cone(fork-Up*.08f,end,.109f,.028f,bark,3,false);
        } else {
            V3 bend=lerp(fork,end,.61f)+V3{ray*.27f,-.31f};
            g.cone(fork-Up*.08f,bend,.114f,.068f,bark,4,false);
            g.cone(bend-unit(end-bend)*.048f,end,.069f,.028f,bark,4,false);
        }
        const float spreadRadius = size*(detail ? 1.24f : 1.06f);
        g.leafCluster(end,{spreadRadius,spreadRadius,spreadRadius*.84f},.18f,
                      tint(leaf,.82f+i*.056f),cluster,detail,flowering);
    }
    if (detail) return;
    sheet(g,{0,0,.658f},across*5.26f,along*2.31f,{0x312823,.86f});
    sheet(g,{0,-1.241f,.43f},across*4.81f,Up*.061f,lit(0xffba71,1.45f));
    for (int i=0;i<42;++i) {
        V3 root{rng.range(-2.4f,2.4f),rng.range(-.94f,.94f),.65f};
        V3 fan{dir(rng.range(0,Tau))*.16f,0};
        V3 peak=root+V3{right(fan.xy()),rng.range(.2f,.52f)};
        g.tri(root-fan,root+fan,peak,{tint(0x759956,rng.range(.7f,1.3f)),.54f,0,.14f});
    }
}

// The old ferry sheds caught rain in a central valley. These smaller roofs
// carry it down the same hollow stanchions that support the reading lights.
void readingBench(Tile& out,Geo g,int detail) {
    constexpr Mat bronze{0x735742,.36f,.45f,.16f,Surface::Metal};
    if (detail<2) {
        solidBox(g,{0,0,.19f},{5.35f,.74f,.38f},enamel);
        solidBox(g,{0,0,.443f},{5.9f,1.07f,.126f},cedar);
        for (float x:{-3.38f,3.38f}) {
            solidBox(g,{x,0,1.49f},{.25f,.27f,2.98f},iron);
            if (!detail) solidBox(g,{x,0,.19f},{.56f,.58f,.38f},cast);
        }
    }
    if (g.fixture({5.57f,.125f},.35f,{0,0,.593f})) return;
    for (float side:{-1.f,1.f}) {
        V3 run{0,2.18f*side,.49f},ridge{0,0,2.94f};
        V3 eave=ridge+run;
        sheet(g,ridge+run*.5f,across*(9*side),run,cedar);
        sheet(g,eave+Up*.094f,across*(-9*side),Up*.188f,bronze);
        sheet(g,eave+V3{0,.008f*side,.072f},across*(-8.84f*side),Up*.068f,opal);
        if (detail==2) {
            V3 post{side*3.38f,0,1.47f};
            sheet(g,post,along*.27f,Up*3.06f,iron);
            sheet(g,post,across*.25f,Up*3.06f,iron);
            continue;
        }
        sheet(g,ridge+run*.5f+Up*.188f,across*(9*side),run,iron);
        for (float x:{-4.5f,4.5f}) {
            V3 mid=ridge+run*.5f+across*x;
            sheet(g,mid+Up*.094f,run,Up*.188f,bronze);
            sheet(g,mid+V3{.002f*x,0,.069f},run*.93f,Up*.064f,opal);
        }
        if (detail) continue;
        float x=side*3.38f;
        g.box({x,0,.4f},{.45f,.48f,.09f},brass);
        sheet(g,{x,-.142f,1.61f},across*.076f,Up*2.18f,opal);
        for (float y:{-1.7f,1.7f})
            g.beam({x,0,2.15f},{x,y,3.32f},.145f,.14f,iron);
        for (int i=1;i<=6;++i)
            sheet(g,ridge+run*(i/7.f)-Up*.005f,across*8.99f,unit(run)*.044f,bronze);
    }
    if (detail==2) return;
    sheet(g,{0,-.378f,.301f},across*5.12f,Up*.079f,opal);
    if (detail) return;
    g.box({0,0,2.91f},{8.94f,.33f,.18f},iron);
    g.box({0,0,2.796f},{6.22f,.23f,.05f},opal);
    for (float x:{-2.47f,0.f,2.47f})
        g.box({x,0,.697f},{.09f,.096f,.41f},brass);
    for (int i=0;i<3;++i)
        g.box({0,0,.64f+.128f*i},{5.57f,.125f,.094f},cedar);
    for (int i=-3;i<=3;++i)
        sheet(g,{0,i*.134f,.51f},across*5.89f,along*.014f,bronze);
    out.lights.push_back({g.frame.point({0,0,2.74f}),0xffb66a,7.8f,2400,-Up,69});
}

void floodGauge(Geo g,bool helix,int detail) {
    // The blue inlay records Lantern's 2068 high water above the pavement.
    solidBox(g,{0,0,1.12f},{.48f,1.34f,2.36f},iron);
    if (!detail) solidBox(g,{0,0,.106f},{.91f,1.68f,.212f},cast);
    if (g.mesh.layout) return;
    for (float side:{-1.f,1.f}) {
        Geo face=g.local({},side>0 ? Pi : 0.f);
        sheet(face,{-.256f,0,1.84f},along*1.34f,Up*.102f,surveyBlue);
        sheet(face,{0,-.678f,1.84f},across*.48f,Up*.102f,surveyBlue);
        if (detail) continue;
        sheet(face,{-.249f,0,1.15f},along*1.22f,Up*2.18f,enamel);
        face.text({-.263f,0,2.05f},along,Up,"2068",.31f,opal);
        face.text({-.263f,.12f,1.56f},along,Up,helix ? "00:29" : "6 FT",.212f,lit(0xbbe6ea,1.6f));
        face.text({-.263f,.12f,1.22f},along,Up,helix ? "HELIX" : "LANTERN",.177f,lit(0xdcb486,1.1f));
        if (helix) {
            // The laboratory's two records diverge after the gate shuts.
            sheet(face,{-.262f,-.134f,.67f},along*.34f,Up*.036f,brass);
            for (float slope:{-1.f,1.f})
                sheet(face,{-.262f,.296f,.67f+.166f*slope},{0,.47f,.28f*slope},
                      Up*.036f,slope>0 ? surveyBlue : brass);
        }
        for (int i=0;i<15;++i)
            sheet(face,{-.259f,-.47f,.24f+i*.1f},along*(i%5 ? .115f : .243f),Up*.035f,brass);
    }
    if (!detail) g.box({0,0,2.34f},{.58f,1.41f,.084f},brass);
}

void tidemark(Tile& out,const City& city,const Cell& cell,int detail) {
    for (Span span:cell.spans) {
        const Road& road=city.roads[span.road];
        if (road.name!="Tidemark Drive" || road.deck!=Deck::Ground) continue;
        // One owner per court, even on bends or across a streaming boundary.
        int count=int((road.length()-32)/45);
        if (count<1) continue;
        float step=(road.length()-32)/count;
        float a=road.arc[span.segment],b=road.arc[span.segment+1];
        int i=int(((a+b)*.5f-16)/step);
        float station=16+(i+.5f)*step;
        if (i<0 || i>=count || station<a || station>=b) continue;
        Rng rng{mixBits(unsigned(i)^unsigned(std::lround(road.length()*10)))};
        station+=rng.range(-1.8f,1.8f);
        V3 p=road.at(station);
        V2 axis=unit(road.tangent(station).xy());
        bool covered=i%5==0 || i%5==3;
        bool gauge=i%5==2;
        float half=rng.index(2) ? 13.f : 15.5f;
        float offset=road.edgeRadius()+rng.range(10.8f,gauge ? 16.f : 13.f);
        Frame court=pose(p+V3{right(axis)*offset,yard+.04f},heading(axis));
        if (!clearCourt(city,court,half)) continue;
        Geo g{out.mesh,court};
        float side=rng.index(2) ? 1.f : -1.f;
        float x=side*(half-4.6f);
        bool helix=zoneAt(p.xy())==Zone::Helix;
        bool flowering=rng.index(helix ? 5 : 2)==0;
        if (!g.mesh.layout && detail<2) pierStones(g,half,detail,Rng{mixBits(rng.seed)});
        Geo tree=g.local({x,rng.range(-2.f,2.f),0});
        plantedPier(tree,flowering,Rng{rng.next()},detail);
        if (covered) {
            bool crosswise=rng.index(3)==0;
            float y=crosswise ? 0.f : rng.range(-1.6f,1.6f);
            readingBench(out,g.local({-side*4.75f,y,0},crosswise ? Pi*.5f : 0.f),detail);
        } else {
            if (gauge) floodGauge(g.local({-side*5.4f,-2.5f,0}),helix,detail);
            else {
                Geo companion=g.local({-x*.62f,rng.range(-2.f,2.f),0});
                plantedPier(companion,false,Rng{rng.next()},detail);
            }
            if (!g.mesh.layout && !detail) {
                sheet(tree,{0,-1.03f,.67f},across*.49f,along*.16f,opal);
                out.lights.push_back({tree.frame.point({0,-1.03f,.72f}),0xffc18a,5,810,
                                      tree.frame.vector(unit(V3{0,.32f,1})),52});
            }
        }
    }
}

} // namespace

void quayGeometry(Tile& out,const City& city,const Cell& cell,int detail) {
    if (!detail && !out.mesh.layout && cell.x==cellCoord(ferryBerth.x) && cell.y==cellCoord(ferryBerth.y))
        ferryWall(out.mesh);
    tidemark(out,city,cell,detail);
    if (city.garage.road<0 || cell.y!=cellCoord(city.garage.p.y)) return;
    Geo g{out.mesh,pose(city.garage.p,city.garage.yaw)};
    if (cell.x==cellCoord(city.garage.p.x)) {
        launchApron(g,city.roads[city.garage.road],detail);
        inspectionRoof(out,g.local({0,0,roofLift}),detail);
        cooperative(out,g,detail);
    }
    if (cell.x==cellCoord(city.garage.p.x+33.5f)) {
        mergeRail({out.mesh},city);
        portScreen(out,g.local({33.5f,9.69f,pad},radians(15)),detail);
        marshallingYard(g,detail);
    }
}

} // namespace night
