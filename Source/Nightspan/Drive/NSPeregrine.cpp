#include "NSCoachwork.h"

namespace night {
namespace {

constexpr Mat weave{0x20252a,.29f,.35f};
constexpr Mat recess{0x07090c,.8f};
constexpr Mat gasket = rubber(0x101318);
constexpr Mat titanium = steel(0x929aa1,.26f);
constexpr Mat graphite = steel(0x454d56,.33f);
constexpr Mat porcelain{0xe1e2da,.34f,.22f};
constexpr Mat ochre{0xf3ac38,.31f,.29f};
constexpr Mat tintGlass = glass(0x101c29,.31f);
constexpr float aft = -2.242f, fore = 2.244f, sill = .147f, rail = .447f;
constexpr float cowl = 1.046f, latch = 2.032f;
constexpr float jamb = .948f, corner = 1.768f;

// Width at the upper break in the door. Only turn the corners in beyond the wheel pockets.
float width(float x) {
    return section(x,{{aft,.913f},{-1.85f,.979f},{-1.358f,.993f},{-.94f,.958f},
        {-.57f,.895f},{.04f,.867f},{.61f,.887f},{1.07f,.955f},{1.39f,.98f},
        {1.773f,.965f},{2.06f,.941f},{fore,.904f}});
}

float wrap(float x,float y) {
    float y2=y*y, y4=y2*y2;
    return x+smooth(-corner,aft,x)*(.041f*y2+.168f*y4*y4)
            -smooth(corner,fore,x)*(.096f*y2+.155f*y4*y4);
}

float waist(float x) {
    return section(x,{{aft,.712f},{-1.88f,.768f},{-1.41f,.833f},{-1.21f,.828f},
        {-.98f,.777f},{-.55f,.724f},{.36f,.652f},{.843f,.675f},{1.24f,.795f},
        {1.39f,.806f},{1.57f,.78f},{1.83f,.694f},{2.086f,.587f},{fore,.517f}});
}

float spine(float x) {
    return section(x,{{aft,.765f},{-2.095f,.741f},{-1.52f,.775f},{-1.04f,.787f},
        {-.36f,.737f},{.494f,.707f},{1.04f,.687f},{1.49f,.62f},{1.88f,.518f},
        {2.097f,.445f},{fore,.392f}});
}

V3 deck(float x,float y) {
    float w=width(x), h=waist(x), crown=spine(x);
    float ridge=section(x,{{aft,.763f},{-1.97f,.815f},{-1.36f,.888f},{-1.12f,.878f},
        {-.74f,.793f},{.32f,.705f},{.8f,.744f},{1.24f,.845f},{1.4f,.851f},
        {1.68f,.789f},{1.97f,.695f},{fore,.588f}});
    float crest=w-.151f-.079f*smooth(.89f,1.295f,x)*smooth(1.876f,1.522f,x);
    float s=sat(y/rail), t=sat((y-rail)/(crest-rail)), r=sat((y-crest)/(w-crest));
    float fall=.013f*s*s*(2-s*s);
    float z=lerp(crown-fall,ridge,t*t*(3-2*t));
    z-=.012f*std::sin(Pi*t)*std::sin(Pi*t);
    z-= (ridge-h)*r*r*(.47f+.53f*r*r);
    return {wrap(x,y),y,z};
}

// Right half only. A patch's first parameter follows the wheelbase, the second runs outboard.
void shoulders(Geo g,Mat finish) {
    for (auto span : {V3{aft,-1.072f,22},V3{-1.072f,cowl,36},V3{cowl,latch,24},V3{latch,fore,6}}) {
        auto panel=[&](float u,float v) {
            float x=lerp(span.x,span.y,u);
            return deck(x,lerp(rail,width(x),v));
        };
        skin(g,finish,int(span.z),15,panel);
        if (span.x==-1.072f || span.x==latch)
            skin(g,finish,int(span.z),4,[&](float u,float v){return deck(lerp(span.x,span.y,u),rail*v);});
    }
}

V3 side(float x,float v) {
    float waistCut=smooth(jamb,.36f,std::abs(x));
    float tuck=.033f*v*v+waistCut*(.041f*v+.035f*std::sin(Pi*v));
    tuck+=.048f*smooth(.43f,-.38f,x)*smooth(-jamb,-.55f,x)*smooth(0,.44f,v)*smooth(.96f,.62f,v);
    float y=width(x)-tuck;
    return {wrap(x,y),y,lerp(waist(x),sill,v)};
}

void wheelhouse(Geo g,Mat finish,float axle,float radius) {
    constexpr int n=36;
    bool front=axle>0;
    float depth=front ? .454f : .631f;
    // The vertical legs flare into the sill. The liner clears the tire at full bump.
    auto rim=[&](float u) {
        float a=(u-.5f)*Pi;
        return V2{axle+.39f*std::sin(a), radius+.085f+(front?.362f:.369f)*std::cos(a)};
    };
    auto arch=[&](float u,float v) {
        V2 p=rim(u);
        V3 q=side(p.x,v*(waist(p.x)-p.y)/(waist(p.x)-sill));
        q.y+=(front?.011f:.006f)*smooth(.58f,1,v);
        return q;
    };
    skin(g,finish,n,5,arch);
    auto lining=[&](auto edge,int count) {
        auto inside=[&](float u,float d) {
            V3 p=edge(u);
            p.y=lerp(p.y,depth,d);
            p.z=std::min(p.z+.004f*smooth(0,.08f,d),deck(p.x,p.y).z-.013f);
            return p;
        };
        skin(g,finish,count,1,[&](float u,float v){return inside(u,.03125f*v);});
        skin(g,gasket,count,front ? 5 : 3,[&](float u,float v){return inside(u,lerp(.03125f,1.f,v));});
        V3 hub{axle,depth,radius};
        for (int i=0;i<count;++i) g.tri(hub,inside(float(i)/count,1),inside(float(i+1)/count,1),recess);
    };
    lining([&](float u){return arch(u,1);},n);
    for (float end : {0.f,1.f}) {
        float sign=2*end-1;
        // Join the quarter to the short leg with a vertical jamb.
        auto post=[&](float u,float v) {
            float a=end ? u : 1-u;
            float x=axle+sign*lerp(.39f,.41f,a);
            float z=lerp(waist(x),lerp(radius+.085f,sill,a),v);
            V3 p=side(x,(waist(x)-z)/(waist(x)-sill));
            p.y+=(front?.011f:.006f)*smooth(.58f,1,v)*(1-a);
            return p;
        };
        skin(g,finish,4,5,post);
        lining([&](float u){return post(u,1);},4);
    }
    V3 a{axle-.41f,depth,sill},b{axle+.41f,depth,sill};
    g.tri({axle,depth,radius},b,a,recess);
}

float shut(float v) {
    return section(v,{{0,-.521f},{.14f,-.39f},{.47f,-.156f},{.75f,-.226f},{1,-.367f}});
}

float hinge(float v) {return .68f+.085f*std::sin(Pi*v)-.022f*v;}

void doors(Geo g,Mat finish) {
    constexpr int n=20;
    auto scoop=[](float u,float v,float d) {
        float a=section(v,{{0,-.604f},{.11f,-.799f},{.25f,-.875f},{.47f,-.843f},
                            {.74f,-.625f},{.89f,-.482f},{1,-.423f}});
        float b=shut(v)-.035f-.094f*smooth(0,.3f,v)*smooth(.99f,.64f,v);
        float x=lerp(a,b,u);
        V3 p=side(x,v);
        float f=smooth(.085f,.27f,v)*smooth(.929f,.67f,v);
        p.y+=f*lerp(.027f,-.066f,u);
        return p+V3{-.067f,-.142f,.018f}*(d*(.08f+.92f*f));
    };
    auto throat=[&](float u,float v,float d){return scoop(u,.1f+.8f*v,d);};
    skin(g,finish,6,n,[&](float u,float v) {
        V3 p=scoop(0,v,0);
        V3 q=side(lerp(-jamb,p.x,u),v);
        q.y+=u*u*(p.y-side(p.x,v).y);
        return q;
    });
    skin(g,finish,4,n,[&](float u,float v) {
        V3 p=scoop(1,v,0);
        V3 q=side(lerp(p.x,shut(v)-.004f,u),v);
        q.y+=(1-u)*(1-u)*(p.y-side(p.x,v).y);
        return q;
    });
    for (float edge : {0.f,1.f}) {
        skin(g,finish,8,2,[&](float u,float v){return scoop(u,.9f*edge+.1f*v,0);});
        skin(g,weave,16,2,[&](float u,float v){return throat(edge,u,v);},edge==0);
        skin(g,weave,8,1,[&](float u,float v){return throat(u,edge,v);},edge!=0);
    }
    skin(g,recess,8,16,[&](float u,float v){return throat(u,v,1);});
    for (int i=1;i<11;++i) {
        float h=i/11.f;
        skin(g,graphite,8,1,[&](float u,float v){return throat(u,h+.019f*v,.82f+.09f*v);});
    }
    // A twisted air fence turns into the lip of the floor.
    auto vane=[&](float u,float v) {
        return throat(.085f+.062f*v,u,.05f+.32f*v)+V3{.042f,.013f,0}*std::sin(Pi*u);
    };
    skin(g,weave,16,2,vane,true);
    skin(g,graphite,16,1,[&](float u,float v){return lerp(throat(0,u,0),vane(u,0),v);},true);
    // Sweep the splitter noses from the twisting fence into the forward duct wall.
    for (float h : {.334f,.565f}) {
        auto splitter=[&](float u,float v,float d) {
            float t=h+.061f*u*u+.016f*d;
            return lerp(vane(t,v),throat(1,t,.105f+.493f*v),u)
                +V3{0,.021f,.013f}*std::sin(Pi*u)*(1-v);
        };
        for (float e : {0.f,1.f}) {
            skin(g,weave,8,2,[&](float u,float v){return splitter(u,v,e);},e==0);
            skin(g,graphite,8,1,[&](float u,float v){return splitter(u,e,v);},e!=0);
        }
    }
    for (auto cut : {shut,hinge}) {
        skin(g,gasket,2,n,[&](float u,float v) {
            return side(cut(v)+.008f*(u-.5f),v)-V3{0,.003f*std::sin(Pi*u),0};
        });
    }
    skin(g,finish,17,n,[](float u,float v){return side(lerp(shut(v)+.004f,hinge(v)-.004f,u),v);});
    skin(g,finish,4,n,[](float u,float v){return side(lerp(hinge(v)+.004f,jamb,u),v);});
    auto pull=[](float u,float v) {
        return side(-.287f+.157f*u,.099f+.018f*u+v*(.035f+.017f*std::sin(Pi*u)));
    };
    skin(g,gasket,10,2,[&](float u,float v){return pull(u,v)+V3{0,.002f,0};});
    skin(g,graphite,10,2,[&](float u,float v){return pull(.05f+.9f*u,.1f+.54f*v)+V3{0,.005f,0};});
    for (float edge : {0.f,1.f}) {
        skin(g,gasket,1,12,[&](float u,float v) {
            float x=lerp(edge ? hinge(0) : shut(0),edge ? .716f : -.574f,v)+.005f*(u-.5f);
            return deck(x,lerp(width(x),.678f,v))+Up*.002f;
        },true);
    }
}

// Both door numbers read from the pit wall. The roundel and lettering follow the door crown.
void roundel(Geo g,float hand) {
    auto mark=[&](float x,float z,float lift) {
        float station=.287f+hand*(x+.14f*z);
        V3 p=side(station,(waist(station)-.424f-z)/(waist(station)-sill));
        p.y=hand*(p.y+lift);
        return p;
    };
    auto circle=[&](float t,float r) {
        V2 q=dir(Tau*t)*r;
        return mark(q.x-.14f*q.y,q.y,.0025f);
    };
    skin(g,porcelain,36,4,[&](float u,float v){return circle(u,lerp(.174f,.027f,v));},true);
    skin(g,porcelain,36,1,[&](float u,float v){return circle(u,lerp(.186f,.181f,v));},true);
    for (int i=0;i<36;++i) g.tri(mark(0,0,.0025f),circle((i+1)/36.f,.027f),circle(i/36.f,.027f),porcelain);
    auto stroke=[&](V2 a,V2 b,V2 c,V2 d) {
        skin(g,weave,5,1,[&](float u,float v) {
            V2 p=lerp(lerp(a,b,u),lerp(c,d,u),v);
            return mark(p.x*.001f,p.y*.001f,.0047f);
        },true);
    };
    auto hook=[&](float x,float z,float from,float to) {
        skin(g,weave,12,2,[&](float u,float v) {
            V2 q=dir(lerp(from,to,u)*Pi);
            return mark(.001f*(x+q.x*lerp(51.f,22.f,v)),.001f*(z+q.y*lerp(51.f,22.f,v)),.0047f);
        },true);
    };
    hook(-61,39,0,1);
    stroke({-108,-61},{-35,-61},{-39,39},{-10,39});
    stroke({-108,-90},{-15,-90},{-108,-61},{-35,-61});
    hook(57,39,0,2);
    stroke({79,-43},{108,-43},{79,39},{108,39});
    hook(57,-43,1,2);
}

void floorpan(Geo g,Mat finish) {
    for (auto range : {V2{aft,-corner},V2{-jamb,jamb},V2{corner,fore}}) {
        bool door=range.x==-jamb;
        int steps=door ? 26 : 10;
        auto point=[&](float u,float v) {
            float x=lerp(range.x,range.y,u);
            V3 p=side(x,1);
            float flare=(door?.063f:.044f)*smooth(0,.12f,u)*smooth(1,.88f,u);
            p.y=std::min(.999f,p.y+(.026f+flare)*smooth(0,.82f,v));
            p.x=wrap(x,p.y);
            p.z-=.052f*v;
            return p;
        };
        skin(g,door ? finish : weave,steps,3,[&](float u,float v){return point(u,.55f*v);});
        skin(g,weave,steps,2,[&](float u,float v){return point(u,.55f+.45f*v);});
        if (door) {
            skin(g,ochre,steps,1,[&](float u,float v){
                return point(.085f+.83f*u,.604f+.13f*v)+V3{0,.002f,0};
            });
        }
        skin(g,recess,steps,door ? 1 : 12,[&](float u,float v) {
            V3 p=point(u,1);
            float x=lerp(range.x,range.y,u);
            float y=p.y*(1-v);
            float extension=.026f*smooth(corner,fore,x)-.028f*smooth(-corner,aft,x);
            return V3{wrap(x,y)+extension*v*(2-v),y,p.z};
        });
        for (float e : {0.f,1.f}) {
            if ((e==0 && range.x==aft) || (e==1 && range.y==fore)) continue;
            float inner=point(e,0).x>0 ? .454f : .631f;
            skin(g,weave,5,1,[&](float u,float v){
                V3 p=point(e,u);
                p.y=lerp(p.y,inner,v);
                return p;
            },e!=0);
        }
    }
    for (float sign : {-1.f,1.f}) {
        float y=sign>0 ? .454f : .631f;
        float a=sign*1.358f;
        g.quad({a-.41f,0,.095f},{a-.41f,y,.095f},{a+.41f,y,.095f},{a+.41f,0,.095f},recess);
        g.quad({a-.41f,y,.095f},{a-.41f,y,sill},{a+.41f,y,sill},{a+.41f,y,.095f},gasket);
    }
}

constexpr float eave=.705f;
V3 bubble(float x,float v) {
    float h=section(x,{{-1.084f,.765f},{-.923f,.922f},{-.696f,1.07f},{-.472f,1.131f},
        {-.262f,1.146f},{-.018f,1.13f},{.21f,1.079f},{.585f,.92f},{.835f,.784f},{1.04f,.672f}});
    float w=section(x,{{-1.084f,.483f},{-.802f,.59f},{-.514f,.709f},{-.174f,.75f},
        {.334f,.755f},{.688f,.719f},{.921f,.63f},{1.04f,.512f}});
    float span=std::min(v/eave,1.f);
    float root=deck(x,w).z-.009f;
    float arc=w*(.73f+.113f*smooth(.12f,.88f,x));
    float drop=.046f+.028f*smooth(.05f,.73f,x);
    V3 p{x,arc*span,h-drop*span*span*(.57f+.43f*span*span)};
    if (v<=eave) return p;
    return bezier(p,{x,lerp(arc,w,.42f),p.z-.038f},{x,w-.026f,lerp(p.z,root,.568f)},
        {x,w,root},(v-eave)/(1-eave));
}

void canopy(Geo g,Mat finish) {
    auto rear=[](float v){return -.587f-.052f*sat(v/eave)+.112f*sat((v-eave)/(1-eave));};
    auto pillar=[](float v){
        float a=sat(v/eave), b=sat((v-eave)/(1-eave));
        return .15f-.154f*a*a+.674f*b;
    };
    auto base=[](float v) {
        float t=sat(v/eave);
        return 1.007f-.161f*t*t-.087f*sat((v-eave)/(1-eave));
    };
    auto strip=[&](float a,float b,int n,Mat roof,Mat frame) {
        auto panel=[&](auto from,auto to,int count,Mat mat,float d0=0,float d1=0) {
            skin(g,mat,count,n,[&](float u,float v) {
                float t=lerp(a,b,v), x=lerp(from(t),to(t),u);
                float inset=.005f*smooth(.739f,.758f,t)*smooth(1,.963f,t)
                    *smooth(rear(t)-.027f,rear(t),x)*smooth(pillar(t),pillar(t)-.018f,x);
                return bubble(x,t)-V3{0,inset,0}-V3{0,smooth(eave,1,t),1-smooth(eave,1,t)}*lerp(d0,d1,u);
            });
        };
        auto wall=[](float){return -1.084f;};
        auto rearSeal=[&](float t){return rear(t)-.027f;};
        auto division=[&](float t){return rear(t)+.181f-.046f*sat((t-eave)/(1-eave));};
        auto bar=[&](float t){return division(t)+.022f;};
        auto bead=[&](float t){return pillar(t)-.018f;};
        auto border=[&](float t){return pillar(t)+.026f+.023f*smooth(eave,.763f,t);};
        auto screen=[&](float t){return border(t)+.013f;};
        auto seal=[&](float t){return base(t)-.026f;};
        panel(wall,rearSeal,9,b<=eave ? tintGlass : weave);
        panel(rearSeal,rear,1,gasket);
        panel(rear,division,4,roof);
        panel(division,bar,1,frame);
        panel(bar,bead,12,roof);
        panel(bead,pillar,1,frame);
        panel(pillar,border,2,finish);
        panel(border,screen,1,gasket,0,.005f);
        panel(screen,seal,16,tintGlass,.005f,.005f);
        panel(seal,base,1,gasket,.005f,0);
        panel(base,[](float){return 1.04f;},4,weave);
    };
    strip(0,eave,10,finish,finish);
    strip(eave,.739f,1,finish,finish);
    strip(.739f,.758f,1,gasket,gasket);
    strip(.758f,.963f,7,tintGlass,weave);
    strip(.963f,1,1,gasket,gasket);
    auto blade=[&](float t,float v) {
        float u=.018f+.665f*t;
        return bubble(base(u)-.046f-.023f*std::sin(t*Pi)+.014f*v,u)+Up*.003f;
    };
    skin(g,gasket,17,2,blade,true);
    V3 stud=blade(.85f,.5f);
    g.tube(stud-Up*.01f,stud+Up*.012f,.011f,graphite,8);
    g.beam(stud+Up*.01f,blade(.432f,.4f)+Up*.013f,.012f,.009f,weave);
}

void mirror(Geo g,Mat finish) {
    V3 root=deck(.538f,.799f);
    V3 center{.485f,.912f,.854f};
    g.ellipsoid(root,{.059f,.033f,.013f},gasket,12,5);
    g.beam(root,center+V3{.018f,-.039f,-.018f},.022f,.036f,weave);
    g.tube(root+V3{-.041f,0,0},center+V3{-.025f,-.035f,-.021f},.007f,graphite,7);
    auto cup=[&](float u,float v) {
        V2 q=dir(Tau*u)*(1-.936f*v*v);
        return center+V3{-.054f+.128f*v-.021f*q.x,.086f*q.x,.041f*q.y+.009f*q.x};
    };
    skin(g,weave,22,2,[&](float u,float v){return cup(u,.16f*v);});
    skin(g,finish,22,6,[&](float u,float v){return cup(u,.16f+.84f*v);});
    auto glassRim=[&](float u){return lerp(center-V3{.046f,0,0},cup(u,0),.861f);};
    skin(g,gasket,22,1,[&](float u,float v){return lerp(cup(u,0),glassRim(u),v);},true);
    for (int i=0;i<22;++i) {
        float u=i/22.f,v=(i+1)/22.f;
        g.tri(center-V3{.054f,0,0},glassRim(v),glassRim(u),steel(0x9cb1be,.12f));
        g.tri(center+V3{.075f,0,0},cup(u,1),cup(v,1),finish);
    }
}

// Trace the four edges of a patch in counterclockwise order, without duplicating the center seam.
void returns(Geo g,Mat m,int nx,int ny,const auto& point,bool openCenter=false,bool reverse=false) {
    for (float e : {0.f,1.f}) {
        skin(g,m,ny,1,[&](float u,float v){return point(e,u,v);},(e==0)!=reverse);
        if (openCenter && e==0) continue;
        skin(g,m,nx,1,[&](float u,float v){return point(u,e,v);},(e!=0)!=reverse);
    }
}

V3 bonnet(float u,float v) {
    V3 p=deck(lerp(cowl,latch,u),rail*v);
    p.z+=.017f*std::sin(Pi*u)*smooth(.22f,0,std::abs(v-.85f));
    return p;
}

void serviceLid(Geo lid,Geo body,Mat finish) {
    auto panel=[&](float u,float v) {
        return bonnet(lerp(.004f,.996f,u),v*.991f);
    };
    auto vent=[&](float u,float v,float d) {
        float x=lerp(5.f,17.f,u)+d*(.52f+.66f*v-.989f*u);
        float y=lerp(2.f,10.f,v)+d*(1.97f*u*(.6f-v)+.54f*(1-2*v));
        V3 p=panel(x/24,y/12);
        p.z-=d*(.032f+.009f*std::sin(Pi*u));
        return p;
    };
    for (auto range : {V2{0,5},V2{17,24}})
        skin(lid,finish,int(range.y-range.x),12,[&](float u,float v){return panel(lerp(range.x,range.y,u)/24,v);});
    for (float e : {0.f,1.f}) {
        skin(lid,finish,12,2,[&](float u,float v){return panel((5+12*u)/24,(10*e+2*v)/12);});
    }
    returns(lid,weave,12,8,vent);
    skin(lid,recess,12,8,[&](float u,float v){return vent(u,v,1);});
    for (int i=0;i<5;++i) {
        auto louver=[&](float u,float v) {
            return vent(.046f+.185f*i+.137f*u,v,.124f+.861f*u);
        };
        auto fin=[&](float u,float v,float d){return louver(u,v)-Up*(.004f*d);};
        skin(lid,weave,2,5,louver);
        skin(lid,recess,2,5,[&](float u,float v){return fin(u,v,1);},true);
        returns(lid,graphite,2,5,fin,false,true);
    }
    auto edge=[&](float u,float v,float d){return panel(u,v)-Up*(.052f*d);};
    returns(lid,weave,24,12,edge,true,true);
    skin(lid,weave,24,12,[&](float u,float v){return edge(u,v,1);},true);
    // Shadow line and a sealed radiator tray remain on the chassis if the lid lifts.
    auto tub=[](float u,float v,float d) {
        V3 p=bonnet(u,v);
        p.z-=.148f*d;
        return p;
    };
    returns(body,gasket,24,12,tub,true);
    skin(body,recess,12,4,[&](float u,float v){return tub(u,v,1);});
    for (int i=0;i<15;++i) {
        float a=.21f+.037f*i;
        body.beam(tub(a,.091f,.84f),tub(a,.858f,.84f),.014f,.023f,graphite);
    }
    for (float y : {.057f,.884f}) body.beam(tub(.184f,y,.83f),tub(.764f,y,.83f),.032f,.044f,weave);
    body.tube(tub(.069f,.94f,.737f),tub(.183f,.73f,.688f),.014f,titanium,9);
    body.tube(tub(.079f,.924f,.702f),tub(.237f,.212f,.687f),.017f,gasket,9);
    for (float x : {.114f,.886f}) {
        auto p=panel(x,.856f);
        V3 axis=unit(cross(panel(x+.004f,.856f)-p,panel(x,.866f)-p));
        lid.tube(p-axis*.004f,p+axis*.002f,.021f,weave,12);
        lid.tube(p+axis*.002f,p+axis*.004f,.014f,titanium,10);
        lid.beam(p+axis*.005f-V3{0,.01f,0},p+axis*.005f+V3{0,.01f,0},.004f,.003f,graphite);
    }
}

void engineCover(Geo g,Mat finish) {
    // Pierced cooling panels over the two banks, with a narrow raised keel in between.
    auto top=[](float u,float v) {
        float x=lerp(aft,-1.072f,u);
        float y=rail*v;
        return deck(x,y)+Up*(.034f*smooth(0,.3f,u)*smooth(1,.71f,u)*smooth(.31f,.011f,v));
    };
    auto sheet=[&](int a,int b,int c,int d,Mat m) {
        skin(g,m,b-a,d-c,[&](float u,float v){return top(lerp(float(a),float(b),u)/26,lerp(float(c),float(d),v)/10);});
    };
    sheet(0,5,0,10,finish);
    sheet(25,26,0,10,gasket);
    sheet(5,25,0,1,finish);
    sheet(5,25,9,10,finish);
    auto field=[&](float u,float v){return top((5+20*u)/26,(1+8*v)/10);};
    returns(g,graphite,20,8,[&](float u,float v,float d){return field(u,v)-Up*(.014f*d);});
    skin(g,recess,10,3,[&](float u,float v){return field(u,v)-Up*.045f;});
    for (int i=0;i<10;++i) for (int j=0;j<4;++j) {
        auto vent=[&](float a,float b,float d) {
            return field((i+.5f+.5f*a)/10,(j+.5f+.5f*b)/4)-Up*(.014f+.012f*d);
        };
        constexpr V2 corners[]={{-1,-1},{0,-1},{1,-1},{1,0},{1,1},{0,1},{-1,1},{-1,0},{-1,-1}};
        for (int k=0;k<8;++k) {
            auto edge=[&](int m,float d) {
                V2 p=corners[m]*(m%2 ? .813f : .616f);
                return vent(.84f*p.x+.126f*p.y,p.y,d);
            };
            auto outer=[&](int m){return vent(corners[m].x,corners[m].y,0);};
            g.quad(outer(k),outer(k+1),edge(k+1,0),edge(k,0),weave);
            g.quad(edge(k,0),edge(k+1,0),edge(k+1,1),edge(k,1),graphite);
        }
    }
    for (int j=0;j<5;++j) {
        float u=.12f+.187f*j;
        g.beam(field(u,.058f)-Up*.036f,field(u,.952f)-Up*.036f,.023f,.009f,steel(0x80634d));
    }
    for (float x : {-1.949f,-1.282f}) {
        V3 p=deck(x,.425f);
        g.tube(p-Up*.006f,p+Up*.003f,.014f,titanium,10);
        g.tube(p+Up*.003f,p+Up*.005f,.007f,graphite,6);
    }
}

// Hollow buttresses leave an open tunnel from the quarter window to the rear deck.
void sail(Geo g,Mat finish) {
    auto arc=[](float u,float v) {
        V3 a=bezier({-1.876f,.707f,.788f},{-1.495f,.744f,.893f},
                    {-.934f,.538f,1.035f},{-.544f,.483f,1.079f},u);
        V3 b=bezier({-1.876f,.815f,.779f},{-1.37f,.854f,.872f},
                    {-.971f,.749f,.94f},{-.544f,.688f,.756f},u);
        b.z+=.095f*std::sin(Pi*u);
        return bezier(a,a+V3{0,.054f,.003f},lerp(a,b,.75f)+V3{0,.012f,.026f},b,v);
    };
    auto bridge=[&](float u,float v,float d) {
        return arc(u,v)-V3{0,.007f,.034f+.029f*smooth(.49f,.93f,u)}*d;
    };
    skin(g,finish,21,5,arc);
    skin(g,weave,21,5,[&](float u,float v){return bridge(u,v,1);},true);
    returns(g,finish,21,5,bridge,false,true);
}

// Each end is lofted in horizontal strips. The outboard edge shares the quarter's tumblehome.
V3 fascia(float x,float y,float z) {
    return {wrap(x,y),y,z};
}

void quarters(Geo g,Mat finish) {
    for (bool front : {false,true}) {
        float start=front ? corner : aft, end=front ? fore : -corner;
        skin(g,finish,12,7,[&](float u,float v){return side(lerp(start,end,u),v);});
        for (int i=0;i<3;++i) {
            auto slot=[&](float u,float v) {
                float x=(front ? 1.807f : -1.987f)+.114f*u+.05f*v;
                return side(x,.429f+.108f*i+.065f*v+.086f*u);
            };
            skin(g,recess,7,2,[&](float u,float v){return slot(u,v)+V3{0,.002f,0};});
            skin(g,weave,7,2,[&](float u,float v){return slot(u,v*.3f)+V3{0,.005f+.008f*v,0};});
        }
        float x=front ? fore : aft;
        auto lip=[&](float u,float v) {
            float y=lerp(width(x)-.033f,width(x)-.007f,smooth(0,.82f,v))*u;
            return fascia(x,y,sill-.052f*v)+V3{(front?.026f:-.028f)*(1-u*u)*smooth(0,.53f,v),0,0};
        };
        skin(g,weave,22,4,lip,front);
        if (front) {
            skin(g,graphite,26,1,[&](float u,float v){
                return lip(.162f+.734f*u,.677f+.138f*v)+V3{.002f,0,0};
            },true);
        }
    }
}

void frontDuct(Geo g,Mat finish,bool outer) {
    auto mouth=[&](float u,float v,float d) {
        float a=outer ? .594f-.056f*v : .046f+.062f*v;
        float b=outer ? .816f-.013f*v : .493f-.038f*v;
        float arch=std::sin(Pi*u);
        float z=lerp(.184f-.01f*arch,(outer?.34f:.309f)+.026f*arch+.021f*u,v);
        float y=lerp(a,b,u);
        return lerp(fascia(fore,y,z),V3{1.92f,lerp(a+.018f,b-.012f,u),lerp(.199f,.337f,v)},d);
    };
    auto margin=[&](float u,float v) {
        float y=outer ? lerp(.521f,.85f,u) : .521f*u;
        float z=lerp(sill,outer ? .37f+.052f*u : .344f+.026f*u,v);
        return fascia(fore,y,z);
    };
    returns(g,finish,12,4,[&](float u,float v,float d){return lerp(margin(u,v),mouth(u,v,0),d);});
    returns(g,weave,12,4,mouth);
    skin(g,recess,10,4,[&](float u,float v){return mouth(u,v,1);});
    for (int i=0;i<7;++i)
        skin(g,graphite,6,1,[&](float u,float v){return mouth(u,.064f+.132f*i+.027f*v,.81f+.113f*v);});
    for (int i=1;i<(outer ? 6 : 11);++i) {
        float t=i/(outer ? 6.f : 11.f);
        g.beam(mouth(t,0,.75f),mouth(t,1,.75f),.007f,.006f,weave);
    }
    auto foil=[&](float u,float v) {
        float t=outer ? .51f-.2f*u : .256f+.157f*u;
        return mouth(u,t+.085f*v,.074f+.331f*v);
    };
    skin(g,weave,14,3,foil);
    skin(g,graphite,14,1,[&](float u,float v){return foil(u,0)-Up*(.009f*v);},true);
}

V3 eye(float u,float v,float d) {
    float y=lerp(.547f+.024f*v,.843f-.022f*v,u);
    float z=lerp(.416f+.019f*u,.479f+.077f*smooth(0,.721f,u)-.015f*smooth(.79f,1,u),v);
    return fascia(fore,y,z)-V3{d,0,0};
}

void headlight(Geo g,Mat finish) {
    auto surround=[](float u,float v) {
        float y=lerp(.521f,.85f,u);
        return lerp(fascia(fore,y,.37f+.052f*u),deck(fore,y),v);
    };
    returns(g,finish,16,4,[&](float u,float v,float d){return lerp(surround(u,v),eye(u,v,0),d);});
    returns(g,gasket,16,4,[](float u,float v,float d){return eye(u,v,.022f*d);});
    skin(g,glass(0x0d1521,.47f),16,4,[](float u,float v){return eye(u,v,.022f);});
    auto ribbon=[](float u,float v) {
        float t=.033f+.926f*u;
        return eye(t,.14f+.688f*smooth(.61f,.96f,u)+.097f*v,.003f);
    };
    skin(g,lit(0xd2efff,4.1f),26,2,ribbon);
    for (float e : {0.f,1.f})
        skin(g,titanium,26,1,[&](float u,float v){return ribbon(u,e)-V3{.018f*v,0,0};},e==0);
    for (int i=0;i<3;++i) {
        float y=.644f+.072f*i, z=i==1 ? .512f : (i ? .518f : .484f);
        float r=i==1 ? .031f : .019f;
        float depth=i==1 ? wrap(fore,y)-2.176f : .006f;
        auto ring=[&](float u,float radius,float d) {
            V2 q=dir(Tau*u)*radius;
            return fascia(fore,y+q.x,z+q.y)-V3{d,0,0};
        };
        auto bezel=[&](float a,float b,float da,float db,Mat m) {
            skin(g,m,18,1,[&](float u,float v){return ring(u,r*lerp(a,b,v),lerp(da,db,v));});
        };
        bezel(1.16f,1,.023f,.005f,graphite);
        bezel(1,.83f,.005f,.004f,titanium);
        bezel(.83f,.666f,.004f,.011f,lit(0x769eca,2.1f));
        bezel(.666f,.53f,.011f,.008f,lit(0xb6ddff,4.f));
        for (int j=0;j<18;++j)
            g.tri(ring(0,0,depth),ring(j/18.f,r*.53f,.008f),ring((j+1)/18.f,r*.53f,.008f),lit(0xe6f6ff,8));
    }
    // Outboard position light sweeps back across the crown.
    auto slash=[](float u,float v) {
        float x=lerp(1.845f,2.215f,u);
        float y=.844f-.037f*u+.037f*std::sin(Pi*u)+(.009f+.037f*u)*v;
        return deck(x,y);
    };
    skin(g,weave,18,4,[&](float u,float v){return slash(u,v)+Up*.0025f;});
    skin(g,lit(0xcce8fa,2.2f),18,2,[&](float u,float v){return slash(.13f+.81f*u,.283f+.31f*v)+Up*.005f;});
}

void nose(Geo g,Mat finish) {
    frontDuct(g,finish,false);
    frontDuct(g,finish,true);
    skin(g,finish,16,3,[](float u,float v) {
        float y=.521f*u;
        V3 p=lerp(fascia(fore,y,.344f+.026f*u),deck(fore,y),v);
        p.x+=.009f*std::sin(Pi*v)*(1-u*u);
        return p;
    });
    skin(g,finish,4,8,[](float u,float v){
        V3 a=fascia(fore,.85f,lerp(sill,deck(fore,.85f).z,v));
        V3 b=side(fore,1-v);
        V3 p=lerp(a,b,u);
        p.x=wrap(fore,p.y)+.01f*std::sin(Pi*u)*std::sin(Pi*v);
        p.z+=(deck(fore,lerp(.85f,width(fore),u)).z-lerp(deck(fore,.85f).z,waist(fore),u))*v;
        return p;
    });
    headlight(g,finish);
    // Split the center point of the nose with a pair of recessed enamel chevrons.
    for (int i=0;i<2;++i) {
        skin(g,i ? titanium : weave,4,5,[&](float u,float v) {
            return deck(2.138f-.061f*v-.029f*i+.019f*u,.061f*v)+Up*.003f;
        });
    }
}

// The same swept guide locates the smoked carrier, the running filament and the live lens.
V3 lightLine(float u,float v,float d) {
    float y=.259f+.56f*u;
    float z=section(y,{{.259f,.596f},{.447f,.624f},{.685f,.645f},{.768f,.646f},{.819f,.624f}});
    float x=-2.218f+.047f*(y*y-.469225f)+.073f*smooth(.688f,.87f,y);
    return {x+d,y,z+v*(.007f+.009f*std::sin(Pi*u))};
}

V3 reverseLens(float u,float v,float d) {
    float y=.442f+.136f*u;
    return {-2.2f+.018f*u+d,y,.53f+.008f*u+.014f*v};
}

void tailLights(Geo g) {
    auto socket=[](float u,float v,float d) {
        V3 p=lightLine(u,lerp(-2.41f,1.891f,v),d*.058f+.009f);
        p.z-=.039f*smooth(.722f,1,u)*(1-v);
        return p;
    };
    skin(g,glass(0x240c12,.37f),18,3,[&](float u,float v){return socket(u,v,0);},true);
    returns(g,weave,18,3,socket,false,false);
    skin(g,Mat{0x77101a,.19f,.45f},18,2,[](float u,float v){return lightLine(u,lerp(-1.24f,1.24f,v),.005f);},true);
    skin(g,lit(0xf21412,1.6f),18,1,[](float u,float v){return lightLine(u,lerp(-.73f,.73f,v),.003f);},true);
    for (int j=0;j<9;++j) {
        skin(g,lit(0xde110a,.83f),3,1,[&](float u,float v) {
            float a=.409f+.062f*j+.039f*u-.029f*v;
            return lightLine(a,-1.59f,.002f)-Up*(.024f*v+.011f*smooth(.738f,1,a));
        });
    }
    skin(g,graphite,5,2,[](float u,float v){return reverseLens(u,v,.003f);},true);
    returns(g,weave,5,2,[](float u,float v,float d){return reverseLens(u,v,.003f+.143f*d);});
    skin(g,steel(0x96a1a6,.23f),5,1,[](float u,float v){return reverseLens(.04f+.92f*u,.09f+.82f*v,.0016f);},true);
}

void tailOpening(Geo g,Mat finish) {
    auto mouth=[](float u,float v,float d) {
        float y=lerp(.732f,.852f,v)*u;
        float upper=.714f-.017f*u*u;
        float lower=.268f+.068f*smooth(.234f,.541f,y)+.019f*u*u;
        return lerp(fascia(aft,y,lerp(lower,upper,v)),V3{-1.965f,.79f*u,lerp(.288f,.688f,v)},d);
    };
    skin(g,recess,16,8,[&](float u,float v){return mouth(u,v,1);},true);
    for (float e : {0.f,1.f}) {
        skin(g,weave,24,2,[&](float u,float v){return mouth(u,e,v);},e!=0);
    }
    skin(g,weave,9,2,[&](float u,float v){return mouth(1,u,v);},true);
    skin(g,finish,24,3,[&](float u,float v) {
        V3 a=mouth(u,1,0), b=deck(aft,a.y);
        return lerp(a,b,v)-V3{.011f*std::sin(Pi*v)*(1-u*u),0,0};
    },true);
    skin(g,finish,5,9,[&](float u,float v) {
        V3 a=mouth(1,v,0), b=side(aft,1-v);
        return lerp(a,b,u)+V3{lerp(.128f,.034f,smooth(0,.38f,v))*std::sin(Pi*u),0,0};
    },true);
    auto end=[](float t){return deck(aft,lerp(.852f,width(aft),t));};
    auto turn=[&](float t){return lerp(mouth(1,1,0),side(aft,0),t)+V3{.034f*std::sin(Pi*t),0,0};};
    for (int i=0;i<5;++i) {
        float a=i/5.f, b=(i+1)/5.f;
        if (i==4) g.tri(turn(a),end(a),end(b),finish);
        else g.quad(turn(a),end(a),end(b),turn(b),finish);
    }
    // Offset lattice over the oil coolers. Keep an unobstructed bore at the center.
    for (int i=0;i<20;++i) for (int j=0;j<7;++j) {
        float y=.021f+.04f*i, z=.369f+.044f*j+.022f*(i%2);
        if (y<.197f && z<.464f) continue;
        if (len(V2{y,z-.591f})<.111f || (i==19 && j<3)) continue;
        float x=-2.126f+.089f*y*y;
        V3 a{x,y,z},b{x,y+.02f,z+.022f},c{x,y-.02f,z+.022f};
        g.quad(a,c,c+Up*.006f,a+Up*.006f,graphite);
        g.quad(a,a+Up*.006f,b+Up*.006f,b,weave);
        g.quad(a-Up*.022f,c-Up*.022f,c-Up*.016f,a-Up*.016f,weave);
        g.quad(a-Up*.022f,a-Up*.016f,b-Up*.016f,b-Up*.022f,graphite);
    }
    for (int i=0;i<11;++i)
        g.beam({-2.045f,.15f,.354f+.03f*i},{-2.045f,.761f,.354f+.03f*i},.014f,.009f,weave);
    for (float y : {.311f,.66f,.773f}) {
        g.beam({-2.025f,y,.634f},lightLine((y-.259f)/.56f,0,.039f),.023f,.04f,graphite);
    }
    // A folded guide below each reverse lamp ties the cooler outlet into the plate carrier.
    auto guide=[&](float u,float v,float d) {
        float t=.252f+.748f*u;
        float h=.22f-.096f*u+.067f*std::sin(Pi*u)+.031f*d;
        return mouth(t,h+.048f*v,.084f+.218f*v+.052f*(1-u));
    };
    for (float e : {0.f,1.f}) {
        skin(g,weave,12,2,[&](float u,float v){return guide(u,v,e);},e!=0);
        skin(g,graphite,12,1,[&](float u,float v){return guide(u,e,v);},e==0);
    }
    skin(g,weave,2,1,[&](float u,float v){return guide(0,u,v);});
}

void diffuser(Geo g,Mat finish) {
    auto ramp=[](float u,float v) {
        float y=.732f*u;
        float z=.268f+.068f*smooth(.234f,.541f,y)+.019f*u*u;
        V3 p=fascia(aft,y,z);
        return lerp(fascia(aft,(width(aft)-.033f)*u,sill),p,v)+V3{.128f*std::sin(Pi*v),0,0};
    };
    skin(g,weave,24,4,[&](float u,float v){return ramp(u,.8f*v);},true);
    skin(g,finish,24,1,[&](float u,float v){return ramp(u,.8f+.2f*v);},true);
    for (float t : {.127f,.368f,.634f,.858f}) {
        auto blade=[&](float u,float v,float d) {
            V3 p=ramp(t,u*.893f);
            p.y+=.013f*d;
            return lerp(p,V3{-2.264f+.105f*t*t+.034f*u,p.y,.098f+.039f*t+.118f*u},v);
        };
        for (float e : {0.f,1.f}) {
            skin(g,weave,8,1,[&](float u,float v){return blade(u,v,e);},e!=0);
            skin(g,graphite,1,1,[&](float u,float v){return blade(e,u,v);},e==0);
        }
        skin(g,graphite,8,1,[&](float u,float v){return blade(u,1,v);});
    }
}

void centerPipe(Geo g) {
    auto rim=[](float u,float x,float r) {
        V2 p=dir(Tau*u);
        return V3{x,p.x*r,.591f+p.y*r};
    };
    auto band=[&](float x,float r,float end,float size,Mat m) {
        skin(g,m,36,1,[&](float u,float v){return rim(u,lerp(x,end,v),lerp(r,size,v));},true);
    };
    band(-2.048f,.108f,-2.171f,.114f,weave);
    band(-2.171f,.114f,-2.187f,.106f,graphite);
    band(-2.187f,.106f,-2.148f,.089f,steel(0x7c6859));
    band(-2.148f,.089f,-2.113f,.081f,gasket);
    band(-2.113f,.081f,-2.211f,.08f,steel(0x5f555e));
    band(-2.211f,.08f,-2.226f,.079f,steel(0xb69368));
    band(-2.226f,.079f,-2.231f,.072f,titanium);
    band(-2.231f,.072f,-2.205f,.068f,steel(0x4a4146));
    band(-2.205f,.068f,-1.99f,.061f,recess);
    for (int i=0;i<18;++i) {
        skin(g,graphite,2,1,[&](float u,float v) {
            return rim((i+.123f+.714f*u)/18,-2.195f+.036f*v,.066f-.003f*std::sin(Pi*u)-.003f*v);
        },true);
        if (i%3==0) {
            V3 p=rim(i/18.f,-2.178f,.11f);
            g.tube(p+V3{.006f,0,0},p-V3{.008f,0,0},.005f,titanium,6);
        }
    }
    g.tube({-1.99f,0,.591f},{-1.974f,0,.591f},.062f,recess,32);
    g.box({-2.197f,0,.375f},{.042f,.397f,.166f},weave);
    for (float sign : {-1.f,1.f}) {
        g.beam({-2.193f,.157f*sign,.424f},{-2.055f,.235f*sign,.527f},.025f,.031f,graphite);
        g.tube({-2.214f,.189f*sign,.374f},{-2.221f,.189f*sign,.374f},.006f,titanium,6);
        g.box({-2.211f,.131f*sign,.461f},{.024f,.046f,.009f},graphite);
        g.box({-2.217f,.131f*sign,.455f},{.009f,.034f,.004f},lit(0xffe9ce,.74f));
    }
}

void wing(Geo g,Mat finish) {
    // Rounded main plane and slotted flap with a bare metal trailing edge.
    for (bool flap : {false,true}) {
        auto foil=[&](float u,float v,float d) {
            float s=1-(1-u)*(1-u);
            float x=flap ? lerp(-2.248f,-2.151f,s) : lerp(-2.182f,-1.916f,s);
            float camber=(flap?.009f:.023f)*std::sin(Pi*s);
            float z=(flap ? 1.087f-.046f*s : 1.029f-.027f*s)-camber+.021f*v*v;
            float thickness=(flap?.013f:.032f)*std::sin(Pi*u)+.004f;
            return V3{x+.065f*v*v,.939f*v,z-thickness*d};
        };
        int n=flap ? 5 : 9;
        for (float d : {0.f,1.f}) {
            skin(g,weave,n,8,[&](float u,float v){return foil(u,v,d);},d!=0);
            skin(g,d ? weave : graphite,8,1,[&](float u,float v){return foil(d,u,v);},d!=0);
        }
        skin(g,weave,n,1,[&](float u,float v){return foil(u,1,v);});
    }
    auto fin=[](float u,float v,float d) {
        V3 base=bezier({-2.17f,.941f,.969f},{-2.067f,.941f,.951f},
            {-1.876f,.941f,.913f},{-1.824f,.941f,.986f},u);
        V3 top=bezier({-2.212f,.941f,1.133f},{-2.093f,.941f,1.129f},
            {-1.912f,.941f,1.085f},{-1.834f,.941f,1.049f},u);
        return lerp(base,top,v)+V3{0,.009f*d-.0045f,0};
    };
    for (float e : {0.f,1.f}) {
        skin(g,e ? finish : weave,10,2,[&](float u,float v){return fin(u,v,e);},e!=0);
        skin(g,weave,14,1,[&](float u,float v){return fin(u,e,v);},e==0);
        skin(g,weave,3,1,[&](float u,float v){return fin(e,u,v);},e!=0);
    }
    skin(g,ochre,12,1,[&](float u,float v){return fin(.101f+.738f*u,.244f+.361f*u+.089f*v,1.24f);},true);
    for (float t : {.187f,.434f,.801f}) {
        V3 p=fin(t,t<.2f?.724f:.35f,1);
        g.tube(p,p+V3{0,.004f,0},.007f,titanium,6);
    }
    // Tapered uprights stand clear of the cooler grids and terminate in a bolted clevis.
    auto upright=[](float u,float v,float d) {
        float x=lerp(-2.015f,-1.878f,u)-.087f*v+.018f*std::sin(Pi*v);
        return V3{x,.461f-.051f*v+.024f*d,.731f+.251f*v};
    };
    for (float e : {0.f,1.f}) {
        skin(g,weave,2,9,[&](float u,float v){return upright(u,v,e);},e!=0);
        skin(g,graphite,9,1,[&](float u,float v){return upright(e,u,v);},e!=0);
    }
    g.box({-1.944f,.473f,.76f},{.167f,.056f,.027f},gasket);
    g.box({-2.03f,.421f,.967f},{.166f,.045f,.025f},graphite);
    for (float t : {.18f,.79f}) {
        V3 p=upright(t,.899f,.5f);
        g.tube(p-V3{0,.027f,0},p+V3{0,.027f,0},.01f,titanium,6);
    }
}

} // namespace

void peregrine(Geo g,const Spec& s,Mesh* hood) {
    Mesh right,lid;
    Geo half{right};
    Mat finish=lacquer(s.color);
    shoulders(half,finish);
    wheelhouse(half,finish,s.wheelbase*.5f,s.frontRadius);
    wheelhouse(half,finish,-s.wheelbase*.5f,s.rearRadius);
    doors(half,finish);
    floorpan(half,finish);
    canopy(half,finish);
    mirror(half,finish);
    serviceLid({lid},half,finish);
    engineCover(half,finish);
    sail(half,finish);
    quarters(half,finish);
    nose(half,finish);
    tailOpening(half,finish);
    tailLights(half);
    diffuser(half,finish);
    wing(half,finish);
    mirrorBody(g,right);
    mirrorBody(hood ? Geo{*hood} : g,lid);
    centerPipe(g);
    for (float hand : {-1.f,1.f}) roundel(g,hand);
}

void peregrineLamps(Geo g,Mat brake,bool reversing) {
    for (float hand : {-1.f,1.f}) {
        skin(g,brake,18,1,[&](float u,float v) {
            V3 p=lightLine(u,lerp(-1.f,1.f,v),0);
            p.y*=hand;
            return p;
        },hand>0);
        if (reversing) {
            skin(g,lit(0xfff6e8,6),5,1,[&](float u,float v) {
                V3 p=reverseLens(.04f+.92f*u,.09f+.82f*v,0);
                p.y*=hand;
                return p;
            },hand>0);
        }
    }
}

} // namespace night
