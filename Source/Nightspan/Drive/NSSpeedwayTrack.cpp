#include "NSMesh.h"
#include "NSSpeedway.h"

// Paving, paint, walls and barriers of Sable Speedway. City::landHeight carries the wheels on the same surface.
namespace night {
namespace {
using namespace speedway;

constexpr Mat asphalt{0xaeb1b6,.44f,0,0,Surface::Asphalt};
constexpr Mat oldAsphalt{0xc6c8ca,.52f,0,0,Surface::Asphalt};
constexpr Mat runoff{0xb9bcc4,.55f,0,0,Surface::Asphalt};
constexpr Mat concrete{0x7b7e80,.58f,0,0,Surface::Concrete};
constexpr Mat gravel{0x9c8e74,.95f,0,0,Surface::Rock};
constexpr Mat white{0xe8e7de,.42f,0,.065f,Surface::Marking};
constexpr Mat letters=lit(0xe8e7de,1.6f); // Daylight never falls on letters, so without glow they turn dark grey by day.
constexpr Mat yellow{0xf0b02c,.42f,0,.07f,Surface::Marking};
constexpr Mat red{0xc0322b,.44f,0,.05f,Surface::Marking};
constexpr Mat black{0x1b1d21,.5f,0,0,Surface::Marking};
constexpr Mat joint{0x35383c,.5f,0,0,Surface::Marking};
constexpr Mat barrier{0xb6b9ba,.6f,0,0,Surface::Concrete};
constexpr Mat barrierFoot{0x7f8182,.68f,0,0,Surface::Concrete};
constexpr Mat stripeTeal{0x1c8a93,.4f,.05f,.25f};
constexpr Mat boardFace{0xe9e8e2,.45f};
constexpr float Inner=-Oval::halfWidth,Shy=OuterWall+WallDepth; // Lower edge of the banking, and the back of the outer wall.

float wrapped(float s) {return s>lap()*.5f ? s-lap() : s;}

struct Track {
    Geo g;
    const Cell& cell;
    int detail;
    std::vector<V2> outline{},scratch{};

    // Paint needs more clearance from the paving as depth precision drops.
    float lift(float height) const {return height*(detail==2 ? 5.f : detail ? 1.8f : 1.f);}
    bool owns(V2 p) const {return cellCoord(p.x)==cell.x && cellCoord(p.y)==cell.y;}

    std::uint32_t put(V3 p,V3 n,Mat m) {
        const float scale=m.surface==Surface::Asphalt ? .25f : m.surface==Surface::Marking ? 1/3.2f :
                          m.surface==Surface::Rock ? TurfGrain : m.surface==Surface::Water ? 3/32.f : 1/6.4f;
        return g.vertex(p,n,(p.xy()-cellCenter(cell.x,cell.y))*scale,m);
    }

    // Keep the part of the outline where the distance is not negative.
    void cut(auto distance) {
        if (outline.empty()) return;
        scratch.clear();
        V2 a=outline.back();
        for (V2 b:outline) {
            const float u=distance(a),v=distance(b);
            if (u*v<0) scratch.push_back(lerp(a,b,u/(u-v)));
            if (v>=0) scratch.push_back(b);
            a=b;
        }
        outline.swap(scratch);
    }

    // Fill the current outline on the infield.
    void fill(float raise,auto finish) {
        if (outline.size()<3) return;
        float area=0;
        for (std::size_t i=2;i<outline.size();++i) area+=cross(outline[i-1]-outline[0],outline[i]-outline[0]);
        if (std::abs(area)<.0001f) return;
        if (area<0) std::reverse(outline.begin(),outline.end());
        const auto first=std::uint32_t(g.mesh.vertices.size());
        for (V2 p:outline) {
            constexpr float e=1;
            const V3 up=unit(V3{infield(p-V2{e,0})-infield(p+V2{e,0}),infield(p-V2{0,e})-infield(p+V2{0,e}),2*e});
            put({p,infield(p)+raise},up,finish(p));
        }
        for (std::uint32_t i=2;i<outline.size();++i) g.face(first,first+i-1,first+i);
    }

    // A level rectangle, clipped to the cell.
    void pad(V2 lo,V2 hi,float z,Mat mat) {
        const V2 origin{cell.x*CellSize,cell.y*CellSize};
        lo={std::max(lo.x,origin.x),std::max(lo.y,origin.y)};
        hi={std::min(hi.x,origin.x+CellSize),std::min(hi.y,origin.y+CellSize)};
        if (lo.x>=hi.x || lo.y>=hi.y) return;
        const float pitch=detail ? 32 : 12;
        const int nx=std::max(1,int(std::ceil((hi.x-lo.x)/pitch))),ny=std::max(1,int(std::ceil((hi.y-lo.y)/pitch)));
        const auto first=std::uint32_t(g.mesh.vertices.size());
        for (int j=0;j<=ny;++j) for (int i=0;i<=nx;++i) {
            const V2 p{lerp(lo.x,hi.x,float(i)/nx),lerp(lo.y,hi.y,float(j)/ny)};
            put({p,z},Up,worn(p,mat));
            if (!i || !j) continue;
            const auto c=first+std::uint32_t(j*(nx+1)+i),back=c-std::uint32_t(nx+1);
            g.face(back-1,back,c);
            g.face(back-1,c,c-1);
        }
    }

    static Mat worn(V2 p,Mat mat) {
        mat.color=tint(mat.color,1+.13f*(patchy(p,93)-.5f)+.10f*(patchy(p+V2{311,97},23)-.5f));
        return mat;
    }
};

// Cross slope to the right at one station, and the ground across it.
struct Section {
    Hit at;
    V2 side;
    float slope;
    explicit Section(float s):at(oval(s)),side(right(at.tangent.xy())),slope(std::tan(-at.bank)) {}
    float level(float u) const {
        if (u<=Shy) return Paving+climb(slope,std::min(u,-Inner));
        return std::max(Shelf,Paving+2*Oval::halfWidth*slope-.55f*(u-Shy));
    }
    float toe() const {return Shy+(Paving-Shelf+2*Oval::halfWidth*slope)/.55f;}
    V3 point(float u,float raise=0) const {return {at.p.xy()+side*u,level(u)+raise};}
    V3 across(float u) const { // The normal, as if the track went on level.
        constexpr float e=.4f;
        return unit(V3{-side*((level(u+e)-level(u-e))/(2*e)),1});
    }
};

// Offset of the fast line. Cars run up to the wall before and after a bend and down to its inner edge in the middle.
float fastLine(float s,const Section& here) {
    const float turning=sat((here.slope-Oval::straightSlope)/(Oval::bowSlope-Oval::straightSlope));
    return 6.2f-12.4f*smooth(0,1,turning)*(std::abs(wrapped(s))<turnOne() ? .85f : 1.f);
}

Mat racingSurface(float s,float u,const Section& here) {
    const V2 p=here.point(u).xy();
    Mat mat=Track::worn(p,u<Inner ? oldAsphalt : asphalt);
    if (u<Inner) return mat;
    const float line=fastLine(s,here),turning=sat(here.slope/Oval::turnSlope);
    // The groove is 4 m wide on a straight and takes in every line through a turn. The sun bleaches what lies above it.
    const float top=line+2+5.5f*turning;
    const float dark=smooth(line-3.4f,line-1.4f,u)*(1-smooth(top-.4f,top+2.2f,u))*(.64f+.14f*patchy(p,37));
    mat.color=mixColor(mat.color,0xc8c7c2,.8f*smooth(top+1,top+4.5f,u));
    mat.color=mixColor(mat.color,0x2c2e32,dark);
    // Crumbs of rubber collect above the line, against the wall. The shader reads them from the finish.
    const float crumbs=(.25f+.75f*turning)*smooth(line+2.4f,line+5.4f,u);
    if (crumbs>0) mat.rough=lerp(mat.rough,1.f,crumbs);
    return mat;
}

// Consecutive rows of the lap that belong to this cell, as a first and a last station. Cells own whole blocks
// of 16 metres at every detail, so tiles of different detail meet without a gap. The ground at offset u decides who owns one.
void ownRows(const Track& t,int split,float u,auto draw) {
    const int blocks=int(std::lround(lap()/16));
    const float block=lap()/float(blocks);
    int start=-1;
    for (int i=0;i<=blocks;++i) {
        const bool mine=i<blocks && t.owns(Section((float(i)+.5f)*block).point(u).xy());
        if (mine && start<0) start=i;
        if (mine || start<0) continue;
        draw(start*split,i*split,block/float(split));
        start=-1;
    }
}

void raceway(Track& t) {
    // Closer together on the round foot, and on both sides of every line of paint.
    constexpr float fine[]{-Apron,-18,-16,-14,-12.4f,-10.9f,-10.1f,-8.8f,-7.5f,-6.2f,-6,-4.7f,-3.4f,-2.2f,-2,-1,0,2,4,6.8f,8.4f,OuterWall+.05f};
    constexpr float middle[]{-Apron,-17,-14,-10.9f,-10.1f,-7.5f,-5,-2.5f,0,4,7,OuterWall+.05f},coarse[]{-Apron,-15,-10.9f,-10.1f,-5,0,5,OuterWall+.05f};
    const std::span<const float> across=t.detail==0 ? std::span<const float>(fine) : t.detail==1 ? middle : std::span<const float>(coarse);
    ownRows(t,t.detail==0 ? 4 : t.detail==1 ? 2 : 1,0,[&](int first,int last,float pitch) {
        auto loft=[&](std::size_t columns,auto vertex) {
            const auto base=std::uint32_t(t.g.mesh.vertices.size());
            for (int i=first;i<=last;++i) {
                const float s=float(i)*pitch;
                const Section here(s),after(s+1),before(s-1);
                for (std::size_t j=0;j<columns;++j) vertex(s,here,after,before,j);
            }
            const auto n=std::uint32_t(columns);
            for (std::uint32_t i=0;i<std::uint32_t(last-first);++i) for (std::uint32_t j=0;j+1<n;++j) {
                const std::uint32_t a=base+i*n+j;
                t.g.face(a,a+n,a+n+1);
                t.g.face(a,a+n+1,a+1);
            }
        };
        auto put=[&](const Section& here,const Section& after,const Section& before,float u,float raise,Mat mat) {
            constexpr float e=.4f;
            const float climb=(here.level(u+e)-here.level(u-e))/(2*e),along=(after.level(u)-before.level(u))*.5f;
            t.put(here.point(u,raise),unit(V3{-here.side*climb-here.at.tangent.xy()*along,1}),mat);
        };
        loft(across.size(),[&](float s,const Section& here,const Section& after,const Section& before,std::size_t j) {
            Mat mat=racingSurface(s,across[j],here);
            // The paver's lanes for the asphalt's shader, see laneMark() in NSRoadMesh.cpp. From 10 on nobody keeps to them.
            mat.glow=12+(across[j]-Inner)*.25f;
            mat.metal=s/128-2*std::floor(float(first)*pitch/256);
            put(here,after,before,across[j],t.lift(.004f),mat);
        });
        // The grass bank behind the wall.
        constexpr float fall[]{0,.12f,.5f,1};
        loft(std::size(fall),[&](float,const Section& here,const Section& after,const Section& before,std::size_t j) {
            const float u=lerp(Shy-.03f,here.toe(),fall[j]);
            put(here,after,before,u,.004f,MownGrass);
        });
        // Paint lies inside one column of the paving, so it cannot sink into the banking.
        auto line=[&](float u,float width,Mat mat) {
            loft(2,[&](float,const Section& here,const Section& after,const Section& before,std::size_t j) {
                put(here,after,before,u+(float(j)-.5f)*width,t.lift(.013f),mat);
            });
        };
        line(Inner-.32f,.16f,yellow);
        if (t.detail<2) line(Inner-.64f,.16f,yellow);
        line(9.1f,.14f,white);
    });
}

// A wall between two offsets that follows the lap. Cars touch the face at u, the wall's body lies beyond it.
void wall(Track& t,float from,float to,float u,float depth,float height,bool race) {
    constexpr float section=4;
    const int count=std::max(1,int(std::lround((to-from)/section)));
    const float pitch=(to-from)/float(count),toward=depth>0 ? 1.f : -1.f;
    for (int i=0;i<count;++i) {
        const float s0=from+float(i)*pitch,s1=s0+pitch;
        const Section a(s0),b(s1);
        const V3 p=a.point(u),q=b.point(u);
        if (!t.owns(((p+q)*.5f).xy())) continue;
        if (t.g.mesh.layout) {
            const V2 axis=(q-p).xy();
            const float base=std::min(p.z,q.z)-.25f;
            Geo row=t.g.local({((p+q)*.5f).xy(),base},heading(axis));
            row.fixture({len(axis),std::abs(depth)},std::max(p.z,q.z)+height-base,{0,.5f*depth,0});
            continue;
        }
        const V3 back0{a.side*depth,0},back1{b.side*depth,0};
        // Faces run toward the driver's side of the wall. Mirror them on the far side.
        auto face=[&](V3 v,V3 w,float lo,float hi,Mat mat,bool front) {
            if (front!=(toward>0)) std::swap(v,w);
            t.g.quad(v+Up*lo,w+Up*lo,w+Up*hi,v+Up*hi,mat,{pitch*.25f,(hi-lo)*.25f},{0,lo*.25f});
        };
        const V3 r=p+back0,v=q+back1;
        if (t.detail==2) face(p,q,-.1f,height,barrier,true);
        else {
            const V2 middle=((p+q)*.5f).xy();
            Mat foot=barrierFoot;
            foot.color=mixColor(foot.color,0x2c2d30,race ? .5f*smooth(.35f,.8f,patchy(middle,19)) : .1f);
            face(p,q,-.1f,.34f,foot,true);
            face(p,q,.34f,height-.42f,Track::worn(middle,barrier),true);
            face(p,q,height-.42f,height-.2f,race ? stripeTeal : yellow,true);
            face(p,q,height-.2f,height,barrier,true);
            // Upright joints between the cast sections.
            if (!t.detail) {
                const V3 off{a.side*(-toward*.004f),0},run{a.at.tangent.xy()*.03f,0};
                face(p+off-run,p+off+run,0,height,joint,true);
            }
        }
        const float sunk=race ? 0.f : -.1f;
        face(r,v,sunk,height,barrier,false);
        const V3 top=Up*height;
        if (toward>0) t.g.quad(p+top,q+top,v+top,r+top,barrier,{pitch*.25f,.12f});
        else t.g.quad(r+top,v+top,q+top,p+top,barrier,{pitch*.25f,.12f});
        if (from+lap()-to<1) continue;
        // Cap both ends of an open wall.
        if (i==0) toward>0 ? t.g.quad(r,p,p+top,r+top,barrier) : t.g.quad(p,r,r+top,p+top,barrier);
        if (i+1==count) toward>0 ? t.g.quad(q,v,v+top,q+top,barrier) : t.g.quad(v,q,q+top,v+top,barrier);
    }
}

void lettering(Track& t) {
    // Sponsors along the wall, read from the track.
    constexpr std::string_view names[]{"SALTGLASS","WAKEBELL AIR","HELIX","THREE LADLES","RIMEHOOK","VESPER","FATHOMFOLD","KITE"};
    constexpr float pitch=62;
    const int count=int(lap()/pitch);
    if (t.detail<2) for (int i=0;i<count;++i) {
        const Section here((float(i)+.5f)*lap()/float(count));
        const V3 p=here.point(OuterWall-.02f,.545f);
        if (!t.owns(p.xy())) continue;
        const Mat paint=i%3==1 ? Mat{0xa3322d,.45f} : i%3 ? Mat{0x15616b,.45f} : Mat{0x23262b,.45f};
        t.g.text(p,-here.at.tangent,Up,names[std::size_t(i)%std::size(names)],.36f,paint,.72f);
    }
    // The name on the infield grass, for the main stand and the air.
    const V2 name=from(80,-235);
    if (t.owns(name)) t.g.text({name,infield(name)+t.lift(.02f)},{1,0,0},{0,-1,0},"SABLE SPEEDWAY",36,letters,.66f);
}

// Across the lap at one station: the line, the grid and the marks in the pits.
void paint(Track& t) {
    const float raise=t.lift(.014f);
    // One strip between two offsets, in pieces short enough to follow the round foot of the banking.
    auto mark=[&](float s0,float s1,float u0,float u1,Mat mat,float height=0) {
        const Section a(s0),b(s1);
        if (!t.owns(oval((s0+s1)*.5f).p.xy()+a.side*((u0+u1)*.5f))) return;
        const int parts=std::max(1,int(std::ceil(u1-u0)));
        for (int i=0;i<parts;++i) {
            const float lo=lerp(u0,u1,float(i)/parts),hi=lerp(u0,u1,float(i+1)/parts);
            t.g.quad(a.point(lo,raise+height),b.point(lo,raise+height),b.point(hi,raise+height),a.point(hi,raise+height),mat);
        }
    };
    mark(-.6f,.6f,Inner,-Inner,white);
    if (t.detail==2) return;
    // Squares of the start line, three deep.
    constexpr float tile=.4f;
    for (int row=0;row<3;++row) for (int i=0;i<50;++i) if ((row+i)%2)
        mark(-.6f+tile*row,-.6f+tile*(row+1),Inner+tile*i,Inner+tile*(i+1),black,t.lift(.004f));

    // Grid boxes. Each car stands with its nose behind the bar.
    auto box=[&](float s,float u,Mat mat) {
        constexpr float half=1.35f,line=.14f;
        const float nose=s+2.8f;
        mark(nose,nose+line,u-half,u+half,mat);
        for (float side:{-1.f,1.f}) mark(nose-1.3f,nose,u+side*(half-line*.5f)-line*.5f,u+side*(half-line*.5f)+line*.5f,mat);
    };
    for (float s:{-4.f,-13.5f,-23.f,-32.5f}) {
        box(s,-3.5f,white);
        box(s-2,3.5f,white);
    }
    box(-44,-3.5f,yellow);

    // Pit boxes, numbered from the exit.
    const int boxes=int(std::lround((Pit::boxes.to-Pit::boxes.from)/Pit::boxPitch));
    for (int i=0;i<=boxes;++i) {
        const float s=Pit::boxes.from+Pit::boxPitch*float(i);
        mark(s-.08f,s+.08f,-28,-20.6f,yellow);
        if (i==boxes) continue;
        const Section here(s+Pit::boxPitch*.5f);
        mark(s+1.2f,s+Pit::boxPitch-1.2f,-22.0f,-21.86f,white);
        if (!t.owns(here.point(-25).xy())) continue;
        t.g.text(here.point(-25,raise),{here.side,0},here.at.tangent,std::to_string(boxes-i),2.2f,letters,.7f);
    }
    for (float s=Pit::lane.from;s<Pit::lane.to;s+=6) {
        const float end=std::min(s+6,Pit::lane.to);
        for (float u:{-28.f,-39.8f}) mark(s,end,u-.07f,u+.07f,white);
    }
    // Speed limit lines at both ends of the lane, with the limit on the ground.
    for (float s:{Pit::lane.from+2,Pit::lane.to-2}) mark(s-.25f,s+.25f,-39.8f,-28,yellow);
    const Section limit(Pit::lane.from+12);
    if (t.owns(limit.point(Pit::center).xy()))
        t.g.text(limit.point(Pit::center,raise),{limit.side,0},limit.at.tangent,"60",5,letters,.6f);
}

// Rubber from single cars: wheelspin on the grid and out of the pits, and slides through the turns.
void tireMarks(Track& t) {
    if (t.detail==2) return;
    auto pair=[&](float from,float to,float strength,auto path) {
        if (!t.owns(Section((from+to)*.5f).point(path(.5f)).xy())) return;
        const int rows=std::max(4,int((to-from)/3));
        for (float side:{-.8f,.8f}) {
            const auto first=std::uint32_t(t.g.mesh.vertices.size());
            for (int i=0;i<=rows;++i) {
                const float f=float(i)/rows,s=lerp(from,to,f),fade=strength*smooth(-.1f,.08f,f)*(1-smooth(.45f,1,f));
                const Section here(s);
                for (float edge:{-.11f,.11f}) {
                    const float u=path(f)+side+edge;
                    Mat mat=racingSurface(s,u,here);
                    mat.color=mixColor(mat.color,0x191a1c,fade);
                    mat.rough=.5f; // Beyond that the shader would strew crumbs on it.
                    t.put(here.point(u,t.lift(.018f)),here.across(u),mat);
                }
                if (!i) continue;
                const auto c=first+std::uint32_t(2*i);
                t.g.face(c-2,c,c+1);
                t.g.face(c-2,c+1,c-1);
            }
        }
    };
    for (float s:{-4.f,-13.5f,-23.f,-32.5f}) for (float side:{-1.f,1.f}) {
        const float rear=s-1.5f-(side>0 ? 2 : 0);
        pair(rear,rear+22+s*.2f,.85f,[&](float f) {return 3.5f*side+.35f*std::sin(5*f+s);});
    }
    Rng rng{77};
    for (int i=0;i<9;++i) {
        const float from=Pit::lane.to-10+rng.range(0,60),to=from+rng.range(40,75),drift=rng.range(-2,2.5f);
        pair(from,to,rng.range(.45f,.8f),[&](float f) {return laneOffset(lerp(from,to,f))+drift+1.5f*f*f;});
    }
    for (float s=Pit::boxes.from+4;s<Pit::boxes.to;s+=Pit::boxPitch) {
        const float to=s+rng.range(20,32),lane=rng.range(-35,-32.5f);
        pair(s,to,rng.range(.4f,.8f),[&](float f) {return lerp(-25.f,lane,smooth(.1f,.9f,f));});
    }
    for (int i=0;i<64;++i) {
        const float from=rng.range(0,lap()-90),to=from+rng.range(25,80);
        const float start=fastLine(from,Section(from))+rng.range(-1.5f,5),slip=rng.range(-1,4);
        pair(from,to,rng.range(.3f,.7f),[&](float f) {return std::clamp(start+slip*f*f,Inner+1.2f,OuterWall-1.1f);});
    }
}

void pits(Track& t) {
    constexpr float step=4;
    const int rows=int((PitOut-PitIn)/step);
    auto edges=[](float s) {
        const float c=laneOffset(s),wide=smooth(Pit::lane.from-18,Pit::lane.from,s)*smooth(Pit::lane.to+18,Pit::lane.to,s);
        return V2{lerp(c-Pit::halfWidth,-41.f,wide),std::min(-Apron+.02f,lerp(c+Pit::halfWidth,Pit::wall-.1f,wide))};
    };
    auto band=[&](float s0,float s1,V2 a,V2 b,Mat mat,float raise,bool wear) {
        const Section p(s0),q(s1);
        if (a.x>=a.y && b.x>=b.y) return;
        const int parts=t.detail ? 2 : 4;
        for (int i=0;i<parts;++i) {
            const auto first=std::uint32_t(t.g.mesh.vertices.size());
            for (auto [row,k]:{std::pair{0,i},{1,i},{1,i+1},{0,i+1}}) {
                const V2 span=row ? b : a;
                const V3 v=(row ? q : p).point(lerp(span.x,std::max(span.x,span.y),float(k)/parts),raise);
                Mat m=Track::worn(v.xy(),mat);
                if (wear) m.color=mixColor(m.color,0x3a3c40,.3f*float(k>0 && k<parts)*(.7f+.3f*patchy(v.xy(),13)));
                t.put(v,Up,m);
            }
            t.g.face(first,first+1,first+2);
            t.g.face(first,first+2,first+3);
        }
    };
    for (int i=0;i<rows;++i) {
        const float s0=PitIn+step*float(i),s1=s0+step,mid=(s0+s1)*.5f;
        const V2 a=edges(s0),b=edges(s1);
        // The lane ends in a straight joint at the pit wall's ends. The ramps are paved like the apron they run into.
        const bool lane=mid>Pit::lane.from && mid<Pit::lane.to;
        if (t.owns(Section(mid).point((a.x+a.y)*.5f).xy())) band(s0,s1,a,b,lane ? asphalt : oldAsphalt,t.lift(.006f),lane);
        if (t.owns(Section(mid).point(-25).xy()) && s0>=Pit::boxes.from-2 && s1<=Pit::boxes.to+2)
            band(s0,s1,{-27.8f,-22.2f},{-27.8f,-22.2f},concrete,t.lift(.010f),false);
        if (t.owns(Section(mid).point(-56).xy()) && s0>=PitApron.s.from-2 && s1<=PitApron.s.to+2)
            band(s0,s1,{PitApron.u.to,PitApron.u.from},{PitApron.u.to,PitApron.u.from},concrete,t.lift(.005f),false);
    }
}

// Turf on the level infield and its hill, a little below the paving. It is mown in bands that run around with the lap,
// and in straight ones across the middle. The floodlights still show on the outer bands.
void turf(Track& t) {
    constexpr float band=11,lane=16,middle=12*band; // Metres beyond the apron.
    const V2 origin{t.cell.x*CellSize,t.cell.y*CellSize};
    const bool hilly=len(cellCenter(t.cell.x,t.cell.y)-Hill::center)<Hill::foot+90;
    const int steps=hilly ? (t.detail==2 ? 8 : 16) : t.detail==2 ? 4 : 8;
    const float pitch=CellSize/float(steps),sunk=t.detail==2 ? -.10f : t.detail ? -.05f : -.02f;
    constexpr float reach=-5; // Tucked under the banking.
    std::vector<float> offset(std::size_t((steps+1)*(steps+1)));
    auto at=[&](int i,int j) {return origin+V2{float(i),float(j)}*pitch;};
    for (int j=0;j<=steps;++j) for (int i=0;i<=steps;++i) offset[std::size_t(j*(steps+1)+i)]=nearest(at(i,j)).offset;
    const float north=TunnelRoad-TunnelHalf,south=TunnelRoad+TunnelHalf;
    for (int j=0;j<steps;++j) for (int i=0;i<steps;++i) {
        const float u[]{offset[std::size_t(j*(steps+1)+i)],offset[std::size_t(j*(steps+1)+i+1)],
                        offset[std::size_t((j+1)*(steps+1)+i)],offset[std::size_t((j+1)*(steps+1)+i+1)]};
        const float near=*std::max_element(u,u+4),far=*std::min_element(u,u+4);
        if (far>=reach) continue;
        const V2 a=at(i,j),b=at(i+1,j+1);
        // Metres beyond the apron, taken between the corners. Neighbors cut their common edge at the same points.
        auto depth=[&](V2 p) {
            const V2 f=(p-a)/pitch;
            return -Apron-lerp(lerp(u[0],u[1],f.x),lerp(u[2],u[3],f.x),f.y);
        };
        auto mow=[&](bool light,auto... keep) {
            const auto whole=t.outline;
            (t.cut(keep),...);
            t.fill(sunk,[&](V2 p) {
                Mat mat=MownGrass;
                mat.color=tint(mixColor(mat.color,0x3d5c35,.5f),light ? 1.09f : .89f);
                mat.glow=(light ? 1.f : .85f)*(.2f+.35f*std::exp(-std::max(0.f,depth(p))/34));
                return mat;
            });
            t.outline=whole;
        };
        auto piece=[&](auto... keep) {
            t.outline={a,{b.x,a.y},b,{a.x,b.y}};
            if (near>reach) t.cut([](V2 p) {return reach-nearest(p).offset;});
            (t.cut(keep),...);
            for (float d=band*std::floor((-Apron-near)/band);d<std::min(middle,-Apron-far);d+=band)
                mow(int(std::lround(d/band))%2==0,[=](V2 p) {return depth(p)-d;},[=](V2 p) {return d+band-depth(p);});
            if (-Apron-far>middle) for (float x=a.x;x<b.x;x+=lane)
                mow(int(std::lround(x/lane))%2==0,[=](V2 p) {return depth(p)-middle;},[=](V2 p) {return p.x-x;},[=](V2 p) {return x+lane-p.x;});
        };
        // Leave the tunnel road's trench open.
        if (b.y<=north || a.y>=south || a.x>=TunnelEnd || b.x<=Portals.to) piece();
        else {
            piece([=](V2 p) {return north-p.y;});
            piece([=](V2 p) {return p.y-south;});
            piece([=](V2 p) {return p.y-north;},[=](V2 p) {return south-p.y;},[=](V2 p) {return p.x-TunnelEnd;});
            piece([=](V2 p) {return p.y-north;},[=](V2 p) {return south-p.y;},[=](V2 p) {return Portals.to-p.x;});
        }
    }
}

// Dark water between two rims of pale stone.
void lakes(Track& t) {
    constexpr Mat water{0x0d2432,.07f,.3f,0,Surface::Water},stone{0xa3a8a4,.5f,0,0,Surface::Concrete};
    constexpr float rim=1.5f;
    ownRows(t,t.detail==2 ? 1 : 2,LakeBank-20,[&](int first,int last,float pitch) {
        for (int i=first;i<last;++i) {
            const Section a(float(i)*pitch),b(float(i+1)*pitch);
            const float wide=lakeWidth(a.at.s),next=lakeWidth(b.at.s);
            if (wide+next<=0) continue;
            auto strip=[&](float a0,float a1,float b0,float b1,float raise,Mat mat) {
                t.outline={a.point(a0).xy(),b.point(b0).xy(),b.point(b1).xy(),a.point(a1).xy()};
                t.fill(raise,[&](V2) {return mat;});
            };
            strip(LakeBank,LakeBank-wide,LakeBank,LakeBank-next,t.lift(.004f),water);
            strip(LakeBank+rim,LakeBank,LakeBank+rim,LakeBank,t.lift(.006f),stone);
            strip(LakeBank-wide,LakeBank-wide-rim,LakeBank-next,LakeBank-next-rim,t.lift(.006f),stone);
        }
    });
}

// Paved yards on both sides of the oval.
void yards(Track& t) {
    const float inside=Paving+t.lift(.007f),outside=Shelf+t.lift(.006f);
    auto site=[&](const Site& where,float z,Mat mat) {
        t.pad(where.center-where.half,where.center+where.half,z,mat);
    };
    site(Paddock,inside,oldAsphalt);
    t.pad({Tower.center.x-19,Paddock.center.y+Paddock.half.y},Tower.center+V2{19,19},inside,concrete);
    const V2 lane=Gates[3];
    t.pad({Hologram.x+6.15f,lane.y-7},{Paddock.center.x-Paddock.half.x,lane.y+7},inside-t.lift(.001f),oldAsphalt);
    for (const Site& park:Parking) site(park,outside,oldAsphalt);
    for (const Site& ground:Grounds) site(ground,outside,oldAsphalt);
    for (int i:{0,1}) t.pad({Gates[std::size_t(i)].x-7,SouthRoad+10.15f},{Gates[std::size_t(i)].x+7,Parking[0].center.y-Parking[0].half.y},outside,oldAsphalt);
    t.pad({WestRoad+10.15f,Gates[2].y-7},{Parking[1].center.x-Parking[1].half.x,Gates[2].y+7},outside,oldAsphalt);

    // The plaza inside its ring street.
    if (len(cellCenter(t.cell.x,t.cell.y)-Hologram)<160) {
        const V2 origin{t.cell.x*CellSize,t.cell.y*CellSize};
        auto ring=[&](float r0,float r1,Mat mat,float raise) {
            const int sides=t.detail==2 ? 24 : 48;
            for (int i=0;i<sides;++i) {
                const V2 a=dir(Tau*float(i)/sides),b=dir(Tau*float(i+1)/sides);
                t.outline={Hologram+a*r0,Hologram+a*r1,Hologram+b*r1,Hologram+b*r0};
                t.cut([=](V2 p) {return p.x-origin.x;});
                t.cut([=](V2 p) {return origin.x+CellSize-p.x;});
                t.cut([=](V2 p) {return p.y-origin.y;});
                t.cut([=](V2 p) {return origin.y+CellSize-p.y;});
                t.fill(raise,[&](V2 p) {return Track::worn(p,mat);});
            }
        };
        constexpr float bands[]{0,14,27,41,55,68.5f};
        for (int i=0;i<5;++i) ring(bands[i],bands[i+1],i%2 ? concrete : Mat{0x5d6164,.5f,0,0,Surface::Concrete},t.lift(.007f));
    }

    // Promenade and forecourt of the main stand, from the foot of the grass bank to Grandstand Road.
    constexpr int rows=40,columns=6;
    constexpr float step=(MainStand.s.to-MainStand.s.from)/rows;
    for (int i=0;i<rows;++i) for (int j=0;j<columns;++j) {
        auto at=[&](int row,int column) {
            const Section here(MainStand.s.from+step*float(row));
            const float near=here.toe()+.3f,far=(SouthRoad-10.15f-here.at.p.y)/here.side.y;
            return here.at.p.xy()+here.side*lerp(near,far,float(column)/columns);
        };
        const V2 p[]{at(i,j),at(i+1,j),at(i+1,j+1),at(i,j+1)};
        if (!t.owns((p[0]+p[2])*.5f)) continue;
        const auto first=std::uint32_t(t.g.mesh.vertices.size());
        for (V2 q:p) t.put({q,outside},Up,Track::worn(q,concrete));
        t.g.face(first,first+1,first+2);
        t.g.face(first,first+2,first+3);
    }
}

// Paving, kerbs, run-off and gravel along the infield circuit.
void circuitRoad(Track& t) {
    const auto& rows=shoulders();
    const int stride=t.detail==2 ? 2 : 1,last=int(rows.size())-1;
    for (int i=0;i<last;i+=stride) {
        const Shoulder& a=rows[std::size_t(i)];
        const Shoulder& b=rows[std::size_t(std::min(i+stride,last))];
        const V2 middle=((a.p+b.p)*.5f).xy();
        // Pairs of rows stay together, as the far detail draws them in one piece.
        if (!t.owns(rows[std::size_t(std::min(i/2*2+1,last))].p.xy())) continue;
        const float gap=nearest(middle).offset+Apron;
        if (gap>8) continue;
        auto strip=[&](float a0,float a1,float b0,float b1,float raise,auto finish) {
            t.outline={a.p.xy()+a.side*a0,b.p.xy()+b.side*b0,b.p.xy()+b.side*b1,a.p.xy()+a.side*a1};
            // The oval's own apron carries on from here.
            if (gap>-32) t.cut([](V2 p) {return -Apron+.03f-nearest(p).offset;});
            t.fill(raise,finish);
        };
        auto plain=[](Mat mat) {return [mat](V2) {return mat;};};
        const float line=clamp((a.bend+b.bend)*42,-3.4f,3.4f);
        auto pavement=[&](V2 p) {
            Mat mat=Track::worn(p,asphalt);
            const float across=dot(p-middle,a.side)-line;
            mat.color=mixColor(mat.color,0x34363b,.42f*std::exp(-across*across/4.5f)*(.8f+.2f*patchy(p,29)));
            return mat;
        };
        constexpr float half=CircuitHalfWidth;
        const int columns=t.detail==0 ? 6 : t.detail==1 ? 3 : 1;
        for (int k=0;k<columns;++k) {
            const float lo=lerp(-half,half,float(k)/columns),hi=lerp(-half,half,float(k+1)/columns);
            strip(lo,hi,lo,hi,t.lift(.008f),pavement);
        }
        for (int which:{0,1}) {
            const float sign=which ? 1.f : -1.f;
            const std::size_t w=std::size_t(which);
            auto beside=[&](float a0,float a1,float b0,float b1,float raise,auto finish) {
                if (a1-a0<.05f && b1-b0<.05f) return;
                strip(sign*(half+a0),sign*(half+a1),sign*(half+b0),sign*(half+b1),raise,finish);
            };
            beside(0,a.runoff[w],0,b.runoff[w],t.lift(.005f),[](V2 p) {return Track::worn(p,runoff);});
            beside(a.runoff[w],a.runoff[w]+a.gravel[w],b.runoff[w],b.runoff[w]+b.gravel[w],t.lift(.004f),[](V2 p) {
                Mat mat=gravel;
                mat.color=tint(mat.color,.88f+.24f*patchy(p,6));
                return mat;
            });
            if (t.detail==2) continue;
            strip(sign*(half-.28f),sign*(half-.13f),sign*(half-.28f),sign*(half-.13f),t.lift(.014f),plain(white));
            if (a.kerb[w]<.1f && b.kerb[w]<.1f) continue;
            // Painted blocks about a metre and a half long. They slope up away from the road.
            const int blocks=std::max(1,int(std::lround((b.s-a.s)/1.5f)));
            for (int k=0;k<blocks;++k) {
                const float f=float(k)/blocks,h=float(k+1)/blocks;
                const V2 p=lerp(a.p.xy(),b.p.xy(),f),q=lerp(a.p.xy(),b.p.xy(),h);
                const V2 n=lerp(a.side,b.side,f)*sign,m=lerp(a.side,b.side,h)*sign;
                const float reach=half+std::max(.3f,lerp(a.kerb[w],b.kerb[w],(f+h)*.5f));
                if (gap>-32 && nearest(p+n*reach).offset>-Apron) continue;
                const Mat mat=int(std::floor((a.s+(b.s-a.s)*(f+h)*.5f)/1.5f))%2 ? red : white;
                auto level=[&](V2 v,float raise) {return V3{v,infield(v)+raise};};
                V3 c0=level(p+n*(half-.08f),t.lift(.012f)),c1=level(q+m*(half-.08f),t.lift(.012f));
                V3 c2=level(q+m*reach,t.lift(.012f)+.03f),c3=level(p+n*reach,t.lift(.012f)+.03f);
                V3 c4=c2-Up*.06f,c5=c3-Up*.06f;
                if (which) {
                    t.g.quad(c0,c1,c2,c3,mat);
                    if (!t.detail) t.g.quad(c3,c2,c4,c5,mat);
                } else {
                    t.g.quad(c1,c0,c3,c2,mat);
                    if (!t.detail) t.g.quad(c2,c3,c5,c4,mat);
                }
            }
        }
    }
}

// Four old tires on a pole, bolted through to their neighbors.
void stack(Geo g,RGB color,int detail) {
    const Mat skin=rubber(color);
    const int sides=detail ? 5 : 7,rings=detail ? 2 : 9;
    const auto first=std::uint32_t(g.mesh.vertices.size());
    for (int j=0;j<rings;++j) {
        const float z=1.0f*float(j)/float(rings-1),radius=j%2 && !detail ? .33f : .27f;
        for (int i=0;i<=sides;++i) {
            const V2 d=dir(Tau*float(i)/sides);
            const float tilt=detail || j==0 || j+1==rings ? 0.f : j%2 ? 0.f : .35f;
            g.vertex({d*radius,z},unit(V3{d,tilt}),{float(i)/sides*2,z*2},skin);
            if (!i || !j) continue;
            const auto c=first+std::uint32_t(j*(sides+1)+i),below=c-std::uint32_t(sides+1);
            g.face(below-1,below,c);
            g.face(below-1,c,c-1);
        }
    }
    const auto top=g.vertex({0,0,.93f},Up,{.5f,.5f},rubber(0x0c0d0f));
    for (int i=0;i<sides;++i) g.face(top,first+std::uint32_t((rings-1)*(sides+1)+i),first+std::uint32_t((rings-1)*(sides+1)+i+1));
}

// Whether a point beside row i is clear of the oval and every other part of the circuit.
bool clearGround(V2 p,float s) {
    if (nearest(p).offset>-Apron-5 || len(p-Hologram)<90) return false;
    for (const Shoulder& row:shoulders())
        if (std::abs(row.s-s)>45 && len2(p-row.p.xy())<15*15) return false;
    return true;
}

void tireWalls(Track& t) {
    const auto& rows=shoulders();
    constexpr float pitch=.66f,depth=.7f;
    for (int which:{0,1}) for (std::size_t i=0;i+1<rows.size();++i) {
        const Shoulder &a=rows[i],&b=rows[i+1];
        const std::size_t w=std::size_t(which);
        if (a.gravel[w]<7 || b.gravel[w]<7) continue;
        const float sign=which ? 1.f : -1.f;
        auto foot=[&](const Shoulder& row) {return row.p.xy()+row.side*(sign*(CircuitHalfWidth+row.runoff[w]+row.gravel[w]+.6f));};
        const V2 p=foot(a),q=foot(b),middle=(p+q)*.5f;
        if (!t.owns(middle) || !clearGround(p,a.s) || !clearGround(q,b.s)) continue;
        const float length=len(q-p);
        Geo row=t.g.local({middle,infield(middle)-.05f},heading(q-p));
        if (row.fixture({length+.04f,depth},1.05f)) continue;
        if (t.detail==2) {
            row.box({0,0,.5f},{length+.04f,depth*.85f,1},rubber(0x24262a));
            continue;
        }
        const int count=std::max(1,int(std::lround(length/pitch)));
        for (int k=0;k<count;++k) {
            // Blocks of six run through white, teal and plain rubber.
            const int block=int(std::floor((a.s+(b.s-a.s)*(float(k)+.5f)/count)/4));
            const RGB color=block%3==0 ? 0xd9d9d3 : block%3==1 ? 0x1c7f88 : 0x24262a;
            stack(row.local({(float(k)+.5f)/float(count)*length-length*.5f,0,.02f}),color,t.detail);
        }
    }
}

// A marshal's shelter behind a block of concrete, with a light panel turned toward the traffic.
void marshalPost(Tile& out,Geo g,int number,int detail) {
    solidBox(g,{.2f,0,.5f},{3.4f,.45f,1},barrier);
    if (g.mesh.layout) return;
    constexpr Mat frame=steel(0x3b4148,.45f),orange{0xe0692a,.45f,.1f};
    g.box({.2f,-.235f,.62f},{3.4f,.02f,.3f},orange);
    const float back=1.9f;
    for (float x:{-1.2f,1.4f}) for (float y:{.55f,back}) g.box({x,y,1.15f},{.07f,.07f,2.3f},frame);
    g.box({.1f,1.2f,2.34f},{3,1.8f,.09f},orange);
    g.box({.1f,back,.95f},{2.6f,.05f,1.3f},steel(0x79828a,.5f));
    if (detail<2) g.text({.1f,.29f,2.34f},{1,0,0},Up,"POST "+std::to_string(number),.2f,letters,.62f);
    // The panel hangs on its own mast, clear of the roof.
    g.tube({-2,.3f,0},{-2,.3f,2.9f},.06f,frame,detail ? 5 : 8);
    Geo panel=g.local({-2,.3f,2.75f},.35f);
    panel.box({0,0,0},{.12f,1.3f,.95f},steel(0x14171b,.5f));
    panel.quad({-.07f,.56f,-.39f},{-.07f,-.56f,-.39f},{-.07f,-.56f,.39f},{-.07f,.56f,.39f},lit(0x2bd96b,2.4f));
    if (!detail) out.lights.push_back({panel.frame.point({-.5f,0,0}),0x2bd96b,7,240});
}

void besideTheRoad(Tile& out,Track& t) {
    // Posts beside the inner edge of the turns and at the circuit's corners.
    int number=1;
    const float lead=turnOne(),end=turnTwo();
    for (float s:{lead+90,(lead+end)*.5f,end-90,lap()-end+90,lap()-(lead+end)*.5f,lap()-lead-90}) {
        const Section here(s);
        const V2 p=here.point(-21).xy();
        // The driver comes from behind, so the block faces outward and the panel looks back along the track.
        if (t.owns(p)) marshalPost(out,t.g.local({p,Paving},heading(here.at.tangent.xy())+Pi),number,t.detail);
        ++number;
    }
    const auto& rows=shoulders();
    for (int corner:{1,3,7,10}) {
        const V2 apex=Corners[std::size_t(corner)].p;
        const auto row=std::min_element(rows.begin(),rows.end(),[&](const Shoulder& a,const Shoulder& b) {
            return len2(a.p.xy()-apex)<len2(b.p.xy()-apex);
        });
        // Behind the tire wall, just before the corner.
        const auto before=std::find_if(rows.begin(),rows.end(),[&](const Shoulder& a) {return a.s>row->s-24;});
        const std::size_t outside=row->bend<0;
        const float sign=outside ? 1.f : -1.f;
        const V2 p=before->p.xy()+before->side*(sign*(CircuitHalfWidth+before->runoff[outside]+before->gravel[outside]+5));
        if (t.owns(p) && clearGround(p,before->s))
            marshalPost(out,t.g.local({p,infield(p)},heading(right(before->side))+(sign>0 ? Pi : 0)+Pi),number,t.detail);
        ++number;
        if (t.g.mesh.fixturesOnly() || t.detail==2) continue;

        // Foam boards count down the braking distance.
        for (int metres:{150,100,50}) {
            const auto at=std::find_if(rows.begin(),rows.end(),[&](const Shoulder& a) {return a.s>row->s-12-float(metres);});
            const V2 q=at->p.xy()+at->side*(sign*(CircuitHalfWidth+2.4f+at->runoff[outside]));
            if (!t.owns(q) || nearest(q).offset>-Apron-1) continue;
            Geo board=t.g.local({q,infield(q)},heading(-right(at->side)));
            for (float y:{-.4f,.4f}) board.box({0,y,.35f},{.05f,.05f,.7f},steel(0x59616a));
            board.box({0,0,1.2f},{.07f,1.15f,1.05f},boardFace);
            board.text({-.042f,0,1.2f},{0,1,0},Up,std::to_string(metres),.5f,{0x17191d,.5f},.68f);
        }
    }
}

} // namespace

void speedwayGeometry(Tile& out,const Cell& cell,int detail) {
    const V2 middle=cellCenter(cell.x,cell.y),margin{CellSize,CellSize};
    if (middle.x<Low.x-margin.x || middle.x>High.x+margin.x || middle.y<Low.y-margin.y || middle.y>High.y+margin.y) return;
    Track t{{out.mesh},cell,detail};
    wall(t,0,lap(),OuterWall,WallDepth,WallHeight,true);
    wall(t,turnTwo()+40,lap()+JoinCircuit-190,InnerWall,-.4f,1.05f,false);
    wall(t,Pit::walls.from,Pit::walls.to,Pit::wall+.2f,-.4f,1.1f,false);
    tireWalls(t);
    besideTheRoad(out,t);
    if (t.g.mesh.fixturesOnly()) return;
    turf(t);
    lakes(t);
    yards(t);
    raceway(t);
    pits(t);
    circuitRoad(t);
    paint(t);
    tireMarks(t);
    lettering(t);
}
} // namespace night
