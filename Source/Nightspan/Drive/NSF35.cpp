#include "NSAircraft.h"
#include "NSCoachwork.h"

namespace night {
namespace {

constexpr Mat Seal35{0x232931,.59f,.17f}, Duct35{0x10151d,.75f}, Ceramic35{0x766e62,.53f,.32f};

Mat shade35(Mat m,float scale) {
    m.color=tint(m.color,scale);
    return m;
}

// Follow a joint on a curved surface. Width and stand-off are in metres even on tapered panels.
void trace35(Geo g,const auto& surface,Mat m,float width,std::initializer_list<V2> points,
             bool reverse=false,float lift=.006f) {
    for (auto end=points.begin()+1;end!=points.end();++end) {
        const V2 a=end[-1],b=*end;
        const int count=std::max(2,int(std::ceil(len(surface(a.x,a.y)-surface(b.x,b.y))/.105f)));
        V3 prev{},half{};
        for (int i=0;i<=count;++i) {
            const auto [u,v]=lerp(a,b,float(i)/count);
            const V3 du=surface(u+.001f,v)-surface(u-.001f,v);
            const V3 dv=surface(u,v+.001f)-surface(u,v-.001f);
            const V3 n=unit(cross(unit(du),unit(dv)))*(reverse?-1.f:1.f);
            const V3 at=surface(u,v)+lift*n;
            const V3 band=unit(cross(n,du*(b.x-a.x)+dv*(b.y-a.y)))*(.5f*width);
            if (i) g.quad(prev-half,at-band,at+band,prev+half,m);
            prev=at;
            half=band;
        }
    }
}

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
    const int rows=detail==0?18:detail==1?10:5;
    const Mat trim=shade35(paint,1.26f),joint=shade35(paint,.60f),nose=shade35(paint,.84f);
    const auto back=[](float x,float v){return body35(x,v,true);};
    const auto belly=[](float x,float v){return body35(x,v,false);};
    const auto bow=[](float v){return 7.57f-.75f*v*v;};
    const auto stern=[](float v){return 4.26f+.39f*v;};
    const auto glassLine=[&](float u,float v){return back(lerp(stern(v),bow(v),u),.65f*v);};
    // Split both skins at the sill and keep the longitudinal stations on the chine identical.
    for (bool upper : {false,true}) {
        for (bool side : {false,true}) {
            const int steps=side?rows/2:rows;
            const auto strip=[&](int band,Mat m,int count) {
                skin(g,m,count,steps,[&](float u,float v) {
                    const float t=side||!upper ? 1.f : v;
                    const float stations[]{-3.92f,stern(t),bow(t),7.78f,9.385f};
                    return body35(lerp(stations[band],stations[band+1],u),side?lerp(.65f,1.f,v):.65f*v,upper);
                },!upper);
            };
            strip(0,paint,rows*3);
            strip(1,upper&&!side ? glass(0x866034,.65f) : paint,rows*2);
            strip(2,paint,5);
            strip(3,nose,rows);
            // A short fan closes the point without collapsing the last row of the loft.
            const auto tip=[&](float v){return body35(9.385f,side?lerp(.65f,1.f,v):.65f*v,upper);};
            for (int j=0;j<steps;++j) {
                const V3 a=tip(float(j)/steps),b=tip(float(j+1)/steps);
                g.tri(upper?a:b,{9.4f,0,1.765f},upper?b:a,nose);
            }
        }
    }
    trace35(g,glassLine,Seal35,.086f,{{0,0},{0,1},{1,1},{1,0}},false,.012f);
    trace35(g,glassLine,trim,.047f,{{0,0},{0,1},{1,1},{1,0}},false,.016f);
    // Faceted chin window and its recessed surround below the radome.
    const V3 rim[]{{7.01f,0,1.23f},{7.22f,.203f,1.29f},{7.83f,.17f,1.324f},{8.03f,0,1.33f}};
    const V3 sill[]{{7.14f,0,1.14f},{7.28f,.174f,1.145f},{7.77f,.143f,1.199f},{7.92f,0,1.22f}};
    const V3 pane[]{{7.32f,0,1.052f},{7.4f,.087f,1.052f},{7.61f,.08f,1.069f},{7.71f,0,1.075f}};
    for (int i=0;i<3;++i) {
        g.quad(rim[i],rim[i+1],sill[i+1],sill[i],nose);
        g.quad(sill[i],sill[i+1],pane[i+1],pane[i],glass(i==1?0x364c54:0x24313b));
    }
    g.quad(pane[0],pane[1],pane[2],pane[3],glass(0x202d35));
    if (detail==2) return;
    trace35(g,glassLine,steel(0xa79775),.017f,{{.612f,0},{.625f,1}},false,.009f);
    trace35(g,back,joint,.017f,{{7.78f,0},{7.78f,1}});
    trace35(g,belly,joint,.017f,{{7.78f,0},{7.78f,1}},true);
    trace35(g,belly,joint,.018f,{{6.24f,0},{6.06f,.29f},{5.88f,.21f},{5.7f,.29f},
                                 {4.25f,.29f},{4.07f,.18f},{4.2f,0}},true);
    trace35(g,back,joint,.034f,{{3.96f,0},{4.09f,.14f},{3.85f,.35f},{3.29f,.35f},{3.04f,.17f},{3.18f,0}});
    trace35(g,back,trim,.055f,{{2.68f,0},{2.87f,.23f},{2.12f,.16f},{2.22f,0}});
    for (float x : {2.85f,2.56f,2.29f}) trace35(g,back,Seal35,.056f,{{x,0},{x,.075f}});
    for (float x : {.4f,-1.48f}) {
        trace35(g,back,joint,.047f,{{x,0},{x+.09f,.075f},{x-.04f,.15f},{x+.09f,.225f},
                                   {x-.04f,.30f},{x+.09f,.375f},{x-.04f,.45f},{x+.09f,.525f},{x-.04f,.60f}});
    }
    if (detail) return;
    trace35(g,back,joint,.019f,{{.41f,.12f},{-1.48f,.12f}});
    trace35(g,back,joint,.022f,{{-.49f,0},{-.49f,.52f}});
    trace35(g,back,joint,.02f,{{-2.34f,0},{-2.17f,.16f},{-2.38f,.29f},{-2.64f,.29f},{-2.8f,.13f},{-2.66f,0}});
    trace35(g,belly,joint,.021f,{{6.99f,.68f},{6.83f,.82f},{6.66f,.71f},{6.51f,.82f},
                                 {6.33f,.68f},{6.51f,.47f},{6.78f,.47f},{6.99f,.68f}},true);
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
    const Mat trim=shade35(paint,1.18f),joint=shade35(paint,.64f);
    const int steps=detail==0?62:detail==1?35:18;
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
    if (detail==2) return;
    const auto deck=[](float x,float v){return lerp(ramp35(x,0),ramp35(x,1),v);};
    const auto flank=[](float x,float v){return lerp(ramp35(x,2),ramp35(x,3),v);};
    const auto base=[](float x,float v){return lerp(ramp35(x,4),ramp35(x,5),v);};
    trace35(g,deck,joint,.035f,{{-1.74f,.34f},{-1.61f,.46f},{-1.74f,.58f},{-1.61f,.7f},
                                 {-1.74f,.82f},{-1.61f,.94f}});
    trace35(g,deck,joint,.027f,{{-1.68f,.65f},{.36f,.65f},{.47f,.74f},{.34f,.84f},{.46f,.94f}});
    trace35(g,deck,joint,.026f,{{-.5f,.35f},{-.5f,.975f}});
    trace35(g,deck,joint,.025f,{{1.51f,.38f},{1.4f,.48f},{1.51f,.57f},{1.4f,.66f},
                                {1.51f,.75f},{1.4f,.84f},{1.51f,.93f}});
    trace35(g,flank,joint,.027f,{{-1.75f,.92f},{-1.75f,.66f},{-1.6f,.54f},{.22f,.54f},{.35f,.71f},{.35f,.96f}});
    trace35(g,base,joint,.024f,{{-1.75f,0},{-1.75f,.36f},{-1.62f,.45f},{.2f,.45f},{.35f,.29f},{.35f,0}});
    trace35(g,flank,joint,.021f,{{.65f,.8f},{.75f,.71f},{.63f,.62f},{.74f,.53f},{.62f,.44f},
                                 {.74f,.35f},{2.94f,.35f},{3.11f,.52f},{3.01f,.63f},{3.11f,.74f},{.65f,.8f}});
    if (detail) return;
    // Shallow flush louvres ahead of the wing.
    trace35(g,deck,Seal35,.145f,{{2.03f,.93f},{2.65f,.93f}});
    for (int j=0;j<9;++j) {
        const float x=2.035f+.065f*j;
        trace35(g,deck,trim,.018f,{{x,.859f},{x+.053f,.99f}},false,.011f);
    }
    trace35(g,deck,joint,.02f,{{.45f,.68f},{1.4f,.68f}});
    trace35(g,deck,joint,.023f,{{2.72f,.7f},{2.83f,.61f},{3.47f,.61f},{3.58f,.72f},{3.48f,.83f},{2.82f,.83f},{2.72f,.7f}});
    trace35(g,flank,trim,.036f,{{3.3f,.31f},{3.85f,.31f}});
}

// Each section runs from the trailing edge to the nose. Chordwise bands let the
// hinge stay nearly parallel to the trailing edge as the chord narrows.
void foil35(Geo g,Mat paint,int detail,V3 root,V3 tip,float inner,float outer,float depth,
            float hinge,bool rudder=false) {
    const V3 normal=unit(cross({1,0,0},tip-root));
    const Mat edge=shade35(paint,1.16f),control=shade35(paint,.91f),joint=shade35(paint,.56f);
    const bool wing=hinge>0&&!rudder;
    const int rows=detail==0?14:detail==1?7:3;
    const auto point=[&](float u,float v,float side) {
        const float chord=lerp(inner,outer,v);
        const float aft=hinge>0?hinge*lerp(1.f,.78f,v):.24f*chord;
        const float x=u<.25f ? 4.f*u*aft : lerp(aft,chord,(u-.25f)/.75f);
        const float bulge=section(u,{{0,.069f},{.25f,.57f},{.56f,.98f},{.7f,1.f},{.91f,.58f},{.985f,.25f},{1,.10f}});
        const float thickness=.007f+depth*lerp(1.f,.32f,v)*bulge;
        return lerp(root,tip,v)+V3{x,0,0}+normal*(side*thickness);
    };
    for (float side : {-1.f,1.f}) {
        const auto surface=[&](float u,float v){return point(u,v,side);};
        const auto band=[&](float a,float b,int count,Mat m) {
            skin(g,m,count,rows,[&](float u,float v){return surface(lerp(a,b,u),v);},side<0);
        };
        band(0,.25f,rows/3,hinge>0?control:paint);
        band(.25f,.92f,rows,paint);
        band(.92f,1,rows/2,edge);
        if (detail==2) continue;
        if (hinge>0) {
            trace35(g,surface,Seal35,.024f,{{.25f,.09f},{.25f,.91f}},side<0);
            for (float v : {.09f,.91f}) trace35(g,surface,Seal35,.021f,{{0,v},{.25f,v}},side<0);
        }
        trace35(g,surface,joint,.017f,{{.92f,.12f},{.92f,.955f}},side<0);
        trace35(g,surface,joint,.021f,{{.02f,.956f},{.92f,.956f}},side<0);
        if (rudder) {
            trace35(g,surface,edge,.048f,{{.43f,.34f},{.49f,.62f}},side<0);
            trace35(g,surface,joint,.021f,{{.31f,.12f},{.77f,.12f},{.86f,.22f},{.94f,.22f}},side<0);
        }
        if (!wing||detail) continue;
        trace35(g,surface,joint,.025f,{{.02f,.52f},{.25f,.52f}},side<0);
        trace35(g,surface,joint,.019f,{{.25f,.15f},{.42f,.15f},{.45f,.19f},{.48f,.15f},
                                       {.51f,.19f},{.54f,.15f},{.84f,.15f},{.92f,.22f}},side<0);
        trace35(g,surface,joint,.017f,{{.68f,.16f},{.74f,.9f},{.92f,.9f}},side<0);
        trace35(g,surface,edge,.043f,{{.79f,.42f},{.81f,.61f}},side<0);
    }
    for (float t : {0.f,1.f}) {
        skin(g,t==0?joint:edge,rows,1,[&](float v,float w){return point(t,v,2*w-1);},t==0);
        const auto cap=[&](float a,float b,int count) {
            skin(g,control,count,1,[&](float u,float w){return point(lerp(a,b,u),t,2*w-1);},t==1);
        };
        cap(0,.25f,rows/3);
        cap(.25f,.92f,rows);
        cap(.92f,1,rows/2);
    }
}

void planes35(Geo g,Mat paint,int detail) {
    foil35(g,paint,detail,{-3.19f,1.38f,2.015f},{-2.045f,5.337f,1.98f},5.29f,1.45f,.151f,.724f);
    foil35(g,paint,detail,{-6.3f,1.035f,1.945f},{-5.79f,3.43f,1.955f},3.55f,1.36f,.093f,0);
    foil35(g,paint,detail,{-4.48f,1.325f,1.958f},{-5.71f,2.245f,4.366f},2.53f,1.36f,.104f,.434f,true);
    if (detail==2) return;
    // Low fairing at the root of the canted fin and the rear formation strip.
    g.ellipsoid({-3.205f,1.37f,2.108f},{1.265f,.144f,.126f},shade35(paint,.96f),detail?10:20,detail?5:9);
    g.ellipsoid({-4.35f,1.369f,2.109f},{.127f,.075f,.057f},glass(0xb4b8aa),10,5);
}

// A serrated shroud, overlapping metal leaves and a recessed ceramic liner.
// The last ring turns back into the tube so the rim has a visible cut edge.
void nozzle35(Geo g,Mat paint,int detail) {
    constexpr int leaves=15;
    const int cuts=detail==0?6:detail==1?4:2;
    const int sides=leaves*cuts;
    const Mat metal=steel(0x706863,.4f),lip=steel(0xb2a696,.34f),joint=steel(0x373437,.47f);
    const auto radial=[&](int index,float x,float radius) {
        const float t=Tau*(index%sides)/sides;
        return V3{x,radius*std::sin(t),1.93f+radius*std::cos(t)};
    };
    const auto contour=[&](int index){
        const float tooth=1.f-std::abs(2.f*(index%cuts)/cuts-1);
        const float valley=tooth==0?.023f:0;
        const float rim=-4.655f-.125f*tooth;
        return std::array<V3,12>{{
            radial(index,-3.78f,.646f),radial(index,-3.83f,.752f),radial(index,-3.91f-.11f*tooth,.738f),
            radial(index,-3.92f-.11f*tooth,.708f-valley),radial(index,-4.095f-.087f*tooth,.69f-valley),
            radial(index,rim+.043f,.563f-valley),radial(index,rim,.552f-valley),
            radial(index,rim,.506f),radial(index,rim+.097f,.525f),radial(index,-4.26f,.582f),
            radial(index,-4.01f,.557f),radial(index,-3.53f,.52f)
        }};
    };
    for (int i=0;i<sides;++i) {
        const auto a=contour(i),b=contour(i+1);
        const bool fold=cuts>2&&(i%cuts==0||i%cuts==cuts-1);
        const Mat leaf=fold?joint:shade35(metal,i/cuts%2?.93f:1.07f);
        const Mat finish[]{paint,shade35(paint,.87f),joint,metal,leaf,fold?joint:metal,lip,
                           Ceramic35,fold?joint:shade35(Ceramic35,.74f),joint,Seal35};
        for (int k=0;k<11;++k) g.quad(a[k],b[k],b[k+1],a[k+1],finish[k]);
        g.tri({-3.53f,0,1.93f},a.back(),b.back(),Duct35);
        if (!detail) {
            const V3 root=radial(i,-3.55f,.185f),tip=radial(i+4,-3.55f,.51f);
            g.quad(root,tip,radial(i+5,-3.565f,.51f),radial(i+1,-3.565f,.185f),steel(0x343539,.49f));
        }
    }
    if (detail==2) return;
    for (int i=0;i<4;++i) g.torus({-3.61f-i*.105f,0,1.93f},{1,0,0},.52f+i*.006f,.016f,joint,36,5);
    g.cone({-3.83f,0,1.93f},{-3.54f,0,1.93f},.062f,.195f,steel(0x252428,.49f),24);
}

} // namespace

void f35(Geo g,Mat paint,int detail) {
    Mesh half;
    Geo side{half};
    fuselage35(side,paint,detail);
    shoulder35(side,paint,detail);
    planes35(side,paint,detail);
    mirrorBody(g,half);
    nozzle35(g,paint,detail);
    for (float sign : {-1.f,1.f}) {
        g.ellipsoid({-1.18f,sign*5.33f,1.98f},{.16f,.02f,.066f},
                    glass(sign>0?0x3aaf8b:0xd84639,.28f),detail?8:16,detail?4:8);
    }
    if (detail==2) return;
    // Offset dorsal vents, upstream of the right shoulder's louvres.
    const auto vent=[](float x,float v){return lerp(ramp35(x,0),ramp35(x,1),v);};
    for (float x : {2.91f,3.19f}) {
        trace35(g,vent,Duct35,.114f,{{x,.72f},{x+.19f,.72f}});
        trace35(g,vent,steel(0x555961),.023f,{{x,.665f},{x+.04f,.775f}},false,.011f);
    }
}

} // namespace night
