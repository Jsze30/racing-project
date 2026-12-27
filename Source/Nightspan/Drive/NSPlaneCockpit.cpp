#include "NSAircraft.h"
#include "NSCoachwork.h"

namespace night {
namespace {

using skyport::Craft;
constexpr Mat padding{0x23282e,.86f}, seal=rubber(0x101419), well{0x080e14,.65f};
constexpr Mat alloy=steel(0x7e8992,.46f), frameMetal{0x393f46,.47f,.48f,.055f};
constexpr Mat keyCap{0x4b545a,.59f,.13f,.09f}, legend{0xc6d1cc,.48f,.18f,.16f};

// Instrument coordinates are in the inclined panel, with the pilot on the -X side.
void inlay(Geo g,V3 p,float width,float height,Mat finish) {
    const V3 y{0,width*.5f,0},z=Up*(height*.5f);
    g.quad(p-y-z,p-y+z,p+y+z,p+y-z,finish);
}

// A clipped face with a flared bevel running back to its mounting plane.
void bezel(Geo g,float width,float height,float depth,float cut,Mat face,Mat edge) {
    const float w=.5f*width,h=.5f*height;
    const V3 rim[]={{0,-w,-h+cut},{0,-w,h-cut},{0,-w+cut,h},{0,w-cut,h},
                    {0,w,h-cut},{0,w,-h+cut},{0,w-cut,-h},{0,-w+cut,-h}};
    const auto foot=[&](V3 p) {
        const float flare=std::min(.004f,depth*.5f);
        return V3{depth,p.y*(1+flare/w),p.z*(1+flare/h)};
    };
    for (int i=0;i<8;++i) {
        const V3 a=rim[i],b=rim[(i+1)%8];
        g.tri({},a,b,face);
        g.quad(a,foot(a),foot(b),b,edge);
    }
}

void fastener(Geo g,V3 p) {
    g.cone(p,p-V3{.0016f,0,0},.004f,.0032f,alloy,10);
    inlay(g,p-V3{.0018f,0,0},.0045f,.0012f,well);
}

void dial(Geo g,float radius) {
    g.tube({}, {-.006f,0,0},radius+.004f,alloy,24);
    g.cone({-.006f,0,0},{-.025f,0,0},radius,radius*.86f,seal,24);
    for (int i=0;i<12;++i) {
        const V2 radial=dir(i*Tau/12);
        const V3 spoke{0,radial.x,radial.y};
        g.tube(spoke*radius-V3{.007f,0,0},spoke*(radius*.86f)-V3{.023f,0,0},.0014f,frameMetal,5,false);
    }
    g.tube({-.025f,0,0},{-.026f,0,0},radius*.7f,keyCap,20);
    inlay(g,{-.0264f,0,radius*.42f},.0025f,radius*.48f,legend);
}

void outlet(Geo g,float radius,Mat trim) {
    g.tube({.009f,0,0},{-.005f,0,0},radius,frameMetal,32);
    g.torus({-.005f,0,0},{1,0,0},radius-.003f,.0035f,trim,32,8);
    g.tube({-.005f,0,0},{-.006f,0,0},radius-.006f,well,32);
    for (int i=-3;i<=3;++i) {
        const float z=i*radius*.21f,r=radius-.006f;
        const float y=std::sqrt(r*r-z*z);
        g.beam({-.008f,-y,z},{-.008f,y,z},.006f,.0024f,frameMetal);
    }
    g.box({-.012f,0,0},{.007f,.007f,radius*.8f},trim);
}

constexpr float LensFace=-.002f;
constexpr bool splitDisplay(float width) {return width>.4f;}

void display(Geo g,float width,float height,V2 lensHalf,Mat trim,Mat light,bool keys) {
    const float w=.5f*width,h=.5f*height;
    bezel(g,width,height,.018f,.013f,frameMetal,seal);
    const float x=lensHalf.x,y=lensHalf.y;
    bezel(g.local({-.001f,0,0}),2*x+.005f,2*y+.005f,.001f,.006f,trim,well);
    const Mat lens{mixColor(0x060b14,light.color,.075f),.21f,.22f,.15f};
    bezel(g.local({LensFace,0,0}),2*x,2*y,.001f,.005f,lens,seal);
    inlay(g,{-.0024f,0,y-.004f},2*x-.012f,.003f,well);
    inlay(g,{-.0024f,0,-y+.003f},2*x-.012f,.001f,frameMetal);
    // Flush panels carry soft keys along the glass edge, with separate left and right panes on the wide units.
    if (!keys) {
        const Mat backlight{light.color,.32f,.14f,.19f};
        if (splitDisplay(width)) inlay(g,{-.0024f,0,0},.003f,2*y-.012f,well);
        for (float s : {-1.f,1.f}) for (int i=-2;i<=2;++i) {
            const V3 key{-.0025f,s*(x-.009f),i*y*.35f};
            inlay(g,key,.012f,.015f,frameMetal);
            inlay(g,key-V3{.0004f,0,0},.006f,.0017f,backlight);
        }
    }
    for (float s : {-1.f,1.f}) {
        if (keys) {
            for (int i=-2;i<=2;++i) {
                const V3 top{-.004f,i*x*.4f,s*(h-.008f)};
                const V3 side{-.004f,s*(w-.008f),i*y*.4f};
                g.box(top,{.008f,.014f,.009f},keyCap);
                g.box(side,{.008f,.009f,.014f},keyCap);
                inlay(g,top-V3{.0045f,0,0},.006f,.0015f,legend);
            }
        }
        for (float t : {-1.f,1.f})
            fastener(g,keys ? V3{0,s*(w-.012f),t*(h-.011f)} : V3{0,s*(w-.0045f),t*h*.7f});
    }
    inlay(g,{-.0025f,-x+.022f,y-.004f},.026f,.0018f,light);
}

// Raised key field and recessed strip above it, flanked by rotary controls.
void keypad(Geo g,Mat light) {
    bezel(g,.17f,.149f,.023f,.012f,frameMetal,seal);
    bezel(g.local({-.003f,0,.049f}),.143f,.031f,.003f,.005f,well,keyCap);
    for (int i=0;i<4;++i)
        inlay(g,{-.0035f,-.056f+i*.031f,.049f},.018f,.0024f,i==0 ? light : keyCap);
    for (int row=0;row<4;++row) for (int col=-1;col<=1;++col) {
        Geo key=g.local({-.007f,.026f*col,.015f-.022f*row});
        bezel(key,.020f,.016f,.007f,.003f,row==3 ? seal : keyCap,well);
        inlay(key,{-.0005f,0,0},.007f,.002f,legend);
    }
    for (float s : {-1.f,1.f}) {
        dial(g.local({0,s*.059f,.005f}),.014f);
        dial(g.local({0,s*.059f,-.041f}),.012f);
    }
}

// Roll lowers the right wing, so the horizon rises on the right. Split the
// circular face at the horizon chord so neither color can escape the rim.
void attitude(Geo g,float r,const Airfield::Flight& plane,Mat ink) {
    Geo ball=g.local(V3{},0,0,-plane.roll);
    const float pitch=degrees(plane.pitch);
    const float cut=std::acos(clamp(-pitch/25,-1,1));
    const auto band=[&](float start,float end,Mat color) {
        const int count=int(std::ceil((end-start)*18/Pi));
        V2 a=dir(start)*r;
        for (int i=1;i<=count;++i) {
            const V2 b=dir(i==count ? end : lerp(start,end,float(i)/count))*r;
            const float span=std::max(0.f,b.y);
            ball.quad({0,-span,b.x},{0,-a.y,a.x},{0,a.y,a.x},{0,span,b.x},color);
            a=b;
        }
    };
    band(0,cut,lit(0x226597,.95f));
    band(cut,Pi,lit(0x754327,.88f));
    constexpr Mat white=lit(0xe1f2f6,1.55f),gold=lit(0xffbf45,1.85f);
    for (int angle=-90;angle<=90;angle+=5) {
        const float z=(angle-pitch)/25;
        if (std::abs(z)>.95f) continue;
        const float half=std::sqrt(1-z*z);
        const float span=angle==0 ? half : std::min(half-.06f,angle%10==0 ? .32f : .15f);
        inlay(ball,{-.0003f,0,z*r},2*r*span,r*(angle==0 ? .047f : .032f),white);
    }
    for (int angle : {-60,-45,-30,-20,-10,0,10,20,30,45,60}) {
        const Geo tick=g.local(V3{},0,0,radians(float(angle)));
        inlay(tick,{0,0,1.1f*r},.044f*r,(angle%30==0 ? .15f : .08f)*r,ink);
    }
    ball.tri({-.0006f,-.11f*r,.81f*r},{-.0006f,0,r},{-.0006f,.11f*r,.81f*r},white);
    // A dark keyline keeps the fixed wings distinct as the ladder passes behind them.
    for (float s : {-1.f,1.f}) {
        inlay(g,{-.0009f,s*.55f*r,0},.65f*r,.14f*r,well);
        inlay(g,{-.0012f,s*.55f*r,0},.58f*r,.075f*r,gold);
        inlay(g,{-.0012f,s*.30f*r,-.10f*r},.08f*r,.13f*r,gold);
    }
    inlay(g,{-.0009f,0,0},.19f*r,.19f*r,well);
    inlay(g,{-.0012f,0,0},.12f*r,.12f*r,gold);
}

void readout(Geo g,float width,float height,std::string_view label,std::string_view value,Mat ink) {
    constexpr V3 across{0,1,0};
    g.text(Up*(height*.58f),across,Up,label,height*.59f,ink);
    g.text(-Up*(height*.24f),across,Up,value,std::min(height,width/(.58f*value.size())),lit(0xe9f6ff,1.55f));
}

void primary(Geo g,V2 size,const Airfield::Flight& plane,Mat ink) {
    const bool narrow=size.x<1.45f*size.y;
    const float lift=narrow ? .013f : 0.f;
    const float radius=.82f*(size.y-lift);
    attitude(g.local(Up*lift),radius,plane,ink);
    const float offset=narrow ? size.x*.5f : .5f*(size.x+radius);
    const float width=narrow ? size.x-.004f : size.x-radius-.004f;
    const float height=narrow ? .015f : std::min(.023f,width*.34f);
    const float z=narrow ? lift-size.y : 0.f;
    readout(g.local({0,-offset,z}),width,height,"MPH",std::to_string(std::lround(plane.speed*(3600.f/MetersPerMile))),ink);
    readout(g.local({0,offset,z}),width,height,"FT",std::to_string(std::lround(plane.p.z/MetersPerFoot)),ink);
}

// A pair of adjacent gauges on the wide units, or one per satellite screen.
void powerAndLoad(Geo g,V2 size,const Airfield::Flight& plane,float load,float side,Mat ink) {
    const float w=side==0 ? size.x*.5f : size.x;
    for (float s : {-1.f,1.f}) {
        if (side!=0 && s!=side) continue;
        const Geo gauge=g.local({0,side==0 ? s*w : 0,0});
        const float power=sat(plane.power);
        const long tenths=std::lround(load*10);
        const std::string number=s<0 ? std::to_string(std::lround(power*100))+"%" :
            (tenths<0 ? "-" : "")+std::to_string(std::abs(tenths)/10)+"."+std::to_string(std::abs(tenths)%10);
        readout(gauge.local(Up*(size.y*.17f)),1.85f*w,std::min(.031f,w*.72f),s<0 ? "PWR" : "G",number,ink);
        // The load scale extends four bars below zero and nine above.
        for (int i=0;i<13;++i) {
            const float y=(i-6)*w*.135f;
            const bool on=s<0 ? i+.5f<13*power : i<4 ? load<i-3.5f : load>i-3.5f;
            inlay(gauge,{0,y,-size.y*.56f},.102f*w,.18f*size.y,on ? ink : keyCap);
        }
        if (s>0) inlay(gauge,{0,-.3375f*w,-size.y*.56f},.026f*w,.29f*size.y,ink);
    }
}

void instruments(Geo panel,Craft craft,Mat trim,Mat light,const Airfield::Flight* plane,float load) {
    const auto screen=[&](Geo g,float width,float height,Mat edge,bool keys,bool main=true,float side=0) {
        const float border=keys ? .018f : .009f;
        const V2 lens{.5f*width-border,.5f*height-border};
        if (!plane) return display(g,width,height,lens,edge,light,keys);
        const Mat ink=lit(light.color,1.45f);
        const float margin=keys ? .003f : .018f;
        const V2 size{lens.x-margin,lens.y-.008f};
        const Geo glassFace=g.local({LensFace-.0008f,0,0});
        if (splitDisplay(width)) {
            const float offset=.5f*(size.x+.004f);
            const V2 pane{size.x-offset,size.y};
            primary(glassFace.local({0,-offset,0}),pane,*plane,ink);
            powerAndLoad(glassFace.local({0,offset,0}),pane,*plane,load,0,ink);
        } else if (main) primary(glassFace,size,*plane,ink);
        else powerAndLoad(glassFace,size,*plane,load,side,ink);
    };
    switch (craft) {
    case Craft::F15:
        screen(panel.local({-.016f,-.177f,-.123f}),.153f,.148f,alloy,true);
        if (plane) break;
        keypad(panel.local({-.021f,0,-.113f}),light);
        outlet(panel.local({-.007f,.146f,-.107f}),.045f,alloy);
        outlet(panel.local({-.007f,.238f,-.107f}),.036f,alloy);
        break;
    case Craft::F16:
        if (!plane) keypad(panel.local({-.022f,0,-.106f}),light);
        for (float s : {-1.f,1.f})
            screen(panel.local({-.014f,s*.18f,-.132f}),.158f,.157f,trim,true,s<0);
        break;
    case Craft::F22:
        screen(panel.local({-.017f,0,-.121f}),.217f,.157f,trim,true);
        for (float s : {-1.f,1.f})
            screen(panel.local({-.012f,s*.197f,-.132f}),.151f,.143f,alloy,true,false,s);
        break;
    case Craft::F35:
        screen(panel.local({-.015f,0,-.131f}),.531f,.179f,trim,false);
        if (plane) break;
        for (float s : {-1.f,1.f}) dial(panel.local({0,s*.294f,-.094f}),.017f);
        break;
    case Craft::Scythe:
        screen(panel.local({-.017f,0,-.114f}),.15f,.159f,trim,false);
        for (float s : {-1.f,1.f})
            screen(panel.local({-.015f,.195f*s,-.126f},0,0,.115f*s),.203f,.134f,trim,false,false,s);
        break;
    case Craft::Nacre:
        screen(panel.local({-.014f,0,-.119f}),.429f,.157f,trim,false);
        if (plane) break;
        for (float s : {-1.f,1.f}) outlet(panel.local({0,.278f*s,-.12f}),.041f,trim);
        break;
    case Craft::Sundog:
        if (!plane) outlet(panel.local({0,0,-.103f}),.053f,trim);
        for (float s : {-1.f,1.f})
            screen(panel.local({-.017f,s*.183f,-.12f}),.229f,.141f,trim,false,s<0);
        break;
    default: break;
    }
}

// One half of the glare shield, including the rolled lip and the panel underneath.
void coaming(Geo g,Craft craft,float width,Mat trim,Mat light) {
    const bool angular=craft==Craft::Scythe || craft==Craft::F22;
    const auto shoulder=[&](float y) {
        if (angular) return -.079f*sat((y-.266f)/(width-.266f));
        const float rise=craft==Craft::F16 ? .019f : craft==Craft::Nacre ? -.012f : 0.f;
        return rise*(1-smooth(.076f,.157f,y))-.088f*smooth(.255f,width,y);
    };
    const auto lip=[&](float u,float a) {
        const float y=width*u;
        return V3{-.032f*std::sin(a),y,shoulder(y)+.016f*(std::cos(a)-1)};
    };
    skin(g,padding,6,40,[&](float u,float v) {
        const float x=u*(.45f-.32f*v*v);
        return V3{x,v*width,shoulder(v*width)-.16f*x};
    });
    skin(g,frameMetal,40,1,[&](float u,float v) {
        return lerp(lip(u,Pi),V3{0,width*u,-.41f},v);
    });
    const auto band=[&](float a,float b,Mat m,int n) {
        skin(g,m,40,n,[&](float u,float v){return lip(u,lerp(a,b,v));});
    };
    band(0,1.48f,padding,7);
    band(1.48f,1.64f,trim,1);
    band(1.64f,Pi,seal,6);

    // Demister and a bank of switches tucked under the outer end of the shield.
    Geo vent=g.local({.085f,.20f,-.0136f},0,-std::atan(.16f));
    vent.box({},{.046f,.093f,.004f},seal);
    for (int i=-2;i<=2;++i)
        vent.box({.007f*i,0,.002f},{.002f,.083f,.002f},frameMetal);
    const float y=lerp(.3f,width,.43f);
    Geo bank=g.local({-.013f,y,shoulder(y)-.094f});
    bezel(bank,.059f,.108f,.014f,.008f,seal,frameMetal);
    fastener(bank,{0,.017f,.043f});
    fastener(bank,{0,-.017f,.043f});
    for (int i=-1;i<=1;++i)
        inlay(bank,{-.0006f,i*.015f,.026f},.010f,.006f,i==0 ? light : keyCap);
    dial(bank.local({0,0,-.009f}),.016f);
    inlay(bank,{-.0005f,0,-.041f},.025f,.002f,legend);
}

// The edge of the combiner catches a little light. The pane itself stays clear.
void combiner(Geo g,float width) {
    Geo glassMount=g.local({.104f,0,-.019f},0,-.26f);
    const V3 a{0,0,0},b{0,0,.154f},c{0,width-.026f,.154f},d{0,width,.128f},e{0,width,0};
    glassMount.quad(a,b,c,{0,width-.026f,0},clear(2));
    glassMount.quad({0,width-.026f,0},c,d,e,clear(2));
    const Mat edge{0x759994,.23f,.37f,.09f};
    glassMount.tube(b,c,.00085f,edge,6,false);
    glassMount.tube(c,d,.001f,edge,6,false);
    glassMount.tube(d,e,.001f,edge,6,false);
    glassMount.cone(e,e+Up*.067f,.009f,.004f,seal,10);
    glassMount.box({0,width,.014f},{.038f,.024f,.043f},frameMetal);
    fastener(glassMount,{-.019f,width,.022f});
    g.box({.063f,width*.5f,-.008f},{.099f,width,.031f},seal);
    g.box({.064f,width*.43f,.008f},{.061f,width*.86f,.004f},{0x233e41,.14f,.46f});
}

void sidewall(Geo g,Craft craft,float width,Mat trim) {
    const Mat hide=craft==Craft::Nacre ? Mat{0x262c49,.8f} :
                   craft==Craft::Sundog ? Mat{0x382f2e,.79f} : padding;
    const auto sill=[&](float u) {
        return V3{.15f+.61f*u,width+.014f-.036f*u*u,-.15f-.122f*u};
    };
    // Recessed seams between padded leather sections. Return the padding under the rail.
    skin(g,seal,16,1,[&](float u,float v){return sill(u)-Up*(.46f*(1-v));});
    for (int i=0;i<5;++i) {
        skin(g,hide,8,6,[&](float u,float v) {
            const V3 p=sill((i+.018f+.964f*u)*.2f);
            const float bulge=.009f*std::sin(Pi*u)+.012f*std::sin(Pi*v);
            return p-V3{0,.004f+bulge,.39f*(1-v)+.036f};
        });
    }
    for (int i=0;i<10;++i) {
        const V3 a=sill(i*.1f),b=sill((i+1)*.1f);
        g.beam(a,b,.052f,.046f,frameMetal);
        g.tube(a+Up*.021f,b+Up*.021f,.011f,seal,10,false);
        const V3 piping{0,-.026f,.013f};
        g.tube(a+piping,b+piping,.003f,trim,8,false);
        const V3 seam{0,-.015f,-.043f};
        g.tube(a+seam,b+seam,.009f,hide,8,false);
        if (i%2==0) {
            const V3 p=a+V3{0,-.015f,.022f};
            g.cone(p,p+Up*.003f,.005f,.0035f,alloy,10);
        }
    }
    const V3 latch=sill(.63f);
    g.beam(latch+V3{-.064f,-.026f,-.026f},latch+V3{.036f,-.026f,-.046f},.036f,.042f,seal);
    g.tube(latch+V3{0,-.023f,-.027f},latch+V3{0,-.058f,-.027f},.014f,alloy,16);
    g.beam(latch+V3{0,-.052f,-.027f},latch+V3{-.084f,-.052f,.011f},.014f,.015f,trim);

    // Only the split canopies have a forward bow. Keep its crown above the normal sight line.
    if (craft!=Craft::F15 && craft!=Craft::Scythe && craft!=Craft::Sundog) return;
    const bool swept=craft==Craft::Scythe;
    const float height=craft==Craft::Sundog ? .32f : swept ? .289f : .254f;
    const V3 foot=sill(swept ? .87f : .66f);
    const auto arch=[&](float u,float inset) {
        const float a=u*Pi*.5f;
        const float x=lerp(swept ? .41f : .445f,foot.x,u*u);
        return V3{x,(foot.y-inset)*std::sin(a),foot.z+(height-foot.z-inset)*std::cos(a)};
    };
    const float thickness=swept ? .014f : .021f;
    skin(g,seal,36,1,[&](float u,float v){return arch(u,v*thickness);});
    skin(g,frameMetal,36,1,[&](float u,float v){return arch(u,thickness)+V3{.031f*v,0,0};});
    skin(g,trim,36,1,[&](float u,float v){return arch(u,thickness*(.54f+.17f*v))-V3{.0007f,0,0};});
    for (int i=1;i<9;++i) fastener(g,arch(i/9.f,thickness*.29f));
}

void cockpit(Mesh& out,Craft craft,const Airfield::Flight* plane,float load) {
    if (!skyport::flyable(craft)) return;
    const Geo eye{out,pose(pilotEye(craft),0)};
    const Frame slope=pose({.695f,0,-.182f},0,-.205f);
    float width=.443f;
    Mat trim=steel(0x75838c,.45f),light=lit(0x78edbe,.65f);
    switch (craft) {
    case Craft::F15: trim=steel(0x8b908b,.52f); break;
    case Craft::F16: width=.394f; trim=steel(0x505d67); break;
    case Craft::F22: trim=steel(0x9e947e); light=lit(0x86cfdb,.72f); break;
    case Craft::F35: width=.42f; light=lit(0x8bd1ef,.69f); break;
    case Craft::Scythe: width=.51f; trim=lacquer(0xff421b); light=lit(0xff8f51,.83f); break;
    case Craft::Nacre: width=.565f; trim=lacquer(0xa2d9ed); light=lit(0x57edff,.78f); break;
    case Craft::Sundog: width=.59f; trim=steel(0xe5bf79); light=lit(0xffc575,.82f); break;
    default: break;
    }

    instruments(eye.local(slope),craft,trim,light,plane,load);
    if (plane) return;

    Mesh half;
    Geo rightHalf{half};
    sidewall(rightHalf,craft,width,trim);
    coaming(rightHalf.local(slope),craft,width,trim,light);
    if (craft==Craft::F16)
        combiner(rightHalf.local(slope).local(Up*.019f),.092f);
    else if (craft==Craft::F15 || craft==Craft::F22 || craft==Craft::Scythe)
        combiner(rightHalf.local(slope),.112f);
    mirrorBody(eye,half);
}

} // namespace

Mesh planeCockpit(skyport::Craft craft) {
    Mesh out;
    cockpit(out,craft,nullptr,0);
    return out;
}

void planeInstruments(Mesh& mesh,const Airfield::Flight& plane,float load) {
    cockpit(mesh,plane.craft,&plane,load);
}

} // namespace night
