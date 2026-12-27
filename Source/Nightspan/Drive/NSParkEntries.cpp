#include "NSPark.h"
#include "NSMesh.h"

namespace night {

void parkScene(Tile& out,const Cell& cell,const StuntPark& park,Mat enamel,RGB color,int detail);

namespace {

constexpr float gatePost=StuntPark::EntranceHalfWidth-.75f;
constexpr Mat concrete=laid(Cover::Cast,0x858784,.81f);
constexpr Mat apron{0x53595c,.56f,0,0,Surface::Asphalt};
constexpr Mat white{0xe7e7d9,.56f,0,.17f,Surface::Marking};

void parkSign(Geo gate,std::string_view name,Mat enamel,RGB color,int detail) {
    constexpr float clear=12.4f;
    constexpr float half=StuntPark::EntranceHalfWidth;
    constexpr V3 size{1.04f,2*half,3.2f},board{0,0,clear+size.z*.5f};
    constexpr Mat steelwork=steel(0x46535b,.48f),zinc=steel(0x99a5a5,.41f);
    const Mat lens=lit(color,1.65f);

    // The crosshead only stops the camera. Keep the feet at the outer edges of the apron.
    gate.roof(board,size);
    for (float side:{-1.f,1.f}) {
        Geo post=gate.local({0,side*gatePost,0});
        if (post.fixture({1.24f,1.f},clear)) continue;
        post.box({0,0,.6f},{1.24f,1.f,1.2f},concrete);
        post.box({0,0,(clear+1.2f)*.5f},{.84f,.70f,clear-1.2f},enamel);
        post.box({0,-side*.35f,2.7f},{.88f,.08f,2.35f},lens);
        if (detail==2) continue;
        post.box({0,0,1.26f},{1.12f,.89f,.12f},steelwork);
        post.box({0,0,clear-.16f},{1.04f,.93f,.32f},steelwork);
        constexpr float bottom=1.32f,top=clear-.32f;
        for (float face:{-1.f,1.f}) {
            post.box({face*.44f,0,(bottom+top)*.5f},{.06f,.82f,top-bottom},steelwork);
            post.box({face*.48f,-side*.28f,2.7f},{.04f,.15f,2.35f},lens);
        }
    }
    if (gate.mesh.fixturesOnly()) return;

    Geo sign=gate.local(board);
    sign.box({},{.92f,size.y-.06f,size.z-.06f},enamel);
    for (float face:{-1.f,1.f})
        sign.text({face*.49f,0,0},{0,-face,0},Up,name,2.24f,lit(color,2.15f),.60f);
    for (float side:{-1.f,1.f}) {
        sign.box({0,side*(half-.25f),0},{1.f,.15f,size.z-.24f},lens);
        if (detail==2) continue;
        sign.box({0,0,side*(size.z*.5f-.06f)},{size.x,size.y,.12f},steelwork);
        if (!detail) for (float face:{-1.f,1.f})
            sign.box({face*.47f,0,side*(size.z*.5f-.14f)},{.02f,size.y-.8f,.04f},zinc);
    }
}

// One flush contact face from the concrete sill to the top cable. The
// supports stay inside it so a car sliding along the wall can't catch a post.
void fenceBay(Geo g,float length,float height,Mat enamel,RGB color,bool last,int detail) {
    constexpr float depth=.8f,sill=1.2f;
    if (g.fixture({length,depth},height)) return;
    constexpr Mat cable=steel(0x96a4ab,.5f);
    constexpr Mat net{0x62747e,1,0,.11f,Surface::Shade};
    const float half=length*.5f;
    g.box({0,0,.49f},{length,depth,.98f},concrete);
    g.box({0,0,1.05f},{length,depth,.14f},lit(color,.94f));
    g.box({0,0,1.16f},{length,depth,.08f},enamel);
    auto band=[&](float y,float low,float high,Mat m) {
        g.quad({-half,y,low},{half,y,low},{half,y,high},{-half,y,high},m);
    };
    band(0,sill,height,net);
    g.box({0,0,height-.09f},{length,.26f,.18f},enamel);
    auto post=[&](float x) {
        g.box({x,0,(sill+height)*.5f},{.28f,.32f,height-sill},enamel);
        if (detail==2) return;
        g.box({x,0,height-.32f},{.32f,.36f,.28f},lit(color,1.4f));
        g.box({x,0,sill+.32f},{.38f,.45f,.64f},cable);
    };
    post(.14f-half);
    if (last) post(half-.14f);
    if (detail==2) return;
    const int ties=int(std::ceil((height-sill)/(detail ? 4.f : 2.f)));
    for (int i=1;i<ties;++i) {
        const float z=lerp(sill,height,float(i)/ties);
        band(.04f,z-.028f,z+.028f,cable);
    }
    if (detail) return;
    // The finer wires read as a translucent net at a distance.
    const int stays=int(std::ceil(length/1.6f));
    for (int i=1;i<stays;++i) {
        const float x=length*i/stays-half;
        g.quad({x-.019f,-.04f,sill},{x+.019f,-.04f,sill},
               {x+.019f,-.04f,height},{x-.019f,-.04f,height},cable);
    }
}

// The cage. Its inner side runs along StuntPark::net everywhere: a padded wall on the edge, a net that stands up straight,
// curves in and lies flat over the park. What carries it stands outside.
struct Bay {V2 a,b,inA,inB; bool main=false,mouth=false;}; // Two neighbors on the edge, and the ways in from there. The first one may carry a main rib.

struct Grid { // The ribs of facing walls line up, and the cables of the roof run from one to the other.
    int count; float reach;
    explicit Grid(float reach):count(6*int(std::ceil(reach/30))),reach(reach){}
    float at(int i) const {return reach*(2*float(i)/count-1);}
};

std::vector<Bay> cageBays(const StuntPark& park) {
    constexpr float corner=StuntPark::Corner;
    const V2 h=park.half,s=h-V2{corner,corner};
    const float gate=park.entrance.y-park.center.y,open=StuntPark::EntranceHalfWidth;
    std::vector<Bay> bays;
    // Posts at the ribs, except close to an opening, which gets its own at both ends.
    const auto wall=[&](float reach,float middle,float half,auto point,V2 in) {
        const Grid grid(reach);
        std::vector<std::pair<float,bool>> posts;
        for (int i=0;i<=grid.count;++i) if (half<=0 || std::abs(grid.at(i)-middle)>half+2) posts.push_back({grid.at(i),i%3==0});
        if (half>0) for (float end:{middle-half,middle+half}) posts.push_back({end,true});
        std::sort(posts.begin(),posts.end());
        for (std::size_t i=1;i<posts.size();++i)
            bays.push_back({point(posts[i-1].first),point(posts[i].first),in,in,posts[i-1].second,
                            in.x<0 && std::abs(.5f*(posts[i-1].first+posts[i].first)-middle)<half});
    };
    for (float side:{-1.f,1.f}) {
        wall(s.x,0,park.avenueHalf,[&](float x) {return V2{x,side*h.y};},{0,-side});
        wall(s.y,gate,side>0 ? open : 0.f,[&](float y) {return V2{side*h.x,y};},{-side,0});
        for (float up:{-1.f,1.f}) for (int i=0;i<8;++i) {
            const auto way=[&](int k) {const V2 d=dir(.5f*Pi*k/8); return V2{side*d.x,up*d.y};};
            const V2 p=way(i),q=way(i+1),middle{side*s.x,up*s.y};
            bays.push_back({middle+p*corner,middle+q*corner,-p,-q,i%4==0});
        }
    }
    return bays;
}

constexpr float padHeight=1.5f; // Above the edge of the rim.
constexpr std::string_view Sponsors[]{"WAKEBELL","KITE","RIMEHOOK","HELIX","SALTGLASS","VESPER","FATHOMFOLD","THREE LADLES"};

void cageWall(Geo g,const StuntPark& park,const Bay& bay,int number,Mat enamel,RGB color,int detail) {
    constexpr float vault=StuntPark::NetVault,wall=StuntPark::NetWall;
    const V2 middle=(bay.a+bay.b)*.5f,in=unit(bay.inA+bay.inB),along=unit(bay.b-bay.a);
    const float width=len(bay.b-bay.a),foot=bay.mouth ? StuntPark::GateHeight-padHeight : park.rise(middle+in*.4f);
    const float pad=foot+padHeight;
    // The solid part keeps cars on the street out. It starts a hand behind the pads, which are for those inside.
    const bool deck=park.bridges(middle+in);
    if (!bay.mouth && !deck)
        if (g.local({middle-in*.6f,0},heading(along)).fixture({width+.1f,.8f},pad)) return;
    if (g.mesh.fixturesOnly()) return;
    const auto at=[&](float t,float inset,float z) {return V3{lerp(bay.a+bay.inA*inset,bay.b+bay.inB*inset,t),z};};
    const bool flip=cross(along,in)>0; // Which way round a face looks to the inside.
    const auto band=[&](float inset0,float z0,float inset1,float z1,float t0,float t1,Mat m) {
        const V3 p=at(t0,inset0,z0),q=at(t1,inset0,z0),r=at(t1,inset1,z1),s=at(t0,inset1,z1);
        if (flip) g.quad(q,p,s,r,m);
        else g.quad(p,q,r,s,m);
    };

    // Pads: a soft wall in the dark color of the park, a line of light on top.
    const Mat soft{enamel.color,.78f,0,.05f},cap=lit(color,1.7f);
    const auto slab=[&](float inset,float thick,float z0,float z1,Mat m) {
        band(inset,z0,inset,z1,0,1,m);
        const V3 a=at(0,inset-thick,z0),b=at(1,inset-thick,z0),up=Up*(z1-z0);
        if (flip) g.quad(a,b,b+up,a+up,m);
        else g.quad(b,a,a+up,b+up,m);
        band(inset,z1,inset-thick,z1,0,1,m);
        if (z0>foot+.1f || bay.mouth) band(inset-thick,z0,inset,z0,0,1,m);
    };
    slab(-.04f,.46f,foot,pad-.12f,soft); // Clear of the light along the edge of the rim.
    slab(-.10f,.34f,pad-.12f,pad,cap);
    if (bay.mouth) {
        // Soft strips hang from the beam over the gate: only wheels on the ground get out.
        constexpr float low=4,tip=.22f,inset=-.27f;
        const auto cloth=[&](float z0,float z1,float t0,float t1,Mat m) {
            band(inset,z0,inset,z1,t0,t1,m);
            band(inset-.02f,z1,inset-.02f,z0,t0,t1,m); // Upside down, so it looks the other way.
        };
        const int strips=detail==0 ? int(width/.65f) : detail==1 ? int(width/1.3f) : 1;
        const float gap=detail==2 ? 0.f : .05f/width;
        for (int i=0;i<strips;++i) {
            const float t0=float(i)/strips+gap,t1=float(i+1)/strips-gap;
            cloth(low+tip,foot,t0,t1,{i%2 ? mixColor(enamel.color,color,.30f) : mixColor(enamel.color,color,.62f),.8f,0,.10f});
            cloth(low,low+tip,t0,t1,cap);
        }
    }
    if (detail<2 && !bay.mouth) {
        const std::string_view name=Sponsors[std::size_t(number/3)%std::size(Sponsors)];
        const bool board=number%3==1;
        for (float out:{0.f,1.f}) {
            const V2 look=out>0 ? -in : in;
            const V3 face=V3{middle,foot+.70f}+V3{look*(out>0 ? .53f : .03f),0};
            const V3 read=cross(V3{look,0},Up);
            if (!board) continue;
            const V3 half=read*(.5f*width-.35f),rise=Up*.5f;
            g.quad(face+half-rise,face-half-rise,face-half+rise,face+half+rise,{0xe9e9e2,.6f,0,.16f});
            g.text(face+V3{look*.02f,0},read,Up,name,std::min(.86f,(width-1.2f)/(.62f*float(name.size()))),{enamel.color,.6f},.60f);
        }
        // Seams between the mats.
        if (!detail && !board) for (float t:{.25f,.5f,.75f}) band(.012f,foot+.06f,.012f,pad-.16f,t-.03f/width,t+.03f/width,{0x1a2226,.8f});
    }

    // The way up, as inset and height.
    const int arcs=detail==2 ? 4 : 6;
    std::vector<V2> rise{{0,pad},{0,wall}};
    for (int i=1;i<=arcs;++i) {
        const float a=.5f*Pi*i/arcs;
        rise.push_back({vault*(1-std::cos(a)),wall+vault*std::sin(a)});
    }
    constexpr Mat net{0x26333a,1,0,.075f,Surface::Shade},cable=steel(0xa3afb4,.5f);
    for (std::size_t j=1;j<rise.size();++j) band(rise[j-1].x,rise[j-1].y,rise[j].x,rise[j].y,0,1,net);
    // Cables in the plane of the net, flat so that they cost little.
    if (detail<2) {
        const float half=detail ? .04f : .03f;
        const int rows=detail ? 3 : 5;
        for (int k=1;k<rows;++k) {
            const float z=lerp(pad,wall,float(k)/rows);
            band(0,z-half,0,z+half,0,1,cable);
        }
        for (int k=1;k<=arcs;++k) {
            const float a=.5f*Pi*k/arcs;
            const V2 t{std::sin(a)*half,std::cos(a)*half},p=rise[std::size_t(k)+1];
            band(p.x-t.x,p.y-t.y,p.x+t.x,p.y+t.y,0,1,cable);
        }
    }
    if (!detail) for (std::size_t j=1;j<rise.size();++j)
        band(rise[j-1].x,rise[j-1].y,rise[j].x,rise[j].y,.5f-.03f/width,.5f+.03f/width,cable);
    // A ring of light where the net begins to lean in.
    const V3 ringA=at(0,-.12f,wall),ringB=at(1,-.12f,wall);
    g.tube(ringA,ringB,detail==2 ? .16f : .1f,lit(color,1.7f),3,false);

    // The post on the first side.
    const auto rib=[&](V2 q) {return V3{bay.a+bay.inA*q.x,q.y};};
    const auto outward=[&](V2 q) { // From the net to the outside, square to it.
        const float a=q.y<=wall ? 0.f : std::acos(clamp(1-q.x/vault,0,1));
        return V3{bay.inA*-std::cos(a),std::sin(a)};
    };
    if (!bay.main) {
        for (std::size_t j=1;j<rise.size();++j) {
            if (bay.mouth && j==1) continue;
            g.tube(rib(rise[j-1])+outward(rise[j-1])*.09f,rib(rise[j])+outward(rise[j])*.09f,.085f,enamel,3,false);
        }
        return;
    }
    // A main rib is a truss: two chords and the lacing between them. It thins out towards the roof.
    const bool portal=park.avenueHalf>0 && std::abs(std::abs(bay.a.x)-park.avenueHalf)<.1f; // Stands on the beam over the street.
    const float ground=portal ? StuntPark::Deck : deck || bay.mouth ? foot : 0.f;
    const auto depth=[&](V2 q) {return lerp(1.5f,.45f,sat((q.y-pad)/(wall+vault-pad)));};
    const Mat paint{mixColor(enamel.color,0x9fb0b6,.34f),.45f,.3f,0,Surface::Metal};
    std::vector<V2> knots{{0,ground},{0,pad}};
    const int half=detail ? 1 : 3;
    for (int k=1;k<=half;++k) knots.push_back({0,lerp(pad,wall,float(k)/half)});
    knots.insert(knots.end(),rise.begin()+2,rise.end());
    for (std::size_t j=1;j<knots.size();++j) {
        const V2 p=knots[j-1],q=knots[j];
        const V3 innerA=rib(p)+outward(p)*.17f,innerB=rib(q)+outward(q)*.17f;
        const V3 outerA=rib(p)+outward(p)*depth(p),outerB=rib(q)+outward(q)*depth(q);
        const int sides=detail || q.y>wall+.1f ? 3 : 4;
        if (j>1) g.tube(innerA,innerB,.16f,paint,sides,false);
        if (detail==2) continue;
        g.tube(outerA,outerB,.13f,paint,sides,false);
        if (detail || q.y>wall+.1f) continue; // Nobody sees the lacing further up.
        g.tube(outerA,innerB,.06f,paint,3,false);
        g.tube(innerB,outerB,.06f,paint,3,false);
    }
    if (detail<2 && ground==0) g.local({bay.a-bay.inA*1.25f,0},heading(bay.inA)).box({0,0,.45f},{1.2f,1.1f,.9f},concrete);
    if (detail<2) g.ellipsoid(rib({0,wall})+outward({0,wall})*.17f,{.3f,.3f,.3f},lit(color,3.2f),5,3);
}

// The flat part, 50 m up. Only cables, so that the sky stays open.
void cageRoof(Geo g,const Cell& cell,const StuntPark& park,Mat enamel,int detail) {
    const V2 low=V2{cell.x*CellSize,cell.y*CellSize}-park.center,high=low+V2{CellSize,CellSize};
    const V2 reach=park.half-V2{StuntPark::NetVault,StuntPark::NetVault},s=park.half-V2{StuntPark::Corner,StuntPark::Corner};
    const float z=StuntPark::NetWall+StuntPark::NetVault;
    constexpr Mat cable=steel(0xa3afb4,.5f);
    const auto lines=[&](bool alongX) {
        const Grid grid(alongX ? s.y : s.x);
        const float from=alongX ? low.x : low.y,to=alongX ? high.x : high.y;
        const int each=detail==2 ? 3 : 1;
        for (int i=0;i<=grid.count;i+=each) {
            const float c=grid.at(i);
            if (c<(alongX ? low.y : low.x) || c>=(alongX ? high.y : high.x)) continue;
            const float end=alongX ? reach.x : reach.y;
            const float a=std::max(from,-end),b=std::min(to,end);
            if (b<=a) continue;
            const bool main=i%3==0;
            const V3 p=alongX ? V3{a,c,z} : V3{c,a,z},q=alongX ? V3{b,c,z} : V3{c,b,z};
            if (main) {
                g.tube(p+Up*.17f,q+Up*.17f,.16f,{enamel.color,.5f,.3f,0,Surface::Metal},detail ? 3 : 4,false);
                continue;
            }
            const V3 wide=(alongX ? V3{0,1,0} : V3{-1,0,0})*.06f;
            g.quad(p-wide,p+wide,q+wide,q-wide,cable);
        }
    };
    lines(true);
    lines(false);
}

void parkNet(Tile& out,const Cell& cell,const StuntPark& park,Mat enamel,RGB color,int detail) {
    const Geo g{out.mesh,pose({park.center,Shelf},0)};
    static const std::array<std::vector<Bay>,2> cages{cageBays(StuntParks[0]),cageBays(StuntParks[1])};
    const auto& bays=cages[std::size_t(&park-StuntParks.data())];
    for (std::size_t i=0;i<bays.size();++i) {
        const V2 middle=park.center+(bays[i].a+bays[i].b)*.5f-(bays[i].inA+bays[i].inB)*.01f;
        if (cell.x==cellCoord(middle.x) && cell.y==cellCoord(middle.y)) cageWall(g,park,bays[i],int(i),enamel,color,detail);
    }
    if (!out.mesh.fixturesOnly()) cageRoof(g,cell,park,enamel,detail);
}

} // namespace

void parkEntries(Tile& out,const City& city,const Cell& cell,int detail) {
    for (const StuntPark& park:StuntParks) {
        if (!park.reserves(cellCenter(cell.x,cell.y),CellSize*.5f+64)) continue;
        // Split the apron evenly between the street turn and the yard approach.
        const float yard=park.center.x+park.half.x;
        const float street=park.entrance.x-city.roads[park.road].edgeRadius();
        const V2 gate{(yard+street)*.5f,park.entrance.y};
        const bool marine=park.avenueHalf>0;
        const RGB color=marine ? 0x51e5df : 0xff9042;
        const Mat enamel{marine ? 0x103e44u : 0x322f30u,.43f,.33f,0,Surface::Metal};
        parkNet(out,cell,park,enamel,color,detail);
        parkScene(out,cell,park,enamel,color,detail);
        // The way in from the street.
        for (float side:{-1.f,1.f}) {
            const V2 a{yard,gate.y+side*StuntPark::EntranceHalfWidth},b{gate.x,gate.y+side*gatePost},middle=(a+b)*.5f;
            if (cell.x==cellCoord(middle.x) && cell.y==cellCoord(middle.y))
                fenceBay({out.mesh,pose({middle,Shelf},heading(b-a))},len(b-a),7,enamel,color,false,detail);
        }
        if (cell.x!=cellCoord(gate.x) || cell.y!=cellCoord(gate.y)) continue;
        Geo g{out.mesh,pose({gate,Shelf},0)};
        parkSign(g,park.name,enamel,color,detail);
        if (out.mesh.fixturesOnly()) continue;

        // Both drives lie flat on the quay. Sampling the terrain grid across the
        // seam would pull the Kiln apron up to the first rise inside the yard.
        const float west=yard-gate.x,east=street-gate.x;
        constexpr float half=StuntPark::EntranceHalfWidth;
        g.quad({west,-half,.006f},{east,-half,.006f},{east,half,.006f},{west,half,.006f},
               apron,{(east-west)/5,2*half/5});

        const Mat stripe{color,.51f,0,.54f,Surface::Marking};
        const float to=east-2.4f; // Keep the paint off the sidewalk slope.
        constexpr float paint=.032f; // Match the yard stripes at the seam.
        for (float side:{-1.f,1.f}) {
            const auto guide=[&](float offset,float width,Mat finish) {
                const float y=side*(8.5f-offset),r=width*.5f;
                g.quad({west,y-r,paint},{to,y-r,paint},{to,y+r,paint},{west,y+r,paint},finish,{(to-west)/3,width/3});
            };
            guide(.5f,.52f,stripe);
            guide(1.1f,.20f,white);
            if (detail==2) continue;
            // Paired diagonal strokes point west at the mouth and again at the yard.
            for (float x:{to-2.f,west+4.f}) for (float offset:{0.f,1.15f}) {
                Geo mark=g.local({x-offset,side*4.56f,paint},side*.72f);
                mark.quad({-.9f,-.16f,0},{.9f,-.16f,0},{.9f,.16f,0},{-.9f,.16f,0},stripe,{.9f,.16f});
            }
        }
    }
}

} // namespace night
