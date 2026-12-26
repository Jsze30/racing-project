#include "NSCoachwork.h"

namespace night {
namespace {

constexpr Mat bronze=steel(0xd09558,.24f), copper=steel(0x8f4c25,.32f);
constexpr Mat bright=steel(0xd6dee1,.19f), satin=steel(0xa7a39c,.36f);
constexpr Mat iron=steel(0x3b4145,.37f), basalt=steel(0x22292b,.33f);
constexpr Mat trim{0x13181a,.41f,.17f}, inlet{0x06090a,.71f};
constexpr Mat hide{0x252628,.66f}, seam{0x48423b,.52f};
constexpr V3 lateral{0,1,0}, ahead{1,0,0};

// Right half of a closed longitudinal section, from its crown to its keel.
// Full shoulders roll under into the narrower knee and seat recesses.
V3 profile(float x,float v,float width,float low,float high,float fullness) {
    const V2 d=dir(Pi*v);
    const float beam=v==1 ? 0.f : d.y*(1+fullness*d.x*d.x);
    const float height=d.x*(1+fullness*d.y*d.y);
    return {x,width*beam,lerp(low,high,.5f+.5f*height)};
}

void tankAndSeat(Geo g,Mat paint,float hip,float seat) {
    auto tank=[](float u,float v) {
        const float x=lerp(-.162f,.457f,u);
        const float w=section(x,{{-.162f,.021f},{-.109f,.108f},{-.027f,.139f},
            {.114f,.184f},{.224f,.194f},{.338f,.164f},{.427f,.097f},{.457f,.022f}});
        const float top=section(x,{{-.162f,.781f},{-.084f,.917f},{.021f,.991f},
            {.188f,1.028f},{.287f,1.017f},{.403f,.958f},{.457f,.861f}});
        const float base=section(x,{{-.162f,.751f},{-.033f,.699f},{.249f,.736f},{.457f,.812f}});
        V3 p=profile(x,v,w,base,top,.256f);
        p.y*=1-.19f*smooth(.92f,.75f,p.z)*smooth(.20f,-.02f,x);
        return p;
    };
    skin(g,paint,28,14,tank);
    skin(g,basalt,1,9,[&](float u,float v) {
        const V3 p=tank(1,v);
        return V3{p.x,u*p.y,p.z};
    },true);
    skin(g,trim,1,10,[&](float u,float v) {
        const V3 p=tank(0,v);
        return V3{p.x,u*p.y,p.z};
    });
    skin(g,basalt,1,13,[&](float u,float v) {
        V3 p=tank(.752f+.005f*u,v);
        p.y*=1.006f;
        p.z+=.001f*std::cos(Pi*v);
        return p;
    });
    skin(g,trim,8,5,[&](float u,float v) {
        V3 p=tank(.046f+.222f*u,.117f*v*(1-.4f*u));
        return p+V3{-.002f,0,.001f};
    });

    const auto saddle=[&](float u,float v) {
        const float x=lerp(-.602f,-.076f,u);
        const float w=section(x,{{-.602f,.092f},{-.525f,.166f},{-.413f,.161f},{hip,.130f},{-.076f,.092f}});
        const float z=seat+section(x,{{-.602f,.067f},{-.488f,.039f},{hip,0},{-.147f,.013f},{-.076f,.035f}});
        return profile(x,v,w,.718f+.072f*smooth(-.353f,-.602f,x),z,.395f);
    };
    skin(g,hide,20,10,saddle);
    skin(g,seam,20,1,[&](float u,float v) {
        return saddle(u,.373f+.027f*v)+.0015f*lateral;
    });
    const auto pillion=[](float u,float v) {
        const float x=lerp(-.925f,-.563f,u);
        const float w=section(x,{{-.925f,.023f},{-.864f,.122f},{-.691f,.147f},{-.589f,.135f},{-.563f,.087f}});
        const float z=section(x,{{-.925f,.889f},{-.864f,.928f},{-.669f,.908f},{-.585f,.899f},{-.563f,.842f}});
        return profile(x,v,w,.831f,z,.325f);
    };
    skin(g,trim,18,10,pillion);
    for(float end : {0.f,1.f}) {
        skin(g,hide,1,10,[&](float u,float v) {
            V3 p=saddle(end,v);
            p.y*=u;
            return p;
        },end==1);
        skin(g,trim,1,10,[&](float u,float v) {
            V3 p=pillion(end,v);
            p.y*=u;
            return p;
        },end==1);
    }
}

// Swept lamp wings tuck below the painted ducktail. The running light,
// switchable stop segments and lower reflector share this slightly convex face.
V3 tailLens(float u,float v) {
    const float y=lerp(.039f-.018f*v,.171f+.011f*v,u);
    const float t=y/.19f;
    const float low=section(u,{{0,.776f},{.18f,.749f},{.84f,.724f},{1,.739f}});
    const float top=.817f-.044f*t*t;
    return {-1.063f+.132f*t*t+.014f*(1-v),y,lerp(low,top,v)};
}

void tail(Geo g,Mat paint) {
    const auto cowl=[](float u,float v) {
        const float x=lerp(-.840f,-.221f,u);
        const float w=section(x,{{-.840f,.196f},{-.737f,.200f},{-.527f,.172f},{-.221f,.113f}});
        const float high=section(x,{{-.840f,.887f},{-.787f,.895f},{-.574f,.866f},
                                    {-.408f,.777f},{-.221f,.749f}});
        const float low=section(x,{{-.840f,.715f},{-.585f,.680f},{-.432f,.604f},{-.221f,.574f}});
        return profile(x,v,w,low,high,.275f);
    };
    skin(g,paint,22,12,cowl);
    skin(g,trim,1,12,[&](float u,float v) {
        V3 p=cowl(1,v);
        p.y*=u;
        return p;
    },true);
    skin(g,basalt,22,5,[&](float u,float v) {
        V3 p=cowl(u,.62f+.38f*v);
        return p+V3{0,.002f*(1-v),-.003f};
    });
    const auto mask=[](float u,float v) {
        const float x=-1.052f+.144f*u*u;
        return V3{x+.020f*(1-v),.196f*u,lerp(.715f-.014f*u,.826f-.048f*u*u,v)};
    };
    skin(g,trim,14,5,mask,true);
    skin(g,paint,14,6,[&](float u,float v) {
        const V3 edge=mask(u,1), shoulder=cowl(0,.5f*u);
        return bezier(edge,edge+V3{.021f,0,.024f},
                      shoulder-V3{.046f,0,.006f},shoulder,v);
    },true);
    skin(g,basalt,14,4,[&](float u,float v) {
        return lerp(mask(u,0),cowl(0,1-.5f*u),v);
    });
    skin(g,paint,6,2,[&](float u,float v) {
        const V3 edge=mask(1,1), shoulder=cowl(0,.5f);
        const V3 top=bezier(edge,edge+V3{.021f,0,.024f},
                            shoulder-V3{.046f,0,.006f},shoulder,u);
        return lerp(top,lerp(mask(1,0),shoulder,u),v);
    });
    skin(g,Mat{0x64111b,.18f,.36f},14,4,tailLens,true);
    skin(g,lit(0xff1811,2.3f),14,2,[](float u,float v) {
        return tailLens(u,.748f+.172f*v)-.002f*ahead;
    },true);
    for(int i=0;i<4;++i) {
        const V3 p=tailLens(.238f+.175f*i,.375f);
        g.ellipsoid(p,{.006f,.010f,.010f},glass(0xa54c28),8,4);
    }
    skin(g,bronze,14,4,[](float u,float v) {
        V3 p=tailLens(u,0);
        return p+V3{.023f*v,-.006f*v,-.004f-.023f*v};
    });
    skin(g,bronze,4,3,[](float u,float v) {
        return V3{-1.054f+.023f*v+.010f*u*u,(.039f-.006f*v)*u,.772f-.023f*v};
    });
    // Grab rail and the bronze seat lock surround above the passenger hanger.
    g.tube({-.795f,.149f,.847f},{-.921f,.126f,.937f},.014f,basalt,8);
    g.tube({-.921f,.126f,.937f},{-.954f,0,.949f},.014f,basalt,8,false);
    skin(g,bronze,15,4,[](float u,float v) {
        return bezier({-.696f,.193f,.855f-.038f*v},{-.527f,.183f,.821f-.039f*v},
                      {-.356f,.159f,.720f-.056f*v},{-.285f+.039f*v,.139f,.605f-.068f*v},u);
    });
    g.tube({-.615f,.166f,.813f},{-.615f,.192f,.813f},.019f,copper,12);
    g.tube({-.615f,.191f,.813f},{-.615f,.194f,.813f},.013f,basalt,10);
    g.beam({-.901f,.072f,.733f},{-1.100f,.053f,.617f},.031f,.047f,trim);
    g.tube({-1.099f,0,.609f},{-1.099f,.090f,.609f},.015f,basalt,8);
}

// Coordinate on the nose, from its central prow to the shoulder and upwards.
// The inner and outer banks turn into the two open ram-air throats.
V3 prow(float u,float v) {
    return {.946f-.164f*u*u-.127f*v,.253f*u,
            .665f+.043f*u*u+(.305f-.052f*u*u)*v};
}

void face(Geo g,Mat paint) {
    auto throat=[](float u,float v) {
        const float y=lerp(.262f+.423f*v,.556f+.190f*v,u);
        return prow(y,.063f+.632f*v);
    };
    skin(g,basalt,16,5,[](float u,float v) {
        return lerp(prow(u,0),V3{.666f,.196f*u,.716f-.024f*u*u},v);
    },true);
    skin(g,paint,16,3,[](float u,float v) {return prow(u,.063f*v);});
    skin(g,paint,16,6,[](float u,float v) {return prow(u,.695f+.305f*v);});
    skin(g,paint,8,12,[](float u,float v) {return prow(u*(.262f+.423f*v),.063f+.632f*v);});
    skin(g,paint,7,12,[](float u,float v) {return prow(lerp(.556f+.190f*v,1.f,u),.063f+.632f*v);});
    auto duct=[&](float u,float v,float depth) {
        return throat(lerp(u,.5f,.23f*depth),lerp(v,.5f,.21f*depth))-.082f*depth*ahead;
    };
    skin(g,inlet,4,7,[&](float u,float v) {return duct(u,v,1);});
    for(float edge : {0.f,1.f}) {
        skin(g,trim,3,10,[&](float u,float v) {return duct(edge,v,u);},edge==1);
        skin(g,basalt,5,2,[&](float u,float v) {return duct(u,edge,v);},edge==1);
    }
    skin(g,bronze,6,12,[](float u,float v) {
        const float y=lerp(.174f+.498f*v,.262f+.423f*v,u);
        return prow(y,.063f+.632f*v)+.003f*ahead;
    });
    skin(g,bronze,8,3,[](float u,float v) {
        return prow(.263f*u,.012f+.095f*v+.127f*u*u*v)+.002f*ahead;
    });
    // The position lights flare at the shoulders and taper down the intake banks.
    auto blade=[](float u,float v) {
        const float width=section(v,{{0,.024f},{.34f,.122f},{.76f,.174f},{1,.034f}});
        return prow(.55f+.215f*v+width*u,.096f+.706f*v+.065f*u*v)+.005f*ahead;
    };
    skin(g,glass(0x384345),4,12,blade);
    skin(g,bright,3,12,[&](float u,float v) {
        return blade(.08f+.83f*u,.025f+.946f*v)+.002f*ahead;
    });
    for(int i=0;i<5;++i) {
        skin(g,lit(0xebf8ff,2.8f),2,3,[&](float u,float v) {
            return blade(.18f+.62f*u,.044f+.182f*i+.172f*v)+(.004f+.003f*std::sin(Pi*u))*ahead;
        });
    }

    auto shield=[](float u,float v) {
        const float w=section(v,{{0,.032f},{.09f,.174f},{.344f,.258f},
                                {.648f,.422f},{.796f,.451f},{1,.369f}});
        return prow(u*w,.061f+.816f*v+.072f*u*u*v)+.006f*ahead;
    };
    skin(g,basalt,8,16,shield);
    skin(g,glass(0x172328),7,15,[&](float u,float v) {
        return shield(.926f*u,.023f+.937f*v)+.002f*ahead;
    });
    // Two fluted reflector tiers share a nearly horizontal cut-off under the curved brow.
    for(int i=0;i<2;++i) {
        auto tier=[&](float u,float v) {
            const float split=.661f-.069f*u*u;
            const float t=i?lerp(split+.018f,.946f,v):lerp(.422f-.042f*u*u,split,v);
            return shield(.895f*u,t);
        };
        skin(g,bright,8,3,[&](float u,float v) {
            return tier(u,v)+(.005f+.003f*std::sin(Pi*v))*ahead;
        });
        for(int j=0;j<3;++j)
            skin(g,lit(0xf1fbff,3.6f),2,3,[&](float u,float v) {
                const float t=.318f*j+.294f*u;
                return tier(t,.096f+(.724f-.196f*t)*v)+(.010f+.003f*std::sin(Pi*u))*ahead;
            });
    }
}

void canopy(Geo g,Mat paint) {
    const auto brow=[](float u,float v) {
        const V3 tip=prow(v,1);
        return bezier(tip,tip+V3{-.070f,0,.079f-.044f*v},
            {.656f-.178f*v*v,.239f*v,.928f-.029f*v*v},
            {.619f-.301f*v*v,.212f*v,.900f-.123f*v*v},u);
    };
    skin(g,paint,12,14,brow,true);
    skin(g,trim,11,12,[&](float u,float v) {
        return brow(u,v)+V3{-.003f,0,-.005f};
    });
    const auto screen=[](float u,float v) {
        const float t=v*v;
        return bezier({.819f-.087f*t,.184f*v,.970f-.0048f*t},
            {.757f-.055f*t,.232f*v,1.113f-.042f*t},
            {.595f-.027f*t,.229f*v,1.153f-.054f*t},
            {.465f+.017f*t,.183f*v,1.163f-.140f*t},u);
    };
    skin(g,clear(88),14,12,screen,true);
    skin(g,basalt,2,14,[&](float u,float v) {
        return screen(.981f+.019f*u,v)+.0015f*Up;
    },true);
    skin(g,paint,12,5,[&](float u,float v) {
        return lerp(screen(u,1),brow(u,.727f),v)+.018f*std::sin(Pi*v)*u*lateral;
    },true);
    for(float t : {.17f,.48f,.76f}) {
        const V3 p=screen(t,1);
        g.tube(p-.005f*lateral,p+.004f*lateral,.0055f,satin,8);
    }
    // Mirror glass is recessed within the teardrop, facing back and slightly out.
    const V3 base=brow(.39f,.844f),elbow{.590f,.274f,1.054f};
    g.ellipsoid(base,{.041f,.021f,.018f},trim,10,5);
    g.cone(base,elbow,.019f,.010f,basalt,9);
    g.cone(elbow,{.531f,.302f,1.064f},.010f,.015f,basalt,9);
    Geo pod=g.local({.523f,.303f,1.069f},-.304f,-.113f,-.199f);
    const auto mirror=[](float u,float v) {
        const V2 d=dir(Tau*v);
        const float taper=1-.176f*d.x;
        const float radius=section(u,{{0,.923f},{.119f,1},{.382f,.98f},{.798f,.689f},{1,.01f}});
        return V3{-.019f+.069f*u,.065f*d.x*radius,.033f*d.y*radius*taper};
    };
    skin(pod,basalt,7,16,mirror,true);
    // Keep one glass normal across the face, including the center.
    const V3 center{mirror(0,0).x,0,0};
    for (int i=0;i<16;++i)
        pod.tri(center,mirror(0,(i+1)/16.f),mirror(0,i/16.f),glass(0x95abb0,.72f));
}

// The bright spear follows the rolled edge of the radiator outlet. Leave
// the space between its return and the rear vane open to the cylinder head.
void fairing(Geo g,Mat paint) {
    auto lip=[](float u) {
        return bezier({.012f,.223f,.307f},{.195f,.272f,.391f},
                      {.513f,.302f,.584f},{.512f,.283f,.668f},u);
    };
    auto wheelArch=[](float u) {
        return bezier({.043f,.163f,.199f},{.429f,.196f,.278f},
                      {.529f,.222f,.637f},prow(1,0),u);
    };
    const auto cheek=[&](float u,float v) {
        return lerp(lip(u),wheelArch(u),v)+.028f*std::sin(Pi*v)*lateral;
    };
    skin(g,paint,20,8,cheek);
    skin(g,bright,20,2,[&](float u,float v) {
        return cheek(u,.058f*v)+V3{0,.0025f,.001f};
    });
    skin(g,basalt,20,3,[&](float u,float v) {
        return wheelArch(u)+V3{-.010f*v,-.063f*v,.018f*v};
    });
    skin(g,bright,20,3,[&](float u,float v) {
        return lip(u)+V3{-.006f*v,-.023f*v,.006f*v};
    },true);

    const auto rim=[](float u) {
        return bezier({.318f,.212f,.777f},{.438f,.267f,.744f},
                      {.516f,.284f,.716f},{.512f,.283f,.668f},u);
    };
    skin(g,paint,12,10,[&](float u,float v) {
        V3 p=lerp(rim(u),prow(1,1-u),v);
        const V3 inner=bezier({.318f,.212f,.777f},{.478f,.239f,.899f},
                              {.585f,.253f,.996f},prow(1,1),v);
        p+=(inner-lerp(rim(0),prow(1,1),v))*(1-u);
        return p+.032f*std::sin(Pi*v)*u*lateral;
    },true);
    skin(g,bright,12,3,[&](float u,float v) {
        return rim(u)+V3{-.010f*v,-.024f*v,-.009f*v};
    });
    auto vane=[](float u) {
        return bezier({.012f,.223f,.307f},{-.102f,.240f,.348f},
                      {.128f,.284f,.700f},{.318f,.212f,.777f},u);
    };
    skin(g,paint,15,6,[&](float u,float v) {
        return lerp(vane(u),bezier({-.076f,.174f,.312f},{-.148f,.190f,.486f},
                    {.022f,.197f,.712f},{.249f,.192f,.780f},u),v)
                    +.011f*std::sin(Pi*v)*lateral;
    },true);
    skin(g,basalt,15,3,[&](float u,float v) {
        return vane(u)+V3{0,-.033f*v,0};
    });
    // Three bronze fins bridge the deep front edge of the vent.
    const auto fin=[](float u,float v) {
        return bezier({.177f,.227f,.409f},{.278f,.246f,.521f},
                      {.352f,.260f,.625f},{.385f,.240f,.738f},u)
                      +v*V3{.047f,-.019f,-.013f};
    };
    skin(g,bronze,10,4,fin);
    skin(g,trim,10,4,[&](float u,float v) {
        return lerp(fin(u,1),lip(.353f+.647f*u)-.020f*lateral,v);
    });
    for(int i=0;i<3;++i) {
        const float t=.253f+.282f*i;
        const V3 end=lip(.499f+.172f*i)-.015f*lateral;
        skin(g,copper,4,3,[&](float u,float v) {
            return lerp(fin(t+.052f*v,.26f),end+.007f*v*Up,u)+.008f*std::sin(Pi*u)*lateral;
        },true);
        g.tube(fin(t+.052f,.26f),end+.007f*Up,.0025f,bronze,6,false);
    }
    // The keel rises behind the front tire and narrows below the collector.
    const auto keel=[](float u,float v) {
        const float x=lerp(-.270f,.410f,u);
        const float top=section(x,{{-.27f,.238f},{-.10f,.273f},{.137f,.343f},{.410f,.490f}});
        const float z=section(x,{{-.27f,.189f},{.094f,.149f},{.308f,.125f},{.410f,.136f}});
        const float w=section(x,{{-.27f,.079f},{.063f,.195f},{.308f,.202f},{.410f,.142f}});
        V3 p=profile(x,v,w,z,top,.29f);
        p.x-=.053f*smooth(.28f,.41f,x)*std::sin(Pi*v);
        return p;
    };
    skin(g,basalt,18,10,keel);
    for(float end : {0.f,1.f}) {
        skin(g,trim,2,10,[&](float u,float v) {
            V3 p=keel(end,v);
            p.y*=u;
            return p;
        },end==1);
    }
}

void chassis(Geo g) {
    constexpr V3 pivot{-.100f,.153f,.410f};
    // Box-section aluminum spars have a deep web at the swingarm bearings.
    const auto spar=[](float u,float v) {
        return bezier({-.116f+.074f*v,.148f,.363f},
                      {-.118f+.092f*v,.193f,.843f-.293f*v},
                      {.110f+.077f*v,.204f,.658f-.054f*v},
                      {.473f,.062f,.933f-.088f*v},u);
    };
    skin(g,iron,18,5,[&](float u,float v) {
        return spar(u,v)+.013f*std::sin(Pi*v)*lateral;
    });
    for(float edge : {0.f,1.f}) {
        skin(g,basalt,18,2,[&](float u,float v) {
            return spar(u,edge)-.044f*v*lateral;
        },edge==0);
    }
    // Textured knee panel fills the scallop from the seat to the spar.
    const auto knee=[](float u,float v) {
        const V3 top=bezier({-.275f,.125f,.752f},{-.113f,.134f,.752f},
                            {.142f,.190f,.768f},{.321f,.205f,.784f},u);
        const V3 lower=bezier({-.252f,.134f,.571f},{-.141f,.187f,.480f},
                              {.100f,.203f,.652f},{.287f,.217f,.747f},u);
        return lerp(top,lower,v)+.016f*std::sin(Pi*v)*lateral;
    };
    skin(g,trim,16,5,knee);
    for(int i=0;i<4;++i) {
        skin(g,basalt,7,1,[&](float u,float v) {
            return knee(.147f+.526f*u,.184f+.125f*i+.063f*u+.022f*v)+.002f*lateral;
        });
    }
    g.tube(pivot-.038f*lateral,pivot+.021f*lateral,.046f,basalt,14);
    g.tube(pivot+.021f*lateral,pivot+.024f*lateral,.024f,satin,12);
    g.tube(pivot+.024f*lateral,pivot+.026f*lateral,.015f,inlet,8);
    const V3 rail{-.719f,.128f,.775f},joint{-.301f,.126f,.685f};
    g.beam(pivot, joint,.043f,.062f,basalt);
    g.beam(joint,rail,.034f,.037f,iron);
    g.beam({-.055f,.140f,.679f},rail,.043f,.051f,basalt);
    g.beam({-.129f,.132f,.457f},{-.568f,.115f,.720f},.028f,.031f,iron);
    g.beam({-.365f,.130f,.683f},{-.473f,.192f,.430f},.021f,.031f,basalt);
    g.beam({-.624f,.121f,.719f},{-.473f,.192f,.430f},.021f,.031f,basalt);
    g.tube({-.473f,.179f,.430f},{-.473f,.269f,.430f},.015f,satin,8);
    g.beam({-.473f,.262f,.430f},{-.522f,.264f,.383f},.029f,.018f,iron);
    g.tube({.314f,.164f,.522f},{.182f,.156f,.637f},.027f,rubber(),9);
    // Curved radiator core, with transverse rows and a crimped header.
    auto core=[](float u,float v) {
        return V3{.349f+.079f*v-.037f*u*u,.199f*u,.403f+.299f*v};
    };
    skin(g,trim,8,4,core);
    for(int i=0;i<15;++i) {
        skin(g,iron,6,1,[&](float u,float v) {
            return core(u,(i+.42f*v)/15.f)+.002f*ahead;
        });
    }
    g.tube(core(1,0),core(1,1),.019f,basalt,8);
    // One inner and one outer primary per side of the transverse four.
    for(float y : {.046f,.138f}) {
        const V3 port{.247f,y,.526f};
        g.tube(port-.035f*ahead,port+.027f*ahead,.028f,iron,9);
        const auto header=[&](float u) {
            return bezier(port,{.379f,y,.519f},{.351f,y,.203f},{.131f,.65f*y,.200f},u);
        };
        skin(g,steel(0x967459,.36f),10,8,[&](float u,float v) {
            const V3 axis=unit(header(sat(u+.003f))-header(sat(u-.003f)));
            const V2 d=dir(Tau*v);
            return header(u)+.021f*(lateral*d.x+unit(cross(axis,lateral))*d.y);
        },true);
        g.cone(header(1),{-.097f,.088f,.187f},.021f,.035f,satin,8,false);
    }
}

// Broad triangular brushed cans with a dished end plate. The section axis
// follows the upsweep, while the outlet sits high in the slanted end cap.
void silencer(Geo g,const Spec& s) {
    const V3 tip=s.tailpipe;
    const auto barrel=[&](float u,float v) {
        const V2 d=dir(Tau*v);
        const float w=section(u,{{0,.068f},{.06f,.083f},{.21f,.088f},
                                {.72f,.081f},{.84f,.075f},{1,.040f}});
        const float h=section(u,{{0,.099f},{.065f,.118f},{.305f,.116f},
                                {.73f,.095f},{.845f,.078f},{1,.037f}});
        const float z=h*d.y*(1+.14f*d.x*d.x);
        const float y=w*d.x*(1+.21f*d.y-.15f*d.y*d.y);
        // Bow around the axle hardware before turning in behind the footrest.
        const float offset=section(u,{{0,0},{.31f,.034f},{.69f,.034f},{.85f,.023f},{1,-.018f}});
        return tip+V3{.026f+.476f*u-.31f*z,y+offset-.104f*z,
                      -.019f-.174f*u-.043f*u*u+z};
    };
    auto band=[&](float start,float finish,Mat m,int n) {
        skin(g,m,n,18,[&](float u,float v) {return barrel(lerp(start,finish,u),v);},true);
    };
    band(0,.064f,bright,4);
    band(.064f,.716f,satin,6);
    band(.716f,.728f,iron,1);
    band(.728f,1,bright,6);
    const auto ring=[&](float v,float offset,float radius) {
        const V2 d=dir(Tau*v);
        return tip+V3{offset-.125f*radius*d.y,radius*d.x,radius*d.y};
    };
    skin(g,satin,5,18,[&](float u,float v) {
        return lerp(ring(v,.008f,.044f),barrel(0,v),u)+.008f*std::sin(Pi*u)*ahead;
    },true);
    skin(g,bright,3,18,[&](float u,float v) {
        return lerp(ring(v,0,s.outlet),ring(v,.008f,.044f),u);
    },true);
    skin(g,inlet,2,18,[&](float u,float v) {return ring(v,.062f*u,s.outlet);});
    g.tube(tip+.060f*ahead,tip+.064f*ahead,s.outlet+.001f,inlet,16);
    for(float t : {.117f,.383f,.750f}) {
        const V3 p=lerp(ring(t,.008f,.044f),barrel(0,t),.56f)+.008f*ahead;
        g.tube(p-.004f*ahead,p+.003f*ahead,.009f,bright,8);
        g.tube(p-.005f*ahead,p-.004f*ahead,.004f,iron,6);
    }
    const V3 join=tip+V3{.502f,-.018f,-.236f};
    g.cone(join-.015f*ahead,{-.187f,.135f,.213f},.041f,.037f,satin,12);
    g.cone({-.187f,.135f,.213f},{-.072f,.082f,.195f},.037f,.049f,iron,10);
    skin(g,satin,10,4,[&](float u,float v) {
        const V3 p=barrel(.735f,.945f+.122f*v);
        return lerp(p,V3{-.181f,.168f,.196f+.056f*v},u)
               +(.006f+.013f*std::sin(Pi*u))*lateral;
    },true);
}

void motor(Geo g) {
    // Wet sump, crankcase, forward-canted cylinder bank and twin cam covers.
    g.ellipsoid({.087f,0,.341f},{.183f,.177f,.131f},basalt,14,8);
    g.tube({.118f,-.173f,.404f},{.118f,.172f,.404f},.107f,iron,18);
    Geo bank=g.local({.141f,0,.400f},0,-.342f);
    for(float y : {-.138f,-.046f,.046f,.138f}) {
        bank.tube({0,y,0},{0,y,.159f},.059f,iron,10);
        bank.tube({-.034f,y,.183f},{-.125f,y,.272f},.026f,basalt,8);
    }
    for(float x : {-.047f,.047f}) {
        bank.tube({x,-.188f,.172f},{x,.188f,.172f},.054f,basalt,12);
        bank.tube({x,-.189f,.191f},{x,.189f,.191f},.041f,iron,12);
    }
    for(float side : {-1.f,1.f}) {
        const V3 out=side*lateral;
        const V3 c=side>0 ? V3{.018f,.181f,.388f} : V3{.125f,-.182f,.407f};
        const float r=side>0 ? .106f : .090f;
        g.tube(c-.121f*out,c+.009f*out,r,basalt,18);
        g.cone(c+.009f*out,c+.024f*out,r,.875f*r,iron,18);
        g.cone(c+.024f*out,c+.032f*out,.788f*r,.663f*r,basalt,16);
        for(int i=0;i<8;++i) {
            const V2 d=dir(Tau*i/8);
            const V3 p=c+.927f*r*V3{d.x,0,d.y};
            g.tube(p+.011f*out,p+.021f*out,.005f,satin,6);
        }
    }
    g.tube({.354f,-.138f,.390f},{.354f,.138f,.390f},.013f,copper,8);
    g.ellipsoid({.073f,0,.671f},{.224f,.147f,.103f},trim,12,6);
    g.tube({.553f,0,.776f},{.484f,0,.963f},.055f,basalt,12);
}

} // namespace

void hayabusa(Geo g,const Spec& s) {
    const Mat paint=lacquer(s.color);
    Mesh right;
    Geo side{right};
    tankAndSeat(side,paint,-.19f*s.wheelbase,s.seatHeight);
    tail(side,paint);
    face(side,paint);
    canopy(side,paint);
    fairing(side,paint);
    chassis(side);
    silencer(side,s);
    mirrorBody(g,right);
    motor(g);

    Geo filler=g.local({.235f,0,1.025f},0,-.075f);
    filler.tube({0,0,-.011f},{0,0,.003f},.058f,satin,24);
    filler.tube({0,0,.003f},{0,0,.005f},.042f,basalt,20);
    filler.tube({0,0,.005f},{0,0,.006f},.030f,iron,16);
    filler.beam({-.014f,0,.007f},{.014f,0,.007f},.009f,.004f,satin);
    for(int i=0;i<6;++i) {
        const V3 p{.050f*dir(Tau*i/6),.003f};
        filler.tube(p,p+.001f*Up,.003f,iron,6);
    }
    // Single projector below the two reflector tiers.
    Geo lamp=g.local({.928f,0,.741f},0,.393f);
    lamp.tube({-.021f,0,0},{.003f,0,0},.046f,basalt,20);
    lamp.cone({.003f,0,0},{.009f,0,0},.043f,.038f,bright,20);
    lamp.tube({.009f,0,0},{.012f,0,0},.037f,iron,20);
    lamp.ellipsoid({.012f,0,0},{.011f,.033f,.033f},lit(0xe5f7ff,4.f),18,7);
}

void hayabusaLamps(Geo g,Mat brake,bool) {
    for(float side : {-1.f,1.f}) {
        skin(g,brake,9,3,[&](float u,float v) {
            V3 p=tailLens(.048f+.882f*u,.528f+.186f*v);
            p.y*=side;
            return p-.003f*ahead;
        },side>0);
        for(int i=0;i<4;++i) {
            V3 p=tailLens(.238f+.175f*i,.375f);
            p.y*=side;
            g.ellipsoid(p-.005f*ahead,{.004f,.0075f,.0075f},brake,8,4);
        }
    }
}

} // namespace night
