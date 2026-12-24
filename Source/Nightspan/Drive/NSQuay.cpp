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
    g.box({0,0,(5.76f+foot)*.5f},{.44f,.48f,5.76f-foot},iron);
    if (detail==2) return;
    g.beam({0,.04f,4.18f},{0,-1.06f,5.76f},.29f,.32f,iron);
    g.beam({0,.13f,3.9f},{0,2.7f,5.76f},.24f,.3f,iron);
    g.box({0,0,foot+.415f},{.89f,.86f,.85f},cast);
    g.box({0,0,foot+.885f},{.76f,.74f,.115f},oxide);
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
        arch(g.local({x,0,0}),detail);
    }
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

// A wheel rack, an empty two-post lift and a tool chest. Keep the
// opening hollow so the near post travels across the bench in the orbit.
void pitEquipment(Geo g) {
    g.box({0,4.58f,.51f},{5.8f,.75f,1.02f},enamel);
    g.box({0,4.55f,1.04f},{5.91f,.88f,.095f},alloy);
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
        g.torus({x,4.735f,2.14f},along,.055f,.02f,alloy,8,4);
    }
    g.box({-.99f,4.51f,1.46f},{1.12f,.13f,.72f},gasket);
    sheet(g,{-.99f,4.437f,1.46f},across*.97f,Up*.58f,lit(0x36778c,2));
    for (int i=0;i<5;++i)
        sheet(g,{-1.1f,4.431f,1.31f+.067f*i},across*(.59f-.067f*i),Up*.02f,ice);
    g.box({0,4.56f,2.5f},{5.85f,.8f,.128f},iron);
    g.box({0,4.29f,2.42f},{5.46f,.11f,.05f},heat);
    g.box({0,4.84f,3.43f},{5.85f,.38f,.18f},iron);

    for (float s:{-1.f,1.f}) {
        float x=s*1.45f;
        g.box({x,2,.09f},{.66f,.82f,.18f},alloy);
        g.box({x,2,1.53f},{.31f,.32f,3.05f},lacquer(0xd34a24));
        g.box({x,1.83f,1.7f},{.138f,.044f,2.64f},iron);
        g.box({x,2,.49f},{.46f,.49f,.32f},safety);
        for (float y:{1.f,3.f})
            g.beam({x,2,.45f},{x*.42f,y,.45f},.15f,.135f,safety);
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

void inspectionBay(Tile& out,Geo g,int detail) {
    g.box({0,2.35f,4.23f},{7.92f,5.96f,1.13f},enamel);
    g.box({0,5.17f,1.83f},{7.8f,.32f,3.67f},iron);
    sheet(g,{0,4.997f,1.86f},across*7.34f,Up*3.62f,lit(0xf38b40,1.75f));
    for (float x:{-3.76f,3.76f})
        g.box({x,2.51f,1.83f},{.31f,5.08f,3.68f},iron);
    g.box({0,-.68f,4.65f},{7.82f,.135f,.095f},rose);
    if (detail==2) return;
    g.text({.32f,-.659f,4.13f},-across,Up,"MOTOR CO-OP",.72f,lit(0xff6297,6),.48f);
    g.box({0,0,3.59f},{7.59f,.56f,.27f},alloy);
    g.box({0,-.15f,3.44f},{6.97f,.15f,.064f},heat);
    g.box({0,2.56f,.015f},{7.31f,5.2f,.11f},steel(0x837361,.32f));
    for (float x:{-3.64f,3.64f}) {
        g.box({x,-.069f,1.81f},{.17f,.174f,3.6f},safety);
        g.box({x,-.164f,2.42f},{.11f,.042f,1.74f},heat);
    }
    if (detail) return;
    pitEquipment(g.local({0,0,.07f}));
    for (float x:{-3.64f,3.64f}) {
        g.box({x,-.49f,.51f},{.32f,.36f,1.02f},enamel);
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
    out.lights.push_back({g.frame.point({0,-.22f,3.26f}),0xff832e,11,4900});
}

void shutter(Geo g,int detail) {
    sheet(g,{0,-.011f,1.88f},across*5.18f,Up*3.76f,iron);
    sheet(g,{0,-.025f,2.34f},across*4.88f,Up*.61f,lit(0xffb462,2.4f));
    g.box({0,-.28f,4.02f},{5.74f,.64f,.19f},enamel);
    g.box({0,-.47f,3.91f},{4.85f,.14f,.06f},heat);
    if (detail) return;
    for (float x:{-2.65f,2.65f}) {
        g.box({x,-.093f,1.94f},{.145f,.21f,3.88f},alloy);
        g.box({x,-.13f,.51f},{.269f,.31f,1.04f},safety);
    }
    for (int i=-3;i<=3;++i)
        g.box({.61f*i,-.053f,2.34f},{.046f,.094f,.68f},gasket);
    for (int i=1;i<26;++i) {
        float z=.14f*i;
        if (z<2 || z>2.66f)
            sheet(g,{0,-.024f,z},across*5.15f,Up*.025f,steel(0x192a36));
    }
    g.box({0,-.085f,.077f},{5.18f,.17f,.15f},gasket);
    sheet(g,{-1.45f,-.036f,1.23f},across*.81f,Up*.8f,Mat{0xf4e6cc,.67f,0,.45f,Surface::Marking});
    g.tri({-1.21f,-.04f,1.63f},{-1.045f,-.04f,1.49f},{-1.045f,-.04f,1.63f},iron);
}

void cooperative(Tile& out,Geo g,int detail) {
    inspectionBay(out,g.local({12.49f,14.76f,pad},radians(-52)),detail);
    g.box({-5.27f,16.2f,2.47f},{22.6f,10.4f,5.09f},enamel);
    g.box({-5.27f,10.91f,4.79f},{22.74f,.25f,.19f},ice);
    if (detail==2) return;
    g.box({-5.27f,16.06f,5.08f},{23.06f,11.27f,.2f},iron);
    for (float x:{-13.f,-6.f,1.f}) shutter(g.local({x,11,pad}),detail);
    g.text({1.f,10.979f,4.37f},-across,Up,"WEST QUAY",.71f,lit(0xb4f8ff,4),.85f);
    if (detail) return;
    for (float x:{-16.36f,-9.5f,-2.5f,4.57f}) {
        g.tube({x,10.73f,pad},{x,10.73f,5.09f},.093f,alloy,10,false);
        for (float z:{.38f,2.82f,4.11f})
            g.box({x,10.826f,z},{.27f,.386f,.066f},oxide);
    }
    for (int i=0;i<2;++i)
        cable(g,{-9.5f,10.71f,4.78f},{-2.5f,10.71f,4.78f},.41f+i*.14f,.046f,gasket);
}

// The screen hangs from a pair of old slipway guide posts. A rear catwalk
// and ladder give it a different silhouette on the return from Ferry Street.
void portScreen(Tile& out,Geo g,int detail) {
    g.box({0,0,7.62f},{.61f,5.66f,10.88f},enamel);
    g.poster({-.319f,0,7.62f},along,1,5.24f,10.48f,5.4f);
    for (float s:{-1.f,1.f}) {
        float y=s*1.86f;
        g.box({.52f,y,6.35f},{.48f,.38f,12.75f},iron);
        if (detail==2) continue;
        g.box({.46f,y,.36f},{1.48f,1.04f,.74f},cast);
        g.box({.49f,y,.77f},{1.25f,.87f,.1f},oxide);
        g.box({-.32f,s*2.737f,7.62f},{.116f,.098f,10.83f},alloy);
        g.box({0,s*2.84f,7.62f},{.29f,.052f,10.62f},ice);
        if (detail) continue;
        g.beam({.53f,y,3.39f},{1.97f,y,pad},.18f,.23f,iron);
        g.box({1.95f,y,.058f},{.67f,.75f,.168f},oxide);
        for (int i=0;i<12;++i) {
            float z=2.58f+.91f*i;
            g.tube({-.386f,s*2.732f,z},{-.367f,s*2.732f,z},.036f,gasket,6);
            g.box({.49f,y,z},{.58f,.44f,.087f},alloy);
        }
    }
    if (detail==2) return;
    g.box({0,0,13.13f},{1.03f,5.95f,.149f},iron);
    g.box({0,0,2.08f},{.95f,5.91f,.23f},iron);
    g.box({-.46f,0,1.97f},{.12f,5.51f,.089f},ice);
    g.box({.47f,0,1.67f},{.32f,3.49f,.87f},enamel);
    g.text({.289f,0,1.67f},along,Up,"WEST QUAY",.537f,lit(0xe2fbff,3));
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
    g.box({0,0,.13f},{.76f,.71f,.3f},cast);
    g.box({0,0,.88f},{.51f,.49f,1.25f},safety);
    g.box({0,0,1.43f},{.54f,.55f,.57f},enamel);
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
    g.box({length*.5f,0,.29f},{length,.294f,.61f},cast);
    g.box({length*.5f,0,.82f},{length,.142f,.106f},alloy);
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

void servicePad(Geo g,int detail) {
    // Step down from the back of the road kerb. Carry the pad under the
    // workshop and around the turn before dropping to the lower freight yard.
    constexpr V3 edges[]={{-18,4.56f,pad},{56,4.56f,pad},{56,23.94f,pad},{-18,23.94f,pad}};
    g.quad(edges[0],edges[1],edges[2],edges[3],cast,{30.83f,8.08f});
    for (int i=0;i<4;++i) {
        V3 a=edges[i],b=edges[(i+1)%4],drop=Up*(pad-yard+.025f);
        g.quad(a-drop,b-drop,b,a,cast,{len(b-a)/2.4f,.11f});
    }
    if (detail) return;
    for (int i=0;i<14;++i) {
        float x=-15.5f+i*5;
        sheet(g,{x,14.21f,pad+.005f},across*.021f,along*19.21f,enamel);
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

void launchApron(Geo g,int detail) {
    servicePad(g,detail);
    if (detail==2) return;
    crashRail(g.local({9.43f,6.39f,pad}),12.19f,5,detail);
    crashRail(g.local({23.4f,6.39f,pad}),16.55f,7,detail);
    crashRail(g.local({40,6.39f,pad},-.09f),15.65f,6,detail);
    reader(g.local({8.85f,6.85f,pad},-.75f),detail);
    reader(g.local({22.53f,6.85f,pad},-.52f),detail);
    if (detail) return;
    for (int i=0;i<17;++i) {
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
    for (float x:{8.85f,22.53f}) {
        for (float s:{-1.f,1.f}) {
            Geo bollard=g.local({x+.63f*s,7.26f,pad});
            bollard.box({0,0,.07f},{.38f,.37f,.14f},iron);
            bollard.tube({0,0,.129f},{0,0,1.11f},.105f,safety,8);
            for (float z:{.65f,.92f})
                bollard.tube({0,0,z},{0,0,z+.124f},.112f,gasket,8,false);
        }
    }
}

// Insulated containers stacked in the marshalling lanes. The freezer plant
// and paired bars on the end doors read first along the eastbound tangent.
void coldStore(Geo g,RGB color,int detail) {
    Mat paint{color,.47f,.29f,.16f,Surface::Metal};
    g.box({0,0,1.28f},{11.98f,2.41f,2.58f},paint);
    if (detail==2) return;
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
    g.box({6.116f,0,1.36f},{.29f,1.99f,2.23f},alloy);
    for (int i=0;i<9;++i)
        sheet(g,{6.27f,0,1.42f+.096f*i},along*1.74f,Up*.051f,gasket);
}

void transferHoist(Geo g,int detail) {
    constexpr Mat gantry{0xc76b30,.5f,.27f,.19f,Surface::Metal};
    g.box({0,0,9.57f},{21.75f,1.64f,1.13f},gantry);
    for (float x:{-8.6f,8.6f}) {
        for (float s:{-1.f,1.f})
            g.beam({x,0,9.35f},{x,s*3.52f,.31f},.56f,.69f,gantry);
        g.box({x,0,.37f},{1.02f,8.67f,.79f},iron);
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
        fence.box({9.5f,0,.35f},{19,.49f,.74f},cast);
        fence.box({9.5f,0,1.73f},{19,.08f,.081f},iron);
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
        post.box({0,0,4.35f},{.22f,.25f,8.77f},iron);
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

} // namespace

void quayGeometry(Tile& out,const City& city,const Cell& cell,int detail) {
    if (city.garage.road<0 || cell.y!=cellCoord(city.garage.p.y)) return;
    Geo g{out.mesh,pose(city.garage.p,city.garage.yaw)};
    if (cell.x==cellCoord(city.garage.p.x)) {
        launchApron(g,detail);
        inspectionRoof(out,g.local({0,0,roofLift}),detail);
        cooperative(out,g,detail);
    }
    if (cell.x==cellCoord(city.garage.p.x+33.5f)) {
        portScreen(out,g.local({33.5f,9.69f,pad},radians(15)),detail);
        marshallingYard(g,detail);
    }
}

} // namespace night
