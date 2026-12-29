#include "NSDockLife.h"
#include "NSGame.h"
#include <atomic>
#include <future>
#include <initializer_list>
#include <map>
#include <set>
#include <thread>

namespace night {
namespace {

// A section carries the fabric up to the next seam. Share the normal across a
// change of cloth, but split the vertices so tape and cuffs have crisp edges.
struct Seam {
    V3 center;
    float depth,width;
    Mat cloth;
    float sideDrop=0;
};

void tailor(Geo g,int sides,std::initializer_list<Seam> cut) {
    const int count=int(cut.size());
    const Seam* rows=cut.begin();
    for (int i=0;i<sides;++i) {
        V2 d=dir(Tau*i/sides);
        const float fullness=sides<6 ? .32f : .105f;
        V2 r{d.x*(1+fullness*d.y*d.y),d.y*(1+fullness*d.x*d.x)};
        auto point=[&](int j) {
            const Seam& s=rows[j];
            return s.center+V3{s.depth*r.x,s.width*r.y,-s.sideDrop*d.y*d.y};
        };
        for (int j=0;j<count;++j) {
            const Seam& s=rows[j];
            V3 rise=point(std::min(j+1,count-1))-point(std::max(0,j-1));
            V3 n=cross({-d.y*s.depth,d.x*s.width,-2*s.sideDrop*d.y*d.x},rise);
            V2 uv{float(i)/sides,float(j)/(count-1)};
            if (j) g.vertex(point(j),n,uv,rows[j-1].cloth);
            if (j+1<count) g.vertex(point(j),n,uv,s.cloth);
        }
    }
    const int stride=2*(count-1);
    const auto base=static_cast<unsigned>(g.mesh.vertices.size())-stride*sides;
    for (int i=0;i<sides;++i) {
        auto a=base+i*stride,b=base+((i+1)%sides)*stride;
        for (int j=0;j<stride;j+=2) {
            g.face(a+j,b+j,b+j+1);
            g.face(a+j,b+j+1,a+j+1);
        }
    }
    for (int j:{0,count-1}) {
        const auto rim=static_cast<unsigned>(g.mesh.vertices.size());
        const V3 normal=unit(j ? g.frame.z : -g.frame.z);
        for (int i=0;i<sides;++i) {
            const V3 p=g.mesh.vertices[base+i*stride+(j ? stride-1 : 0)].p;
            g.mesh.vertices.push_back({p,normal,{},rows[j].cloth});
            if (i>=2) g.face(rim,rim+i-(j!=0),rim+i-(j==0));
        }
    }
}

constexpr Mat leather{0x22212a,.39f,.09f}, sole{0x141621,.78f};
constexpr Mat knit{0x252932,.88f}, visor{0x172e40,.14f,.46f,.08f};

void boot(Geo g,int lod,Mat trim) {
    if (!lod) {
        tailor(g,8,{{{.055f,0,0},.142f,.058f,sole},{{.055f,0,.029f},.146f,.061f,leather},
                    {{.054f,0,.072f},.142f,.061f,leather},{{.013f,0,.102f},.095f,.056f,leather},
                    {{-.006f,0,.137f},.068f,.052f,leather},{{-.008f,0,.183f},.063f,.054f,knit}});
        g.quad({-.085f,.014f,.103f},{-.085f,-.014f,.103f},
               {-.074f,-.014f,.181f},{-.074f,.014f,.181f},trim);
        g.quad({.102f,-.027f,.106f},{.102f,.027f,.106f},
               {.066f,.025f,.134f},{.066f,-.025f,.134f},knit);
    } else if (lod==1) {
        tailor(g,5,{{{.051f,0,0},.167f,.068f,sole},{{.05f,0,.083f},.157f,.068f,leather},
                    {{0,0,.174f},.081f,.064f,leather}});
    } else g.box({.054f,0,.06f},{.286f,.119f,.12f},leather);
}

void shadow(Geo g,float lift) {
    V3 center{.045f,0,.024f}; // Over the joints of the paving.
    const Mat shade{0x05040c,1,0,.9f*(1-sat(lift/.14f)),Surface::Shade};
    auto k=g.vertex(center,Up,{},shade);
    for (unsigned i=0;i<8;++i) {
        V2 d=dir(Tau*i/8);
        g.vertex(center+V3{.285f*d.x,.18f*d.y,0},Up,{},{0x05040c,1,0,0,Surface::Shade});
        g.face(k,k+1+i,k+1+(i+1)%8);
    }
}

// The supporting sole travels back exactly as fast as the body advances.
// The other leg clears the pavement, then reaches forward for heel strike. Returns hip, knee, ankle and toe.
std::array<V3,4> leg(Geo g,int lod,V3 pelvis,float side,float cycle,float pace,float stance,float pivot,Mat cloth,Mat trim,
         bool pockets,bool seated,const auto& footing) {
    float t=cycle+(side>0 ? .5f : 0.f);
    t-=std::floor(t);
    float swing=sat((t-.54f)/.46f);
    float stride=.3294f-1.22f*t+1.22f*smooth(0,1,swing);
    float lift=std::sin(Pi*swing)*pace;
    V3 foot{lerp(-stance*.083f*side,stride,pace),side*lerp(.123f,.091f,pace),.124f*lift};
    float yaw=side*lerp(.19f+.09f*side*stance,.085f,pace);
    if (seated) foot={.40f+.05f*side*stance,.14f*side,0};
    // Turn in two steps. Rotate the resting foot back by the body's turn
    // so it stays planted while the other boot lifts and changes heading.
    if (pivot!=0) {
        const float angle=std::copysign(Pi*.5f,pivot);
        const float step=sat(2*std::abs(pivot)-(pivot*side>0 ? 0.f : 1.f));
        const float relative=angle*(smooth(0,1,step)-smooth(0,1,std::abs(pivot)));
        foot=rotateZ(foot,relative);
        foot.z+=.072f*std::sin(Pi*step);
        yaw+=relative;
    }
    const Frame floor=footing(foot.xy(),yaw);
    const Frame shoe=floor.compose(pose(Up*foot.z,0,-lift*(.36f-.37f*swing)));
    boot(g.local(shoe),lod,trim);
    if (lod<2) shadow(g.local(floor),foot.z);
    // Solve both links in body space. The knee folds forward even on a short stride.
    const V3 ankle=shoe.point({0,0,.104f}),toe=shoe.point({.14f,0,.03f});
    const V3 hip=pelvis+V3{0,.095f*side,0};
    const V3 axis=hip-ankle;
    const V3 bend=unit(V3{axis.z,0,-axis.x});
    const V3 knee=(hip+ankle)*.5f+bend*std::sqrt(std::max(0.f,.431f*.431f-.25f*len2(axis)));
    if (!lod) {
        const V3 calf=lerp(ankle,knee,.63f)-V3{.014f,0,0};
        tailor(g,6,{{ankle,.057f,.052f,knit},{lerp(ankle,knee,.18f),.072f,.068f,trim},
                    {lerp(ankle,knee,.23f),.074f,.071f,cloth},{lerp(ankle,knee,.31f),.065f,.064f,cloth},
                    {calf,.084f,.078f,cloth},{knee,.071f,.069f,cloth},
                    {lerp(knee,hip,.58f),.102f,.093f,cloth},{hip+Up*.04f,.088f,.09f,cloth}}); // Slim enough for the jacket.
        if (!pockets) return {hip,knee,ankle,toe};
        V3 pocket=lerp(knee,hip,.54f)+V3{0,side*.078f,0};
        Geo flap=g.local(pocket,0,heading({hip.z-knee.z,knee.x-hip.x}));
        flap.box({},{.121f,.029f,.146f},{tint(cloth.color,.78f),.68f});
        flap.quad({.062f*side,.018f*side,.043f},{-.062f*side,.018f*side,.028f},
                  {-.062f*side,.016f*side,.074f},{.062f*side,.016f*side,.074f},cloth);
    } else if (lod==1) {
        tailor(g,5,{{ankle,.077f,.073f,cloth},{knee,.087f,.078f,cloth},
                    {lerp(knee,hip,.63f),.096f,.086f,cloth},{hip,.091f,.087f,cloth}});
    } else {
        tailor(g,4,{{ankle,.084f,.076f,cloth},{knee,.091f,.083f,cloth},
                    {hip,.097f,.095f,cloth}});
    }
    return {hip,knee,ankle,toe};
}

void courierHelmet(Geo g,Mat shell) {
    // The seal follows the brow and sweeps up to the two visor pivots.
    tailor(g,12,{{{.024f,0,-.126f},.084f,.073f,knit},{{.024f,0,-.106f},.119f,.094f,shell,-.009f},
                 {{.022f,0,-.066f},.132f,.108f,leather,-.038f},
                 {{.017f,0,-.056f},.133f,.11f,visor,-.037f},
                 {{.008f,0,.039f},.135f,.113f,leather,.004f},
                 {{.006f,0,.048f},.137f,.114f,shell,.003f},
                 {{-.009f,0,.098f},.115f,.101f,shell},{{-.016f,0,.137f},.064f,.063f,shell},
                 {{-.018f,0,.144f},.028f,.026f,shell}});
    for (float s:{-1.f,1.f}) {
        g.tube({-.008f,.102f*s,.014f},{-.008f,.117f*s,.014f},.032f,leather,6);
        g.tube({-.008f,.116f*s,.014f},{-.008f,.12f*s,.014f},.015f,steel(),4);
        Geo vent=g.local({.147f,.023f*s,-.087f},s*.29f,-.33f);
        vent.quad({0,-.014f,-.008f},{0,.014f,-.008f},{0,.018f,.008f},{0,-.018f,.008f},knit);
    }
    g.quad({-.123f,.037f,.052f},{-.132f,0,.052f},{-.129f,0,.066f},{-.12f,.037f,.066f},tape);
    g.quad({-.132f,0,.052f},{-.123f,-.037f,.052f},{-.12f,-.037f,.066f},{-.129f,0,.066f},tape);
}

// A head close up is modeled once per hairstyle. Every wearer brings the colors.
struct Likeness {
    enum Cloth {Skin,Hair,Crown,White,Iris,Lips};
    struct Dab {int cloth=Skin,into=Skin; float mix=0,shade=1;};
    struct Point {V3 p,n; Dab dab;};
    std::vector<Point> points;
    std::vector<std::uint32_t> faces;

    // Columns run toward the wearer's left, rows up. Neighbors share their points, so the cloth stays smooth.
    void sheet(int across,int up,bool ring,const auto& place,const auto& paint) {
        const auto base=std::uint32_t(points.size());
        const auto at=[&](int i,int j) {return place(ring ? (i+across)%across : clamp(i,0,across-1),clamp(j,0,up-1));};
        for (int j=0;j<up;++j) for (int i=0;i<across;++i)
            points.push_back({at(i,j),unit(cross(at(i+1,j)-at(i-1,j),at(i,j+1)-at(i,j-1))),paint(i,j)});
        for (int j=0;j+1<up;++j) for (int i=0;i<across-(ring ? 0 : 1);++i) {
            const auto a=base+std::uint32_t(j*across+i),b=base+std::uint32_t(j*across+(i+1)%across),row=std::uint32_t(across);
            faces.insert(faces.end(),{a,b,b+row,a,b+row,a+row});
        }
    }
    // Closes the first or the last row of a sheet that was just made.
    void close(int across,bool ring,V3 tip,V3 normal,bool top) {
        const auto end=std::uint32_t(points.size()),first=top ? end-std::uint32_t(across) : 0u;
        points.push_back({tip,normal,points[first].dab});
        for (int i=0;i<across-(ring ? 0 : 1);++i) {
            const auto a=first+std::uint32_t(i),b=first+std::uint32_t((i+1)%across);
            if (top) faces.insert(faces.end(),{a,b,end});
            else faces.insert(faces.end(),{b,a,end});
        }
    }
    void wear(Geo g,std::span<const Mat> cloths) const {
        const auto base=std::uint32_t(g.mesh.vertices.size());
        for (const Point& at:points) {
            Mat m=cloths[std::size_t(at.dab.cloth)];
            m.color=tint(mixColor(m.color,cloths[std::size_t(at.dab.into)].color,at.dab.mix),at.dab.shade);
            g.vertex(at.p,at.n,{},m);
        }
        for (std::size_t i=0;i<faces.size();i+=3) g.face(base+faces[i],base+faces[i+1],base+faces[i+2]);
    }
};

float curve(std::initializer_list<V2> knots,float at) {
    const V2* b=knots.begin()+1;
    while (b+1!=knots.end() && at>b->x) ++b;
    return lerp(b[-1].y,b->y,smooth(b[-1].x,b->x,at)*.35f+.65f*sat((at-b[-1].x)/(b->x-b[-1].x)));
}

float hump(float x,float width) {return std::exp(-x*x/(width*width));}

// Forehead, brow, nose, lips and chin. Around is 0 in front and grows toward the left ear.
V3 skull(float around,float z,float slim) {
    const float front=curve({{-.121f,.084f},{-.112f,.093f},{-.1f,.096f},{-.082f,.0905f},{-.07f,.0925f},{-.06f,.095f},{-.048f,.094f},{-.018f,.092f},
                             {.002f,.09f},{.018f,.096f},{.045f,.097f},{.07f,.091f},{.1f,.07f},{.12f,.035f},{.128f,0}},z);
    const float back=curve({{-.121f,.036f},{-.112f,.012f},{-.1f,-.01f},{-.082f,-.035f},{-.06f,-.062f},{-.033f,-.082f},{.002f,-.097f},{.045f,-.104f},
                            {.07f,-.102f},{.1f,-.085f},{.12f,-.06f},{.128f,-.03f}},z);
    const float width=curve({{-.121f,.018f},{-.112f,.034f},{-.1f,.046f},{-.082f,.056f},{-.06f,.063f},{-.033f,.07f},{.002f,.0735f},{.045f,.0755f},
                             {.07f,.072f},{.1f,.056f},{.12f,.032f},{.128f,.01f}},z)*(1-slim*smooth(-.02f,-.095f,z));
    const V2 d=dir(around),r{std::copysign(std::pow(std::abs(d.x),.86f),d.x),std::copysign(std::pow(std::abs(d.y),.86f),d.y)};
    V3 p{.5f*(front+back)+.5f*(front-back)*r.x,width*r.y,z};
    if (d.x<=0) return p;
    const float side=std::abs(p.y);
    p.x+=curve({{-.054f,0},{-.044f,.007f},{-.034f,.023f},{-.018f,.0145f},{.002f,.0065f},{.02f,0}},z)*hump(side,curve({{-.04f,.0125f},{.004f,.0075f}},z));
    p.x-=.0075f*hump(side-.0315f,.0145f)*hump(z-.002f,.0125f);
    p.x+=.003f*hump(side-.03f,.02f)*hump(z-.02f,.008f)+.0035f*hump(side-.046f,.016f)*hump(z+.024f,.014f);
    p.x+=.003f*hump(side,.02f)*hump(z+.061f,.009f);
    return p;
}

Likeness modeled(int style) {
    using L=Likeness;
    Likeness out;
    const float slim=style==3 ? .17f : .03f;
    const auto angle=[](std::span<const float> half,int i) {
        const int n=int(half.size());
        return radians(i<n ? half[std::size_t(i)] : -half[std::size_t(2*n-1-i-1)]);
    };
    constexpr float columns[]{0,7,14,21,29,38,50,66,90,125,180},rows[]{-.121f,-.112f,-.1f,-.086f,-.074f,-.062f,-.052f,-.043f,-.034f,-.018f,.002f,.019f,.042f,.072f};
    constexpr int Around=20,Rows=int(std::size(rows));
    // Under the hair the skin stays a little back.
    const auto face=[&](int i,int j) {
        const float around=angle(columns,i),in=std::abs(around)>2 ? .92f : 1.f;
        const V3 p=skull(around,rows[j],slim);
        return V3{p.x*in,p.y*in,p.z};
    };
    out.sheet(Around,Rows,true,face,[&](int i,int j) {
        const V3 p=face(i,j);
        const float side=std::abs(p.y),front=p.x>0 ? 1.f : 0.f;
        L::Dab dab{L::Skin,L::Lips,front*(.16f*hump(side-.044f,.018f)*hump(p.z+.03f,.018f)+.14f*hump(side,.012f)*hump(p.z+.034f,.008f))};
        dab.shade=1-front*(.24f*hump(side-.0315f,.016f)*hump(p.z-.003f,.012f)+.3f*hump(side,.013f)*hump(p.z+.0445f,.006f)+.13f*hump(side,.018f)*hump(p.z+.08f,.007f))
                   -.25f*smooth(-.105f,-.121f,p.z);
        if (style==2 && p.z<-.045f && p.x>0) dab={L::Skin,L::Hair,.1f,dab.shade};
        return dab;
    });
    out.close(Around,true,{.06f,0,-.122f},-Up,false);
    // Everything finer lies on that surface.
    const std::size_t skin=out.faces.size();
    const auto onto=[&](float y,float z,float lift) {
        float x=0;
        for (std::size_t f=0;f<skin;f+=3) {
            const V3 a=out.points[out.faces[f]].p,b=out.points[out.faces[f+1]].p-a,c=out.points[out.faces[f+2]].p-a;
            const float area=b.y*c.z-c.y*b.z;
            if (std::abs(area)<1e-9f) continue;
            const float u=((y-a.y)*c.z-c.y*(z-a.z))/area,v=(b.y*(z-a.z)-(y-a.y)*b.z)/area;
            if (u>=-1e-3f && v>=-1e-3f && u+v<=1.001f) x=std::max(x,a.x+u*b.x+v*c.x);
        }
        return V3{x+lift,y,z};
    };
    for (float s:{-1.f,1.f}) {
        constexpr float Wide=.0138f;
        const V2 eye{.0318f*s,.0008f};
        const auto rim=[&](float t,float grow) {
            const V2 d=dir(t);
            return V2{eye.x+Wide*grow*d.x,eye.y+(d.y>0 ? .0062f : .0045f)*grow*d.y+.0012f*d.x*s};
        };
        const auto disc=[&](int sides,V2 middle,float lift,const auto& edge,L::Dab center,L::Dab around) {
            const auto base=std::uint32_t(out.points.size());
            const auto put=[&](V2 q,float rise,L::Dab dab) {
                out.points.push_back({onto(q.x,q.y,rise),unit(V3{1,26*(q.x-eye.x)+.2f*s,26*(q.y-eye.y)}),dab});
            };
            put(middle,lift,center);
            for (int i=0;i<sides;++i) put(edge(Tau*float(i)/float(sides)),lift-.0022f,around);
            for (int i=0;i<sides;++i) out.faces.insert(out.faces.end(),{base,base+1+std::uint32_t(i),base+1+std::uint32_t((i+1)%sides)});
        };
        disc(8,eye,.004f,[&](float t) {return rim(t,1);},{L::White},{L::White,L::Skin,.35f,.72f});
        const V2 pupil=eye+V2{0,.0008f};
        disc(6,pupil,.0062f,[&](float t) {return pupil+dir(t)*.0056f;},{L::Iris,L::Iris,0,.22f},{L::Iris,L::Iris,0,.95f});
        // The upper lid with its lashes, then the brow.
        out.sheet(5,2,false,[&](int i,int j) {
            const V2 q=rim(Pi*(1-float(i)/4),1.04f);
            return onto(q.x,q.y-.0004f+float(j)*(.0008f+.0028f*std::sin(Pi*float(i)/4)),j ? .0016f : .0058f);
        },[](int,int j) {return j ? L::Dab{L::Skin,L::Skin,0,.8f} : L::Dab{L::Hair,L::Skin,.12f,.5f};});
        out.sheet(4,2,false,[&](int i,int j) {
            const float t=float(s>0 ? i : 3-i)/3,z=.0168f+.0045f*std::sin(2.4f*t)-.0015f*t;
            return onto(s*lerp(.0125f,.0475f,t),z+float(j)*lerp(.0068f,.0024f,t),.0012f);
        },[](int,int j) {return L::Dab{L::Hair,L::Skin,j ? .5f : .14f};});
    }
    out.sheet(5,4,false,[&](int i,int j) {
        const float y=.0125f*float(i-2),open=1-.21f*float((i-2)*(i-2));
        constexpr float up[]{-.0115f,-.0065f,0,.0072f},lift[]{.0006f,.0034f,.0008f,.001f};
        return onto(y,-.0608f+up[j]*open-(j==3 && i==2 ? .0012f : 0.f)+.0006f*std::abs(float(i-2)),lerp(.0011f,lift[j],open));
    },[](int i,int j) {
        constexpr L::Dab row[]{{L::Lips,L::Skin,.6f},{L::Lips,L::Skin,.1f,1.06f},{L::Lips,L::Skin,0,.42f},{L::Lips,L::Skin,.45f,.92f}};
        return i%4 ? row[j] : L::Dab{L::Lips,L::Skin,.5f,.6f};
    });
    // Hair starts thin at the hairline, comes down at the temple and passes behind the ear.
    constexpr float locks[]{0,18,36,52,64,74,84,96,112,142,180};
    const auto over=[&](float around,float z,float thick) {
        const V3 p=skull(around,z,slim);
        return p+unit(V3{p.x+.006f,p.y*1.15f,p.z-.02f})*thick;
    };
    const float full=style==2 ? .013f : style==3 ? .0085f : .005f;
    const int tall=style==1 ? 3 : 8;
    const auto lock=[&](int i,int j) {
        const float around=angle(locks,i),wide=std::abs(degrees(around)),up=float(j)/float(tall-1);
        const float low=curve({{0,.062f},{20,.06f},{36,.054f},{52,.041f},{64,.021f},{74,-.012f},{84,-.02f},{96,.01f},{112,-.02f},{142,-.066f},{180,-.074f}},wide);
        const float high=style==1 ? std::max(low+.004f,.052f) : .128f;
        // A parting on one side, and locks that do not lie even.
        const float wave=style==2 ? .0035f*std::sin(3*around+5*up)+.004f*std::cos(around-.7f) : .0012f*std::sin(7*around);
        return over(around,lerp(low,high,std::sin(Pi*.5f*up)),(wide>90 ? .0045f : .0018f)+(full+wave*(1-up*up))*smooth(0,.4f,up));
    };
    out.sheet(Around,tall,true,lock,[&](int i,int j) {
        return j ? L::Dab{L::Hair,L::Hair,0,.86f+.2f*float((i*7+j*3)%5)/4} : L::Dab{L::Hair,L::Skin,.38f};
    });
    if (style!=1) out.close(Around,true,over(0,.128f,full)+V3{-.018f,0,-.0006f},Up,true);
    else {
        // A cap: its band, the crown and a brim that bends down at the sides.
        const auto dome=[&](int i,int j) {
            const float around=angle(locks,i),low=.034f+.008f*std::cos(around),up=float(std::max(0,j-1))/5;
            return over(around,lerp(low,.128f,std::sin(Pi*.5f*up)),j ? .0125f+.001f*smooth(0,.5f,up) : .004f);
        };
        out.sheet(Around,7,true,dome,[](int,int j) {return L::Dab{L::Crown,L::Crown,0,j<2 ? .74f : 1.f};});
        out.close(Around,true,over(0,.128f,.0135f)+V3{-.018f,0,-.0006f},Up,true);
        const auto brim=[&](int i,float reach) {
            const float t=float(i-3)/3;
            const V3 root=over(radians(56*t),.038f+.004f*(1-t*t),.009f);
            return root+V3{reach*.066f*std::sqrt(1.02f-t*t),0,-reach*.012f-.01f*reach*t*t};
        };
        out.sheet(7,3,false,[&](int i,int j) {return brim(i,1-.5f*float(j))+V3{0,0,.0022f};},[](int,int) {return L::Dab{L::Crown};});
        out.sheet(7,2,false,[&](int i,int j) {return brim(i,float(j))-V3{0,0,.0022f};},[](int,int) {return L::Dab{L::Crown,L::Crown,0,.5f};});
    }
    return out;
}

// Open around the face, with the lining in sight.
Likeness hoodie() {
    Likeness out;
    const auto place=[](int i,float x,float grow) {
        const float back=x+.035f,turn=radians(lerp(25,36,smooth(.05f,-.1f,x))*float(i-5));
        const float r=grow*(back<0 ? std::sqrt(std::max(0.f,1-back*back/(.132f*.132f))) : 1-9.5f*back*back);
        return V3{x-.018f*(1-std::cos(turn))*smooth(-.06f,.08f,x),.121f*r*std::sin(turn),.012f+.154f*r*std::cos(turn)};
    };
    constexpr float x[]{.092f,.064f,.005f,-.058f,-.112f,-.149f};
    out.sheet(11,6,false,[&](int i,int j) {return place(i,x[j],1);},[](int,int) {return Likeness::Dab{};});
    out.close(11,false,{-.166f,0,.012f},{-1,0,0},true);
    out.sheet(11,4,false,[&](int i,int j) {return place(i,x[3-j]-.002f,j==3 ? .985f : .95f);},[](int,int j) {return Likeness::Dab{.shade=.26f+.12f*float(j)};});
    return out;
}

void head(Geo g,int lod,Mat skin,Mat hair,Mat trim,int style) {
    const bool helmet=style==0;
    Mat crown=helmet ? Mat{trim.color,.24f,.32f} : style==1 ? trim : hair;
    if (lod==2) {
        tailor(g,4,{{{.026f,0,-.105f},.081f,.076f,helmet ? visor : skin},
                    {{-.008f,0,.034f},.132f,.109f,crown},{{-.017f,0,.133f},.071f,.068f,crown}});
        return;
    }
    if (lod) {
        tailor(g,6,{{{.04f,0,-.114f},.06f,.064f,helmet ? knit : skin},
               {{.006f,0,-.049f},.107f,.088f,helmet ? visor : skin},
               {{0,0,.039f},.117f,.097f,crown},{{-.01f,0,.109f},.089f,.079f,crown},
               {{-.012f,0,.137f},.048f,.046f,crown}});
        if (!helmet) g.ellipsoid({-.062f,0,0},{.067f,.095f,.109f},hair,4,2);
        if (style==3) g.ellipsoid({-.096f,0,.062f},{.064f,.068f,.076f},hair,4,2);
        return;
    }
    if (helmet) {
        courierHelmet(g,crown);
        return;
    }
    static const std::array<Likeness,3> people{modeled(1),modeled(2),modeled(3)};
    const Mat cloths[]{skin,hair,crown,{0xdcd6cc,.24f,0,.05f},{mixColor(hair.color,0x4a2c18,.55f),.2f},{mixColor(skin.color,0xa8403f,.36f),.5f,0,skin.glow}};
    people[std::size_t(style-1)].wear(g,cloths);
    for (float s:{-1.f,1.f}) g.ellipsoid({-.006f,s*.0765f,-.014f},{.0165f,.0105f,.0295f},skin,5,4);
    if (style==3) g.ellipsoid({-.112f,0,.068f},{.056f,.062f,.06f},hair,8,4);
}

void jacket(Geo g,Seam hem,Mat shell,Mat trim,Mat lining,Mat band,bool workwear) {
    // Run the storm flap along the actual front of the cut, including
    // the gathered waist and the dropped point of the shoulder yoke.
    const std::initializer_list<Seam> cut{
        {hem.center,hem.depth,hem.width,lining,-.01f},{hem.center+V3{.006f,0,.034f},hem.depth-.005f,hem.width-.003f,shell,-.012f},
        {{.004f,0,.104f},.13f,.18f,shell,.009f},{{-.004f,0,.154f},.146f,.185f,shell,.013f},
        {{.003f,0,.307f},.151f,.201f,shell},{{0,0,.381f},.145f,.214f,workwear ? band : knit,-.048f},
        {{0,0,.395f},.142f,.215f,trim,-.048f},{{-.006f,0,.506f},.12f,.208f,trim,.025f},
        {{-.008f,0,.557f},.09f,.124f,knit,.019f}};
    tailor(g,8,cut);
    auto zip=[](const Seam& s) {return s.center+V3{s.depth+.002f,0,0};};
    constexpr V3 edge{0,.008f,0};
    for (auto it=cut.begin()+1;it!=cut.end();++it) {
        const V3 a=zip(it[-1]),b=zip(*it);
        g.quad(a-edge,a+edge,b+edge,b-edge,leather);
    }
    for (float s:{-1.f,1.f}) {
        Geo welt=g.local({.105f,.124f*s,.085f},.49f*s);
        welt.quad({0,-.009f+.032f*s,-.061f},{0,.009f+.032f*s,-.061f},
                  {.001f,.009f-.032f*s,.061f},{.001f,-.009f-.032f*s,.061f},lining);
    }
    if (workwear) {
        // Chipped white square on the co-op's clipped work pass.
        Geo pass=g.local({.137f,-.066f,.346f},-.245f,.109f);
        pass.quad({0,-.024f,-.035f},{0,.024f,-.035f},{0,.024f,.035f},{0,-.024f,.035f},leather);
        pass.quad({.002f,-.016f,-.01f},{.002f,.016f,-.01f},{.002f,.016f,.022f},{.002f,-.016f,.022f},tape);
        pass.tri({.003f,.005f,.022f},{.003f,.016f,.009f},{.003f,.016f,.022f},leather);
    }
    // Raised collar and folded hood. The inner rib reaches the jaw when
    // the wearer tips their head forward to read a screen.
    tailor(g,8,{{{-.086f,0,.403f},.091f,.099f,lining},{{-.059f,0,.508f},.142f,.151f,shell,.023f},
                {{-.023f,0,.581f},.143f,.128f,lining,.021f},{{-.012f,0,.605f},.112f,.105f,knit},
                {{.026f,0,.659f},.074f,.073f,knit}});
}

void packStrap(Geo g,float side) {
    // Continuous webbing bends over the shoulder and around the ribs.
    V3 a{-.184f,.109f*side,.428f},width{0,.021f,0};
    auto strap=[&](V3 b,V3 edge) {
        g.quad(a+width,a-width,b-edge,b+edge,leather);
        a=b;
        width=edge;
    };
    strap({-.095f,.144f*side,.517f},width);
    strap({0,.137f*side,.544f},width);
    strap({.076f,.125f*side,.49f},width);
    strap({.126f,.115f*side,.366f},{-.006f*side,.02f,0});
    strap({.112f,.139f*side,.278f},{-.014f*side,.015f,0});
    strap({.058f,.174f*side,.192f},{-.016f*side,.007f,.01f*side});
    strap({-.14f,.136f*side,.13f},{0,0,.019f*side});
}

// The hem is as wide as the stride beneath it.
void coat(Geo g,int lod,Mat shell,Mat trim,Mat band,Seam hem,bool pack,bool workwear) {
    const Mat lining{tint(shell.color,.68f),.71f};
    if (!lod) {
        jacket(g,hem,shell,trim,lining,band,workwear);
    } else if (lod==2) {
        tailor(g,4,{{hem.center,hem.depth+.012f,hem.width+.012f,shell},{{0,0,.391f},.164f,.237f,trim},
                    {{-.009f,0,.51f},.128f,.207f,knit,.025f},{{.017f,0,.646f},.098f,.086f,knit}});
    } else {
        tailor(g,6,{{hem.center,hem.depth,hem.width,shell},{{0,0,.135f},.15f,.194f,shell},
               {{0,0,.38f},.148f,.218f,workwear ? band : knit,-.043f},
               {{0,0,.397f},.145f,.219f,trim,-.043f},{{-.009f,0,.514f},.126f,.209f,knit,.028f},
               {{.017f,0,.646f},.098f,.086f,knit}});
    }
    if (!pack) return;
    if (!lod) {
        tailor(g,6,{{{-.184f,0,.079f},.065f,.127f,leather},{{-.207f,0,.135f},.087f,.147f,lining},
                    {{-.207f,0,.361f},.092f,.148f,band},{{-.207f,0,.389f},.092f,.148f,trim},
                    {{-.184f,0,.478f},.065f,.129f,trim}});
        for (float side:{-1.f,1.f}) packStrap(g,side);
    } else g.box({-.195f,0,.282f},{.183f,.274f,.383f},lining);
}

Frame alongArm(V3 start,V3 end) {
    const V3 z=unit(end-start);
    const V3 x=unit(cross({0,1,0},z),{1,0,0});
    return {start,x,cross(z,x),z};
}

// Plant one sole on the paving. Rock the other boot on the toe as
// the knee bends, independent of the height of the slats.
std::array<V3,4> seatedLeg(Geo g,int lod,V3 hips,float side,float rock,Mat cloth) {
    const V3 hip=hips+V3{0,.091f*side,0};
    const V3 knee=hip+V3{.408f,.037f*side,-.016f};
    const Frame floor=pose({knee.x+(side>0 ? .054f : 0.f),.151f*side,0},side*.12f);
    Frame shoe=floor;
    if (side>0) {
        const V3 toe{lod==1 ? .218f : .197f,0,0};
        const V3 contact=shoe.point(toe);
        shoe=shoe.compose(pose({},0,-.21f+.067f*rock));
        shoe.origin+=contact-shoe.point(toe);
    }
    const V3 ankle=shoe.point({0,0,.104f});
    Geo thigh=g.local(alongArm(hip,knee));
    tailor(thigh,lod ? 4 : 7,{{{0,0,-.062f},.099f,.094f,cloth},{{0,0,.23f},.091f,.084f,cloth},
                              {{0,0,.454f},.075f,.074f,cloth}});
    if (lod) g.cone(ankle,knee,.067f,.082f,cloth,5,false);
    else tailor(g,6,{{ankle,.064f,.058f,knit},{lerp(ankle,knee,.23f),.067f,.066f,cloth},
                     {lerp(ankle,knee,.62f),.081f,.077f,cloth},{knee+Up*.04f,.08f,.073f,cloth}});
    boot(g.local(shoe),lod,leather);
    if (lod<2) shadow(g.local(floor),shoe.origin.z);
    return {hip,knee,ankle,shoe.point({.14f,0,.03f})};
}

void sleeve(Geo g,int lod,V3 shoulder,V3 elbow,V3 wrist,Mat shell,Mat trim,bool bent) {
    // The forearm can double back past the upper arm. Turn the cuff
    // with the wrist and tuck the gathered sleeve into the elbow cap.
    if (!lod) {
        const V3 upper=Up*len(shoulder-elbow),lower=Up*len(elbow-wrist);
        tailor(g.local(alongArm(elbow,shoulder)),6,{
            {{0,0,-.058f},.033f,.034f,shell},{{},.071f,.063f,shell},
            {upper*.52f,.078f,.073f,shell},{upper*.84f,.083f,.078f,trim},
            {upper+Up*.017f,.074f,.069f,trim},{upper+Up*.061f,.036f,.033f,trim}});
        tailor(g.local(alongArm(wrist,elbow)),6,{
            {{},.041f,.036f,knit},{lower*.14f,.046f,.041f,shell},
            {lower*.21f,.061f,.056f,shell},{lower*.65f,.069f,.064f,shell},
            {lower,.062f,.058f,shell}});
    } else if (bent && lod==1) {
        constexpr int n=4;
        const V3 cuff=lerp(wrist,elbow,.2f);
        g.cone(elbow,shoulder,.068f,.081f,shell,n,false);
        g.ellipsoid(shoulder,{.082f,.076f,.073f},trim,n,2);
        g.ellipsoid(elbow,{.071f,.067f,.069f},shell,n,2);
        g.cone(elbow,cuff,.068f,.056f,shell,n,false);
        g.cone(cuff,wrist,.056f,.042f,knit,n);
    } else {
        const Frame cut=alongArm(wrist,shoulder);
        const V3 e=elbow-wrist,b{dot(e,cut.x),dot(e,cut.y),dot(e,cut.z)};
        const V3 c=Up*len(shoulder-wrist);
        tailor(g.local(cut),lod==1 ? 5 : 4,{{{},.049f,.044f,shell},{b,.071f,.066f,shell},
               {c,.082f,.074f,trim},{c+Up*.057f,.043f,.042f,trim}});
    }
}

void relaxedHand(Geo g,int lod,V3 wrist,V3 palm,float side,Mat skin) {
    Geo hand=g.local(alongArm(palm,wrist));
    if (lod) {
        hand.ellipsoid({},{.043f,.031f,.087f},skin,4,2);
        return;
    }
    tailor(hand,5,{{{0,0,-.038f},.04f,.021f,skin},{{},.045f,.027f,skin},
                   {{0,0,.079f},.029f,.022f,skin}});
    // Separate the index finger from the curl of the three outer fingers.
    hand.cone({.026f,0,-.028f},{.021f,-side*.022f,-.099f},.014f,.009f,skin,4);
    hand.cone({-.011f,0,-.022f},{-.012f,-side*.028f,-.087f},.025f,.016f,skin,4);
    hand.ellipsoid({.034f,-side*.019f,.004f},{.016f,.015f,.043f},skin,4,2);
}

void phoneGrip(Geo device,int lod,Mat skin,float breath) {
    if (lod<2) {
        device.box({},{.015f,.076f,.15f},leather);
        device.quad({-.009f,-.032f,.066f},{-.009f,.032f,.066f},
                    {-.009f,.032f,-.066f},{-.009f,-.032f,-.066f},lit(0x91dafa,1.16f));
    }
    if (lod) {
        device.ellipsoid({.012f,.046f,-.04f},{.035f,.035f,.084f},skin,4,2);
        return;
    }
    // Hold the case by the right rail. Fingers curl behind the case
    // and the thumb scrolls on the glass, all in the phone's frame.
    tailor(device,5,{{{.009f,.064f,-.108f},.028f,.022f,skin},
                     {{.011f,.054f,-.053f},.033f,.024f,skin},
                     {{.01f,.05f,.006f},.02f,.016f,skin}});
    for (int i=0;i<3;++i) {
        const float z=.001f-.021f*i;
        device.cone({.023f,.053f,z-.009f},{.017f,-.022f+.004f*i,z},.012f,.009f,skin,4);
    }
    device.cone({-.012f,.052f,-.048f},{-.019f,.006f,-.012f+.014f*breath},.016f,.011f,skin,4);
}

using Arm=std::array<V3,3>; // Shoulder, elbow and wrist.
Arm armAndHand(Geo g,int lod,float side,float swing,float breath,float draw,
               Mat shell,Mat trim,Mat hand,bool phone,bool smoke,bool tucked,bool seated=false) {
    const V3 shoulder{.009f,.19f*side,.448f-.009f*side};
    V3 elbow{-.05f-.121f*swing,.238f*side,.151f+.027f*swing*swing};
    V3 wrist{.066f-.237f*swing,.24f*side,-.09f+.042f*swing*swing-.044f*swing};
    V3 palm=wrist+V3{.024f-.028f*swing,-.009f*side,-.063f};
    if (seated) { // Hands on the thighs.
        elbow={.012f,.245f*side,.178f};
        wrist={.235f,.135f*side,.118f+.006f*breath};
        palm=wrist+V3{.066f,-.012f*side,-.018f};
    }
    if (phone) {
        const Frame device=pose({.353f,.051f,.368f+breath*.011f},.174f,-.577f);
        elbow={.105f,.228f,.173f};
        wrist=device.point({.009f,.064f,-.1f});
        phoneGrip(g.local(device),lod,hand,breath);
    } else if (tucked) {
        elbow={-.103f,.253f*side,.183f};
        wrist={.088f,.127f*side,.081f};
    } else if (smoke) {
        elbow=lerp(V3{-.011f,.244f,.166f},V3{.216f,.182f,.276f},draw);
        const float angle=lerp(-.62f,1.62f,draw);
        wrist=elbow+V3{.254f*std::cos(angle),-.04f-.058f*draw,.254f*std::sin(angle)};
        palm=wrist+lerp(V3{.062f,0,-.026f},V3{-.01f,-.032f,.057f},draw);
        if (!lod) {
            V3 filter=palm+lerp(V3{.031f,-.016f,.012f},V3{-.04f,-.038f,.035f},draw);
            V3 tip=filter+V3{.089f,.027f,-.027f};
            g.tube(filter,tip,.005f,{0xd1be99},4,false);
            g.ellipsoid(tip,{.007f,.006f,.006f},lit(0xff6a27,.74f+1.56f*draw),4,2);
        }
    }
    sleeve(g,lod,shoulder,elbow,wrist,shell,trim,phone || smoke || tucked);
    if (!phone && !tucked) relaxedHand(g,lod,wrist,palm,side,hand);
    return {shoulder,elbow,wrist};
}

// The anchor and the entire walking strip belong to one frontage. Selection
// uses only the anchor so a step or a glance never reorders nearby people.
struct Shift {
    using Task=Duty::Task;
    using enum Duty::Task;
    V3 anchor{};
    float yaw=0,run=0;
    unsigned seed=0;
    Zone zone{};
    bool pavement=true;
    Task action=Idle;
    float finish=0,counterSide=0;
    float seatHeight=action==Nap ? .5f : 0.f;
    float distance2=0;
    bool labor() const {return action==Catch || action==Returns || action==Gauge || action>=Push;}
};

// A full basket goes out of Lantern. Kiln gets the same chipped crates back empty.
void fishCrate(Geo g,int lod,bool full) {
    constexpr Mat resin{0x596d72,.73f},rim{0x94a3a1,.59f},paint{0xfff5df,.76f};
    if (lod) {
        g.box({0,0,-.078f},{.305f,.54f,.178f},resin);
        if (lod==1) g.quad({-.15f,-.26f,.012f},{.15f,-.26f,.012f},
                           {.15f,.26f,.012f},{-.15f,.26f,.012f},full ? rim : knit);
        return;
    }
    g.quad({-.137f,.249f,-.156f},{.137f,.249f,-.156f},
           {.137f,-.249f,-.156f},{-.137f,-.249f,-.156f},resin);
    if (!full) g.quad({-.137f,-.249f,-.152f},{.137f,-.249f,-.152f},
                      {.137f,.249f,-.152f},{-.137f,.249f,-.152f},resin);
    for (float s:{-1.f,1.f}) {
        Geo wall=g.local({},s<0 ? Pi : 0);
        wall.local({.144f,0,-.077f},0,-.09f).box({},{.014f,.508f,.163f},resin);
        wall.box({0,.253f,-.077f},{.29f,.022f,.162f},resin);
        wall.box({.15f,0,0},{.026f,.54f,.026f},rim);
        wall.box({0,.26f,0},{.29f,.028f,.026f},rim);
        Geo face=wall.local({.153f,0,-.08f},0,-.09f);
        face.quad({0,-.054f,-.054f},{0,.054f,-.054f},{0,.054f,.054f},{0,-.02f,.054f},paint);
        face.tri({0,-.054f,-.054f},{0,-.02f,.054f},{0,-.054f,.021f},paint);
        for (float y:{-.163f,.163f})
            face.quad({0,y-.055f,0},{0,y+.055f,0},{0,y+.055f,.027f},{0,y-.055f,.027f},knit);
    }
    if (!full) return;
    g.quad({-.141f,-.244f,-.026f},{.141f,-.244f,-.026f},
           {.141f,.244f,-.026f},{-.141f,.244f,-.026f},{0xbfd7dc,.53f});
    for (float s:{-1.f,1.f}) {
        Geo fish=g.local({s*.065f,0,.008f},s*1.49f,-.19f);
        fish.ellipsoid({},{.177f,.05f,.051f},steel(s<0 ? 0x789cae : 0xb7c8cc,.43f),6,3);
        fish.tri({-.225f,.058f,0},{-.225f,-.058f,0},{-.122f,0,.018f},rim);
        fish.ellipsoid({.127f,0,.037f},{.012f,.011f,.009f},knit,4,2);
    }
}

void foldedLinen(Geo g,int lod) {
    constexpr Mat wool{0xc7b8a2,.95f},binding{0x715c73,.87f};
    if (lod) {
        g.box({0,0,.052f},{.293f,.443f,.18f},wool);
        return;
    }
    for (int i=0;i<2;++i) {
        Geo fold=g.local({.012f*i,0,.088f*i},.058f*i);
        tailor(fold,8,{{{0,0,-.041f},.137f,.208f,wool},{{},.16f,.234f,wool},
                       {{0,0,.021f},.159f,.231f,binding},{{0,0,.032f},.154f,.228f,wool},
                       {{0,0,.047f},.134f,.204f,wool}});
    }
}

void travelCase(Geo g,int lod) {
    constexpr Mat hide{0x784431,.67f},brass=steel(0xbd894f,.51f);
    g.box({0,0,-.249f},{.5f,.189f,.35f},hide);
    if (lod) {
        g.box({0,0,-.016f},{.134f,.033f,.131f},leather);
        return;
    }
    g.box({},{.155f,.03f,.028f},leather);
    for (float s:{-1.f,1.f}) {
        g.box({s*.071f,0,-.04f},{.017f,.021f,.084f},brass);
        g.box({s*.168f,0,-.249f},{.036f,.201f,.362f},leather);
        g.box({s*.168f,.104f,-.143f},{.044f,.012f,.041f},brass);
    }
    g.local({-.113f,.106f,-.151f},0,.29f).box({},{.078f,.01f,.126f},{0xead5aa,.87f});
}

// The hands and the load share a frame. Solve back from each grip so the
// elbows fold outward as the shoulders settle and the load rises.
Arm grip(Geo g,int lod,float side,V3 palm,Mat shell,Mat trim,Mat hand,bool bent) {
    const V3 shoulder{.009f,.19f*side,.448f-.009f*side};
    const V3 reach=palm-shoulder,axis=unit(reach);
    const V3 pole{-.36f,.48f*side,-1};
    const V3 bend=unit(pole-axis*dot(axis,pole));
    const V3 elbow=shoulder+reach*.5f+bend*std::sqrt(std::max(0.f,.31f*.31f-.25f*len2(reach)));
    const V3 wrist=lerp(palm,elbow,.21f);
    sleeve(g,lod,shoulder,elbow,wrist,shell,trim,bent);
    const Arm arm{shoulder,elbow,wrist};
    if (lod==2) return arm;
    Geo fist=g.local(alongArm(palm,wrist));
    fist.ellipsoid({0,0,.013f},{.047f,.04f,.068f},hand,lod ? 4 : 6,lod ? 2 : 3);
    if (!lod) fist.ellipsoid({.027f,-.028f*side,.013f},{.019f,.017f,.047f},hand,5,2);
    return arm;
}

// Returns the left arm and the right one.
std::array<Arm,2> carry(Geo g,int lod,Shift::Task action,float lift,float swing,float breath,
                        Mat shell,Mat trim,Mat hand) {
    if (action==Shift::Case) {
        const V3 palm{.039f+.073f*swing,.36f,-.129f+.012f*breath};
        travelCase(g.local(palm,0,-.15f*swing),lod);
        const Arm full=grip(g,lod,1,palm,shell,trim,hand,false);
        return {armAndHand(g,lod,-1,swing,breath,0,shell,trim,hand,false,false,false),full};
    }
    const bool reading=action==Shift::Gauge || action==Shift::Ticket;
    const bool linen=action==Shift::Linen || action==Shift::Nap;
    float width=linen ? .219f : action==Shift::Hold ? .07f : .269f;
    Frame load=pose({.363f-.032f*lift,0,.151f+.109f*lift+.009f*breath},0,.06f+.031f*lift);
    if (reading) {
        width=action==Shift::Gauge ? .098f : .081f;
        load=pose({.372f-.048f*lift,0,.163f+.254f*lift},-.08f+.053f*breath,.42f+.43f*lift);
        Geo instrument=g.local(load);
        if (action==Shift::Gauge) {
            instrument.box({},{.18f,.194f,.089f},{0xc57538,.57f});
            if (!lod) {
                instrument.tube({0,0,.044f},{0,0,.062f},.082f,steel(0xbd894f),10);
                instrument.tube({0,0,.062f},{0,0,.064f},.068f,{0xe9dbb9},10);
                instrument.beam({0,0,.066f},{.046f,.027f+.008f*breath,.066f},.007f,.004f,knit);
            }
        } else {
            instrument.box({},{.107f,.177f,.004f},{0xffdda5,.87f});
            if (!lod) for (float x:{-.034f,.024f})
                instrument.box({x,0,.003f},{.011f,.154f,.002f},{0x8c4834});
        }
    } else if (linen) {
        if (action==Shift::Nap) load=pose({.23f,0,.229f},0,.32f);
        foldedLinen(g.local(load),lod);
    } else if (action<Shift::Push) fishCrate(g.local(load),lod,action==Shift::Catch);
    const auto hold=[&](float side) {return grip(g,lod,side,load.point({-.025f*side,width*side,0}),shell,trim,hand,true);};
    return {hold(-1),hold(1)};
}

float walk(Frame& frame,float& cycle,float& pace,double time,float run,float scale,Rng rng) {
    const float speed=rng.range(1.06f,1.38f);
    const float pause=rng.range(3.7f,8.f);
    constexpr float ramp=.66f;
    const float duration=run/speed+ramp;
    const double half=duration+pause;
    double elapsed=std::fmod(time+2*half*rng.value(),2*half);
    if (elapsed<0) elapsed+=2*half;
    const float sign=elapsed<half ? 1.f : -1.f;
    const float t=float(elapsed<half ? elapsed : elapsed-half);
    const float remaining=std::max(0.f,duration-t);
    float distance=speed*(t-.5f*ramp);
    if (t<ramp) distance=.5f*speed*t*t/ramp;
    if (remaining<ramp) distance=run-.5f*speed*remaining*remaining/ramp;
    frame.origin+=frame.y*(sign*(distance-.5f*run));
    // Turn to look across the street during the pause, then start the return.
    const float arrival=sat((t-duration)/1.1f),departure=sat(1+(t-float(half))/1.1f);
    const float turn=smooth(0,1,arrival)+smooth(0,1,departure);
    frame=frame.compose(pose({},sign*Pi*.5f*(1-turn)));
    cycle=distance/(1.22f*scale);
    pace=smooth(0,ramp,std::min(t,remaining));
    return -sign*(arrival<1 ? arrival : departure);
}

struct Outfit {
    Mat shell,trim,cloth,skin,hair;
    int style=0;
    bool courier=false,phone=false,smoke=false,pack=false,raincoat=false,workwear=false;
    float scale=1,hem=-.063f;
    Mat band=tape,shade{},pole=steel(); // The last two are of the umbrella.
};

Outfit outfit(const Shift& site,Rng& rng) {
    constexpr RGB jackets[]{0x4a6176,0xc38b46,0x348380,0x353949,0x9b5044,0xb5b0a0,0x406996};
    constexpr RGB shoulders[]{0xd17c35,0x889997,0x914333,0xb7bab2,0x397a85,0x4e5d77};
    constexpr RGB skins[]{0x8c5541,0xce9069,0xe0a981,0x754636,0xb2795c};
    constexpr RGB hairColors[]{0x211b20,0x46312a,0x221e1c,0x806453,0x463844};
    const bool port=site.zone==Zone::WestQuay || site.zone==Zone::Kiln || site.zone==Zone::Breakwater;
    const auto action=site.action;
    const bool busy=action!=Shift::Idle,labor=site.labor();
    const bool courier=!busy && site.run && site.seed%11==0;
    const int style=courier ? 0 : labor && (site.seed&16) ? 1 : 1+rng.index(3);
    const bool phone=!busy && !site.run && rng.index(5)<2;
    const bool smoke=!busy && !site.run && !phone && rng.index(3)==0;
    const bool pack=!busy && (courier || rng.index(site.run ? 3 : 5)==0);
    const bool raincoat=!busy && !site.run && rng.index(3)==0;
    const RGB accent=labor ? (site.seed&8 ? 0xe0a751u : 0x9ba9a5u) : shoulders[rng.index(6)];
    const RGB color=action==Shift::Catch ? (site.seed&32 ? 0x276260u : 0x445577u) :
                    action==Shift::Returns ? (site.seed&32 ? 0x924734u : 0x594742u) :
                    action==Shift::Case && site.zone==Zone::Crown ? 0x353347u : jackets[rng.index(7)];
    const Mat shell{color,raincoat ? .43f : .82f,0,.072f};
    const bool workwear=labor || courier || (port && !busy);
    const Mat trim{workwear ? accent : mixColor(shell.color,accent,raincoat ? .12f : .42f),.73f,0,.042f};
    const Mat cloth{rng.index(2) ? 0x30343eu : 0x363941u,.72f,.01f,.06f};
    const Mat skin{skins[rng.index(5)],.72f,0,.092f};
    const Mat hair{hairColors[rng.index(5)],.84f};
    const float scale=site.seatHeight>0 ? 1.f : rng.range(.942f,1.072f);
    return {.shell=shell,.trim=trim,.cloth=cloth,.skin=skin,.hair=hair,.style=style,.courier=courier,.phone=phone,.smoke=smoke,
            .pack=pack,.raincoat=raincoat,.workwear=workwear,.scale=scale,
            .shade={site.seed&2 ? 0x20232bu : mixColor(trim.color,0x30343e,.35f),.5f}};
}

// How somebody stands or walks at a moment. The clock drives breath and glances.
struct Gait {
    double clock=0;
    float cycle=0,pace=0,pivot=0;
    bool umbrella=false,hood=false,seated=false;
    Rider::Pose* joints=nullptr; // Filled in if somebody asks.
};

void umbrella(Geo chest,int lod,V3 palm,Mat cloth,Mat pole) {
    // Held a little back over the shoulder. The canopy clears the wearer's head.
    const V3 top=palm+V3{-.05f,-.07f,.86f};
    chest.tube(palm-V3{0,0,.09f},top+Up*.05f,.009f,pole,lod ? 3 : 5,false);
    const int ribs=lod==2 ? 6 : 8;
    chest.cone(top-Up*.17f,top,.54f,.03f,cloth,ribs,false);
}

void figure(Geo g,const Shift& site,const Outfit& wear,const Gait& gait,int lod,const auto& footing);

Passerby employed(const Shift& site,const Frame& frame,const Gait& gait,float scale) {
    return {.p=frame.origin,.yaw=heading(frame.x.xy()),.cycle=gait.cycle,.pace=gait.pace,.idle=float(std::fmod(gait.clock,1000.)),
            .look=Passerby::Working,.id=mixBits(site.seed^0x3a11u),.scale=scale,.seed=site.seed,.zone=site.zone,.task=site.action,
            .run=site.run,.seat=site.seatHeight};
}

void worker(Geo world,const City& city,const Shift& site,double time,int lod,const People& people,People& met) {
    Rng rng{site.seed};
    const Outfit wear=outfit(site,rng);
    const float scale=wear.scale;
    Gait gait{time+rng.range(0,57)};
    Frame frame=pose(site.anchor,site.yaw);
    if (site.run>0) gait.pivot=walk(frame,gait.cycle,gait.pace,time,site.run,scale,rng);
    // Query at the current station, including the rise since the strip's
    // midpoint. A doorway or the inspection lift has its own level floor.
    // Finished yards follow the ground beneath the worker, independently
    // of the equipment anchor. Only street paving needs a road query.
    const bool onGround=site.pavement || site.finish>0;
    if (onGround) frame.origin.z=city.landHeight(frame.origin.xy());
    Hit road;
    if (site.pavement) {
        road=city.sample(frame.origin);
        if (road.valid()) {
            const float paved=city.tireHeight(frame.origin,road,0);
            // Retain the inexpensive terrain normal only on bare ground
            // beyond the boot sweep. Wider aprons still get four contacts.
            if (road.distance>city.roads[road.road].edgeRadius()+2.45f && paved==frame.origin.z) road={};
            frame.origin.z=paved;
        }
    }
    const float ground=frame.origin.z;
    frame.origin.z+=site.finish;
    const Passerby who=employed(site,frame,gait,scale);
    if (people.away(who,met.homes)) return;
    met.seen.push_back(who);
    frame.x*=scale;
    frame.y*=scale;
    frame.z*=scale;
    // Fit each planted boot and its shadow to the paving, keeping the
    // torso upright. The ankle then drives the existing two-link leg.
    auto footing=[&](V2 foot,float yaw) {
        if (!onGround) return pose({foot,0},yaw);
        const V2 forward=dir(yaw),across=right(forward);
        const V2 center=foot+forward*.05f;
        V2 slope;
        float z;
        if (road.valid()) {
            // The apron curves across the walk and rises along the street.
            auto height=[&](float x,float y) {
                V3 p=frame.point({center+forward*x+across*y,0});
                return (city.tireHeight(p,road,0)-frame.origin.z)/scale;
            };
            const float heel=height(-.14f,0),toe=height(.14f,0);
            const float left=height(0,-.06f),rightEdge=height(0,.06f);
            slope={(toe-heel)/.28f,(rightEdge-left)/.12f};
            z=.5f*std::max(heel+toe,left+rightEdge);
        } else {
            V2 grade;
            z=(city.landHeight(frame.point({center,0}).xy(),&grade)-ground)/scale;
            const V2 local{dot(grade,frame.x.xy())/scale,dot(grade,frame.y.xy())/scale};
            slope={dot(local,forward),dot(local,across)};
        }
        z-=.05f*slope.x;
        // The forward boot on the hatch side straddles a 3 mm landing
        // lip. Add that rise to the grade while keeping the heel planted.
        if (foot.x>0 && foot.y*site.counterSide<0) {
            const float rise=.003f/(.28f*scale);
            z+=.09f*rise;
            slope.x+=rise;
        }
        return pose({foot,z},yaw,std::atan(slope.x),-std::atan(slope.y));
    };
    figure(world.local(frame),site,wear,gait,lod,footing);
}

void figure(Geo g,const Shift& site,const Outfit& wear,const Gait& gait,int lod,const auto& footing) {
    const auto [clock,cycle,pace,pivot,sheltered,hooded,sits,joints]=gait;
    const auto& [shell,trim,cloth,skin,hair,style,courier,phone,smoke,pack,raincoat,workwear,scale,hem,band,shade,pole]=wear;
    const auto action=site.action;
    const bool busy=action!=Shift::Idle,seated=site.seatHeight>0,asleep=action==Shift::Nap;
    const bool reading=action==Shift::Gauge || action==Shift::Ticket,labor=site.labor(),suitcase=action==Shift::Case;
    const float breath=float(std::sin(clock*1.43));
    const float glance=float(std::sin(clock*.72)+.38*std::sin(clock*1.71));
    const float draw=smoke ? 1-smooth(.56f,1.75f,float(std::abs(std::remainder(clock,13.7)))) : 0.f;
    const float sway=std::sin(Tau*cycle);
    const float swing=pace*std::cos(Tau*(cycle-.02f));
    // Load one hip while waiting, then unwind the shoulders into the stride.
    const float stance=(site.seed&1) ? -1.f : 1.f;
    const float shift=lerp(.042f*stance+.012f*float(std::sin(clock*.49)),-.029f*sway,pace);
    // Check the gauge while stopped, or hitch a heavy basket higher in
    // both hands. Give each motion a hold and a slower return.
    const float beat=float(std::abs(std::remainder(clock,reading ? 10.9 : 8.3)));
    float lift=(1-smooth(reading ? 1.67f : .36f,reading ? 2.83f : 1.41f,beat))*(1-.76f*pace);
    if (action>=Shift::Push) lift=0; // What the caller draws in these hands stays where it is.
    // As the ticket or gauge comes down, turn towards the standing passenger.
    const float glanceUp=seated && reading ? 1-lift : 0;
    float turn=-.39f*stance*glanceUp;
    if (action==Shift::Gauge && site.run) {
        // Inspect the dial at each turnaround. At Breakwater sight along
        // the linkage toward the wheel or the gate as the dial comes down.
        const float stopped=sat(dot(g.frame.x.xy(),dir(site.yaw))/scale);
        lift=stopped*(.6f+.4f*breath);
        if (site.zone==Zone::Breakwater)
            turn=std::copysign(stopped*(1-lift),g.frame.origin.y-site.anchor.y);
    }
    const V3 hips=sits ? V3{0,0,(Standing::SeatHeight+.1f)/scale} : seated ? V3{0,0,site.seatHeight+.1f} :
                  V3{-.016f*(1-pace),shift,.955f-.052f*swing*swing+.003f*breath};
    const float twist=busy ? .05f*glance-.045f*swing+.46f*turn : lerp(-.14f*stance,-.112f*swing,pace)+.044f*glance;
    const float lean=asleep ? -.32f-.023f*breath : reading ? -.12f+.045f*lift :
                     busy && !suitcase ? .014f+.05f*lift : -.039f-.041f*pace-(phone ? .1f : 0);
    const Frame torso=pose(hips,twist,lean,seated ? .09f : sits ? 0 : -1.36f*shift-(suitcase ? .069f : 0));
    Geo chest=g.local(torso);
    const auto note=[&](int joint,const Geo& in,V3 p) {if (joints) (*joints)[std::size_t(joint)]=in.frame.point(p);};
    const auto noteArm=[&](int right,const Arm& arm) {
        note(2+right,chest,arm[0]);
        note(5+right,chest,arm[1]);
        note(7+right,chest,arm[2]);
    };
    const float low=raincoat || suitcase ? std::min(hem,-.139f) : hem;
    const float fall=std::max(0.f,-.139f-low);
    float front=.165f,back=-.165f;
    const Mat hand=courier || labor ? leather : skin;
    for (float s:{-1.f,1.f}) {
        const bool tucked=!site.run && s<0 && (phone || smoke || (site.seed&4));
        const int right=s>0;
        if (seated) {
            const auto line=seatedLeg(g,lod,hips,s,breath,cloth);
            for (int i=0;i<4;++i) note(i ? 7+2*i+right : right,g,line[std::size_t(i)]);
        } else {
            const auto line=leg(g,lod,hips,s,cycle,pace,stance,pivot,cloth,courier ? tape : leather,low>-.2f,sits,footing);
            for (int i=0;i<4;++i) note(i ? 7+2*i+right : right,g,line[std::size_t(i)]);
            const V3 hip=line[0],knee=line[1];
            const float top=dot(hip-hips,torso.z),t=sat((top-low)/std::max(.01f,top-dot(knee-hips,torso.z)));
            const float thigh=dot(lerp(hip,knee,t)-hips,torso.x);
            if (!sits) {
                front=std::max(front,thigh+.15f+.06f*fall);
                back=std::min(back,thigh-.135f-.06f*fall);
            }
        }
        if (sheltered && s>0) noteArm(right,grip(chest,lod,s,{.235f,.15f,.29f},shell,trim,hand,true));
        else if (!busy) noteArm(right,armAndHand(chest,lod,s,-s*swing+.041f*breath+.12f*s*stance*(1-pace),breath,draw,
                                                 shell,trim,hand,phone && s>0,smoke && s>0,tucked,sits));
    }
    coat(chest,lod,shell,trim,band,{{.5f*(front+back),0,low},.5f*(front-back),.236f+.17f*fall,shell},pack,workwear);
    if (busy) {
        const auto arms=carry(chest,lod,action,lift+.28f*glanceUp,swing,breath,shell,trim,hand);
        for (int i=0;i<2;++i) noteArm(i,arms[std::size_t(i)]);
    }
    const float attention=asleep || phone ? 1.f : reading ? lift : busy && !suitcase ? lift*.57f : 0;
    const float down=lerp(-.035f,-.565f,attention)+.042f*breath+.33f*glanceUp;
    const float look=phone ? .157f : lerp(glance*.287f+.105f*stance*(1-pace),.124f,std::max(draw,attention));
    note(4,chest,{.052f+.038f*attention,0,.697f});
    Geo face=chest.local({.052f+.038f*attention,0,.697f},look+.78f*turn,down,asleep ? .23f : .035f*glance);
    head(face,lod,skin,hair,trim,hooded && style==3 ? 2 : style); // Hair that is tied up does not fit under a hood.
    if (hooded && style && lod) face.ellipsoid({-.035f,0,.012f},{.132f,.121f,.158f},shell,6,3);
    else if (hooded && style) {
        static const Likeness hood=hoodie();
        hood.wear(face,{&shell,1});
    }
    // Last, so that the crowd can fold it. See PosedCrowd.
    if (sheltered) umbrella(chest,lod,{.235f,.15f,.29f},shade,pole);
}

} // namespace

Frame deckhand(Geo g,Duty::Task task,float run,float seat,unsigned seed,double time,int lod,const People& people,People& met,bool& there) {
    const Shift site{.run=run,.seed=seed,.zone=Zone::WestQuay,.pavement=false,.action=task,.seatHeight=seat};
    Rng rng{seed};
    const Outfit wear=outfit(site,rng);
    Gait gait{time+rng.range(0,57)};
    Frame frame;
    if (run>0) gait.pivot=walk(frame,gait.cycle,gait.pace,time,run,wear.scale,rng);
    const Passerby who=employed(site,g.frame.compose(frame),gait,wear.scale);
    there=!people.away(who,met.homes);
    if (!there) return frame;
    met.seen.push_back(who);
    frame.x*=wear.scale;
    frame.y*=wear.scale;
    frame.z*=wear.scale;
    figure(g.local(frame),site,wear,gait,lod,[](V2 foot,float yaw) {return pose({foot,0},yaw);});
    return frame;
}

namespace {

// Match the bays of NSShops. Only the top tread sits under the rain cover
// and behind the line of the vending cabinets, projecting signs and railings.
float entranceOffset(const Lot& lot) {
    const unsigned layout=mixBits(lot.seed^0xe09a37u);
    const float side=(layout&1) ? 1.f : -1.f;
    if (lot.size.y<9) return side*1.5f;
    const float extra=(lot.size.y-9)*.5f;
    const int spare=int(extra*2/3),reserve=spare/3;
    const float shift=3.f*(reserve+(layout>>8)%(spare-2*reserve+1))-extra;
    const bool loading=lot.zone==Zone::Kiln || lot.zone==Zone::Breakwater;
    return shift+((loading || (layout&8)) ? side*3.f : 0.f);
}

// A neighboring corner lot can face across the strip. Reserve the sweep
// of both boots plus space for that frontage's most projecting fixtures.
bool clearFrontages(const City& city,const Lot& owner,Frame strip,float run) {
    const int cx=cellCoord(strip.origin.x),cy=cellCoord(strip.origin.y);
    auto overlaps=[&](const Footprint& box,float margin) {
        const float reach=.5f*(box.size.x+box.size.y)+margin;
        const V3 delta=box.base-strip.origin;
        const float radius=reach+.5f*run+margin;
        if (len2(delta.xy())>radius*radius) return false;
        const float across=std::abs(dot(delta,strip.x)),along=std::abs(dot(delta,strip.y));
        if (across>reach || along>reach+.5f*run) return false;
        const V2 front=dir(box.yaw);
        const float c=std::abs(dot(front,strip.x.xy())),s=std::abs(dot(front,strip.y.xy()));
        return across<margin+.5f*(c*box.size.x+s*box.size.y) &&
               along<margin+.5f*(run+s*box.size.x+c*box.size.y);
    };
    for (int y=cy-1;y<=cy+1;++y) for (int x=cx-1;x<=cx+1;++x) {
        const auto cell=city.cells.find(cellKey(x,y));
        if (cell==city.cells.end()) continue;
        for (int id:cell->second.lots) {
            const Lot& lot=city.lots[id];
            if (&lot!=&owner && overlaps(lot,2.2f)) return false;
        }
        for (const Footprint& fixture:cell->second.fixtures)
            if (overlaps(fixture,.68f)) return false;
    }
    return true;
}

// Keep walking strips clear of the raised walk and its street furniture.
bool promenade(const City& city,const Lot& lot,Frame strip,float run) {
    // Reject narrow setbacks before doing the full road surface query.
    int lastKey=-1;
    for (float side:{-1.f,1.f}) {
        const V3 end=strip.origin+strip.y*(run*.5f*side);
        const float z=run ? city.landHeight(end.xy()) : strip.origin.z;
        if (z<0 || std::abs(z-strip.origin.z)>.1f+run*.06f) return false;
        const int key=cellKey(cellCoord(end.x),cellCoord(end.y));
        if (key==lastKey) continue;
        lastKey=key;
        const auto it=city.nearby.find(key);
        if (it==city.nearby.end()) return false;
        for (Span span:it->second) {
            const Road& r=city.roads[span.road];
            const V3 a=r.path[span.segment]-strip.origin,b=r.path[span.segment+1]-strip.origin;
            const V3 mid=(a+b)*.5f,half=(a-b)*.5f;
            const float padding=r.edgeRadius()+.8f;
            if (std::abs(dot(mid,strip.x))<padding+std::abs(dot(half,strip.x)) &&
                std::abs(dot(mid,strip.y))<padding+std::abs(dot(half,strip.y))+run*.5f) return false;
        }
    }
    const Hit hit=city.sample(strip.origin);
    if (!hit.valid()) return false;
    const Road& road=city.roads[hit.road];
    if (road.kind!=Street::Avenue && road.kind!=Street::Local) return false;
    if (road.deck!=Deck::Ground || road.oneWay ||
        hit.distance<road.edgeRadius()+.8f || dot(hit.p-strip.origin,strip.x)<hit.distance-.01f ||
        std::min(hit.s,road.length()-hit.s)<run*.5f+16.f) return false;
    return clearFrontages(city,lot,strip,run);
}

// A terrace or a bed of trees has taken this piece of the strip, and brings its own people.
bool furnished(const City& city,const Frame& strip,float span) {
    const V2 at=strip.origin.xy();
    for (int y=cellCoord(at.y-24);y<=cellCoord(at.y+24);++y) for (int x=cellCoord(at.x-24);x<=cellCoord(at.x+24);++x) {
        const auto cell=city.cells.find(cellKey(x,y));
        if (cell==city.cells.end()) continue;
        for (const Lot& bay:cell->second.yards) if (bay.use==Lot::Use::Streetside) {
            const V2 q=rotate(at-bay.base.xy(),-bay.yaw);
            if (std::abs(q.x)<bay.size.x*.5f+.45f && std::abs(q.y)<(bay.size.y+span)*.5f+.45f) return true;
        }
    }
    return false;
}

void frontage(const City& city,const Lot& lot,V3 focus,float range2,auto& submit) {
    // Infill is placed after reserving these walks. It can block a path
    // like any wall, but cannot introduce a new, unreserved walking strip.
    if (lot.use!=Lot::Use::Building) return;
    const Frame base=pose(lot.base,lot.yaw);
    const unsigned seed=mixBits(lot.seed^0x3da27fb1u);
    // Keep one passenger at the ticket window and one on the open concourse.
    if (lot.landmark==Landmark::Ferry) {
        submit({base.point({18.12f,30.8f,-.26f}),lot.yaw+2.29f,0,seed,lot.zone,true,Shift::Ticket});
        submit({base.point({22.6f,17.8f,-.26f}),lot.yaw,20,mixBits(seed),lot.zone,true,Shift::Case});
        return;
    }
    if (lot.landmark==Landmark::Market) {
        // Pass the gate west of the flood board, leaving the porter at the shutter.
        submit({base.point({15.7f,8.6f,-.26f}),lot.yaw,14,mixBits(seed),lot.zone,true,Shift::Returns});
        submit({base.point({12.28f,-14.72f,-.26f}),lot.yaw+.66f,0,seed,lot.zone,true,Shift::Catch});
        return;
    }
    if (lot.landmark!=Landmark::None || lot.size.y<6 || lot.zone==Zone::Highbank) return;
    Rng rng{mixBits(seed)};
    const bool market=lot.zone==Zone::Lantern;
    const bool campus=lot.zone==Zone::Helix;
    const bool broad=campus || lot.zone==Zone::Kiln;
    if (rng.index(100)>=(market ? 64 : broad ? 86 : 76)) return;
    const float front=lot.size.x*.5f;
    const V3 start=base.point({front,0,0});
    if (start.x>-1200 && start.x<-990 && start.y>1094 && start.y<1204) return;
    for (const StorySite& site:stories())
        if (len2(site.p-start)<28*28) return;
    const float door=entranceOffset(lot);
    const bool stroll=lot.size.y>=9 && (market || rng.index(4)!=0);
    const float run=stroll ? std::min(24.f,lot.size.y-(market ? 3 : 6)) : 0.f;
    // Keep the open leaf clear. Friends meet by the window on the longer
    // side of the entrance. On deep courts a walker can pass in front.
    const float side=door>0 ? -1.f : 1.f;
    const bool pair=lot.size.y>=12 && (!stroll ? rng.index(3)!=0 : broad && rng.index(3)==0);
    const float setback=broad ? rng.range(3.8f,4.9f) : lot.zone==Zone::Crown ? 2.22f : 1.85f;
    auto place=[&](float depth,float y,float span,bool friends) {
        Frame strip=base;
        strip.origin=base.point({front+depth,y,0});
        const float d2=len2(strip.origin.xy()-focus.xy());
        if (d2>range2 && (!friends || std::sqrt(d2)>std::sqrt(range2)+.5f*span)) return;
        strip.origin.z=city.landHeight(strip.origin.xy());
        if (strip.origin.z<0 || !promenade(city,lot,strip,span) || furnished(city,strip,span)) return;
        // Fathomfold and Shift pickup use the same lease in NSShops.
        // Keep the exchange on the reserved walk beside the entrance.
        const bool laundry=lot.zone==Zone::Northline && mixBits(lot.seed^0x9d505u)%5==0;
        if (friends) {
            submit({strip.point({0,-.62f,0}),lot.yaw+1.26f,0,mixBits(seed+1),lot.zone,true,
                    laundry ? Shift::Linen : Shift::Idle});
            submit({strip.point({0,.62f,0}),lot.yaw-1.44f,0,mixBits(seed+2),lot.zone,true,
                    laundry ? Shift::Ticket : Shift::Idle});
        } else {
            auto task=Shift::Idle;
            if (laundry) task=span ? Shift::Linen : Shift::Ticket;
            else if (span && seed%4==0) {
                if (market) task=Shift::Catch;
                if (lot.zone==Zone::Kiln) task=Shift::Returns;
                if (lot.zone==Zone::Northline || lot.zone==Zone::WestQuay) task=Shift::Case;
            }
            submit({strip.origin,lot.yaw+(span ? 0 : rng.range(-1.25f,1.25f)),span,seed,lot.zone,true,task});
        }
    };
    if (stroll || !pair) {
        const float drift=market ? .3f : .4f*(lot.size.y-run);
        const float offset=stroll ? rng.range(-drift,drift) : door+side*1.7f;
        place(setback,offset,run,false);
    }
    if (pair) place(campus ? 2.55f : 1.96f,door+side*2.53f,1.24f,true);

    // Match the clamped shop foundation and the top tread in NSShops.
    if (!broad || pair || !stroll || rng.index(3)) return;
    const V2 step=base.point({front+1.3f,door,0}).xy();
    const float rise=clamp(terrainAt(step)-lot.base.z,-.8f,.60f);
    const V3 threshold=base.point({front+.635f,door+side*.39f,rise+.317f});
    if (len2(threshold-focus)>range2) return;
    const float stepHeight=threshold.z-city.landHeight(threshold.xy());
    if (stepHeight<.18f || stepHeight>.98f) return;
    submit({threshold,lot.yaw+rng.range(-.68f,.68f),0,mixBits(seed+3),lot.zone,false});
}

// These walks fit inside the existing landmark setbacks. Keep them out of
// the initial yard packing pass so they cannot move a driveway or building.
void nightShift(const Lot& lot,auto& submit) {
    const V3 p=lot.base-Up*.26f;
    auto place=[&](V3 offset,float yaw,float run,Shift::Task action,unsigned index=0) {
        submit({p+offset,yaw,run,mixBits(lot.seed+index),lot.zone,action!=Shift::Nap,action});
    };
    switch (lot.landmark) {
    case Landmark::Station:
        // The laundry counter sits against glass. Serve from its open
        // end, opposite a passenger with a paper claim slip.
        place({35.39f,14.42f,0},-.79f,0,Shift::Linen);
        place({36.77f,13.06f,0},2.47f,0,Shift::Ticket,1);
        place({44,-12,0},0,14,Shift::Case,2);
        // Third seat in the centre hall, under the fanlight awning.
        place({34.16f,-12.495f,.26f},0,0,Shift::Nap,3);
        break;
    case Landmark::Market:
        place({-11.8f,-18,0},-Pi*.5f,7,Shift::Catch);
        break;
    case Landmark::TwinCrown:
        place({-15,37,0},Pi*.5f,8,Shift::Case);
        break;
    case Landmark::Radar:
        place({0,-27.5f,0},0,15,Shift::Gauge);
        break;
    case Landmark::Laboratory:
        place({24,33,0},Pi*.5f,10,Shift::Gauge);
        break;
    default:
        // The wash drum at the south end of the Kiln Coast shed.
        if (lot.zone==Zone::Kiln && lot.seed==0x63935ae5u)
            place({-22,-26,0},Pi,9,Shift::Returns);
        break;
    }
}

// Yard fixtures belong to the cell of the yard, even across a tile seam.
// Use the installed equipment after packing so no worker moves a driveway.
void yardShift(const Cell& cell,const Footprint& fixture,V3 focus,float radius,auto& submit) {
    const bool cabinet=fixture.size.x==.54f && fixture.size.y>=1.12f && fixture.size.y<=1.64f &&
                       fixture.height>=1.38f && fixture.height<=2.12f;
    const bool power=fixture.size.x==1.62f && fixture.size.y==3.28f && fixture.height==1.81f;
    const bool locker=fixture.size.x==.88f && fixture.size.y==2.68f && fixture.height==2.22f;
    const bool counter=fixture.size.x==1.56f && fixture.size.y==2.78f && fixture.height==2.48f;
    if (!(cabinet || power || locker || counter) || len2(fixture.base-focus)>(radius+2)*(radius+2)) return;
    const auto use=cabinet ? Lot::Use::Alley : power ? Lot::Use::Loading : Lot::Use::Court;
    for (const Lot& yard:cell.yards) {
        if (yard.use!=use) continue;
        const V2 delta=fixture.base.xy()-yard.base.xy();
        if (len2(delta)>.25f*len2(yard.size)) continue;
        const V2 front=dir(yard.yaw);
        const float x=dot(front,delta),y=cross(front,delta);
        if (std::abs(x)>yard.size.x*.5f || std::abs(y)>yard.size.y*.5f) continue;

        const Zone zone=yard.zone;
        const bool port=zone==Zone::WestQuay || zone==Zone::Kiln;
        if (yard.seed%(power || (port && cabinet) ? 2 : 3)) return;
        const unsigned seed=mixBits(yard.seed);
        // The yard owns the finished pad even if its equipment crosses a
        // cell edge. Keep the placement anchor independent of the finish.
        const bool raised=cell.onPromenade(yard.base.xy());
        const float finish=raised ? (locker ? .012f : counter ? .009f : .006f) : 0.f;
        if (cabinet) {
            // Stand off the end of the cabinet, inside its service strip.
            // The other end of the alley holds the rail and parked equipment.
            const float side=y>0 ? 1.f : -1.f;
            const float end=x>0 ? 1.f : -1.f;
            const V3 p=fixture.base-V3{front*(end*(fixture.size.y*.5f+.82f))+right(front)*(.05f*side),0};
            auto task=Shift::Idle;
            if (zone==Zone::Lantern) task=Shift::Returns;
            else if (fixture.height==2.12f || (zone==Zone::WestQuay && (seed&4))) task=Shift::Ticket;
            else if (zone==Zone::Kiln && (seed&4)) task=Shift::Returns;
            else if (seed&2) task=Shift::Gauge;
            submit({p,yard.yaw+(end<0 ? Pi : 0.f)-end*side*.19f,0,seed,zone,!raised,task,finish});
            return;
        }
        const Frame bay=pose(fixture.base,fixture.yaw);
        if (power) {
            // Read the pack at the indicator end, clear of the truck approach.
            submit({bay.point({1.46f,.94f,0}),fixture.yaw+Pi-.16f,0,seed,zone,!raised,Shift::Gauge,finish});
            return;
        }
        // Face the ticket slot or the open half of the serving hatch.
        // Keep the full central four metres free for through traffic.
        const float hand=seed&8 ? 1.f : -1.f;
        const V3 p=bay.point(locker ? V3{1.21f,.29f*hand,0} : V3{1.75f,.54f*hand,0});
        if (std::abs(cross(front,p.xy()-yard.base.xy()))<2.48f) return;
        const auto task=locker ? (zone==Zone::Northline && (seed&4) ? Shift::Linen : Shift::Ticket) :
                        zone==Zone::Lantern ? Shift::Catch : Shift::Idle;
        submit({p,fixture.yaw+Pi+hand*(locker ? .4f : .68f),0,seed,zone,!raised,task,finish,
                raised && counter ? hand : 0.f});
        return;
    }
}

unsigned stopSeed(V3 p) {
    return mixBits(unsigned(std::lround((p.x+4000)*16)) ^ (unsigned(std::lround((p.y+4000)*16))<<16));
}

// The garden seats sit on the finished forecourt slabs, including those
// raised with the block. Work inside the reserved strip between planters.
void forecourt(const Footprint& seat,auto& submit) {
    const Zone zone=zoneAt(seat.base.xy());
    const unsigned seed=stopSeed(seat.base);
    // Leave the station approaches to the passengers in Fanlight Hall.
    if (zone==Zone::Northline && seat.base.z<6) return;
    if (seed%5==0 || (zone==Zone::Crown && !(seed&1))) return;
    const Frame bay=pose(seat.base,seat.yaw);
    const float side=seed&1 ? 1.f : -1.f; // Opposite the loaded hip in worker.
    const bool lab=zone==Zone::Helix;
    if (seed%3==2 || (zone==Zone::Crown && seed%5==4)) {
        // Pacing along the seat wall, turning out towards the court.
        submit({bay.point({0,-1.48f,0}),seat.yaw-Pi*.5f,6,seed,zone,false,
                lab ? Shift::Gauge : Shift::Case});
        return;
    }
    // Turn in to compare a reading, or check a ticket with a companion.
    const float facing=seat.yaw-Pi*.5f;
    submit({bay.point({-.46f*side,-.18f,0}),facing+.28f*side,0,seed,zone,false,
            lab ? Shift::Gauge : Shift::Ticket,0,0,.48f});
    if (seed%3==1)
        submit({bay.point({.55f*side,-1.43f,0}),facing+Pi+.72f*side,0,mixBits(seed),zone,false,
                lab ? Shift::Ticket : zone==Zone::Northline ? Shift::Linen : Shift::Case});
}

// People stroll along both sides of the ways through the blocks.
void passersby(const Lot& lane,auto& submit) {
    if (lane.use!=Lot::Use::Alley || lane.size.y<6 || lane.size.x<14) return;
    const Frame way=pose(lane.base,lane.yaw);
    for (float side:{-1.f,1.f}) {
        const unsigned seed=mixBits(lane.seed+(side>0));
        if (seed%4==0) continue;
        const auto task=seed%7==1 ? Shift::Case : lane.zone==Zone::Kiln && seed%7==2 ? Shift::Returns : Shift::Idle;
        submit({way.point({0,side*(lane.size.y*.5f-.85f),0}),lane.yaw+Pi*.5f,std::min(24.f,lane.size.x-4),seed,lane.zone,false,task,.008f});
    }
}

// Only after packing, use the ground beside the market power cabinets.
void marketShift(const Footprint& fixture,auto& submit) {
    if (launchRoom(fixture.base.xy(),2) || zoneAt(fixture.base.xy())!=Zone::Lantern) return;
    const unsigned seed=stopSeed(fixture.base);
    if (seed%5==0) return;
    const Frame bay=pose(fixture.base,fixture.yaw);
    submit({bay.point({1.48f,-.09f,0}),fixture.yaw-Pi+.49f,0,seed,Zone::Lantern,true,Shift::Gauge});
}

void passengers(const Footprint& stop,auto& submit,const City* city=nullptr) {
    // Use the actual shelter footprint recorded by NSStreetProps, so a
    // skipped bay never leaves a queue standing on a bare curb.
    if (stop.size.x!=4.78f || stop.size.y!=1.36f || stop.height!=2.52f) return;
    const unsigned seed=stopSeed(stop.base);
    const Zone zone=zoneAt(stop.base.xy());
    const Frame bay=pose(stop.base,stop.yaw);
    if (seed%5==0) {
        // Beyond the garage, queue at the open end of the east Slip 1
        // shelter. Leave the boarding strip and validator free.
        if (!city || stop.base.x<-990 || zone!=Zone::WestQuay) return;
        const Hit hit=city->sample(stop.base);
        if (!hit.valid() || city->roads[hit.road].name!="Ferry Street") return;
        submit({bay.point({3.28f,-.12f,0}),stop.yaw+2.94f,0,seed,zone,true,Shift::Ticket});
        submit({bay.point({4.69f,.08f,0}),stop.yaw-2.61f,0,mixBits(seed),zone,true,Shift::Case});
        return;
    }
    // Between the bench and the fare reader, then beyond the timetable.
    submit({bay.point({1.02f,-.08f,0}),stop.yaw-1.94f,0,seed,zone,true,
            seed%3==0 ? Shift::Ticket : Shift::Idle});
    if (seed&2) submit({bay.point({4.24f,.03f,0}),stop.yaw-2.54f,0,mixBits(seed),zone});
}

void garageVisitors(const City& city,auto& submit) {
    if (city.garage.road<0) return;
    const Frame apron=pose(city.garage.p,city.garage.yaw);
    // At the lip of the co-op lift, then just past the westbound
    // shelter on Ferry Street. Its bench and boarding strip stay clear.
    const Frame lift=apron.compose(pose({12.49f,14.76f,.035f},radians(-52)));
    submit({lift.point({0,.52f,0}),city.garage.yaw-2.26f,0,814,Zone::WestQuay,false});
    submit({apron.point({28.3f,-16.08f,-.26f}),city.garage.yaw+1.03f,0,2068,Zone::WestQuay});
}

} // namespace

void reserveWalks(const City& city,std::vector<Footprint>& out) {
    // Yard placement needs every potential walk, before camera culling.
    auto reserve=[&](const Shift& site) {
        out.push_back({site.anchor,{2.6f,site.run+2.6f},site.yaw,2.f});
    };
    garageVisitors(city,reserve);
    for (const Lot& lot:city.lots)
        frontage(city,lot,lot.base,std::numeric_limits<float>::max(),reserve);
    for (const auto& [key,cell]:city.cells) {
        for (const Footprint& fixture:cell.fixtures) passengers(fixture,reserve);
        for (const Lot& yard:cell.yards) if (yard.use==Lot::Use::Streetside) out.push_back(yard);
    }
}

namespace {

// Everything that takes up room on a walk, by map cell.
bool covers(const Footprint& box,V2 p,float room) {
    const V2 gap=p-box.base.xy();
    const float reach=.5f*(box.size.x+box.size.y)+room;
    if (len2(gap)>reach*reach) return false;
    const V2 q=rotate(gap,-box.yaw);
    return std::abs(q.x)<.5f*box.size.x+room && std::abs(q.y)<.5f*box.size.y+room;
}

struct Clutter {
    std::unordered_map<int,std::vector<Footprint>> cells;

    explicit Clutter(const City& city) {
        auto add=[&](const Footprint& box) {
            const float reach=.5f*len(box.size)+1.2f;
            for (int y=cellCoord(box.base.y-reach);y<=cellCoord(box.base.y+reach);++y)
                for (int x=cellCoord(box.base.x-reach);x<=cellCoord(box.base.x+reach);++x) cells[cellKey(x,y)].push_back(box);
        };
        for (const Lot& lot:city.lots) add(lot);
        for (const auto& [key,cell]:city.cells) {
            for (const Footprint& box:cell.fixtures) add(box);
            for (const Lot& tower:cell.towers) add(tower);
        }
    }

    bool taken(V2 p,float room) const {
        const auto cell=cells.find(cellKey(cellCoord(p.x),cellCoord(p.y)));
        return cell!=cells.end() && std::any_of(cell->second.begin(),cell->second.end(),[&](const Footprint& box) {return covers(box,p,room);});
    }
    bool fills(V3 p) const { // Not only below or above whoever stands there.
        const auto cell=cells.find(cellKey(cellCoord(p.x),cellCoord(p.y)));
        return cell!=cells.end() && std::any_of(cell->second.begin(),cell->second.end(),[&](const Footprint& box) {
            return covers(box,p.xy(),.12f) && box.base.z<p.z+1.6f && box.base.z+box.height>p.z+.2f;
        });
    }
};

// How many of those who live here are out, from 0 to 1. Zone, hour and rain decide.
float outdoors(Zone zone,float hour,float rain) {
    constexpr float busy[]{.62f,.72f,.26f,.12f,.2f,.34f,.38f,0,.3f,.6f};
    constexpr std::array<V2,9> day{{{0,.42f},{2,.2f},{3.5f,.05f},{5,.08f},{8,.7f},{12,.78f},{17,.88f},{19,1},{22.5f,.9f}}};
    std::size_t i=day.size()-1;
    while (i && hour<day[i].x) --i;
    const V2 a=day[i],b=i+1<day.size() ? day[i+1] : V2{24,day[0].y};
    return busy[std::size_t(zone)]*lerp(a.y,b.y,(hour-a.x)/(b.x-a.x))*(1-.55f*sat(rain));
}

constexpr float Stride=1.22f,FileStep=2;
// Each kind has its own part of the wardrobe and takes the outfits in turn, so that no two neighbors look alike.
constexpr int Strolling=20,Over=12,Waiting=Passersby::Looks-Strolling-Over;
constexpr double Minute=60;

// Everybody walks in one of these outfits.
Shift dressed(int look) {
    constexpr Zone zones[]{Zone::Crown,Zone::Lantern,Zone::Helix,Zone::WestQuay};
    return {.run=1,.seed=mixBits(0x51f3u+unsigned(look)*977u),.zone=zones[look%4]};
}

Outfit dress(int look) {
    const Shift site=dressed(look);
    Rng rng{site.seed};
    constexpr RGB coats[]{0x23262f,0x1f3f66,0x9a7549,0x55613f,0x742f3c,0xcfc6b4,0x6f7680,0xc08a2f,0x2a726c,0xa34b32,0x5d4670,0xe3e4e2,0x3f6189};
    constexpr RGB trousers[]{0x30343e,0x27364f,0x514a3b,0x1c1e24,0x5d6069};
    constexpr RGB shades[]{0x20232b,0x8f2c33,0x2c3f63,0xc9c4b6,0x2b7278,0x20232b,0xb98328};
    constexpr RGB glows[]{0xd5e4d7,0x62dcff,0xff5f94,0xffb04a};
    Outfit wear=outfit(site,rng);
    wear.shell.color=coats[look*5%13];
    wear.cloth.color=trousers[look*2%5];
    wear.phone=look%5==2;
    wear.shade.color=shades[look/2%7];
    if (look%8==0) { // A few umbrellas shine by themselves.
        wear.pole=lit(glows[1+look/8%3],1.6f);
        wear.shade={mixColor(glows[1+look/8%3],0xe8ecf2,.6f),.5f,0,.10f};
    }
    wear.raincoat|=look%7==3;
    wear.workwear=wear.courier || look%6==1; // Its band across the chest shines.
    wear.band=look%6==1 && look/6%4 ? lit(glows[look/6%4],1.3f) : tape;
    if (!wear.workwear && look%4==2) wear.hem=-.44f;
    wear.trim.color=wear.workwear ? tint(wear.shell.color,.62f) : mixColor(wear.shell.color,wear.trim.color,wear.hem<-.2f ? .06f : .3f);
    return wear;
}

bool umbrellaOf(int look,bool wet) {return wet && look%5!=2 && look%2==0;}
bool hoodOf(int look,bool wet) {return wet && (look%5==2 || look%2);}

// No garage, ramp or carriageway, and a floor that belongs to the walk.
bool footpath(const City& city,V2 p,float kerb,float& z) {
    if (launchRoom(p,4)) return false;
    for (const Garage& garage:GaragePads)
        if (len2(p-garage.pad.p.xy())<13*13 || garage.keeps(p)) return false;
    const V3 at{p,kerb};
    const Hit road=city.sample(at);
    if (!road.valid() || road.distance<road.halfWidth+.6f) return false;
    z=city.tireHeight(at,road,0);
    return std::abs(z-kerb)<.7f;
}

} // namespace

void person(Geo at,unsigned seed,bool seated) {
    if (!at.mesh.layout) return;
    const V3 p=at.frame.origin;
    // Two stalls of one kind can have the same seed, but everybody needs a number of their own.
    const unsigned id=mixBits(seed^0x71c3u^unsigned(int(8*p.x))*73856093u^unsigned(int(8*p.y))*19349663u);
    at.mesh.layout->people.push_back({p,heading(at.frame.x.xy()),-1,id,int(seed%unsigned(Passersby::Looks)),seated});
}

Passersby::Passersby(const City& city) {
    for (int look=0;look<Looks;++look) strides[std::size_t(look)]=Stride*dress(look).scale;
    // The outlines that they get hit by, while there is time.
    for (int i=0;i<ModelCount;++i) silhouette(Model(i));
    for (int style=0;style<4;++style) for (int id=0;id<40;++id) silhouette(TrafficCar{.id=id,.style=style});
    const Clutter clutter(city);
    // Join the curbs end to end. Neighbors share their ends exactly.
    std::map<std::pair<float,float>,const Curb*> starts;
    std::set<std::pair<float,float>> ends;
    for (const auto& [key,cell]:city.cells) for (const Curb& c:cell.curbs) {
        const Zone zone=zoneAt(c.a.xy());
        if (outdoors(zone,19,0)<=0 || len2((c.b-c.a).xy())<1e-6f || len2((c.backA-c.a).xy())<4 || len2((c.backB-c.b).xy())<4) continue;
        starts.emplace(std::pair{c.a.x,c.a.y},&c);
        ends.emplace(c.b.x,c.b.y);
    }
    std::vector<std::vector<const Curb*>> chains;
    for (const bool rings:{false,true}) for (auto& [start,first]:starts) {
        if (!first || (!rings && ends.contains(start))) continue;
        auto& chain=chains.emplace_back();
        for (const Curb* c=std::exchange(first,nullptr);c;) {
            chain.push_back(c);
            const auto next=starts.find({c->b.x,c->b.y});
            c=next==starts.end() ? nullptr : std::exchange(next->second,nullptr);
        }
    }
    // Walk every chain in even steps. One file keeps to the curb, the other to the houses and comes the other way.
    struct Step {V2 kerb,out; float z=0; std::array<float,2> off{}; bool open=false;};
    constexpr int Bins=32;
    auto survey=[&](const std::vector<const Curb*>& chain) {
        std::vector<File> made;
        std::vector<float> arc{0};
        for (const Curb* c:chain) arc.push_back(arc.back()+len((c->b-c->a).xy()));
        const int count=int(arc.back()/FileStep);
        if (count<12) return made;
        const bool ring=chain.front()->a.x==chain.back()->b.x && chain.front()->a.y==chain.back()->b.y;
        std::vector<Step> steps(count);
        std::vector<std::array<bool,Bins>> taken(count);
        std::size_t at=0;
        for (int i=0;i<count;++i) {
            const float s=(float(i)+.5f)*arc.back()/float(count);
            while (at+2<arc.size() && arc[at+1]<s) ++at;
            const Curb& c=*chain[at];
            const float t=(s-arc[at])/(arc[at+1]-arc[at]);
            Step& step=steps[i];
            const V3 kerb=lerp(c.a,c.b,t);
            step.kerb=kerb.xy();
            step.z=kerb.z;
            step.out=unit(lerp((c.backA-c.a).xy(),(c.backB-c.b).xy(),t));
            for (int b=0;b<Bins;++b) taken[i][b]=clutter.taken(step.kerb+step.out*(.85f+.1f*float(b)),.46f);
        }
        // The cheapest way along the chain: close to its own line, no sudden sidestep, through nothing.
        for (const int file:{0,1}) {
            std::vector<std::array<std::int8_t,Bins>> from(count);
            std::array<float,Bins> cost{};
            for (int i=0;i<count;++i) {
                std::array<float,Bins> next{};
                for (int b=0;b<Bins;++b) {
                    float best=std::numeric_limits<float>::infinity();
                    for (int k=std::max(0,b-5);k<=std::min(Bins-1,b+5);++k) {
                        const float total=cost[k]+.05f*float(std::abs(b-k));
                        if (total<best) {best=total; from[i][b]=std::int8_t(k);}
                    }
                    const float off=.85f+.1f*float(b);
                    const float crowd=file ? std::max(0.f,1.05f-(off-steps[i].off[0])) : 0;
                    next[b]=best+std::abs(off-(file ? 2.35f : 1.2f))+(taken[i][b] ? 60 : 0)+20*crowd;
                }
                cost=next;
            }
            int b=int(std::min_element(cost.begin(),cost.end())-cost.begin());
            for (int i=count-1;i>=0;--i) {
                steps[i].off[file]=.85f+.1f*float(b);
                if (taken[i][b]) steps[i].off[file]=-1;
                b=from[i][b];
            }
        }
        auto place=[&](const Step& step,int file) {return step.kerb+step.out*step.off[file];};
        for (Step& step:steps) {
            float z=0;
            step.open=step.off[0]>0 && step.off[1]>0 && step.off[1]-step.off[0]>.7f &&
                footpath(city,place(step,0),step.z,z) && footpath(city,place(step,1),step.z,z);
        }
        // Not even between two steps does anybody touch the asphalt.
        for (int i=0;i+1<count;++i) for (const int file:{0,1}) for (const float t:{.33f,.67f}) {
            float z=0;
            steps[i].open=steps[i].open && (!steps[i+1].open ||
                footpath(city,lerp(place(steps[i],file),place(steps[i+1],file),t),lerp(steps[i].z,steps[i+1].z,t),z));
        }
        auto finish=[&](const std::vector<V2>& line,const std::vector<float>& kerb) {
            File file;
            const std::size_t n=line.size();
            float length=0;
            std::vector<float> run{0};
            for (std::size_t i=0;i<n;++i) run.push_back(length+=len(line[(i+1)%n]-line[i]));
            const int points=int(length/FileStep);
            std::size_t k=0;
            float share=0;
            for (int i=0;i<points;++i) {
                const float s=float(i)*length/float(points);
                while (k+1<n && run[k+1]<s) ++k;
                const float t=sat((s-run[k])/std::max(.01f,run[k+1]-run[k]));
                const V2 p=lerp(line[k],line[(k+1)%n],t);
                const V3 above{p,lerp(kerb[k],kerb[(k+1)%n],t)};
                file.path.push_back({p,city.tireHeight(above,city.sample(above),0)});
                share+=outdoors(zoneAt(p),19,0);
                file.low={std::min(file.low.x,p.x),std::min(file.low.y,p.y)};
                file.high={std::max(file.high.x,p.x),std::max(file.high.y,p.y)};
            }
            file.length=length;
            file.seed=mixBits(unsigned(std::lround(line[0].x*8))^(unsigned(std::lround(line[0].y*8))<<16));
            file.speed=Rng{file.seed}.range(1.14f,1.36f);
            file.share=share/float(points);
            made.push_back(std::move(file));
        };
        std::vector<V2> line;
        std::vector<float> kerb;
        const auto shut=std::find_if(steps.begin(),steps.end(),[](const Step& step) {return !step.open;});
        if (ring && shut==steps.end()) {
            for (const int file:{0,1}) {
                line.clear();
                kerb.clear();
                for (int i=0;i<count;++i) {
                    const Step& step=steps[file ? count-1-i : i];
                    line.push_back(place(step,file));
                    kerb.push_back(step.z);
                }
                finish(line,kerb);
            }
            return made;
        }
        // Where something bars the way, both files turn around and become one.
        if (ring) std::rotate(steps.begin(),shut,steps.end());
        for (int first=0;first<count;) {
            int last=first;
            while (last<count && steps[last].open) ++last;
            if (last-first>=12) {
                line.clear();
                kerb.clear();
                for (int i=first;i<last;++i) {line.push_back(place(steps[i],0)); kerb.push_back(steps[i].z);}
                for (int i=last-1;i>=first;--i) {line.push_back(place(steps[i],1)); kerb.push_back(steps[i].z);}
                finish(line,kerb);
            }
            first=last+1;
        }
        return made;
    };
    const unsigned crew=std::clamp(std::thread::hardware_concurrency(),2u,8u);
    std::vector<std::future<std::vector<File>>> jobs;
    std::atomic<std::size_t> next=0;
    for (unsigned i=0;i<crew;++i) jobs.push_back(std::async(std::launch::async,[&] {
        std::vector<File> mine;
        for (std::size_t k=next++;k<chains.size();k=next++) std::ranges::move(survey(chains[k]),std::back_inserter(mine));
        return mine;
    }));
    for (auto& job:jobs) std::ranges::move(job.get(),std::back_inserter(files));

    // Whoever crosses waits behind the curb until the light has just turned red for the cars. A minute later they come back.
    for (int node=0;node<int(city.nodes.size());++node) {
        const Junction& j=city.nodes[node];
        if (!j.signal) continue;
        const float cut=city.mouth(node);
        for (int id:j.roads) {
            const Road& road=city.roads[id];
            if ((road.kind!=Street::Avenue && road.kind!=Street::Local) || road.deck!=Deck::Ground || cut<=0) continue;
            const float share=outdoors(zoneAt(j.p.xy()),19,0);
            if (share<=0) continue;
            // The longest red of this arm, for those who go straight on and for those who turn left.
            float red=0,start=0,longest=0;
            for (int half=0;half<240;++half) {
                const double time=.5*half+j.phase;
                const bool held=signalAt(city,node,id,time)==Light::Red && signalAt(city,node,id,time,true)==Light::Red;
                red=held ? red+.5f : 0;
                if (red>longest) {longest=red; start=.5f*float(half+1)-red;}
            }
            const V2 axis=road.outwardAxis(node),side=right(axis);
            const V2 middle=j.p.xy()+axis*(cut-Junction::setbackFromBar-.5f*Junction::crossingWidth);
            Crossing c{.node=node,.road=id,.start=std::fmod(start,60.f)+j.phase,.share=share};
            c.axis=axis;
            bool good=longest>12;
            for (const int k:{0,1}) {
                // Out from the middle of the road to where the walk begins.
                float z=0,off=road.halfWidth+.6f;
                while (off<road.halfWidth+5 && !(footpath(city,middle+side*(k ? off : -off),j.p.z,z) && z>j.p.z-.1f)) off+=.1f;
                off+=.55f;
                good&=off<road.halfWidth+5;
                c.ends[k]={middle+side*(k ? off : -off),z};
            }
            if (!good || len((c.ends[1]-c.ends[0]).xy())/1.35f+2>longest) continue;
            for (const int k:{0,1}) for (int spot=0;spot<Crossing::Spots;++spot) {
                const V2 out=side*(k ? 1.f : -1.f);
                Rng rng{mixBits(unsigned(node*8+spot*2+k)^unsigned(id<<12))};
                const V2 wait=c.ends[k].xy()+axis*((spot%2 ? 1.f : -1.f)*(.36f+.72f*float(spot/2)))+out*(.1f*float(spot%3));
                float z=0;
                Crossing::Stop& stop=c.stops[k][spot];
                stop.free=footpath(city,wait,c.ends[k].z,z) && !clutter.taken(wait,.3f);
                stop.wait={wait,z};
                stop.rest=stop.wait;
                for (float far:{rng.range(8,15),rng.range(4.5f,8),3.f}) {
                    const V2 p=wait+axis*far+out*rng.range(.9f,2.2f);
                    if (!footpath(city,p,c.ends[k].z,z) || clutter.taken(p,.45f) || clutter.taken(lerp(p,wait,.5f),.4f)) continue;
                    stop.rest={p,z};
                    break;
                }
            }
            crossings.push_back(c);
        }
    }

    // Small groups who have stopped to talk, and the line behind a bus shelter.
    std::vector<Footprint> walks;
    reserveWalks(city,walks);
    std::unordered_map<int,std::vector<Footprint>> strips;
    for (const Footprint& box:walks) strips[cellKey(cellCoord(box.base.x),cellCoord(box.base.y))].push_back(box);
    auto stand=[&](V2 p,float kerb,float yaw,unsigned seed,float rank,unsigned turn) {
        float z=0;
        if (!footpath(city,p,kerb,z) || clutter.taken(p,.34f)) return false;
        for (int y=cellCoord(p.y-14);y<=cellCoord(p.y+14);++y) for (int x=cellCoord(p.x-14);x<=cellCoord(p.x+14);++x)
            if (const auto cell=strips.find(cellKey(x,y)); cell!=strips.end())
                for (const Footprint& box:cell->second) {
                    const V2 q=rotate(p-box.base.xy(),-box.yaw);
                    if (std::abs(q.x)<.5f*box.size.x-.5f && std::abs(q.y)<.5f*box.size.y) return false;
                }
        groups[cellKey(cellCoord(p.x),cellCoord(p.y))].push_back({{p,z},yaw,rank,seed,Strolling+Over+int(turn%unsigned(Waiting))});
        return true;
    };
    for (const auto& chain:chains) {
        float since=0;
        for (const Curb* c:chain) {
            since+=len((c->b-c->a).xy());
            const unsigned seed=stopSeed(c->a);
            if (since<14 || c->driveway) continue;
            const V2 out=unit((c->backA-c->a).xy());
            const V2 middle=c->a.xy()+out*3.9f;
            const float turn=Rng{seed}.range(0,Tau);
            const int count=seed%5==0 ? 3 : seed%5<3 ? 2 : 1;
            const float rank=Rng{seed^0x55u}.value();
            bool any=false;
            for (int i=0;i<count;++i) {
                const V2 to=dir(turn+Tau*float(i)/float(count)+.3f*float(i));
                any|=stand(middle+to*(count>1 ? .46f : 0.f),c->a.z,count>1 ? heading(-to) : heading(-out)+.6f*std::sin(turn),mixBits(seed+unsigned(i)),rank,(seed>>4)+unsigned(i));
            }
            if (any) since=0;
        }
    }
    for (const auto& [key,cell]:city.cells) for (const Standing& who:cell.people)
        if (who.seated || !clutter.fills(who.p)) groups[cellKey(cellCoord(who.p.x),cellCoord(who.p.y))].push_back(who);
    for (const auto& [key,cell]:city.cells) for (const Footprint& stop:cell.fixtures) {
        const bool shelter=stop.size.x==4.78f && stop.size.y==1.36f && stop.height==2.52f;
        const bool stall=stop.fixture==Fixture::Counter || (stop.size.x==2.8f && stop.size.y==4.2f && stop.height==2.9f);
        if (!shelter && !stall) continue;
        const Frame bay=pose(stop.base,stop.yaw);
        const unsigned seed=stopSeed(stop.base);
        const float side=seed&1 ? -1.f : 1.f;
        for (int i=0;i<(shelter ? 4 : 1+int(seed>>3)%5);++i) {
            Rng rng{mixBits(seed+unsigned(i)*77u)};
            // One orders at the counter, the others line up along the front.
            const V2 at=shelter ? V2{5.05f+.82f*float(i),0} : V2{.5f*stop.size.x+(i ? .95f : .75f),side*.8f*float(i)};
            stand(bay.point({at+V2{rng.range(-.08f,.08f),rng.range(-.1f,.14f)},0}).xy(),stop.base.z,
                  stop.yaw+(shelter || !i ? Pi+rng.range(-.5f,.5f) : -side*Pi*.5f+rng.range(-.25f,.25f)),mixBits(seed*3+unsigned(i)),
                  shelter ? .12f+.2f*float(i) : .03f+.11f*float(i),(seed>>4)+unsigned(i));
        }
    }
}

void Passersby::update(const City& city,const Frame& eye,double time,float hour,float rain,
                       std::span<const Moving> cars,const People& people,float late,const Course* race,bool fenced) {
    constexpr float Far=150;
    seen.clear();
    homes.clear();
    if (std::abs(std::remainder(hour-lastHour,24.f))>.03f) settled.clear(); // Somebody has set the clock.
    int cells=1; // At most one more with watchers per picture, or it would stutter.
    if (const Course* now=fenced ? race : nullptr; now!=course) {
        cells=99;
        course=now;
        settled.clear();
        watchers.clear();
        shut.assign(files.size(),false);
        if (course) for (std::size_t f=0;f<files.size();++f) {
            const File& file=files[f];
            const bool close=std::ranges::any_of(course->route.line,[&](V3 p) {
                return p.x>file.low.x-20 && p.x<file.high.x+20 && p.y>file.low.y-20 && p.y<file.high.y+20;
            });
            shut[f]=close && std::ranges::any_of(file.path,[&](V3 p) {return raced(p);});
        }
    }
    lastHour=hour;
    if (++round%120==0) std::erase_if(settled,[&](const auto& entry) {return round-entry.second.round>1;});
    const auto out=[&](unsigned id,const auto& now) {
        const auto [entry,fresh]=settled.try_emplace(id);
        if (fresh) entry->second.out=now();
        entry->second.round=round;
        return entry->second.out;
    };
    const V3 look=eye.x;
    const V2 ahead=unit(look.xy(),{1,0});
    auto visible=[&](V2 p,float distance) {return distance<14 || dot(p-eye.origin.xy(),ahead)>distance*.35f;};
    auto enter=[&](Passerby who,double walked) {
        who.look%=Looks;
        who.umbrella=umbrellaOf(who.look,wet);
        who.hood=hoodOf(who.look,wet);
        who.scale=strides[std::size_t(who.look)]/Stride;
        const double stride=walked/double(strides[std::size_t(who.look)]);
        who.cycle=float(stride-std::floor(stride));
        const double clock=(time+double(who.id%977u))/11.;
        who.idle=5.5f*std::abs(float(clock-std::floor(clock))*2-1);
        if (!people.away(who,homes)) seen.push_back(who);
    };
    // Where somebody in a file is, and which way it goes there.
    struct Place {V3 p; V2 way; float rise;};
    const auto follow=[](const File& file,double walked) {
        const int points=int(file.path.size());
        const double lap=walked/double(file.length);
        const float s=float(lap-std::floor(lap))*float(points);
        const int i=std::min(int(s),points-1);
        const V3 a=file.path[i],b=file.path[(i+1)%points];
        const V2 before=file.path[(i+points-1)%points].xy(),after=file.path[(i+2)%points].xy();
        return Place{lerp(a,b,s-float(i)),unit(lerp(b.xy()-before,after-a.xy(),s-float(i)),{1,0}),(b.z-a.z)*float(points)/file.length};
    };
    // Nobody keeps an even pace.
    const auto walkedBy=[](const File& file,double now,float wobble) {return now*double(file.speed)+.45*std::sin(now*.21+double(wobble));};
    // Past whoever lies in the way, on the side that is closer, unless a vehicle stands there.
    const auto around=[&](V3 p,V2 way) {
        float aside=0;
        for (const Astray& a:people.strays) {
            if (a.standing() || len2(a.body.at[0]-p)>9) continue;
            // They need a moment to see it, make no room for a body that flies past, and come back when it is almost on its feet.
            const float share=a.up>=0 ? 1-smooth(.75f,1,a.up) : smooth(4,1.5f,len(a.body.velocity[0]))*smooth(0,.8f,a.body.time);
            if (share<=0) continue;
            V2 low{1e6f,1e6f},high{-1e6f,-1e6f}; // Along the way and across it, as seen from here.
            for (V3 joint:a.pose()) {
                const V2 d=(joint-p).xy(),l{dot(d,way),dot(d,right(way))};
                low={std::min(low.x,l.x),std::min(low.y,l.y)};
                high={std::max(high.x,l.x),std::max(high.y,l.y)};
            }
            const float gap=std::max(low.x,-high.x),left=low.y-.45f,over=high.y+.45f;
            if (left>=0 || over<=0) continue;
            const auto taken=[&](float side) {
                const V2 q=p.xy()+way*(.5f*(low.x+high.x))+right(way)*side;
                return std::ranges::any_of(cars,[&](const Moving& car) {
                    const V2 d=q-car.p.xy(),f=dir(car.yaw);
                    return std::abs(car.p.z-p.z)<2 && std::abs(dot(d,f))<car.half.x+.3f && std::abs(cross(f,d))<car.half.y+.3f;
                });
            };
            const bool first=-left<over;
            aside+=(first!=(taken(first ? left : over) && !taken(first ? over : left)) ? left : over)*smooth(1.6f,.25f,gap)*share;
        }
        if (aside==0) return p;
        p+=V3{right(way)*aside,.3f};
        p.z=city.tireHeight(p,city.sample(p),0);
        return p;
    };
    for (std::size_t f=0;f<files.size();++f) {
        const File& file=files[f];
        if (course && shut[f]) continue;
        const V2 near{clamp(eye.origin.x,file.low.x,file.high.x),clamp(eye.origin.y,file.low.y,file.high.y)};
        if (len2(near-eye.origin.xy())>Far*Far) continue;
        const float share=outdoors(Zone::Lantern,hour,rain)*file.share/outdoors(Zone::Lantern,19,0);
        const int slots=int(file.length/5.2f);
        for (int k=0;k<slots;++k) {
            const unsigned id=mixBits(file.seed+unsigned(k)*0x9e37u);
            Rng rng{id};
            const float rank=rng.value();
            const float where=(float(k)+rng.range(-.3f,.3f))*file.length/float(slots);
            const float wobble=rng.range(0,Tau);
            const double walked=walkedBy(file,time,wobble);
            const auto [p,way,rise]=follow(file,walked+double(where));
            const float distance=len(p.xy()-eye.origin.xy());
            if (distance>=Far || !out(id,[&] {return rank<share;}) || !visible(p.xy(),distance)) continue;
            const V2 across=right(way);
            const int party=rng.value()<.62f ? 1 : rng.value()<.8f ? 2 : 3;
            const float own=rng.range(-.12f,.12f);
            for (int m=0;m<party;++m) {
                const V2 beside=party==1 ? V2{0,own} : V2{m==2 ? -.95f : -.1f*float(m),m==1 ? .29f : -.29f};
                enter({.p=around({p.xy()+way*beside.x+across*beside.y,p.z},way),.yaw=heading(way)+(party>1 && m<2 ? (m ? -.1f : .1f) : 0.f),.pace=1,.rise=rise,
                       .look=int(file.seed%Strolling+unsigned(k*3+m))%Strolling,.id=mixBits(id+unsigned(m)+1u),.distance=distance,
                       .file=int(f),.start=double(where),.wobble=wobble,.beside=beside},walked+.37*m);
            }
        }
    }
    for (const Crossing& c:crossings) {
        const V2 middle=(c.ends[0]+c.ends[1]).xy()*.5f;
        if (len2(middle-eye.origin.xy())>(Far+20)*(Far+20)) continue;
        const bool racing=race && std::find(race->route.roads.begin(),race->route.roads.end(),c.road)!=race->route.roads.end();
        const float share=c.share*outdoors(Zone::Lantern,hour,rain)/outdoors(Zone::Lantern,19,0);
        for (int k=0;k<2;++k) for (int spot=0;spot<Crossing::Spots;++spot) {
            const unsigned id=mixBits(unsigned(c.node)*64u+unsigned(c.road)*4096u+unsigned(k*16+spot));
            Rng rng{id};
            const float rank=rng.value();
            const Crossing::Stop &home=c.stops[k][spot],&over=c.stops[1-k][spot];
            if (!home.free || !over.free) continue;
            const float speed=rng.range(1.32f,1.6f),delay=rng.range(1,2.4f);
            double turn=(time-double(c.start+delay))/(2*Minute);
            float t=float((turn-std::floor(turn))*2*Minute);
            const bool back=t>=float(Minute);
            if (back) t-=float(Minute);
            const V3 from=(back ? over : home).wait,to=(back ? home : over).wait,rest=(back ? home : over).rest;
            const float width=len((to-from).xy()),walk=len((rest-to).xy());
            const float early=rng.range(4,10);
            const float landed=width/speed,arrived=landed+walk/speed,left=float(Minute)-early-walk/speed;
            // On a race course they only wait.
            const V2 street=(to-from).xy();
            struct Leg {V3 a,b; float start,end,yaw;};
            const float idle=heading((rest-to).xy())+(id&1 ? 1.5f : -1.5f);
            const std::array<Leg,5> legs{{{from,to,0,landed,heading(street)},{to,rest,landed,arrived,heading((rest-to).xy())},
                {rest,rest,arrived,left,idle},{rest,to,left,left+walk/speed,heading((to-rest).xy())},
                {to,to,left+walk/speed,float(Minute),heading(-street)}}};
            std::size_t i=0;
            while (i+1<legs.size() && t>=legs[i].end) ++i;
            if (racing && i==0) continue;
            const Leg& leg=legs[i];
            const bool moving=i==0 || ((i==1 || i==3) && walk>.5f);
            const float part=leg.end>leg.start ? sat((t-leg.start)/(leg.end-leg.start)) : 1;
            const V3 p=lerp(leg.a,leg.b,part);
            const float distance=len(p.xy()-eye.origin.xy());
            if (distance>=Far || !out(id,[&] {return rank<1.25f*share && !(course && (raced(from) || raced(to)));}) || !visible(p.xy(),distance)) continue;
            const float last=i ? legs[i-1].yaw : heading(street);
            const float yaw=last+wrapAngle(leg.yaw-last)*smooth(0,.7f,t-leg.start);
            float z=p.z;
            if (i==0) {
                // Down one curb and up the other, over the length of a foot.
                z=0;
                for (const float step:{-.2f,0.f,.2f}) {
                    const V3 level{p.xy()+unit(street)*step,city.nodes[c.node].p.z};
                    z+=city.tireHeight(level,city.sample(level),0)/3;
                }
            }
            enter({.p=around({p.xy(),z},dir(yaw)),.yaw=yaw,.pace=moving ? smooth(0,.4f,std::min(t-leg.start,leg.end-t)) : 0.f,
                   .look=Strolling+int(mixBits(unsigned(c.node))%Over+unsigned(k*Crossing::Spots+spot))%Over,.id=id,.distance=distance},
                  double(speed*(t-leg.start)));
        }
    }
    for (int y=cellCoord(eye.origin.y-Far);y<=cellCoord(eye.origin.y+Far);++y)
        for (int x=cellCoord(eye.origin.x-Far);x<=cellCoord(eye.origin.x+Far);++x) {
            const auto stand=[&](const std::vector<Standing>& all,bool watching) {
                for (const Standing& who:all) {
                    const float distance=len(who.p.xy()-eye.origin.xy());
                    if (distance<Far && out(who.seed,[&] {return who.rank<.8f*outdoors(zoneAt(who.p.xy()),hour,rain) && (watching || !course || !raced(who.p));}) &&
                        visible(who.p.xy(),distance)) {
                        enter({.p=who.p,.yaw=who.yaw+(who.seated ? .03f : .12f)*float(std::sin(time*.4+double(who.seed%7u))),.look=who.look,
                               .fenced=watching,.seated=who.seated,.id=who.seed,.distance=distance},0);
                    }
                }
            };
            const int key=cellKey(x,y);
            if (const auto cell=groups.find(key); cell!=groups.end()) stand(cell->second,false);
            if (course && (watchers.contains(key) || cells-->0)) stand(watching(city,key),true);
        }
    // Those a vehicle has met keep their own time.
    for (const Astray& a:people.strays) {
        Passerby who=a.who;
        if (who.look<0) continue;
        if (who.file>=0) {
            const File& file=files[std::size_t(who.file)];
            const double walked=walkedBy(file,time-a.late,who.wobble);
            const auto [p,way,rise]=follow(file,walked+who.start);
            Passerby home=who;
            home.p=around({p.xy()+way*who.beside.x+right(way)*who.beside.y,p.z},way);
            home.yaw=heading(way);
            home.rise=rise;
            home.pace=1;
            const double stride=walked/double(strides[std::size_t(who.look)]);
            home.cycle=float(stride-std::floor(stride));
            homes.push_back(home);
            if (a.back) who=home;
        }
        if (!a.standing()) continue;
        if (!a.back) who.p+=V3{a.velocity*late,0};
        who.distance=len(who.p.xy()-eye.origin.xy());
        if (who.distance<Far) seen.push_back(who);
    }
    const auto nearer=[](const Passerby& a,const Passerby& b) {return a.distance!=b.distance ? a.distance<b.distance : a.id<b.id;};
    float edge=Far;
    if (seen.size()>Crowd) {
        std::nth_element(seen.begin(),seen.begin()+Crowd,seen.end(),nearer);
        edge=seen[Crowd].distance;
        seen.resize(Crowd);
    }
    std::sort(seen.begin(),seen.end(),nearer);
    for (Passerby& who:seen) who.size=smooth(edge,edge-9,who.distance); // Nobody pops up at the edge.
    react(cars);
}

// On the ground of the race, up to its fences and right behind them.
bool Passersby::raced(V3 p) const {
    const auto& line=course->route.line;
    for (std::size_t i=0;i<line.size();++i) {
        const float room=.5f*course->width[i]+8;
        const float gap=len((line[i]-p).xy())-room;
        if (gap<0 && std::abs(line[i].z-p.z)<6) return true;
        i+=std::size_t(std::max(0.f,gap/2.5f)); // Its points are at most 2.5 m apart.
    }
    for (int y=cellCoord(p.y-3);y<=cellCoord(p.y+3);++y) for (int x=cellCoord(p.x-3);x<=cellCoord(p.x+3);++x)
        if (const auto cell=course->barricades.find(cellKey(x,y)); cell!=course->barricades.end() &&
            std::ranges::any_of(cell->second,[&](const Footprint& piece) {return std::abs(piece.base.z-p.z)<3 && covers(piece,p.xy(),1);})) return true;
    return false;
}

// Those who watch the race from behind its fences, in one map cell.
const std::vector<Standing>& Passersby::watching(const City& city,int key) {
    const auto [entry,fresh]=watchers.try_emplace(key);
    const auto pieces=course->barricades.find(key);
    if (!fresh || pieces==course->barricades.end()) return entry->second;
    std::vector<const Cell*> around;
    for (int y=-1;y<=1;++y) for (int x=-1;x<=1;++x)
        if (const auto cell=city.cells.find(key+y*2048+x); cell!=city.cells.end()) around.push_back(&cell->second);
    const auto taken=[&](V2 p) {
        return std::ranges::any_of(around,[&](const Cell* cell) {
            const auto solid=[&](const Footprint& box) {return covers(box,p,.34f);};
            return std::ranges::any_of(cell->fixtures,solid) || std::ranges::any_of(cell->towers,solid) ||
                   std::ranges::any_of(cell->lots,[&](int lot) {return solid(city.lots[std::size_t(lot)]);});
        });
    };
    for (const Footprint& piece:pieces->second) {
        const V2 front=dir(piece.yaw);
        const unsigned seed=mixBits(unsigned(std::lround(piece.base.x*8))*0x9e37u+unsigned(std::lround(piece.base.y*8)));
        Rng rng{seed};
        const float keen=rng.range(-.35f,1); // Some places draw a crowd, others nobody.
        const int places=int(piece.size.y/.78f);
        for (int i=0;i<places && keen>0;++i) {
            const float rank=rng.value()/keen,side=(float(i)+.5f)*piece.size.y/float(places)-.5f*piece.size.y+rng.range(-.1f,.1f);
            const V2 p=piece.base.xy()-front*(.5f*piece.size.x+rng.range(.38f,.62f)+(rng.value()<.25f ? .7f : 0))+right(front)*side;
            float z=0;
            const bool blocked=std::ranges::any_of(pieces->second,[&](const Footprint& other) {return covers(other,p,.3f);});
            if (rank<1 && !blocked && footpath(city,p,piece.base.z,z) && !taken(p))
                entry->second.push_back({{p,z},piece.yaw+rng.range(-.4f,.4f),rank,mixBits(seed+unsigned(i)*77u),int((seed>>4)+unsigned(i))%Looks});
        }
    }
    return entry->second;
}

// Heads turn after a loud car. What it does to those in its way is up to Game::meetPeople.
void Passersby::react(std::span<const Moving> cars) {
    for (Passerby& who:seen) {
        float heed=0;
        V2 toward{};
        for (const Moving& car:cars) {
            const V2 gap=who.p.xy()-car.p.xy();
            if (len2(gap)>48*48 || std::abs(car.p.z-who.p.z)>3) continue;
            const float distance=len(gap);
            const float loud=smooth(13,30,len(car.velocity))*smooth(48,20,distance);
            if (loud>heed) {heed=loud; toward=-gap;}
        }
        const float turn=wrapAngle(heading(toward)-who.yaw);
        who.glance=heed*clamp(turn,-1.25f,1.25f)*smooth(3.1f,2.2f,std::abs(turn));
    }
}

PosedCrowd poseCrowd(bool wet) {
    constexpr int Looks=Passersby::Looks,Lods=3;
    PosedCrowd out;
    std::array<std::array<Mesh,Lods>,Looks+PosedCrowd::Seats> bodies; // Those who sit come after all others.
    const auto flat=[](V2 foot,float yaw) {return pose({foot,0},yaw);};
    auto body=[&](int look,bool seated,int lod,int frame) {
        Mesh mesh;
        const bool walks=frame<PosedCrowd::Walk;
        const Gait gait{.clock=walks ? 0. : 5.5*double(frame-PosedCrowd::Walk)/double(PosedCrowd::Idle-1),
                        .cycle=walks ? float(frame)/PosedCrowd::Walk : 0.f,.pace=walks ? 1.f : 0.f,
                        .umbrella=umbrellaOf(look,wet),.hood=hoodOf(look,wet),.seated=seated};
        const Outfit wear=dress(look);
        Frame at;
        at.x*=wear.scale;
        at.y*=wear.scale;
        at.z*=wear.scale;
        Geo{mesh}.quad({-1,-1,.03f},{1,-1,.03f},{1,1,.03f},{-1,1,.03f},{0,1,0,PosedCrowd::Spot,Surface::Shade});
        figure(Geo{mesh,at},dressed(look),wear,gait,lod,flat);
        return mesh;
    };
    const auto pack=[](float v,float low) {return std::uint16_t(std::lround(sat((v-low)/2.6f)*65535));};
    for (int slot=0;slot<PosedCrowd::Slots;++slot) {
        const bool seated=slot>=PosedCrowd::Standing;
        const int seat=slot-PosedCrowd::Standing;
        const int look=seated ? seat%PosedCrowd::Seats : slot%Looks,lod=seated ? seat/PosedCrowd::Seats : std::min(slot/Looks,Lods-1);
        PosedCrowd::Body made{look,int(out.poses.size()/4),0,0,1.5f*dress(look).scale};
        Mesh shade;
        if (umbrellaOf(look,wet)) umbrella(Geo{shade},lod,{},{},{});
        Mesh& source=bodies[std::size_t(seated ? Looks+look : look)][std::size_t(lod)];
        if (seated || slot<Lods*Looks) {
            for (int frame=seated ? PosedCrowd::Walk : 0;frame<PosedCrowd::Walk+PosedCrowd::Idle;++frame) {
                Mesh mesh=body(look,seated,lod,frame);
                made.count=int(mesh.vertices.size());
                made.shade=made.count-int(shade.vertices.size());
                for (const Vertex& v:mesh.vertices) {
                    // The normal goes onto an octahedron, in two bytes.
                    V3 n=unit(v.n);
                    n=n/(std::abs(n.x)+std::abs(n.y)+std::abs(n.z));
                    V2 o=n.xy();
                    if (n.z<0) o={(1-std::abs(n.y))*(n.x<0 ? -1.f : 1.f),(1-std::abs(n.x))*(n.y<0 ? -1.f : 1.f)};
                    const auto byte=[](float value) {return unsigned(std::lround(sat(value*.5f+.5f)*255));};
                    for (std::uint16_t value:{pack(v.p.x,-1.3f),pack(v.p.y,-1.3f),pack(v.p.z,-.1f),
                                              std::uint16_t(byte(o.x)*256+byte(o.y))}) out.poses.push_back(value);
                }
                if (source.empty()) source=std::move(mesh);
            }
            if (seated) made.first-=PosedCrowd::Walk*made.count; // They have no pictures of a step.
        } else made=out.bodies[std::size_t((Lods-1)*Looks+look)];
        Mesh& mesh=out.mesh[lod<2 ? 0 : 1];
        const auto base=std::uint32_t(mesh.vertices.size());
        for (std::size_t i=0;i<source.vertices.size();++i) {
            Vertex v=source.vertices[i];
            v.p={};
            v.uv={float(i),0};
            v.mat.shelter=std::uint8_t(slot);
            mesh.vertices.push_back(v);
        }
        for (std::uint32_t i:source.indices) mesh.indices.push_back(base+i);
        out.bodies.push_back(made);
    }
    // Two loose corners tell the engine how far the crowd reaches.
    for (Mesh& mesh:out.mesh) for (const float s:{-1.f,1.f}) mesh.vertices.push_back({V3{s*240,s*240,s*80},Up,{},{}});
    out.poses.resize((out.poses.size()/4+PosedCrowd::Width-1)/PosedCrowd::Width*PosedCrowd::Width*4);
    return out;
}

// Each slot of the crowd wears one outfit. The closer somebody is, the finer the body.
void Passersby::table(const PosedCrowd& crowd,V3 origin,float sheltered,std::vector<float>& out) const {
    out.assign(std::size_t(PosedCrowd::Slots)*PosedCrowd::Texels*4,0.f);
    std::array<bool,PosedCrowd::Slots> used{};
    for (const Passerby& who:seen) {
        const bool seated=who.seated && !who.empty;
        const int first=seated ? PosedCrowd::Standing : 0,last=seated ? PosedCrowd::Slots : PosedCrowd::Standing,looks=seated ? PosedCrowd::Seats : Looks;
        int slot=first+who.look%looks+looks*(who.distance<20 ? 0 : who.distance<45 ? 1 : 2);
        while (slot<last && used[std::size_t(slot)]) slot+=looks;
        // Dressed alike with too many others. Far off somebody else's clothes will do.
        if (slot>=last) for (slot=last-1;slot>=first && used[std::size_t(slot)];) --slot;
        if (slot<first) continue;
        used[std::size_t(slot)]=true;
        const auto& body=crowd.bodies[std::size_t(slot)];
        const V3 p=who.p-origin;
        // Everybody opens the umbrella a little sooner or later than the others.
        const float early=.88f*float(who.id%61u)/60,open=who.empty ? 0.f : smooth(early,early+.12f,sheltered);
        const float values[]{p.x,p.y,p.z,who.yaw, who.cycle*PosedCrowd::Walk,who.pace,who.glance,who.size,
                             float(body.first),float(body.count),who.idle/5.5f*float(PosedCrowd::Idle-1),who.rise, body.neck,float(body.shade),open,0.f};
        static_assert(std::size(values)==PosedCrowd::Texels*4);
        std::copy(std::begin(values),std::end(values),out.begin()+std::ptrdiff_t(slot*PosedCrowd::Texels*4));
    }
}

namespace {

// What somebody wears, and what they have to do in it.
std::pair<Shift,Outfit> clothes(const Passerby& who) {
    if (who.look>=0) return {dressed(who.look),dress(who.look)};
    const Shift site{.run=who.run,.seed=who.seed,.zone=who.zone,.pavement=false,.action=who.task,.seatHeight=who.seat};
    Rng rng{site.seed};
    return {site,outfit(site,rng)};
}

// On their feet or on a seat, as the crowd shows them.
void upright(Geo world,const Passerby& who,int lod,Rider::Pose* joints) {
    auto [site,wear]=clothes(who);
    if (who.empty) {
        site.action=Shift::Idle;
        site.seatHeight=0;
    }
    Frame at=pose(who.p,who.yaw);
    at.x*=wear.scale;
    at.y*=wear.scale;
    at.z*=wear.scale;
    figure(world.local(at),site,wear,{.clock=double(who.idle),.cycle=who.cycle,.pace=who.pace,.umbrella=who.umbrella && !who.empty,
                                      .hood=who.hood,.seated=who.seated && !who.empty,.joints=joints},lod,
           [&](V2 foot,float yaw) {return pose({foot,who.rise*foot.x},yaw);});
}

} // namespace

Rider::Pose stance(const Passerby& who) {
    Rider::Pose joints{};
    Mesh scratch;
    upright({scratch},who,2,&joints);
    return joints;
}

// What fell out of somebody's hands. Its origin is the point that comes to lie on the ground.
void dropped(Mesh& out,const Astray& a,int lod) {
    const auto [site,wear]=clothes(a.who);
    const float t=smooth(0,1,a.settled);
    // An umbrella leans on its handle and its rim, a case lies on its side.
    const bool brolly=a.who.umbrella,luggage=!brolly && a.who.task==Duty::Case;
    const float lift=brolly ? .051f : luggage ? .1f : a.who.task==Duty::Linen ? .041f : .168f;
    Frame at=pose(a.load.origin+Up*(lift*wear.scale),heading(a.load.x.xy()),brolly ? -.965f*t : 0.f,luggage ? .5f*Pi*t : 0.f);
    at.x*=wear.scale;
    at.y*=wear.scale;
    at.z*=wear.scale;
    const Geo g{out,at};
    if (brolly) umbrella(g,lod,{},wear.shade,wear.pole);
    else if (luggage) travelCase(g,lod);
    else if (a.who.task==Duty::Linen) foldedLinen(g,lod);
    else fishCrate(g,lod,a.who.task==Duty::Catch);
}

// The same clothes on joints that can lie any way. Every limb keeps the cut it has in a step.
void fallen(Mesh& out,const Astray& a,int lod,float late) {
    const Passerby& who=a.who;
    const auto [site,wear]=clothes(who);
    const float scale=wear.scale;
    const Rider::Pose x=a.pose(late);
    const auto frames=riderFrames(x);
    const auto sized=[&](Frame f) {
        f.x*=scale;
        f.y*=scale;
        f.z*=scale;
        return Geo{out,f};
    };
    const Frame trunk=frames[1];
    const Geo chest=sized(trunk);
    const auto in=[&](V3 p) {p-=trunk.origin; return V3{dot(trunk.x,p),dot(trunk.y,p),dot(trunk.z,p)}/scale;};
    const Mat trim=wear.courier ? tape : leather,&cloth=wear.cloth;
    const Mat hand=wear.courier || site.labor() ? leather : wear.skin;
    const float low=wear.raincoat || site.action==Shift::Case ? std::min(wear.hem,-.139f) : wear.hem;
    const float fall=std::max(0.f,-.139f-low);
    float front=.165f,back=-.165f;
    for (int i=0;i<2;++i) {
        const V3 hip=x[std::size_t(i)],knee=x[std::size_t(9+i)],ankle=x[std::size_t(11+i)];
        // The hem follows a thigh that hangs below it, not one that is drawn up.
        const V3 bone=in(knee)-in(hip);
        if (bone.z<-.1f) {
            const float thigh=clamp(bone.x*low/bone.z,-.12f,.12f);
            front=std::max(front,thigh+.15f+.06f*fall);
            back=std::min(back,thigh-.135f-.06f*fall);
        }
        const Geo upper=sized(frames[std::size_t(7+i)]),lower=sized(frames[std::size_t(9+i)]);
        const float t=len(knee-hip)/scale,s=len(knee-ankle)/scale;
        if (!lod) {
            tailor(lower,6,{{{},.057f,.052f,knit},{{0,0,.18f*s},.072f,.068f,trim},{{0,0,.23f*s},.074f,.071f,cloth},
                            {{0,0,.31f*s},.065f,.064f,cloth},{{-.014f,0,.63f*s},.084f,.078f,cloth},{{0,0,s},.071f,.069f,cloth},
                            {{0,0,s+.045f},.046f,.045f,cloth}});
            tailor(upper,6,{{{0,0,-.05f},.082f,.084f,cloth},{{0,0,.42f*t},.102f,.093f,cloth},{{0,0,t},.072f,.070f,cloth},
                            {{0,0,t+.045f},.046f,.045f,cloth}});
        } else {
            const int sides=lod==1 ? 5 : 4;
            tailor(lower,sides,{{{},.077f,.073f,cloth},{{0,0,s+.03f},.087f,.078f,cloth}});
            tailor(upper,sides,{{{0,0,-.04f},.091f,.087f,cloth},{{0,0,.4f*t},.096f,.086f,cloth},{{0,0,t+.03f},.080f,.074f,cloth}});
        }
        // From the ankle to the toe the sole points down by 28 degrees.
        const Frame& toe=frames[std::size_t(11+i)];
        Frame shoe{{},toe.x*.884f+toe.z*.467f,toe.y,toe.z*.884f-toe.x*.467f};
        shoe.origin=ankle-shoe.z*(.104f*scale);
        boot(sized(shoe),lod,trim);
        const float side=i ? 1.f : -1.f;
        const V3 elbow=in(x[std::size_t(5+i)]),wrist=in(x[std::size_t(7+i)]);
        sleeve(chest,lod,in(x[std::size_t(2+i)]),elbow,wrist,wear.shell,wear.trim,true);
        relaxedHand(chest,lod,wrist,wrist+unit(wrist-elbow)*.068f,side,hand);
    }
    coat(chest,lod,wear.shell,wear.trim,wear.band,{{.5f*(front+back),0,low},.5f*(front-back),.236f+.17f*fall,wear.shell},wear.pack,wear.workwear);
    // The neck leans ahead of the shoulders, the face does not.
    const Geo face=sized(frames[2]).local({},who.glance*std::exp(-9*std::max(0.f,a.body.time)),.138f);
    head(face,lod,wear.skin,wear.hair,wear.trim,who.hood && wear.style==3 ? 2 : wear.style);
    if (who.hood && wear.style) {
        static const Likeness hood=hoodie();
        if (lod) Geo(face).ellipsoid({-.035f,0,.012f},{.132f,.121f,.158f},wear.shell,6,3);
        else hood.wear(face,{&wear.shell,1});
    }
    // How it darkens the ground below, less and less the higher it flies.
    const V3 middle=lerp(trunk.origin,x[4],.35f);
    const float dark=.62f*smooth(1.1f,.1f,middle.z-a.body.floor);
    if (lod==2 || dark<=0) return;
    const V2 along=unit((x[4]-lerp(x[11],x[12],.5f)).xy(),{1,0});
    const float half=.35f+.5f*len((x[4]-lerp(x[11],x[12],.5f)).xy());
    Geo ground{out,pose({middle.xy(),a.body.floor+.024f},heading(along))};
    const auto center=ground.vertex({},Up,{},{0x05040c,1,0,dark,Surface::Shade});
    for (unsigned i=0;i<12;++i) {
        const V2 d=dir(Tau*float(i)/12);
        ground.vertex({half*d.x,.46f*d.y,0},Up,{},{0x05040c,1,0,0,Surface::Shade});
        ground.face(center,center+1+i,center+1+(i+1)%12);
    }
}

void streetLife(Mesh& out,const City& city,const Passersby::Moving& player,double time,int detail,const Frame& eye,const People& people,
                People& met,float late) {
    const V3 focus=player.p;
    const float radius=detail ? 64.f : 88.f;
    const int limit=detail ? 3 : 8;
    std::array<Shift,8> nearby{};
    int count=0;
    auto submit=[&](Shift site) {
        site.distance2=len2(site.anchor-focus);
        if (site.distance2>radius*radius) return;
        int at=count;
        while (at && (site.distance2<nearby[at-1].distance2 ||
               (site.distance2==nearby[at-1].distance2 && site.seed<nearby[at-1].seed))) {
            if (at<limit) nearby[at]=nearby[at-1];
            --at;
        }
        if (at==limit) return;
        nearby[at]=site;
        count=std::min(count+1,limit);
    };
    garageVisitors(city,submit);
    const float reach=radius+46;
    for (int y=cellCoord(focus.y-reach);y<=cellCoord(focus.y+reach);++y) {
        for (int x=cellCoord(focus.x-reach);x<=cellCoord(focus.x+reach);++x) {
            auto cell=city.cells.find(cellKey(x,y));
            if (cell==city.cells.end()) continue;
            for (const Footprint& fixture:cell->second.fixtures) {
                passengers(fixture,submit,detail<2 ? &city : nullptr);
                if (detail>=2) continue;
                if (fixture.size.x==8.4f && fixture.size.y==1.02f && fixture.height==.54f)
                    forecourt(fixture,submit);
                else if (fixture.size.x==1.24f && fixture.size.y==.74f && fixture.height==2.43f)
                    marketShift(fixture,submit);
                else yardShift(cell->second,fixture,focus,radius,submit);
            }
            for (const Lot& yard:cell->second.yards) passersby(yard,submit);
            for (int id:cell->second.lots) {
                const Lot& lot=city.lots[id];
                if (len2(lot.base-focus)>=reach*reach) continue;
                if (detail<2 && (lot.landmark!=Landmark::None || lot.zone==Zone::Kiln)) nightShift(lot,submit);
                const float range2=count==limit ? nearby[limit-1].distance2 : radius*radius;
                frontage(city,lot,focus,range2,submit);
            }
        }
    }
    // The full basket and both grips fit in the same 1400-triangle
    // allowance as the courier. Keep reduced figures within 404 each.
    for (int i=0;i<count;++i) {
        const float d2=nearby[i].distance2;
        const int lod=!detail && i<2 && d2<30*30 ? 0 : detail<2 && d2<52*52 ? 1 : 2;
        worker({out},city,nearby[i],time,lod,people,met);
    }
    // Whoever a vehicle has knocked down no longer stands in the crowd, nor does anybody who works until all is quiet again.
    int near=0;
    for (const Astray& who:people.strays) {
        const bool down=!who.standing();
        if (const float away=len(who.load.origin-eye.origin); who.settled>=0 && away<120 && (away<6 || dot(who.load.origin-eye.origin,eye.x)>away*.2f))
            dropped(out,who,away<20 ? 0 : away<45 ? 1 : 2);
        if (!down && who.who.look!=Passerby::Working) continue;
        const V3 at=down ? who.body.at[0] : who.who.p;
        const float distance=len(at-eye.origin);
        if (distance>240 || (distance>6 && dot(at-eye.origin,eye.x)<distance*.2f)) continue;
        const int lod=distance<(detail ? 12.f : 20.f) && near<6 ? 0 : distance<45 ? 1 : 2;
        near+=lod==0;
        if (down) fallen(out,who,lod,late);
        else {
            Passerby on=who.who;
            on.p+=V3{who.velocity*late,0};
            met.seen.push_back(on);
            upright({out},on,lod,nullptr);
        }
    }
}

} // namespace night
