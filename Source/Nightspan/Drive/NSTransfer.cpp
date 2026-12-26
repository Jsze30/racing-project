#include "NSMesh.h"

namespace night {
namespace {

constexpr const Jump& transfer=Jumps[0];
constexpr float railDepth=.47f;
constexpr Mat hull{0x203c4a,.54f,.41f,.06f,Surface::Metal};
constexpr Mat apron{0x868b92,.56f,.02f,0,Surface::Asphalt};
constexpr Mat shoulder{0x395963,.57f,.16f,0,Surface::Metal};
constexpr Mat ochre{0xe78c32,.43f,.34f,.19f,Surface::Metal};
constexpr Mat chalk{0xffecd0,.52f,.03f,.41f,Surface::Marking};
constexpr Mat quayStone{0x849196,.72f,0,0,Surface::Concrete};
constexpr Mat fairlead=steel(0xa3b3b7,.41f);
constexpr Mat tideLight=lit(0x60ffe1,2.65f);
constexpr Mat workLight=lit(0xffb254,2.85f);

// Local X is station, Y is offset, Z stays at world height. The lift has
// a level bed all the way to the open end, including beneath the shoe.
V3 transferEdge(const City& city,float s) {
    float lo,hi,z,slope;
    if (transfer.extension(city,s,lo,hi,z,slope)) {
        // Keep the flush end plates clear of the existing quay paving.
        return {s,hi,std::max(z,Shelf+.007f)};
    }
    return {s,transfer.width*.5f+.5f,transfer.toe.z};
}

float depthAt(float s) {
    // Shallow steel approach plates over the moorings on both seawalls.
    return .48f+1.38f*std::min(sat((s+449)/30),sat((965-s)/32));
}

// Sweep a strip from the left edge to the right, folding it back along
// the underside. UVs stay continuous across cuts at tile and grade changes.
void transferBed(Geo g,V3 a,V3 b,int detail) {
    const V3 low=a-Up*depthAt(a.x),far=b-Up*depthAt(b.x);
    const V3 left{a.x,-a.y,low.z},next{b.x,-b.y,far.z};
    g.quad(low,far,next,left,hull,{(b.x-a.x)*.25f,a.y*.5f});
    for (float side:{-1.f,1.f}) {
        V3 p{a.x,a.y*side,a.z},q{b.x,b.y*side,b.z};
        V3 u{p.xy(),low.z},v{q.xy(),far.z};
        if (side>0) {std::swap(p,q);std::swap(u,v);}
        if (detail==2) g.quad(u,v,q,p,hull);
        else {
            const V3 lip=Up*.19f;
            g.quad(u,v,v+lip,u+lip,shoulder);
            g.quad(u+lip,v+lip,q,p,hull,{(b.x-a.x)*.35f,.65f});
        }
    }
    if (b.x==transfer.length || b.x==1001) g.quad(next,far,b,{b.x,-b.y,b.z},hull);
    if (a.x==158 || a.x==-492) g.quad(low,left,{a.x,-a.y,a.z},a,hull);

    const float w=a.y-railDepth,h=b.y-railDepth;
    auto strip=[&](float innerA,float innerB,float outerA,float outerB,Mat m) {
        if (innerA>outerA) {std::swap(innerA,outerA);std::swap(innerB,outerB);}
        V3 p{a.x,innerA,a.z},q{b.x,innerB,b.z},r{b.x,outerB,b.z},t{a.x,outerA,a.z};
        g.panel(p,q,r,t,m,p.xy()*.25f,q.xy()*.25f,r.xy()*.25f,t.xy()*.25f);
    };
    if (a.x>=0 && b.x<=transfer.length) {
        // The rising plate owns the entire top of the shoe. Leave just
        // the two narrow seats exposed until it clears the level floor.
        const float seat=.5f*transfer.width;
        if (a.x>=12) strip(-w,-h,w,h,hull);
        else {
            strip(-w,-h,-seat,-seat,hull);
            strip(seat,seat,w,h,hull);
        }
        return;
    }
    // Cut the alignment marks into the flat bays instead of painting a
    // second surface. The landing combs read from the top of the arc.
    const float i=w-.54f,j=h-.54f;
    if (a.x==160 && detail<2) {
        strip(-3,-3,3,3,apron);
        for (float side:{-1.f,1.f}) {
            for (int k=0;k<8;++k) {
                const float y=side*(3.f+k*.86f);
                strip(y,y,y+.86f*side,y+.86f*side,k%2 ? apron : chalk);
            }
            strip(9.88f*side,9.88f*side,i*side,j*side,apron);
        }
    } else if (a.x==-115 || a.x==-67 || a.x==-19) {
        for (float side:{-1.f,1.f}) {
            V3 p{a.x,0,a.z},q{a.x,i*side,a.z};
            auto cut=[&](float x,float nose,Mat m) {
                V3 r{x,i*side,a.z},t{nose,0,a.z};
                if (side>0) g.panel(p,t,r,q,m,p.xy()*.25f,t.xy()*.25f,r.xy()*.25f,q.xy()*.25f);
                else g.panel(q,r,t,p,m,q.xy()*.25f,r.xy()*.25f,t.xy()*.25f,p.xy()*.25f);
                p=t;
                q=r;
            };
            cut(a.x+3,a.x+6,apron);
            cut(a.x+3.64f,a.x+6.64f,chalk);
            cut(b.x,b.x,apron);
        }
    } else strip(-i,-j,i,j,apron);
    for (float side:{-1.f,1.f}) {
        const Mat paint=a.x>=158 && a.x<170 ? tideLight : chalk;
        strip(i*side,j*side,(i+.17f)*side,(j+.17f)*side,paint);
        strip((i+.17f)*side,(j+.17f)*side,w*side,h*side,shoulder);
    }
}

// A single shaft forks into two heads. There is no through lane across Tidemark.
void transferTurns(Geo g,float size) {
    const auto p=[&](float x,float y){return V3{x*size,y*size,0};};
    g.quad(p(-2.8f,-.18f),p(.65f,-.18f),p(.65f,.18f),p(-2.8f,.18f),chalk);
    g.quad(p(.65f,-1.02f),p(1.21f,-1.02f),p(1.21f,1.02f),p(.65f,1.02f),chalk);
    for (float side:{-1.f,1.f})
        g.tri(p(.93f-1.14f*side,1.02f*side),p(.93f+1.14f*side,1.02f*side),p(.93f,2.18f*side),chalk);
}

// Lay the warnings in the plane of the actual panel, including on the descent.
void transferWarnings(Geo g,V3 a,V3 b) {
    const V3 along=unit(V3{b.x-a.x,0,b.z-a.z}),across{0,1,0};
    const V3 middle{(a.x+b.x)*.5f,0,(a.z+b.z)*.5f+.012f};
    Geo paint=g.local(Frame{middle,along,across,cross(along,across)});
    if (a.x==542 || a.x==746)
        paint.text({},across,{1,0,0},"BRAKE",6.f,chalk,.24f);
    if (a.x==889) transferTurns(paint,1.9f);

    // The amber pairs close up as the available stopping distance falls.
    constexpr Mat amber{0xffb33e,.5f,0,.23f,Surface::Marking};
    for (float s:{598.f,680.f,740.f,798.f,848.f,886.f,923.f,955.f,980.f}) {
        if (s<a.x || s>=b.x) continue;
        const float x=(s-middle.x)/along.x;
        const float edge=lerp(a.y,b.y,(s-a.x)/(b.x-a.x))-1.32f;
        for (float side:{-1.f,1.f}) {
            const float lo=side<0 ? -edge : edge*.34f,hi=side<0 ? -edge*.34f : edge;
            paint.quad({x,lo,0},{x+.52f,lo,0},{x+.52f,hi,0},{x,hi,0},amber);
        }
    }
}

// The far bank retains its straight two-way exit onto Tidemark Drive.
void transferExit(Geo g,float from,float to,int detail) {
    constexpr float z=Shelf+.007f;
    constexpr float edge=3.1f-railDepth-.54f;
    auto band=[&](float lo,float hi,Mat m) {
        if (lo>hi) std::swap(lo,hi);
        g.quad({from,lo,z},{to,lo,z},{to,hi,z},{from,hi,z},m,
               {(to-from)*.25f,(hi-lo)*.25f},{from*.25f,lo*.25f});
    };
    band(-edge,edge,apron);
    for (float side:{-1.f,1.f}) {
        band(side*edge,side*(edge+.17f),chalk);
        band(side*(edge+.17f),side*3.1f,shoulder);
    }
    if (detail<2) transferTurns(g.local({(from+to)*.5f,0,z+.012f}),.85f);
}

void transferRail(Geo g,V3 a,V3 b,float side,int detail) {
    auto crest=[](V3 p) {
        if (p.x>0 && p.x<=transfer.length) p.z+=transfer.rise(p.x);
        return p;
    };
    auto height=[](float s) {
        const float end=s<=transfer.length ? transfer.length-s : s-158;
        return .31f+.59f*sat(end/12);
    };
    a.y*=side;
    b.y*=side;
    const V3 across{0,railDepth*side,0};
    const V3 p=crest(a),q=crest(b),u=p+Up*height(a.x),v=q+Up*height(b.x);
    if (g.mesh.layout) {
        // Match the contact face through each taper. The sweep uses level
        // boxes, so bound the vertical error on the inclined rail.
        const V2 delta=b.xy()-a.xy();
        const int count=std::max(1,int(std::ceil(std::max(std::abs(p.z-q.z),std::abs(u.z-v.z))/.15f)));
        const float length=len(delta),width=railDepth*delta.x/length;
        const float yaw=heading(delta);
        for (int k=0;k<count;++k) {
            const float l=float(k)/count,r=float(k+1)/count;
            const float z=std::min(lerp(p.z,q.z,l),lerp(p.z,q.z,r));
            const float top=std::max(lerp(u.z,v.z,l),lerp(u.z,v.z,r));
            const V2 center=lerp(a.xy(),b.xy(),(l+r)*.5f)-across.xy()*.5f;
            g.local({center,z},yaw).fixture({length/count,width},top-z);
        }
        return;
    }

    auto face=[&](V3 x,V3 y,V3 z,V3 w,Mat m) {
        if (side>0) g.quad(x,y,z,w,m);
        else g.quad(w,z,y,x,m);
    };
    const bool lift=a.x>=0 && b.x<=transfer.length;
    const bool sill=a.x>=158 && a.x<170;
    const Mat cap=lift || sill ? ochre : fairlead;
    face(a,u,v,b,lift ? shoulder : hull);
    face(u-across,v-across,v,u,cap);
    if (lift) face(a-across,b-across,q-across,p-across,hull);
    if (detail==2) face(p-across,q-across,v-across,u-across,hull);
    else {
        const V3 rim=Up*.14f;
        face(p-across,q-across,v-across-rim,u-across-rim,shoulder);
        face(u-across-rim,v-across-rim,v-across,u-across,cap);
    }
    if (a.x==-492 || a.x==158) face(a,a-across,u-across,u,ochre);
    if (b.x==1001 || b.x==transfer.length) face(b-across,b,v,v-across,ochre);
    if (detail==2 || b.x-a.x<2) return;

    // Pairs of flush glass studs, tightening to a continuous cadence on
    // the moving leaf. Amber marks the braking run into the far taper.
    const bool brake=a.x>=698;
    const Mat light=brake ? workLight : tideLight;
    const V3 inset=across+V3{0,.012f*side,.055f};
    const V3 start=u-inset,end=v-inset;
    const V3 run=(end-start)/(b.x-a.x);
    const V3 at=lerp(start,end,.5f);
    const V3 half=run*(lift || sill ? .65f : .36f),drop=Up*.079f;
    face(at-half-drop,at+half-drop,at+half,at-half,light);
}

// The two retractable freight aprons hang off independent pairs of winches.
// Each cable plane is beyond its own parapet, even at the return anchors.
// Local X points toward open water on both halves.
void transferWinch(Tile& out,Geo g,float side,int detail) {
    const V3 axle{0,side,0},crown{-4,0,25};
    g.box({-1,0,.34f},{7.44f,2.52f,1.76f},hull);
    g.beam({1.48f,0,.6f},crown,1.44f,1.88f,ochre);
    g.beam({-3.7f,0,-.36f},crown,1.12f,1.25f,ochre);
    g.box({-1.83f,0,1.16f},{5.56f,1.68f,.75f},fairlead);
    g.box(crown+Up*.58f,{3.48f,1.94f,2.15f},hull);
    g.box(crown+Up*1.79f,{3.86f,2.21f,.32f},ochre);
    g.box(crown+Up*2.27f,{.48f,.48f,.64f},lit(0xff5038,4.2f));

    for (int i=0;i<3;++i) {
        const float distance=i==0 ? -49.f : i==1 ? 33.f : 64.f;
        const V3 foot{distance,0,-.12f};
        const V3 head=crown+V3{i==0 ? -.89f : .89f,0,i==1 ? -3.6f : .23f};
        const V3 cable=unit(head-foot);
        g.box(foot-axle*1.19f-Up*.86f,{2.52f,4.06f,1.21f},hull);
        g.box(foot-Up*.32f,{1.8f,1.16f,1.29f},ochre);
        g.tube(foot,head,detail==2 ? .153f : .116f,{0xe6d5b1,.35f,.41f,.46f},detail ? 4 : 7,false);
        if (detail==2) continue;
        g.tube(foot,foot+cable*2.82f,.32f,fairlead,7,false);
        g.tube(foot+cable*2.37f,foot+cable*2.68f,.38f,ochre,7,false);
        g.tube(foot-axle*.72f,foot+axle*.72f,.44f,hull,8);
        if (!detail) {
            g.tube(foot-axle*.77f,foot+axle*.77f,.23f,fairlead,8);
            g.tube(head-axle*1.08f,head+axle*1.08f,.59f,fairlead,10);
            g.tube(head-axle*1.15f,head+axle*1.15f,.31f,ochre,8);
        }
    }
    if (detail==2) return;

    // Exposed hydraulic ram between the back leg and the raked arm.
    const V3 pin{-3.76f,0,4.4f},eye{-1.49f,0,13.9f};
    const V3 joint=lerp(pin,eye,.64f);
    g.tube(pin,joint,.49f,hull,8);
    g.tube(joint,eye,.28f,steel(0xe3e9ed,.19f),8,false);
    g.tube(joint-Up*.26f,joint,.56f,workLight,8,false);
    g.tube(eye-axle*.91f,eye+axle*.91f,.55f,hull,8);
    const V3 lamp=V3{-.49f,0,9.3f}-axle*1.08f;
    g.box(lamp,{1.83f,.92f,.5f},hull);
    g.box(lamp-Up*.26f,{1.62f,.78f,.06f},lit(0xffeac6,4));
    out.lights.push_back({g.frame.point(lamp-Up*.31f),0xffeac6,22,13000,
                          g.frame.vector(unit(Up*(-1.f)-axle*.9f)),58});
    if (detail) return;
    for (float y:{-1.f,1.f}) {
        const V3 rail{0,y*.76f,0};
        g.beam(V3{1.26f,0,1.68f}+rail,V3{-3.85f,0,24.42f}+rail,.095f,.31f,chalk);
        for (int k=0;k<4;++k) {
            const V3 step{-3.74f,0,2.5f+k*.41f};
            g.box(step+rail*.83f,{.88f,.17f,.085f},fairlead);
        }
    }
}

void transferPier(Tile& out,Geo g,V3 edge,bool winch,int detail) {
    const float seat=edge.z-depthAt(edge.x)+.17f;
    const float reach=winch ? edge.y+3.69f : edge.y-.44f;
    const float depth=winch ? 6.6f : 3.2f;
    const float width=winch ? 3.9f : 2.52f;
    const float bottom=seat-1.18f;
    solidBox(g,{edge.x,0,seat-.59f},{depth,reach*2,1.18f},winch ? hull : quayStone);
    for (float side:{-1.f,1.f}) {
        const float y=side*edge.y*.52f;
        solidBox(g,{edge.x,y,(bottom-2)*.5f},{depth-.42f,width,bottom+2},quayStone);
        if (g.mesh.layout) continue;
        g.box({edge.x,y,.35f},{depth+.76f,width+.9f,2.15f},hull);
        if (detail<2) {
            g.box({edge.x,y,1.23f},{depth+.8f,width+.94f,.24f},ochre);
            g.beam({edge.x,y,bottom-2.82f},{edge.x,(reach-.82f)*side,bottom+.38f},
                   1.42f,1.23f,quayStone);
        }
        if (!winch) continue;
        const float toward=edge.x<transfer.length ? 1.f : -1.f;
        const V3 socket{edge.x,(edge.y+2.18f)*side,edge.z};
        g.box(socket-Up*1.13f-V3{toward,0,0},{7.16f,2.26f,1.56f},shoulder);
        transferWinch(out,g.local({socket,{toward,0,0},{0,toward,0},Up}),side*toward,detail);
    }
}

} // namespace

// Both bridges meet straight, level streets at right angles. The road owns
// the paving through the drop behind the walk. Carry just the paint over it.
void bridgeApproach(Geo g,const City& city,const Jump& jump,V3 deck,float stripe,float lineWidth,
                    Mat bed,Mat paint,Mat trim,int detail) {
    const auto owner=city.cells.find(cellKey(cellCoord(jump.entrance.x),cellCoord(jump.entrance.y)));
    if (owner==city.cells.end()) return;
    const Cell& cell=owner->second;
    const V2 origin=cellCenter(cell.x,cell.y);
    const float mouth=jump.mouthWidth()*.5f;
    const auto cut=std::find_if(cell.curbs.begin(),cell.curbs.end(),[&](const Curb& c) {
        return c.driveway && dot(c.runA,jump.direction)>0 && len2(c.a.xy()-jump.entrance)<4*mouth*mouth &&
               c.heightA<=Curb::entrance && c.heightB<=Curb::entrance &&
               cross(jump.direction,c.a.xy()-jump.entrance)>=0 &&
               cross(jump.direction,c.b.xy()-jump.entrance)<0;
    });
    if (cut==cell.curbs.end()) return;
    const float rim=dot(cut->a.xy()-jump.toe.xy(),jump.direction)+Curb::channel;
    const float back=dot(cut->backA.xy()-jump.toe.xy(),jump.direction);
    const float foot=back+dot(cut->runA,jump.direction);
    const float top=cut->backA.z+Curb::top;
    const float land=city.landHeight(cut->backA.xy()+cut->runA);

    // Concentric quarter ellipses turn from parallel to the gutter to
    // parallel to the rails. Split at every crease of the paved walk.
    auto arc=[&](float x,float start,float outer,float inner) {
        const float t=sat((deck.x-x)/(deck.x-start));
        return lerp(inner,outer,1-std::sqrt(1-t*t));
    };
    auto line=[&](float x,float z,float inset) {
        return V3{x,arc(x,rim+inset,mouth-.2f,stripe+inset),z};
    };
    auto pave=[&](V3 a,V3 b,V3 c,V3 d,Mat m) {
        const auto uv=[&](V3 p){return (g.frame.point(p).xy()-origin)*.25f;};
        const auto first=g.mesh.vertices.size();
        g.panel(a,b,c,d,m,uv(a),uv(b),uv(c),uv(d));
        if (m.surface!=Surface::Asphalt) return;
        // Blend the street finish into the deck without a second surface.
        for (auto i=first;i<g.mesh.vertices.size();++i) {
            auto& v=g.mesh.vertices[i];
            const float t=smooth(foot,deck.x,dot(v.p.xy()-jump.toe.xy(),jump.direction));
            v.mat.color=mixColor(0x9da3af,bed.color,t);
            v.mat.rough=lerp(.39f,bed.rough,t);
        }
    };
    auto panel=[&](V3 a,V3 b,V3 c,V3 d,Mat m) {
        auto mirror=[](V3 p){return V3{p.x,-p.y,p.z};};
        pave(a,b,c,d,m);
        pave(mirror(d),mirror(c),mirror(b),mirror(a),m);
    };
    const float lip=cut->a.z+Curb::entrance-Curb::depth;
    V3 a=line(rim,lip+.01f,0),d=line(rim+lineWidth,lip+.01f,lineWidth);
    auto row=[&](float x,float z) {
        const float gap=lineWidth*sat(1-(x-rim)/Curb::nose);
        const V3 b=line(x,z,0),c=line(x+gap,z,lineWidth);
        panel(a,b,c,d,paint);
        a=b;
        d=c;
    };
    for (int i=1;i<=5;++i) row(rim+Curb::nose*i*i/25,lip+.01f);
    for (int i=1;i<=6;++i)
        row(lerp(rim+Curb::nose,back,i/6.f),lerp(lip,top,i/6.f)+.01f);
    for (float t:{.15f,.33f,.67f,.85f,1.f})
        row(lerp(back,foot,t),lerp(top,land,smooth(0,1,t))+(t==1 ? 0 : .01f));

    // Ease the paved wings in from the full curb cut. Grow the metal
    // shoulders only as the turn straightens onto the bridge end plate.
    constexpr int steps=12;
    V3 edge{foot,mouth,land},inside=edge;
    for (int i=1;i<=steps;++i) {
        const float t=float(i)/steps;
        const float x=lerp(foot,deck.x,t*t);
        const float z=lerp(land,deck.z,sat((x-foot)/.15f));
        const V3 next{x,arc(x,foot,mouth,deck.y),z};
        const V3 b=line(x,z,0),c=line(x,z,lineWidth);
        const V3 inner=i==steps ? c : next-V3{0,(deck.y-stripe-lineWidth)*t,0};
        panel({a.x,0,a.z},{b.x,0,b.z},b,a,bed);
        panel(a,b,c,d,paint);
        panel(d,c,inner,inside,bed);
        panel(inside,inner,next,edge,trim);
        a=b;
        d=c;
        edge=next;
        inside=inner;
    }
    if (detail==2) return;
    Geo arrow=g.local({(foot+deck.x)*.5f,0,deck.z+.012f});
    arrow.quad({-1.3f,-.18f,0},{0,-.18f,0},{0,.18f,0},{-1.3f,.18f,0},paint);
    arrow.tri({0,-.95f,0},{1.3f,0,0},{0,.95f,0},paint);
}

void transferGeometry(Tile& out,const City& city,const Cell& cell,int detail) {
    if (cell.y!=cellCoord(transfer.toe.y)) return;
    const float start=cell.x*CellSize-transfer.toe.x,end=start+CellSize;
    constexpr float entry=-496,exit=1012;
    if (end<=entry || start>=exit) return;
    Geo g{out.mesh,Frame{{transfer.toe.xy(),0}}};
    if (!out.mesh.layout) {
        if (start<=entry && entry<end) {
            const V3 deck=transferEdge(city,-492);
            bridgeApproach(g,city,transfer,deck,deck.y-railDepth-.54f,.17f,apron,chalk,shoulder,detail);
        }
        if (start<=exit && exit<end) transferExit(g,1001,exit,detail);
    }
    // Each panel has one midpoint owner. Keep the exact same knots in
    // every tier, including the flush joins with the launch and quays.
    auto run=[&](float from,float until,float pitch) {
        if (until<=start || from>=end) return;
        for (float s=from;s<until;s+=pitch) {
            const float next=std::min(s+pitch,until),mid=(s+next)*.5f;
            if (mid<start || mid>=end) continue;
            const V3 a=transferEdge(city,s),b=transferEdge(city,next);
            if (!out.mesh.layout) transferBed(g,a,b,detail);
            if (!out.mesh.layout && detail<2 && s>=542 && s<988) transferWarnings(g,a,b);
            for (float side:{-1.f,1.f}) transferRail(g,a,b,side,detail);
        }
    };
    run(-492,-470,2);
    run(-470,-449,7);
    run(-449,-419,10);
    run(-419,-394,5);
    run(-394,-347,12);
    run(-347,-235,4);
    run(-235,0,12);
    run(0,transfer.length,4);
    run(158,160,2);
    run(160,166,6);
    run(166,170,4);
    run(170,769,12);
    run(769,858,4);
    run(858,889,4);
    run(889,933,11);
    run(933,965,8);
    run(965,988,8);
    run(988,989,1);
    run(989,1001,2);

    // Open navigation bays straddle the ferry's two crossings at X +/-504.
    // The two end cantilevers have no piles or braces in the centre gap.
    for (float x:{-664.f,-610.f,-555.f,-456.f,-393.f,-328.f,-263.f,-198.f,
                  -12.f,53.f,118.f,183.f,248.f,313.f,378.f,443.f,557.f,612.f,667.f,710.f}) {
        if (cellCoord(x)!=cell.x) continue;
        transferPier(out,g,transferEdge(city,x-transfer.toe.x),x==-198 || x==-12,detail);
    }
}

} // namespace night
