#include "NSMesh.h"

namespace night {
namespace {

constexpr V3 Read{0,-1,0};
constexpr Mat Housing=steel(0x384152);
constexpr Mat Chrome=steel(0xb7bbc4);
constexpr Mat Enamel{0x201c29,.29f,.26f};

// Each row follows one sheet in print order. The last word also fits the
// narrow folded return on the street cabinets.
constexpr std::string_view Taglines[]={
    "DRY ROOMS","SLIP 1","TIDAL LAB","HOT BROTH","FLAKE ICE","VESPER 12","ALL NIGHT","KITE 900",
    "SODA POP","SOFT SERVE","BOX LUNCH","ICED BREW","DEEP ICE","STEAM","BAKERY","LIME FIZZ",
    "FAST LAP","BOOST","SLICKS","HILL RUN","RED LINE","RACE KIT","OCTANE","OFF ROAD",
    "SKY TRAM","POOL BAR","PALM ROOM","SET SAIL","POLAR SKY","OLD TOWN","LAVA RUN","HIGH TIDE",
    "STYLE","ON TIME","INK MIST","SUN LENS","FINE GOLD","FOLDS","LOW CUT","ROSE MIST",
    "SUB BASS","REEF DIVE","LIVE JAZZ","FILM CLUB","VINYL","ON STAGE","SUN FEST","LION DANCE",
    "JET SHOW","ZOOM","FAST RAIL","FPV RACE","AIR LIFT","STEREO","WAKE","IN ORBIT",
    "HOOPS","HIKE","CLIMB","SURF","SKATE","MATCH DAY","SNOW FOX","DIRT TOUR"
};
constexpr RGB Edges[]={
    0xff389b,0x12e5ff,0xb04eff,0xff4924,0x62a8ff,0x12ffe7,0xff962f,0xff223b,
    0xff8c22,0xff429b,0x1ae8a2,0xffbe6e,0x38dfff,0xff5336,0x467dff,0x92ff37,
    0xff2438,0xb8ff25,0x9dcfff,0xffa322,0xff349b,0xff7331,0xffda29,0xffad68,
    0xffd235,0x32cfff,0x36edab,0x4c85ff,0xae68ff,0xff4131,0xff6827,0x12dfdb,
    0xff2343,0xff9262,0xb8d5ff,0x23baff,0xffbf37,0x69ffd5,0xff394f,0xff369a,
    0xb5ff23,0xff7a32,0xffab21,0xff313d,0x20edff,0xff319d,0xffdb31,0x11ebcf,
    0x529cff,0x20ffa5,0xff4d31,0xe3ff21,0x21e8ff,0xae61ff,0xff3596,0xff7466,
    0xff8132,0x91ff36,0xffdb32,0x39c6ff,0x11ecff,0xdcff32,0x71acff,0xff7a23
};
static_assert(std::size(Taglines)==CampaignCount && std::size(Edges)==CampaignCount);

// Stagger neighboring rows by seven places in one citywide rotation. A
// second wing runs half a cycle away, drifting by one place between rows
// so the same two prints don't always travel together. Only the market
// needs a finer pitch for its six-meter stalls.
std::array<int,2> streetCampaigns(const Lot& lot) {
    const float pitch=lot.zone==Zone::Lantern ? 5.f : 16.f;
    const int x=int(std::floor(lot.base.x/pitch)),y=int(std::floor(lot.base.y/pitch));
    const int slot=x+7*y;
    const int offset=CampaignCount/2+int(mixBits(unsigned(y))%3)-1;
    constexpr unsigned rotation=mixBits(0x28d17feu);
    int a=campaignAt(rotation,slot),b=campaignAt(rotation,slot+offset);
    if (lot.seed&1u) std::swap(a,b);
    return {a,b};
}

// Favor local sponsors and related sheets when available, keeping both
// choices on the same rotation as the buildings across the district line.
int streetCampaign(const Lot& lot,int sponsor,int sheet) {
    const auto [a,b]=streetCampaigns(lot);
    if (lot.zone==Zone::Lantern && (a==3 || b==3)) return a==3 ? b : a; // Three Ladles owns the shelter.
    return a!=sponsor && (b==sponsor || b/8==sheet) ? b : a;
}

// Count in the same direction on both curbs. Crown splits even and odd entries
// between curbs. Lantern shares the full rotation, starting half a cycle apart.
int streetSlot(const Lot& lot,float pitch,int count) {
    V2 along=right(dir(lot.yaw));
    bool reverse=(std::abs(along.x)>std::abs(along.y) ? along.x : along.y)<0;
    float station=dot(lot.base.xy(),reverse ? -along : along);
    int slot=lot.zone==Zone::Crown
        ? 2*static_cast<int>(std::round(station/pitch))+int(reverse)
        : static_cast<int>(std::floor(station/pitch))+(reverse ? count/2 : 0);
    return (slot%count+count)%count;
}

// Local +X faces the viewer. The face of a cabinet sits at x = 0.
void strip(Geo g,float x,float y,float z,float w,float h,Mat m) {
    float l=y-w*.5f,r=y+w*.5f,b=z-h*.5f,t=z+h*.5f;
    g.quad({x,l,b},{x,r,b},{x,r,t},{x,l,t},m);
}

// Stand off below the trim. Narrow the cone on tall signs and keep its
// back edge six degrees out from vertical to clear the shop canopies.
void signSpill(Tile& out,Geo street,V3 base,RGB color) {
    base.z-=.18f;
    const float cone=std::min(radians(38.f),std::atan2(6.4f,base.z));
    const float tilt=cone+radians(6.f);
    const V3 aim=street.frame.vector({std::sin(tilt),0,-std::cos(tilt)});
    // Budget 16 lux at one mounting height before tilt and radial falloff, a third of what a street lamp
    // gives. No picture is all of one color, so what falls on the pavement is paler than the frame.
    const float solidAngle=Tau*(1.f-std::cos(cone));
    const float lumens=16.f*solidAngle*base.z*base.z;
    out.lights.push_back({street.frame.point(base),mixColor(color,0xffffff,.6f),base.z*2.1f,lumens,aim,degrees(cone)});
}

// Attach to the solid wall behind the mullions, even on projecting balcony stacks.
void bracket(Geo wall,V3 end,int detail) {
    V3 foot{-.04f,end.y,end.z};
    wall.beam(foot,end,.135f,.16f,Housing);
    if (detail) return;
    float inward=end.z>0 ? -1.f : 1.f;
    wall.beam(foot+Up*(inward*.58f),lerp(foot,end,.87f),.085f,.095f,Chrome);
    wall.box({.108f,end.y,end.z+inward*.25f},{.25f,.26f,.91f},Housing);
    wall.box({end.x-.13f,end.y,end.z},{.105f,.185f,.21f},Chrome);
}

// A narrow return on the folded billboards.
void verticalType(Geo sign,std::string_view copy,float w,float h,RGB ink,RGB trim,int detail) {
    float spacing=(h-.36f)/float(copy.size());
    float size=std::min(spacing*1.12f,w*1.26f);
    for (std::size_t i=0;i<copy.size();++i) {
        float z=spacing*((float(copy.size())-1)*.5f-float(i));
        sign.text({.075f,0,z},Read,Up,copy.substr(i,1),size,lit(ink,4.f),.69f);
    }
    for (float side : {-1.f,1.f}) {
        float y=side*(w*.5f-.095f);
        strip(sign,.025f,y,0,.051f,h-.14f,lit(trim,7.2f));
        if (detail) continue;
        sign.box({.018f,y-side*.066f,0},{.054f,.035f,h-.05f},Chrome);
    }
}

// Raised trade marks above the short, horizontal names on the market lanterns.
void tradeMark(Geo face,bool fish,Mat ink,Mat paper,int detail) {
    if (fish) {
        face.quad({0,-.88f,0},{0,-.15f,-.34f},{0,.42f,0},{0,-.15f,.34f},ink);
        face.tri({0,.32f,0},{0,.78f,-.32f},{0,.78f,.32f},ink);
        strip(face,.02f,-.47f,.058f,.11f,.11f,paper);
        if (!detail) {
            face.tri({.009f,-.18f,.29f},{.009f,.19f,.12f},{.009f,.26f,.5f},ink);
            for (int i=0;i<3;++i)
                strip(face,.018f,-.16f+.13f*i,.04f,.046f,.32f-i*.06f,paper);
        }
    } else {
        face.quad({0,-.31f,-.38f},{0,.31f,-.38f},{0,.71f,.08f},{0,-.71f,.08f},ink);
        strip(face,.012f,0,-.44f,.52f,.062f,ink);
        for (int i=-1;i<=1;++i) {
            float y=i*.26f;
            face.quad({0,y,.17f},{0,y+.09f,.17f},{0,y+.17f,.48f},{0,y+.08f,.48f},ink);
            if (!detail)
                face.quad({0,y+.08f,.48f},{0,y+.17f,.48f},{0,y+.1f,.69f},{0,y+.01f,.69f},ink);
        }
    }
}

bool roundSign(std::string_view copy) {
    return copy=="FISH" || copy=="TEA" || copy=="SOUP";
}

void lanternDisc(Geo blade,float w,float h,std::string_view copy,RGB trim,int detail) {
    const bool fish=copy=="FISH";
    const Mat paper=fish ? lit(0xffdfa1,2.25f) : lit(copy=="TEA" ? 0x136058 : 0xa31321,1.85f);
    const Mat ink=fish ? Mat{0x501726} : lit(0xffda84,5.6f);
    const int count=detail==0 ? 24 : detail==1 ? 8 : 6;
    auto rim=[&](int i) {
        V2 v=dir(Tau*(i%count)/count);
        return V3{0,v.x*w*.5f,v.y*h*.5f};
    };
    for (int i=0;i<count;++i) {
        V3 a=rim(i),b=rim(i+1),d{.155f,0,0};
        if (detail<2) blade.quad(a-d,b-d,b+d,a+d,lacquer(0x98302c));
        for (float s : {1.f,-1.f}) {
            V3 p=d*s;
            if (s<0) std::swap(a,b);
            blade.tri(p,p+a,p+b,paper);
            if (!detail) {
                p.x+=s*.021f;
                blade.quad(p+a*.885f,p+a,p+b,p+b*.885f,Enamel);
                p.x+=s*.016f;
                blade.quad(p+a*.91f,p+a*.96f,p+b*.96f,p+b*.91f,
                           i==5 ? Housing : lit(trim,6.6f));
            }
        }
    }
    if (detail==2) return;
    for (float yaw : {0.f,Pi}) {
        Geo face=blade.local({},yaw);
        face.text({.195f,0,-h*.15f},Read,Up,copy,.86f,ink,.53f);
        tradeMark(face.local({.19f,0,h*.131f}),fish,ink,paper,detail);
        if (!detail) {
            strip(face,.2f,0,-h*.287f,.61f,.032f,ink);
            strip(face,.2f,0,-h*.314f,.33f,.023f,ink);
        }
    }
}

// Individual porcelain letter pans on a common steel spine. The alternating
// overhang keeps the light and shadow between pans legible from the street.
void stackedLetters(Geo blade,float w,float h,std::string_view copy,RGB ink,RGB trim,int detail) {
    float pitch=h/copy.size();
    blade.box({0,w*.36f,0},{.22f,.22f,h},Housing);
    for (std::size_t i=0;i<copy.size();++i) {
        float z=(.5f*(copy.size()-1)-i)*pitch;
        float offset=i%2 ? -.047f : .047f;
        Geo pan=blade.local({0,offset*w,z});
        Mat glaze=lit(trim,i%2 ? .54f : .85f);
        if (!detail) {
            pan.box({},{.346f,w*.9f,pitch*.92f},lacquer(0x5d2333));
            pan.box({0,0,-pitch*.445f},{.38f,w*.91f,.049f},Chrome);
        }
        strip(pan.local({0,-w*.45f,0},-Pi*.5f),.004f,0,0,.31f,pitch*.8f,lit(trim,3.7f));
        for (float yaw : {0.f,Pi}) {
            Geo face=pan.local({},yaw);
            strip(face,.18f,0,0,w*.85f,pitch*.86f,glaze);
            float size=std::min(pitch*1.04f,w*1.05f);
            auto letter=copy.substr(i,1);
            if (!detail) {
                face.text({.204f,.021f,-.052f},Read,Up,letter,size,Enamel,.82f);
                face.text({.24f,0,-.026f},Read,Up,letter,size,Chrome,.82f);
            }
            face.text({.279f,0,0},Read,Up,letter,size,lit(ink,5.f),.82f);
        }
    }
}

// Flared aluminum head and a narrower toe. Each bent neon run has a gap
// for the electrode boots and one short return to the transformer.
void taperedBlade(Geo blade,float w,float h,std::string_view copy,RGB ink,RGB trim,int detail) {
    const float b=w*.33f,t=w*.5f;
    for (float s : {-1.f,1.f}) {
        Geo face=blade.local({s*.15f,0,0},s>0 ? 0 : Pi);
        face.quad({0,-b,-h*.5f},{0,b,-h*.5f},{0,t,h*.5f},{0,-t,h*.5f},lit(trim,.19f));
        face.quad({0,t,h*.5f},{0,b,-h*.5f},{-.3f,b,-h*.5f},{-.3f,t,h*.5f},Chrome);
        float end=s>0 ? t : b;
        float zEnd=h*.5f*s;
        blade.quad({-.15f,-s*end,zEnd},{.15f,-s*end,zEnd},{.15f,s*end,zEnd},{-.15f,s*end,zEnd},Housing);
        if (!detail) blade.box({0,0,zEnd},{.37f,end*2+.08f,.11f},Housing);
        float pitch=(h-.36f)/copy.size();
        for (std::size_t i=0;i<copy.size();++i) {
            float z=(.5f*(copy.size()-1)-i)*pitch;
            float size=std::min(pitch*1.12f,w*1.1f);
            float aspect=std::min(.78f,1.34f*(lerp(b,t,z/h+.5f)-.12f)/size);
            auto letter=copy.substr(i,1);
            if (!detail) face.text({.027f,.028f,-.045f+z},Read,Up,letter,size,Enamel,aspect);
            face.text({.067f,0,z},Read,Up,letter,size,lit(ink,5.9f),aspect);
        }
        for (float edge : {-1.f,1.f}) {
            auto point=[&](float u) { return V3{.039f,edge*(lerp(b,t,u)-.094f),h*(u-.5f)}; };
            V3 dy{0,.034f,0};
            float joint=edge>0 ? .29f : .72f;
            for (int i=0;i<2;++i) {
                V3 a=point(i ? joint+.014f : .027f),c=point(i ? .973f : joint-.014f);
                face.quad(a-dy,a+dy,c+dy,c-dy,lit(trim,6.8f));
                if (!detail) {
                    face.beam(a-V3{.027f,0,0},c-V3{.027f,0,0},.049f,.11f,Housing);
                    face.box(i ? a : c,{.1f,.107f,.07f},Chrome);
                }
            }
        }
    }
}

// Return the distance from the wall to the light under the blade.
float bladeSign(Geo wall,float h,std::string_view copy,RGB ink,RGB trim,float reach,int ad,int detail) {
    bool disc=roundSign(copy);
    bool stack=copy=="WASH" || copy=="OPEN" || copy=="BAR" || copy=="PARK" || copy=="RICE";
    float w=ad>=0 ? h*.5f+.08f : disc ? 2.45f : stack ? 1.52f : 2.03f;
    Geo blade=wall.local({reach+w*.5f,0,0},Pi*.5f);
    if (detail<2) {
        for (float s : {-1.f,1.f})
            bracket(wall,{reach+w*(disc ? .22f : stack ? .14f : .18f),0,s*h*(disc ? .29f : .36f)},detail);
    } else {
        for (float yaw : {0.f,Pi})
            strip(wall.local({reach*.5f,0,0},yaw+Pi*.5f),0,0,0,reach+.13f,.21f,Housing);
    }
    if (ad>=0) {
        if (detail<2) blade.box({},{.266f,w,h},Enamel);
        for (float yaw : {0.f,Pi}) {
            Geo face=blade.local({},yaw);
            face.poster({.15f,0,0},Read,ad,w-.16f,h-.16f,5.1f);
            if (detail==2) continue;
            for (float s : {-1.f,1.f}) {
                // Cool artwork gets full-height tubes, warm prints get
                // staggered lights along the roof and sill.
                if ((trim&255)>(trim>>16))
                    strip(face,.155f,s*(w*.5f-.04f),0,.041f,h-.23f,lit(trim,6.f));
                else
                    strip(face,.155f,s*w*.1f,s*(h*.5f-.04f),w*.72f,.045f,lit(trim,6.f));
                if (!detail)
                    strip(face,.157f,s*(w*.5f-.04f),s*(h*.5f-.055f),.068f,.09f,Chrome);
            }
        }
        strip(wall,reach+w+.012f,0,0,.14f,h-.19f,lit(trim,4.8f));
    } else if (disc) lanternDisc(blade,w,h,copy,trim,detail);
    else if (detail==2) {
        for (float yaw : {0.f,Pi}) {
            Geo face=blade.local({},yaw);
            strip(face,.16f,0,0,w,h,lit(trim,stack ? .72f : .2f));
            strip(face,.2f,0,0,w*.33f,h*.84f,lit(ink,2.1f));
        }
        strip(wall,reach+w,0,0,.22f,h,lit(trim,3.f));
    } else if (stack) stackedLetters(blade,w,h,copy,ink,trim,detail);
    else taperedBlade(blade,w,h,copy,ink,trim,detail);
    return reach+w*.42f;
}

// The canted face spans two pairs of cantilevers. Leave the screen opening clear
// so there is no second opaque face behind the campaign texture.
void cabinet(Geo wall,Frame frame,float w,float h,RGB trim,bool screen,int detail) {
    Geo g=wall.local(frame);
    float a=w*.5f,b=h*.5f;
    strip(g.local(V3{-.25f,0,0},Pi),0,0,0,w,h,Housing);
    for (float s : {-1.f,1.f}) {
        Geo end=g.local({-.125f,s*a,0},s*Pi*.5f);
        strip(end,0,0,0,.25f,h,Housing);
        g.quad({0,-s*a,s*b},{0,s*a,s*b},{-.25f,s*a,s*b},{-.25f,-s*a,s*b},Chrome);
        for (float z : {-h*.36f,h*.36f})
            bracket(wall,frame.point({-.205f,s*(a-.21f),z}),detail);
        if (screen) {
            strip(g,0,s*(a-.07f),0,.14f,h,Housing);
            strip(g,0,0,s*(b-.07f),w-.28f,.14f,Housing);
        }
        strip(g,.026f,0,s*(b-.068f),w-.11f,.046f,lit(trim,6.2f));
        if (detail) continue;
        g.box({-.07f,s*(a-.029f),0},{.24f,.07f,h-.02f},Chrome);
        g.box({-.11f,0,s*(b-.016f)},{.31f,w+.034f,.047f},Housing);
        g.box({-.29f,s*(a-.21f),0},{.115f,.15f,h-.32f},Housing);
        for (int i=0;i<8;++i)
            strip(g,.06f,s*(a-.036f),h*((i+.5f)/8-.5f),.043f,.043f,Housing);
    }
    if (!detail) {
        // Ribbed transformer tray and its warm service lights, visible from below.
        g.box({-.24f,0,-b+.08f},{.39f,w*.81f,.28f},Housing);
        for (int i=-2;i<=2;++i) {
            float y=w*.15f*i;
            g.quad({-.38f,y-.13f,-b-.067f},{-.38f,y+.13f,-b-.067f},
                   {-.14f,y+.13f,-b-.067f},{-.14f,y-.13f,-b-.067f},lit(0xffdfac,3.f));
        }
    }
}

void channels(Geo face,std::string_view copy,float w,float h,RGB ink,RGB trim,int detail) {
    float size=std::min(h,(w-.48f)/(.62f*copy.size()));
    if (!detail) {
        // Separate enamel pans, with a deeper metal return under each channel.
        for (std::size_t i=0;i<copy.size();++i) {
            if (copy[i]==' ') continue;
            float y=((copy.size()-1)*.5f-i)*size*.62f;
            strip(face,.018f,y,0,size*.59f,size*.88f,lit(trim,.12f));
        }
        face.text({.05f,0,-.036f},Read,Up,copy,size,steel(0x956856),.62f);
    }
    face.text({.123f,0,0},Read,Up,copy,size,lit(ink,7.3f),.62f);
}

void channelSign(Geo face,std::string_view copy,float w,float h,RGB ink,RGB trim,int detail) {
    strip(face,0,0,0,w,h,Enamel);
    if (detail==2) {
        strip(face,.06f,0,0,w*.82f,h*.28f,lit(ink,3.3f));
        strip(face,.03f,0,-h*.43f,w,.1f,lit(trim,5.f));
        return;
    }
    auto cut=copy.rfind(' ');
    if (copy.size()>10 && cut!=std::string_view::npos) {
        channels(face.local(Up*(h*.16f)),copy.substr(0,cut),w,h*.57f,ink,trim,detail);
        channels(face.local(Up*(-h*.26f)),copy.substr(cut+1),w,h*.32f,trim,ink,detail);
    } else channels(face,copy,w,h*.87f,ink,trim,detail);
}

// The short trade name faces the reverse approach. The last pair of brackets
// can share a support with the open deck on the parking structures.
void returnFace(Geo wall,V3 edge,float side,float depth,float h,std::string_view word,
                RGB color,int detail,bool parking) {
    float run=depth*.57f;
    float w=std::hypot(depth,run);
    Frame fold=pose(edge-V3{depth,side*run,0}*.5f,-side*std::atan2(depth,run));
    Geo wing=wall.local(fold);
    strip(wing,0,0,0,w,h,lit(color,.16f));
    if (detail==2) {
        strip(wing,.04f,0,0,w*.26f,h*.81f,lit(color,3));
        return;
    }
    if (!detail) {
        wing.box({-.093f,0,0},{.17f,w-.15f,h-.02f},Housing);
        for (float s : {-1.f,1.f}) {
            wing.box({0,0,s*(h*.5f-.055f)},{.09f,w,.11f},Chrome);
            V3 end=fold.point({-.11f,-side*(w*.5f-.19f),h*.34f*s});
            if (parking) wall.beam({.065f,edge.y,end.z},end,.135f,.16f,Housing);
            else bracket(wall,end,0);
        }
    }
    if (h>w*1.53f) verticalType(wing,word,w,h,0xffe6cf,color,detail);
    else channels(wing,word,w,h*.84f,0xffe6cf,color,detail);
}

Frame displayFrame(float span,float width,float depth,float gap,float side) {
    float run=std::sqrt(width*width-depth*depth);
    float y=side*(span*.5f-.82f-run*.5f);
    return pose({gap+depth*.5f,y,0},side*std::atan2(depth,run));
}

// Open parking bays need a continuous upright tied into both edge beams.
void deckRail(Geo street,float y,float height,int detail) {
    if (detail==0) street.box({.065f,y,(height+5.f)*.5f},{.24f,.2f,height-5.24f},Housing);
    if (detail==1) strip(street,.11f,y,(height+5.f)*.5f,.2f,height-5.24f,Housing);
}

// Leave the middle of the podium open for the rooftop gallery. The transfer
// beam sits above its roof, with both feet outboard of the landing recess.
void crownDisplay(Tile& out,Geo street,float span,float side,float ceiling,std::array<int,2> ads,int detail) {
    constexpr float base=20.f,back=5.48f,maxDepth=7.96f,beamSetback=3.67f;
    constexpr float apronRatio=.19f,finRatio=1.053f;
    const float maxRun=span*.5f-1.4f;
    const float maxWidth=(ceiling-base-.4f)/((2.f+apronRatio)*finRatio);
    const float w=std::min(maxWidth,std::hypot(maxRun,maxDepth));
    const float height=2*w;
    const float depth=std::min(maxDepth,w*.84f);
    const float run=std::sqrt(w*w-depth*depth);
    const float center=side*(maxRun-run)*.64f;
    Geo g=street.local({-back,center,base});
    const float apron=w*apronRatio;
    const float top=height+apron;
    Geo support=street.local({-beamSetback,0,base});
    if (!detail) support.box({0,0,-.23f},{.65f,span-.38f,.5f},Housing);
    else strip(support,.32f,0,-.23f,span-.38f,.5f,Housing);
    for (float s : {-1.f,1.f}) {
        const int ad=ads[s>0];
        const Mat line=lit(Edges[ad],6.7f);
        Geo wing=g.local({depth*.5f,s*(.5f+run*.5f),0},s*std::atan2(depth,run));
        wing.poster({0,0,apron+height*.5f},Read,ad,w,height,5.8f);
        strip(wing,.018f,0,top-.13f,w-.28f,.12f,line);
        strip(wing,0,0,apron*.5f,w,apron,Enamel);
        float y=s*(span*.5f-.41f);
        if (detail==2) {
            strip(support,.25f,y,(15.f-base)*.5f,.52f,base-15.f,Housing);
            continue;
        }
        wing.text({.061f,0,apron*.51f},Read,Up,Taglines[ad],apron*.85f,lit(0xffe4c2,4.2f),.59f);
        strip(wing,.025f,s*(w*.5f-.055f),top*.5f,.11f,top-.42f,line);
        if (detail==1) {
            strip(wing.local({-.34f,0,0},Pi),0,0,top*.5f,w,top,Housing);
            strip(wing.local({-.17f,s*w*.5f,0},s*Pi*.5f),0,0,top*.5f,.34f,top,Chrome);
            wing.quad({0,-w*.5f,0},{-.34f,-w*.5f,0},{-.34f,w*.5f,0},{0,w*.5f,0},Housing);
            support.box({0,y,(15.f-base)*.5f},{.5f,.52f,base-15.f},Housing);
            continue;
        }

        // The service rails and the light trough underneath are seen from a car.
        wing.box({-.19f,0,top*.5f},{.34f,w,top},Housing);
        for (float end : {-1.f,1.f}) {
            wing.box({-.12f,end*(w*.5f-.052f),top*.5f},{.278f,.123f,top+.1f},Chrome);
            wing.box({-.16f,0,end>0 ? top : .025f},{.47f,w+.1f,.099f},Enamel);
        }
        wing.box({-.18f,0,-.06f},{.18f,w*.9f,.076f},line);
        wing.box({-.26f,0,top+.18f},{.21f,w*.97f,.26f},Housing);
        for (int i=-3;i<=3;++i) {
            float at=i*w*.129f;
            strip(wing,-.145f,at,top+.18f,w*.117f,.1f,i==2 ? Chrome : line);
        }
        support.box({0,y,(14.94f-base)*.5f},{.49f,.54f,base-14.94f},Housing);
        support.box({0,y,15.17f-base},{.86f,.74f,.4f},Chrome);
        V3 rear{0,s*(run+.5f),0};
        g.beam({back-beamSetback,y-center,-.19f},rear+Up*(top*.28f),.29f,.28f,Chrome);
        g.beam(rear,{depth-.28f,s*.47f,top*.44f},.29f,.29f,Housing);
    }
    // A triple stepped fin closes the arris between the two faces.
    const Mat line=lit(mixColor(Edges[ads[0]],Edges[ads[1]],.5f),6.7f);
    if (detail) {
        strip(g,depth,0,top*.5f,1.02f,top,Housing);
        if (detail==1) strip(g,depth+.03f,0,top*.52f,.23f,top*.92f,line);
        return;
    }
    constexpr float centerProjection=.42f;
    signSpill(out,street,{depth-back+centerProjection,center,base},line.color);
    g.box({depth-.23f,0,top*.5f},{.54f,1.03f,top},Enamel);
    for (int i=-1;i<=1;++i) {
        float rise=top*(i==0 ? finRatio : .94f);
        float projection=i==0 ? centerProjection : .23f;
        g.box({depth+projection*.5f,i*.323f,rise*.5f},{projection,.28f,rise},Chrome);
        strip(g,depth+projection+.02f,i*.323f,rise*.5f,.164f,rise-.36f,line);
    }
}

} // namespace

void campaignGeometry(Tile& out,const Lot& lot,int detail) {
    if (lot.landmark!=Landmark::None || lot.use==Lot::Use::Infill || lot.height<8) return;
    Rng rng{mixBits(lot.seed^0x28d17fbu)};
    int pick=rng.index(100);
    float side=rng.index(3) ? -1.f : 1.f;
    float front=lot.size.x*.5f,span=lot.size.y;
    float low=6.05f,high=lot.height-.45f,gap=.99f;
    bool blade=false,parking=false;
    Geo g{out.mesh,pose(lot.base,lot.yaw)};
    RGB ink=0xffdfac,trim=0xff387b;
    int ad=-1;
    std::string_view copy,reverse;
    switch (lot.zone) {
    case Zone::Skyport:
    case Zone::Speedway:
    case Zone::Crown: {
        if (pick>=81 || lot.height<14) return;
        front-=.5f;
        span-=1.f;
        high=(lot.height>=26 ? 15.f : lot.height>=15 ? 11.6f : lot.height)-.55f;
        if (pick<54 && high-low>=4.9f) {
            const auto ads=streetCampaigns(lot);
            float ceiling=std::min(lot.height,rng.range(47.f,59.f));
            if (lot.height>=33.f) {
                crownDisplay(out,g.local({front,0,0}),span,side,ceiling,ads,detail);
                return;
            }
            ad=ads[0];
        } else if (pick<65 && high-low>=4.9f) {
            constexpr std::string_view signs[]={"DESK","LOBBY","HOTEL","ROOMS"};
            blade=true;
            copy=signs[streetSlot(lot,40.f,std::size(signs))];
            trim=rng.index(2) ? 0xff9c32 : 0xff318c;
        } else {
            constexpr std::string_view signs[]={"LOBBY BAR","SALTGLASS HOTEL","NIGHT DESK","DRY ROOMS"};
            copy=signs[streetSlot(lot,32.f,std::size(signs))];
            reverse=copy.substr(copy.rfind(' ')+1);
            ink=rng.index(2) ? 0xffdfac : 0xffe6cf;
            trim=reverse=="BAR" ? 0xff7383 : reverse=="DESK" ? 0xb6daff : 0xff9229;
        }
        break;
    }
    case Zone::Lantern: {
        if (pick>=66) return;
        front-=1.18f;
        span-=.48f;
        low=5.14f;
        high=std::min(high-1.8f,14.2f);
        blade=true;
        gap=1.87f;
        if (pick<13) {
            ad=streetCampaign(lot,4,1);
            trim=rng.index(3) ? Edges[ad] : mixColor(Edges[ad],0xffe8bf,.32f);
        } else {
            // Offset the opposite stalls by half a cycle.
            constexpr std::string_view signs[]={
                "BAR","DINER","CINEMA","TEA","MARKET","SHOP","FISH",
                "BROTH","FIX","RICE","ICE","SOUP","SEW","OPEN"};
            copy=signs[streetSlot(lot,7.f,std::size(signs))];
            if (roundSign(copy)) gap=1.61f;
            trim=copy=="TEA" ? 0x58ffba : copy=="ICE" ? 0x21dffc :
                 copy=="BAR" || copy=="CINEMA" ? 0xff2682 : pick%3 ? 0xff3223 : 0xff841f;
            ink=copy=="ICE" ? 0x8bffeb : copy=="CINEMA" ? 0xff89be : 0xffd781;
        }
        break;
    }
    case Zone::WestQuay: {
        if (pick>=79) return;
        front-=.5f;
        span-=1.f;
        low=5.58f;
        unsigned use=mixBits(lot.seed^0x92837fu)%5;
        parking=use<2 || lot.size.y>=60;
        bool hotel=!parking && use!=2;
        reverse=parking ? "PARK" : hotel ? "ROOMS" : "FERRY";
        if (!parking) high=(hotel ? lot.height-3.2f : lot.height-2.1f)-.15f;
        trim=0x19deff;
        ink=0xc2f4ff;
        if (pick<34 && high-low>4.15f) ad=streetCampaign(lot,rng.index(3) ? 1 : 5,3);
        else if (pick<52 && high-low>4) {
            blade=true;
            copy=parking ? "PARK" : hotel ? "HOTEL" : "FERRY";
        } else copy=parking ? "NIGHT PARKING" : hotel ? "DRY ROOMS" : "WAKEBELL";
        break;
    }
    case Zone::Kiln:
    case Zone::Breakwater: {
        bool cold=lot.zone==Zone::Kiln;
        reverse=cold ? "ICE" : "NET";
        if (pick>=(cold ? 59 : 31)) return;
        front-=.92f;
        span-=1.26f;
        high=lot.height-2.85f;
        trim=cold ? 0x3997ff : 0xff7534;
        ink=cold ? 0xc9eeff : 0xffd285;
        if (cold && pick<16 && high-low>4.5f) ad=streetCampaign(lot,4,1);
        else if (cold) copy=pick%2 ? "RIMEHOOK ICE" : "COLD STORE";
        else copy=pick%2 ? "WINCHWICK MARINE" : "NET LOFT";
        break;
    }
    case Zone::Helix:
        if (pick>=58) return;
        reverse="LAB";
        front-=.5f;
        span-=1.f;
        high=lot.height-8.8f;
        gap=1.17f;
        if (pick<32 && high-low>4.5f) ad=streetCampaign(lot,rng.index(3) ? 2 : 5,6);
        else {
            copy=pick%2 ? "TIDAL LAB" : "HELIX";
            ink=0x62ffea;
            trim=0x9855ff;
        }
        break;
    case Zone::Northline:
    case Zone::Highbank:
        if (pick>=(lot.zone==Zone::Northline ? 53 : 12)) return;
        reverse="WASH";
        front-=1.18f;
        span-=.48f;
        high=lot.height-5.25f;
        gap=1.61f;
        trim=0xac53ff;
        ink=0xffd3eb;
        if (pick<11 && high-low>4.6f) ad=streetCampaign(lot,rng.index(2) ? 6 : 7,4);
        else if (pick<37 && high-low>5) {
            copy=pick%2 ? "WASH" : "LAUNDRY";
            blade=true;
        } else copy=pick%2 ? "FATHOMFOLD" : "ALL NIGHT WASH";
        break;
    }
    if (high-low<1.8f) return;
    float limit=copy.size()>10 ? 4.25f : 3.1f;
    if (blade) limit=1.54f*copy.size();
    if (ad>=0) limit=blade ? 4.25f : 9.8f;
    if (roundSign(copy)) limit=3.58f;
    float h=std::min(high-low,limit*rng.range(.82f,1.f));
    float z=low+h*.5f+rng.range(0.f,high-low-h)*(lot.zone==Zone::Lantern ? .45f : .78f);
    Geo street=g.local({front,0,0});
    Geo wall=street.local({0,0,z});
    if (blade) {
        float y=side*(span*.5f-(lot.zone==Zone::Lantern ? .12f : .68f));
        if (parking) deckRail(street,y,lot.height,detail);
        float x=bladeSign(wall.local({0,y,0}),h,copy,ink,trim,gap,ad,detail);
        if (!detail) signSpill(out,street,{x,y,z-h*.5f},trim);
        return;
    }

    bool screen=ad>=0;
    if (screen) {
        constexpr std::string_view words[]={"HOTEL","FERRY","HELIX","BROTH","ICE","VESPER","WASH","KITE"};
        reverse=ad<int(std::size(words)) ? words[ad] : Taglines[ad].substr(Taglines[ad].rfind(' ')+1);
        trim=Edges[ad];
    }
    float width=screen ? (h-.28f)*.5f+.28f : std::min({span-1.6f,8.5f,h*(copy.size()*.53f+.36f)});
    float reach=lot.size.x*.5f-front+2.94f;
    float depth=std::min(reach-gap,width*.82f);
    Frame frame=displayFrame(span,width,depth,gap,side);
    Geo face=wall.local(frame);
    if (detail<2) {
        cabinet(wall,frame,width,h,trim,screen,detail);
        if (parking) {
            for (float s : {-1.f,1.f})
                deckRail(street,frame.point({-.205f,s*(width*.5f-.21f),0}).y,lot.height,detail);
        }
    } else {
        V3 edge=frame.point({0,side*width*.5f,0});
        Geo end=wall.local({gap*.5f,edge.y,0},side*Pi*.5f);
        strip(end,0,0,0,gap,h,Housing);
    }
    returnFace(wall,frame.point({0,-side*width*.5f,0}),side,depth,h,reverse,trim,detail,parking);
    if (!detail) signSpill(out,street,frame.point({0,-side*width*.4f,z-h*.5f}),trim);
    if (!screen) {
        channelSign(face,copy,width,h,ink,trim,detail);
        return;
    }
    face.poster({},Read,ad,width-.28f,h-.28f,ad==4 || ad==6 ? 4.5f : 5.6f);
    if (detail==2) strip(face,0,0,-h*.5f+.07f,width,.14f,lit(trim,6.2f));
}
} // namespace night
