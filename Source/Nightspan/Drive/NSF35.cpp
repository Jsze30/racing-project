#include "NSAircut.h"
#include "NSCoachwork.h"

namespace night {
namespace {

using airwork::tone;
using airwork::groove;

constexpr Mat Seal35{0x232931,.59f,.17f}, Duct35{0x10151d,.75f}, Ceramic35{0x766e62,.53f,.32f};

// One continuous spine from the engine collar to the radome. Separate sweeps above
// and below the chine allow the hard forebody edge to dissolve into the round aft end.
V3 body35(float x,float v,bool top) {
    const float width=section(x,{{-3.92f,.71f},{-2.8f,.87f},{-.5f,1.075f},{2,1.01f},
        {3.65f,.86f},{4.34f,.88f},{5.03f,.737f},{6.55f,.655f},{7.78f,.53f},{8.6f,.34f},{9.385f,.012f}});
    const float chine=section(x,{{-3.92f,1.93f},{-1,1.99f},{4.65f,2.015f},{7.5f,1.88f},{9.385f,1.765f}});
    const float mid=top ? section(x,{{-3.92f,2.64f},{-2,2.775f},{1.7f,2.845f},{4.26f,2.94f},
        {5.35f,3.126f},{5.82f,3.15f},{6.29f,3.11f},{6.77f,2.95f},{7.57f,2.405f},
        {7.91f,2.28f},{8.66f,2.09f},{9.385f,1.777f}})
        : section(x,{{-3.92f,1.22f},{-2.35f,.98f},{.3f,.94f},{3.8f,1.04f},
            {5.97f,1.125f},{7.8f,1.21f},{8.65f,1.39f},{9.385f,1.753f}});
    const float bubble=top ? smooth(3.45f,4.93f,x)*smooth(7.91f,6.47f,x) : 0;
    const V3 contour=bezier({x,0,mid},{x,width*(.59f+.11f*bubble),mid},
        {x,width*(top?.66f:.89f),lerp(chine,mid,(top?.19f:.48f)+.11f*bubble)},{x,width,chine},v);
    const float angle=v*.5f*Pi;
    return lerp(contour,V3{x,width*std::sin(angle),chine+(mid-chine)*std::cos(angle)},smooth(-2.1f,-3.92f,x));
}

void fuselage35(Geo g,Mat paint,int detail) {
    const int rows=detail==0?18:detail==1?7:4;
    const Mat trim=tone(paint,1.17f,-.035f),joint=tone(paint,.69f,.09f),nose=tone(paint,.84f,.07f);
    Mat bronze=clear(92);
    bronze.color=0x422b13;
    const Mat canopy=detail ? glass(0x866034,.65f) : bronze;
    const auto back=[](float x,float v){return body35(x,v,true);};
    const auto belly=[](float x,float v){return body35(x,v,false);};
    const auto bow=[](float v){return 7.57f-.75f*v*v;};
    const auto stern=[](float v){return 4.26f+.39f*v;};
    const auto glassLine=[&](float u,float v){return back(lerp(stern(v),bow(v),u),.65f*v);};
    // Split both skins at the sill and keep the longitudinal stations on the chine identical.
    for (bool upper : {false,true}) {
        for (bool side : {false,true}) {
            const int steps=side?rows/2:rows;
            const auto strip=[&](int first,int last,Mat m,int count) {
                skin(g,m,count,steps,[&](float u,float v) {
                    const float t=side||!upper ? 1.f : v;
                    const float tooth=.36f*std::abs(std::remainder(3.f*t,1.f));
                    const float aft=-1.57f+tooth,front=.31f+tooth;
                    const float stations[]{-3.92f,aft,aft+.072f,front,front+.072f,stern(t),bow(t),7.78f,9.385f};
                    return body35(lerp(stations[first],stations[last],u),side?lerp(.65f,1.f,v):.65f*v,upper);
                },!upper);
            };
            if (detail==2) strip(0,5,paint,rows*3);
            else {
                const Mat join=upper && !side ? joint : paint;
                strip(0,1,tone(paint,.90f,.05f),rows-1);
                strip(1,2,join,1);
                strip(2,3,tone(paint,.955f,.08f),rows*2/3);
                strip(3,4,join,1);
                strip(4,5,paint,rows*4/3-1);
            }
            strip(5,6,upper&&!side ? canopy : paint,rows*2);
            strip(6,7,paint,5);
            strip(7,8,nose,rows);
            // A short fan closes the point without collapsing the last row of the loft.
            const auto tip=[&](float v){return body35(9.385f,side?lerp(.65f,1.f,v):.65f*v,upper);};
            for (int j=0;j<steps;++j) {
                const V3 a=tip(float(j)/steps),b=tip(float(j+1)/steps);
                g.tri(upper?a:b,{9.4f,0,1.765f},upper?b:a,nose);
            }
        }
    }
    if (!detail) {
        const V3 floor=pilotEye(skyport::Craft::F35)-Up*.48f;
        const auto foot=[&](V3 p){return V3{lerp(p.xy(),floor.xy(),.18f),floor.z};};
        const auto lining=[&](int count,const auto& edge) {
            V3 a=edge(0);
            for (int i=1;i<=count;++i) {
                const V3 b=edge(float(i)/count);
                g.quad(a,foot(a),foot(b),b,Seal35);
                g.tri(floor,foot(b),foot(a),Duct35);
                a=b;
            }
        };
        lining(rows,[&](float t){return glassLine(0,t);});
        lining(rows*2,[&](float t){return glassLine(t,1);});
        lining(rows,[&](float t){return glassLine(1,1-t);});
    }
    groove(g,glassLine,false,{{0,0},{0,1},{1,1},{1,0}},.102f,Seal35,.012f);
    if (detail<2) groove(g,glassLine,false,{{0,0},{0,1},{1,1},{1,0}},.056f,trim,.019f);
    // Faceted chin window and its recessed surround below the radome.
    const V3 rim[]{{7.01f,0,1.23f},{7.22f,.203f,1.29f},{7.83f,.17f,1.324f},{8.03f,0,1.33f}};
    const V3 sill[]{{7.14f,0,1.14f},{7.28f,.174f,1.145f},{7.77f,.143f,1.199f},{7.92f,0,1.22f}};
    const V3 pane[]{{7.32f,0,1.052f},{7.4f,.087f,1.052f},{7.61f,.08f,1.069f},{7.71f,0,1.075f}};
    for (int i=0;i<3;++i) {
        g.quad(rim[i],rim[i+1],sill[i+1],sill[i],nose);
        g.quad(sill[i],sill[i+1],pane[i+1],pane[i],glass(i==1?0x364c54:0x24313b));
    }
    g.quad(pane[0],pane[1],pane[2],pane[3],glass(0x202d35));
    if (detail) return;
    groove(g,glassLine,false,{{.612f,0},{.625f,1}},.017f,steel(0xa79775),.009f);
    groove(g,back,false,{{7.78f,0},{7.78f,1}},.017f,joint,.008f);
    groove(g,belly,true,{{7.78f,0},{7.78f,1}},.017f,joint,.008f);
    groove(g,belly,true,{{6.24f,0},{6.06f,.29f},{5.88f,.21f},{5.7f,.29f},
                                 {4.25f,.29f},{4.07f,.18f},{4.2f,0}},.018f,joint,.008f);
    groove(g,back,false,{{3.96f,0},{4.09f,.14f},{3.85f,.35f},{3.29f,.35f},{3.04f,.17f},{3.18f,0}},.034f,joint,.008f);
    groove(g,back,false,{{2.68f,0},{2.87f,.23f},{2.12f,.16f},{2.22f,0}},.055f,trim,.008f);
    for (float x : {2.85f,2.56f,2.29f}) groove(g,back,false,{{x,0},{x,.075f}},.056f,Seal35,.008f);
    groove(g,back,false,{{.416f,.12f},{-1.46f,.12f}},.031f,joint,.008f);
    groove(g,back,false,{{-2.34f,0},{-2.17f,.16f},{-2.38f,.29f},{-2.64f,.29f},{-2.8f,.13f},{-2.66f,0}},.036f,joint,.008f);
    groove(g,belly,true,{{6.99f,.68f},{6.83f,.82f},{6.66f,.71f},{6.51f,.82f},
                                 {6.33f,.68f},{6.51f,.47f},{6.78f,.47f},{6.99f,.68f}},.021f,joint,.008f);
}

// Walk clockwise around the right intake looking aft. The outer lip projects
// forward of the compression bump and the ramps flatten into the tail boom.
V3 ramp35(float x,int i) {
    const float breadth=section(x,{{-4.64f,1.52f},{-3.35f,1.77f},{-2.88f,1.86f},{.86f,1.95f},
        {1.57f,2.14f},{2.4f,1.76f},{4,1.61f}});
    const float roof=section(x,{{-4.64f,2.04f},{-3.4f,2.18f},{-.6f,2.33f},{2.55f,2.38f},{4,2.32f}});
    const float floor=section(x,{{-4.64f,1.88f},{-3.6f,1.56f},{-2.2f,1.08f},{0,.982f},{2.4f,1.01f},{4,1.14f}});
    const float wall=section(x,{{-4.64f,.88f},{-3,.46f},{2,.41f},{4,.56f}});
    const float lip=smooth(2.1f,4.f,x);
    const float reach=breadth-wall,h=roof-floor;
    const V3 ring[]{
        {x+.44f*lip,wall,roof},
        {x+1.15f*lip,wall+.84f*reach,roof-.14f*h},
        {x+.97f*lip,breadth,roof-.29f*h},
        {x+.47f*lip,wall+.79f*reach,floor+.13f*h},
        {x+.32f*lip,wall+.69f*reach,floor+.028f*h},
        {x+.26f*lip,wall,floor},
        {x+.35f*lip,wall-.07f*reach,floor+.57f*h}
    };
    return ring[i%7];
}

void shoulder35(Geo g,Mat paint,int detail) {
    const Mat trim=tone(paint,1.12f,-.03f),joint=tone(paint,.71f,.09f);
    const int steps=detail==0?62:detail==1?20:9;
    const V3 center{4.53f,1.04f,1.72f},deep{3.29f,1.12f,1.71f};
    const auto edge=[&](int i){return lerp(ramp35(4,i),center,.095f)-V3{.012f,0,0};};
    const auto throat=[&](int i) {
        const V3 at=edge(i)-center;
        return deep+V3{0,at.y*.76f,at.z*.78f};
    };
    for (int i=0;i<7;++i) {
        skin(g,i==1?trim:paint,steps,1,[&](float u,float v) {
            const float x=lerp(-4.64f,4.f,u);
            return lerp(ramp35(x,i),ramp35(x,i+1),v);
        });
        const V3 a=ramp35(4,i),b=ramp35(4,i+1);
        g.quad(a,edge(i),edge(i+1),b,trim);
        g.quad(edge(i),throat(i),throat(i+1),edge(i+1),i<2?Duct35:steel(0x343c46,.57f));
        g.tri(deep,throat(i+1),throat(i),Duct35);
        g.tri({-4.64f,1.18f,1.96f},ramp35(-4.64f,i),ramp35(-4.64f,i+1),joint);
    }
    if (detail) return;
    const auto deck=[](float x,float v){return lerp(ramp35(x,0),ramp35(x,1),v);};
    const auto flank=[](float x,float v){return lerp(ramp35(x,2),ramp35(x,3),v);};
    const auto base=[](float x,float v){return lerp(ramp35(x,4),ramp35(x,5),v);};
    for (float x : {-1.53f,.35f,1.39f})
        groove(g,deck,false,{{x,.34f},{x+.15f,.46f},{x,.58f},{x+.15f,.7f},{x,.82f},{x+.15f,.94f}},.047f,joint,.008f);
    groove(g,deck,false,{{-1.44f,.65f},{1.48f,.65f}},.034f,joint,.008f);
    groove(g,flank,false,{{-1.75f,.92f},{-1.75f,.66f},{-1.6f,.54f},{.22f,.54f},{.35f,.71f},{.35f,.96f}},.027f,joint,.008f);
    groove(g,base,false,{{-1.75f,0},{-1.75f,.36f},{-1.62f,.45f},{.2f,.45f},{.35f,.29f},{.35f,0}},.024f,joint,.008f);
    groove(g,flank,false,{{.65f,.8f},{.75f,.71f},{.63f,.62f},{.74f,.53f},{.62f,.44f},
                                 {.74f,.35f},{2.94f,.35f},{3.11f,.52f},{3.01f,.63f},{3.11f,.74f},{.65f,.8f}},.021f,joint,.008f);
    // Shallow flush louvres ahead of the wing.
    groove(g,deck,false,{{2.03f,.93f},{2.65f,.93f}},.145f,Seal35,.008f);
    for (int j=0;j<6;++j) {
        const float x=2.035f+.10f*j;
        groove(g,deck,false,{{x,.859f},{x+.053f,.99f}},.034f,trim,.016f);
    }
    groove(g,deck,false,{{2.72f,.7f},{2.83f,.61f},{3.47f,.61f},{3.58f,.72f},{3.48f,.83f},{2.82f,.83f},{2.72f,.7f}},.023f,joint,.008f);
    groove(g,flank,false,{{3.3f,.31f},{3.85f,.31f}},.036f,trim,.008f);
}

// Each section runs from the trailing edge to the nose. Chordwise bands let the
// hinge stay nearly parallel to the trailing edge as the chord narrows.
void foil35(Geo g,Mat paint,int detail,V3 root,V3 tip,float inner,float outer,float depth,
            float hinge,bool rudder=false) {
    const V3 normal=unit(cross({1,0,0},tip-root));
    const Mat edge=tone(paint,1.13f,-.04f),control=tone(paint,.86f,.065f),joint=tone(paint,.62f,.10f);
    const bool wing=hinge>0&&!rudder;
    const int rows=detail==0?14:detail==1?4:3;
    const auto point=[&](float u,float v,float side) {
        const float chord=lerp(inner,outer,v);
        const float aft=hinge>0?hinge*lerp(1.f,.78f,v):.24f*chord;
        const float x=u<.25f ? 4.f*u*aft : lerp(aft,chord,(u-.25f)/.75f);
        const float bulge=section(u,{{0,.069f},{.25f,.57f},{.56f,.98f},{.7f,1.f},{.91f,.58f},{.985f,.25f},{1,.10f}});
        const float thickness=.007f+depth*lerp(1.f,.32f,v)*bulge;
        return lerp(root,tip,v)+V3{x,0,0}+normal*(side*thickness);
    };
    const float split=hinge>0 && detail<2 ? .234f : .25f;
    const auto bands=[&](const auto& draw) {
        draw(0,split,rows/3,hinge>0 ? control : paint);
        if (split<.25f) draw(split,.25f,1,joint);
        draw(.25f,.92f,rows,paint);
        draw(.92f,1,rows/2,edge);
    };
    for (float side : {-1.f,1.f}) {
        const auto surface=[&](float u,float v){return point(u,v,side);};
        bands([&](float a,float b,int count,Mat m) {
            skin(g,m,count,rows,[&](float u,float v){return surface(lerp(a,b,u),v);},side<0);
        });
        if (detail) continue;
        if (hinge>0) for (float v : {rudder ? .14f : .09f,.91f}) groove(g,surface,side<0,{{0,v},{split,v}},.033f,joint,.008f);
        groove(g,surface,side<0,{{.02f,.956f},{.92f,.956f}},.031f,joint,.008f);
        if (rudder) {
            groove(g,surface,side<0,{{.43f,.34f},{.49f,.62f}},.061f,edge,.008f);
            groove(g,surface,side<0,{{.25f,.14f},{.77f,.14f},{.86f,.22f},{.92f,.22f}},.034f,joint,.008f);
        }
        if (!wing) continue;
        groove(g,surface,side<0,{{.02f,.52f},{split,.52f}},.037f,joint,.008f);
        groove(g,surface,side<0,{{.25f,.15f},{.42f,.15f},{.45f,.19f},{.48f,.15f},
                                       {.51f,.19f},{.54f,.15f},{.84f,.15f},{.92f,.22f}},.034f,joint,.008f);
        groove(g,surface,side<0,{{.68f,.15f},{.74f,.9f},{.92f,.9f}},.029f,joint,.008f);
        groove(g,surface,side<0,{{.79f,.42f},{.81f,.61f}},.043f,edge,.008f);
    }
    for (float t : {0.f,1.f}) {
        skin(g,t==0?joint:edge,rows,1,[&](float v,float w){return point(t,v,2*w-1);},t==0);
        bands([&](float a,float b,int count,Mat m) {
            skin(g,m,count,1,[&](float u,float w){return point(lerp(a,b,u),t,2*w-1);},t==1);
        });
    }
}

void planes35(Geo g,Geo wings,Geo rear,Mat paint,int detail) {
    foil35(wings,paint,detail,{-3.19f,1.38f,2.015f},{-2.045f,5.337f,1.98f},5.29f,1.45f,.151f,.724f);
    foil35(rear,paint,detail,{-6.3f,1.035f,1.945f},{-5.79f,3.43f,1.955f},3.55f,1.36f,.093f,0);
    constexpr V3 root{-4.48f,1.325f,1.958f},tip{-5.71f,2.245f,4.366f};
    foil35(wings,paint,detail,root,tip,2.53f,1.36f,.104f,.434f,true);
    if (detail==2) return;
    // The fin straddles two faces of the intake ramp. Sink both feet into the
    // deck and follow the cant of the blade up to the fairing's crown.
    const auto fairing=[&](float x,float halfWidth,float rise) {
        const V3 inner=ramp35(x,0),ridge=ramp35(x,1),outer=ramp35(x,2);
        const float center=root.y+(ridge.z+rise-root.z)*(tip.y-root.y)/(tip.z-root.z);
        const auto corner=[&](float across,float height) {
            const float y=center+halfWidth*across;
            const V3 a=y<ridge.y ? inner : ridge,b=y<ridge.y ? ridge : outer;
            return V3{x,y,lerp(a.z,b.z,(y-a.y)/(b.y-a.y))-.018f+rise*height};
        };
        return std::array{corner(-1,0),corner(-.76f,.32f),corner(-.31f,1),
                          corner(.31f,1),corner(.76f,.32f),corner(1,0)};
    };
    const Mat seal=tone(paint,.67f,.12f),slope=tone(paint,.91f,.055f),cap=tone(paint,1.07f);
    const Mat finish[]{seal,slope,cap,slope,seal};
    auto aft=fairing(-4.63f,.06f,0);
    for (V3 station : {V3{-4.54f,.11f,.11f},V3{-4.20f,.17f,.16f},V3{-3.36f,.235f,.22f},
                       V3{-2.58f,.25f,.19f},V3{-2.17f,.19f,.115f},V3{-1.77f,.055f,0}}) {
        const auto fore=fairing(station.x,station.y,station.z);
        for (std::size_t i=0;i+1<aft.size();++i) g.quad(aft[i],fore[i],fore[i+1],aft[i+1],finish[i]);
        aft=fore;
    }
    g.ellipsoid({-4.56f,1.39f,2.108f},{.071f,.058f,.037f},glass(0xb4b8aa),8,4);
}

// A serrated shroud, overlapping metal leaves and a recessed ceramic liner.
// The last ring turns back into the tube so the rim has a visible cut edge.
void nozzle35(Geo g,Mat paint,int detail) {
    constexpr int leaves=15;
    const int cuts=detail==0?6:detail==1?2:1;
    const int sides=leaves*cuts;
    constexpr Mat metal=steel(0x78726a,.41f),lip=steel(0xb2a696,.36f),joint=steel(0x373437,.51f);
    constexpr Mat collar=steel(0x595c63,.38f),tempered=steel(0x796457,.49f);
    const Mat shroud=tone(paint,.87f,.07f),liner=tone(Ceramic35,.83f,.06f);
    const auto radial=[&](int index,float x,float radius) {
        const float t=Tau*(index%sides)/sides;
        return V3{x,radius*std::sin(t),1.93f+radius*std::cos(t)};
    };
    const auto contour=[&](int index){
        const float tooth=1.f-std::abs(2.f*(index%cuts)/cuts-1);
        const float valley=tooth==0 ? .019f : -.006f*tooth;
        const float rim=-4.655f-.125f*tooth;
        return std::array<V3,14>{{
            radial(index,-3.78f,.646f),radial(index,-3.83f,.752f),radial(index,-3.91f-.11f*tooth,.738f),
            radial(index,-3.92f-.11f*tooth,.708f-valley),radial(index,-4.095f-.087f*tooth,.69f-valley),
            radial(index,-4.148f-.087f*tooth,.673f-valley),radial(index,rim+.18f,.601f-valley),
            radial(index,rim+.043f,.563f-valley),radial(index,rim,.552f-valley),
            radial(index,rim,.506f),radial(index,rim+.097f,.525f),radial(index,-4.26f,.582f),
            radial(index,-4.01f,.557f),radial(index,-3.53f,.52f)
        }};
    };
    for (int i=0;i<sides;++i) {
        const auto a=contour(i),b=contour(i+1);
        const bool fold=cuts>2&&(i%cuts==0||i%cuts==cuts-1);
        const Mat leaf=fold ? joint : tone(metal,i/cuts%2 ? .95f : 1.04f);
        const Mat finish[]{paint,shroud,joint,collar,fold ? joint : metal,leaf,fold ? joint : tempered,
                           fold ? collar : metal,lip,Ceramic35,fold ? joint : liner,joint,Seal35};
        for (std::size_t k=0;k+1<a.size();) {
            // The distant nozzle uses one face across the heat-tinted bands.
            const std::size_t next=detail && k==4 ? 7 : k+1;
            g.quad(a[k],b[k],b[next],a[next],finish[k]);
            k=next;
        }
        g.tri({-3.53f,0,1.93f},a.back(),b.back(),Duct35);
        if (!detail) {
            const V3 root=radial(i,-3.55f,.185f),tip=radial(i+4,-3.55f,.51f);
            g.quad(root,tip,radial(i+5,-3.565f,.51f),radial(i+1,-3.565f,.185f),steel(0x343539,.49f));
        }
    }
    if (detail) return;
    for (int i=0;i<2;++i) g.torus({-3.66f-i*.21f,0,1.93f},{1,0,0},.52f+i*.012f,.019f,joint,30,4);
    g.cone({-3.83f,0,1.93f},{-3.54f,0,1.93f},.062f,.195f,steel(0x252428,.49f),24);
}

} // namespace

void f35(Aircraft& plane,Mat paint,int livery,int detail) {
    Geo g{plane.body};
    Mesh half,sheet,tail;
    Geo side{half};
    fuselage35(side,paint,detail);
    if (!detail) airwork::lined(half,{4.1f,-.1f,2.2f},{7.7f,.7f,3.4f},.003f,Seal35);
    shoulder35(side,paint,detail);
    planes35(side,{sheet},{tail},paint,detail);
    constexpr airwork::Coat coat{9.4f,-6.3f,5.35f,{2.95f,4.38f},.95f};
    for (Mesh* part : {&half,&sheet,&tail}) airwork::houses(*part,livery,detail,paint.color,coat);
    airwork::swing(plane,tail,{-4.9f,1.035f,1.945f},{0,2.395f,.01f},{.elevator=.42f,.aileron=.2f});
    if (detail<2) { // Leaning out, both rudders brake her while the flaperons droop.
        const Mat cove=tone(paint,.42f,.2f);
        auto flap=airwork::prism(2,{{-2.377f,1.736f},{-1.569f,4.98f},{-4.f,4.98f},{-4.f,1.736f}});
        flap.push_back({-Up,-2.2f});
        airwork::sawn(plane,sheet,flap,{-2.377f,1.736f,2.012f},{-1.569f,4.98f,1.983f},{.088f,.040f},{.aileron=.36f,.flap=-.5f,.brake=-.3f},cove);
        mirrorPart(plane);
        airwork::sawn(plane,sheet,airwork::prism(1,{{-4.232f,2.295f},{-5.252f,4.149f},{-7,4.149f},{-7,2.295f}}),
                      {-4.232f,1.454f,2.295f},{-5.252f,2.162f,4.149f},{.061f,.030f},{.rudder=.45f,.brake=.42f},cove);
        mirrorPart(plane);
        constexpr Mat white{0xb9c0bd,.6f,.1f};
        airwork::wheelBay(plane,half,{4.36f,0},{6.22f,.20f},1.4f,.45f,white);
        airwork::wheelBay(plane,half,{-1.55f,1.06f},{.30f,1.52f},1.7f,.45f,white);
    }
    half.append(sheet);
    mirrorBody(g,half);
    if (!detail) airwork::tailCode(g,{-3.95f,1.862f,3.162f},{0,.92f,2.408f},livery,3,.26f);
    nozzle35(g,paint,detail);
    for (float sign : {-1.f,1.f}) {
        g.ellipsoid({-1.18f,sign*5.33f,1.98f},{.16f,.02f,.066f},
                    glass(sign>0?0x3aaf8b:0xd84639,.28f),detail?8:16,detail?4:8);
    }
    if (detail==2) return;
    // Offset dorsal vents, upstream of the right shoulder's louvres.
    const auto vent=[](float x,float v){return lerp(ramp35(x,0),ramp35(x,1),v);};
    for (float x : {2.91f,3.19f}) {
        groove(g,vent,false,{{x,.72f},{x+.19f,.72f}},.114f,Duct35,.008f);
        groove(g,vent,false,{{x,.665f},{x+.04f,.775f}},.023f,steel(0x555961),.011f);
    }
}

constinit const Fittings F35Fit{{5.95f,0,1.57f},{{{-4.78f,0,1.93f}}},.49f,{-1.18f,5.33f,1.98f},{-4.8f,0,2.5f},
    {5.92f,0,2.88f},{0,1.36f,1.54f},.27f,.39f,.49f,0x707982,0xff954e,f35,{1.54f,2.67f,2.02f}};

} // namespace night
