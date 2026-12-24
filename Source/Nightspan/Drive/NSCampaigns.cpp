#include "NSMesh.h"

namespace night {
namespace {

constexpr V3 Read{0,-1,0};
constexpr Mat Housing=steel(0x384152);
constexpr Mat Chrome=steel(0xb7bbc4);
constexpr Mat Enamel{0x201c29,.29f,.26f};

// Local +X faces the viewer. The face of a cabinet sits at x = 0.
void strip(Geo g,float x,float y,float z,float w,float h,Mat m) {
    float l=y-w*.5f,r=y+w*.5f,b=z-h*.5f,t=z+h*.5f;
    g.quad({x,l,b},{x,r,b},{x,r,t},{x,l,t},m);
}

void wallWash(Tile& out,Geo wall,V3 point,float side,RGB color) {
    out.lights.push_back({wall.frame.point(point),color,7.f,890.f,
                          wall.frame.vector(unit(V3{-1,side*.83f,-1.15f})),52.f});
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

// Double-sided theater blades. The lamps are individual sockets at street distance.
void verticalType(Geo sign,std::string_view copy,float w,float h,RGB ink,RGB trim,int detail) {
    float spacing=(h-.36f)/float(copy.size());
    float size=std::min(spacing*1.12f,w*1.26f);
    for (std::size_t i=0;i<copy.size();++i) {
        float z=spacing*((float(copy.size())-1)*.5f-float(i));
        sign.text({.075f,0,z},Read,Up,copy.substr(i,1),size,lit(ink,8.6f),.75f);
    }
    for (float side : {-1.f,1.f}) {
        float y=side*(w*.5f-.095f);
        strip(sign,.025f,y,0,.051f,h-.14f,lit(trim,7.2f));
        if (detail) continue;
        sign.box({.018f,y-side*.066f,0},{.054f,.035f,h-.05f},Chrome);
        int bulbs=std::min(16,int(h/.31f));
        for (int i=0;i<bulbs;++i) {
            float z=(h-.18f)*((i+.5f)/bulbs-.5f);
            strip(sign,.055f,y,z,.084f,.085f,lit(0xffd694,i%9==4 ? .5f : 9.f));
        }
    }
}

void bladeSign(Geo wall,float height,std::string_view copy,RGB ink,RGB trim,
               float reach,int detail) {
    const float w=2.04f;
    Geo blade=wall.local({reach+w*.5f,0,0},Pi*.5f);
    if (detail<2) {
        blade.box({},{.34f,w,height},Enamel);
        for (float s : {-1.f,1.f}) {
            bracket(wall,{reach+.07f,0,s*height*.37f},detail);
            if (!detail) {
                blade.box({0,0,s*(height*.5f-.034f)},{.4f,w+.09f,.09f},Chrome);
                blade.box({0,s*(w*.5f-.014f),0},{.38f,.05f,height-.14f},Housing);
            }
        }
    }
    for (float yaw : {0.f,Pi}) {
        Geo face=blade.local({std::cos(yaw)*.17f,0,0},yaw);
        if (detail==2) {
            strip(face,0,std::cos(yaw)*reach*.5f,0,w+reach,height,Enamel);
            strip(face,.04f,0,0,w*.35f,height*.84f,lit(ink,2.1f));
        } else verticalType(face,copy,w,height,ink,trim,detail);
    }
    strip(wall,reach+w+.018f,0,0,.16f,height-.25f,lit(trim,6.5f));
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

// Fold a luminous return around the street edge of selected displays. A short
// trade name reads on the reverse approach without repeating the whole image.
void returnFace(Geo wall,V3 edge,float side,float depth,float h,int ad,RGB color,int detail) {
    constexpr std::string_view words[]={"HOTEL","FERRY","HELIX","BROTH","ICE","VESPER","WASH","KITE"};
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
            bracket(wall,fold.point({-.11f,-side*(w*.5f-.19f),h*.34f*s}),0);
        }
    }
    verticalType(wing,words[ad],w,h,0xffe6cf,color,detail);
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

} // namespace

void campaignGeometry(Tile& out,const Lot& lot,int detail) {
    if (lot.landmark!=Landmark::None || lot.height<8) return;
    Rng rng{mixBits(lot.seed^0x28d17fbu)};
    int pick=rng.index(100);
    float side=rng.index(3) ? -1.f : 1.f;
    float front=lot.size.x*.5f,span=lot.size.y;
    float low=6.05f,high=lot.height-.45f,gap=.99f;
    bool tower=false,blade=false,parking=false;
    RGB ink=0xffdfac,trim=0xff387b;
    int ad=-1;
    std::string_view copy;
    switch (lot.zone) {
    case Zone::Crown: {
        if (pick>=81 || lot.height<14) return;
        bool court=lot.size.x>=54 && span>=72 && lot.height>=30;
        tower=lot.height>=44 && pick<24 && span>=30;
        if (tower) {
            // The court face is at X=2. Reserve the common lower shaft of
            // all Crown profiles, below the first possible hotel setback.
            front=court ? 2.f : front-7.f;
            span=court ? 48.f : span-14.5f;
            high=15.f+.61f*(lot.height-15.f-4.2f)-.55f;
            low=rng.range(16.6f,std::min(high-11.f,32.f));
        } else {
            front-=.5f;
            span-=1.f;
            high=(lot.height>=26 ? 15.f : lot.height>=15 ? 11.6f : lot.height)-.55f;
        }
        if (pick<43 && high-low>=4.9f) {
            constexpr int campaigns[]={0,5,2,0,1,7};
            ad=campaigns[rng.index(6)];
        } else if (pick<65 && high-low>=4.9f) {
            blade=true;
            copy=rng.index(2) ? "HOTEL" : "ROOMS";
            trim=pick%2 ? 0xff318c : 0xff9c32;
        } else {
            copy=rng.index(2) ? "SALTGLASS HOTEL" : "DRY ROOMS";
            trim=0xff9229;
        }
        break;
    }
    case Zone::Lantern:
        if (pick>=66) return;
        front-=1.18f;
        span-=.48f;
        high-=1.8f;
        gap=1.61f;
        if (pick<13) ad=rng.index(3) ? 3 : 7;
        else {
            constexpr std::string_view signs[]={"DINER","BROTH","CINEMA","MARKET","FISH","TEA"};
            copy=signs[rng.index(6)];
            blade=true;
            trim=pick%3 ? 0xff3028 : 0xff197f;
        }
        break;
    case Zone::WestQuay: {
        if (pick>=79) return;
        front-=.5f;
        span-=1.f;
        low=5.58f;
        unsigned use=mixBits(lot.seed^0x92837fu)%5;
        parking=use<2 || lot.size.y>=60;
        bool hotel=!parking && use!=2;
        if (!parking) high=(hotel ? lot.height-3.2f : lot.height-2.1f)-.15f;
        trim=0x19deff;
        ink=0xc2f4ff;
        if (pick<34 && high-low>4.15f) ad=rng.index(3) ? 1 : 5;
        else if (pick<52 && high-low>4) {
            blade=true;
            copy=parking ? "PARK" : hotel ? "HOTEL" : "FERRY";
        } else copy=parking ? "NIGHT PARKING" : hotel ? "DRY ROOMS" : "WAKEBELL";
        break;
    }
    case Zone::Kiln:
    case Zone::Breakwater: {
        bool cold=lot.zone==Zone::Kiln;
        if (pick>=(cold ? 59 : 31)) return;
        front-=.92f;
        span-=1.26f;
        high=lot.height-2.85f;
        trim=cold ? 0x3997ff : 0xff7534;
        ink=cold ? 0xc9eeff : 0xffd285;
        if (cold && pick<16 && high-low>4.5f) ad=4;
        else if (cold) copy=pick%2 ? "RIMEHOOK ICE" : "COLD STORE";
        else copy=pick%2 ? "WINCHWICK MARINE" : "NET LOFT";
        break;
    }
    case Zone::Helix:
        if (pick>=58) return;
        front-=.5f;
        span-=1.f;
        high=lot.height-8.8f;
        gap=1.17f;
        if (pick<32 && high-low>4.5f) ad=rng.index(3) ? 2 : 5;
        else {
            copy=pick%2 ? "TIDAL LAB" : "HELIX";
            ink=0x62ffea;
            trim=0x9855ff;
        }
        break;
    case Zone::Northline:
    case Zone::Highbank:
        if (pick>=(lot.zone==Zone::Northline ? 53 : 12)) return;
        front-=1.18f;
        span-=.48f;
        high=lot.height-5.25f;
        gap=1.61f;
        trim=0xac53ff;
        ink=0xffd3eb;
        if (pick<11 && high-low>4.6f) ad=rng.index(2) ? 6 : 7;
        else if (pick<37 && high-low>5) {
            copy=pick%2 ? "WASH" : "LAUNDRY";
            blade=true;
        } else copy=pick%2 ? "FATHOMFOLD" : "ALL NIGHT WASH";
        break;
    }
    if (high-low<1.8f) return;
    float limit=copy.size()>10 ? 4.25f : 3.1f;
    if (ad>=0) limit=tower ? 20.f : 9.8f;
    if (blade) limit=1.67f*copy.size();
    float h=std::min(high-low,limit*rng.range(.82f,1.f));
    float z=low+h*.5f+rng.range(0.f,high-low-h)*(tower ? .13f : .78f);
    Geo g{out.mesh,pose(lot.base,lot.yaw)};
    Geo street=g.local({front,0,0});
    Geo wall=street.local({0,0,z});
    if (blade) {
        float y=side*(span*.5f-1.36f);
        if (parking) deckRail(street,y,lot.height,detail);
        bladeSign(wall.local({0,y,0}),h,copy,ink,trim,gap,detail);
        if (!detail && rng.index(4)==0) wallWash(out,wall,{gap+.2f,y+.26f,-h*.32f},1,trim);
        return;
    }

    constexpr RGB edges[]={0xff389b,0x12e5ff,0xb04eff,0xff4924,0x62a8ff,0x12ffe7,0xff962f,0xff223b};
    bool screen=ad>=0;
    if (screen) trim=edges[ad];
    float width=screen ? (h-.28f)*.5f+.28f : std::min({span-1.6f,8.5f,h*(copy.size()*.53f+.36f)});
    float reach=tower ? 6.2f : lot.size.x*.5f-front+2.94f;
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
    if (!screen) {
        channelSign(face,copy,width,h,ink,trim,detail);
        return;
    }
    face.poster({},Read,ad,width-.28f,h-.28f,ad==4 || ad==6 ? 4.5f : 5.6f);
    if (!parking && span>=12 && rng.index(2))
        returnFace(wall,frame.point({0,-side*width*.5f,0}),side,depth,h,ad,trim,detail);
    if (detail==2) strip(face,0,0,-h*.5f+.07f,width,.14f,lit(trim,6.2f));
    if (!detail && !tower && rng.index(2))
        wallWash(out,wall,frame.point({-.17f,-side*width*.37f,-h*.51f}),-side,trim);
}
} // namespace night
