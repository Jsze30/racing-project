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

// The cage. Its inner side runs along StuntPark::net everywhere, for cars drive on it: a bend up from the floor, a wall,
// a curve over and a roof. See-through panels with bright seams, above a solid foot. What carries it stands outside.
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
        if (in.y!=0 && half>0) for (float side:{-1.f,1.f}) { // Closer together where the foot climbs to the deck.
            const float length=deckRamp().back().d;
            std::erase_if(posts,[&](const auto& p) {return p.first*side>half+.1f && p.first*side<half+length+3;});
            for (int i=1;i<=8;++i) posts.push_back({side*(half+length*float(i)/8),i==8});
        }
        std::sort(posts.begin(),posts.end());
        for (std::size_t i=1;i<posts.size();++i)
            bays.push_back({point(posts[i-1].first),point(posts[i].first),in,in,posts[i-1].second,
                            in.x<0 && std::abs(.5f*(posts[i-1].first+posts[i].first)-middle)<half});
    };
    for (float side:{-1.f,1.f}) {
        wall(s.x,0,park.avenueHalf,[&](float x) {return V2{x,side*h.y};},{0,-side});
        wall(s.y,gate,side>0 ? open : 0.f,[&](float y) {return V2{side*h.x,y};},{-side,0});
        for (float up:{-1.f,1.f}) for (int i=0;i<16;++i) {
            const auto way=[&](int k) {const V2 d=dir(.5f*Pi*k/16); return V2{side*d.x,up*d.y};};
            const V2 p=way(i),q=way(i+1),middle{side*s.x,up*s.y};
            bays.push_back({middle+p*corner,middle+q*corner,-p,-q,i%8==0});
        }
    }
    return bays;
}

constexpr float barrier=1.5f; // From the solid foot up to the top of the wall that stands behind it.
constexpr std::string_view Sponsors[]{"WAKEBELL","KITE","RIMEHOOK","HELIX","SALTGLASS","VESPER","FATHOMFOLD","THREE LADLES"};
// Every other panel is smoked and the rest are clear. Pale ones take on the blue of the sky, and a car on them seems to hang in the air.
constexpr Mat Smoked{0x0e1c24,1,0,.18f,Surface::Shade}; // Any darker and they flicker past a fast car.
constexpr bool smoked(int turn) {return turn%2!=0;}

void cageWall(Geo g,const StuntPark& park,const Bay& bay,int number,Mat enamel,RGB color,int detail) {
    constexpr float vault=StuntPark::NetVault,wall=StuntPark::NetWall;
    const float bend=park.foot,rim=bend*(1-std::cos(RimAngle));
    const V2 middle=(bay.a+bay.b)*.5f,in=unit(bay.inA+bay.inB),along=unit(bay.b-bay.a);
    const float width=len(bay.b-bay.a),pad=rim+barrier;
    // The solid part keeps cars on the street out.
    const bool deck=park.bridges(middle+in);
    if (!bay.mouth && !deck)
        if (g.local({middle-in*.6f,0},heading(along)).fixture({width+.1f,.8f},pad)) return;
    if (g.mesh.fixturesOnly()) return;
    const float sillA=park.sill(bay.a+bay.inA),sillB=park.sill(bay.b+bay.inB);
    const auto at=[&](float t,float inset,float z) {return V3{lerp(bay.a+bay.inA*inset,bay.b+bay.inB*inset,t),z};};
    const bool flip=cross(along,in)>0; // Which way round a face looks to the inside.
    const auto face=[&](V3 p,V3 q,V3 r,V3 s,Mat m) {
        if (flip) g.quad(q,p,s,r,m);
        else g.quad(p,q,r,s,m);
    };
    const auto band=[&](float inset0,float z0,float inset1,float z1,float t0,float t1,Mat m) {
        face(at(t0,inset0,z0),at(t1,inset0,z0),at(t1,inset1,z1),at(t0,inset1,z1),m);
    };
    const bool marine=park.avenueHalf>0;
    const Mat solid=marine ? laid(Cover::Cast,0x2b6f95,.72f) : laid(Cover::Brick,0xa5482f,.84f),cap=lit(color,1.7f);

    // The way up on both sides of the bay: inset and height.
    const int low=detail==0 ? 5 : detail==1 ? 3 : 2,high=detail==0 ? 12 : detail==1 ? 6 : 4;
    std::vector<V3> rise; // Inset, and the heights at A and at B.
    const float from=bay.mouth ? std::acos(1-(StuntPark::GateHeight-.05f)/bend) : RimAngle;
    for (int i=0;i<=low;++i) {
        const float a=lerp(from,.5f*Pi,float(i)/low),up=bend*(1-std::cos(a));
        rise.push_back({bend*(1-std::sin(a)),sillA+up,sillB+up});
    }
    if (std::max(rise.back().y,rise.back().z)<wall-.02f) rise.push_back({0,wall,wall});
    const std::size_t bent=rise.size()-1; // The vault begins here.
    for (int i=1;i<=high;++i) {
        const float a=.5f*Pi*i/high;
        rise.push_back({vault*(1-std::cos(a)),wall+vault*std::sin(a),wall+vault*std::sin(a)});
    }
    const auto on=[&](std::size_t j,float t) {return at(t,rise[j].x,lerp(rise[j].y,rise[j].z,t));};
    // A stripe on the surface along seam j, or up it at one place.
    const auto seam=[&](std::size_t j,float half,Mat m) {
        const auto lean=[&](float t) {
            const V3 d=unit(on(std::min(j+1,rise.size()-1),t)-on(j>0 ? j-1 : j,t));
            return d*half;
        };
        const V3 a=on(j,0),b=on(j,1),da=lean(0),db=lean(1);
        face(a-da,b-db,b+db,a+da,m);
    };
    for (std::size_t j=1;j<rise.size();++j) if (smoked(number+int(j-1)*(detail==0 ? 1 : detail==1 ? 2 : 3)/3))
        face(on(j-1,0),on(j-1,1),on(j,1),on(j,0),Smoked);
    const Mat line{mixColor(0xe9eef0,color,.25f),.5f,0,.30f,Surface::Marking},bright{color,.5f,0,.75f,Surface::Marking};
    // Seams that run level tell how high it is and seams that run up tell which way is up.
    for (std::size_t j=1;j+1<rise.size();++j) {
        const bool ring=j==bent;
        if (detail==2 ? ring : ring || j<=bent || (j-bent)%(detail ? 2 : 3)==0) seam(j,ring ? .16f : detail ? .06f : .045f,ring ? bright : line);
    }
    if (detail<2) for (std::size_t j=1;j<rise.size();++j) {
        const float t=.045f/width*(detail ? 1.6f : 1.f);
        face(on(j-1,0),on(j-1,t),on(j,t),on(j,0),line);
    }
    // Arrows show that the way goes on up the wall.
    if (detail<2 && !bay.mouth && !deck && number%3==1 && width>6) for (std::size_t j=1;j<4;++j) for (float side:{-1.f,1.f}) {
        const auto arm=[&](std::size_t k,float t) {return on(k,t)+unit(on(k+1,t)-on(k,t))*.45f;};
        const float t=.5f+side*1.7f/width;
        if (side>0) face(on(j,.5f),on(j-1,t),arm(j-1,t),arm(j,.5f),bright);
        else face(on(j-1,t),on(j,.5f),arm(j,.5f),arm(j-1,t),bright);
    }

    // Behind the foot stands the wall that the street sees.
    if (!bay.mouth && !deck) {
        constexpr float back=-.5f;
        const float top=std::max(sillA,sillB)-.05f+pad;
        band(0,0,0,top,0,1,solid);
        const V3 a=at(0,back,0),b=at(1,back,0),up=Up*top;
        face(b,a,a+up,b+up,solid);
        band(0,top,back,top,0,1,cap);
    }
    if (bay.mouth) {
        // The lower edge over the gate. Soft strips hang from it: only wheels on the ground get out.
        const float edge=rise.front().x,sill=StuntPark::GateHeight;
        const auto beam=[&](float inset0,float z0,float inset1,float z1,Mat m) {band(inset0,z0,inset1,z1,0,1,m);};
        beam(edge,sill-.62f,edge,sill,enamel);
        beam(edge-.6f,sill-.62f,edge,sill-.62f,enamel);
        beam(edge+.02f,sill-.16f,edge+.02f,sill,cap);
        {
            const V3 a=at(0,edge-.6f,sill-.62f),b=at(1,edge-.6f,sill-.62f),up=Up*.62f;
            face(b,a,a+up,b+up,enamel);
        }
        constexpr float hang=4,tip=.22f;
        const float inset=edge-.27f;
        const auto cloth=[&](float z0,float z1,float t0,float t1,Mat m) {
            band(inset,z0,inset,z1,t0,t1,m);
            band(inset-.02f,z1,inset-.02f,z0,t0,t1,m); // Upside down, so it looks the other way.
        };
        const int strips=detail==0 ? int(width/.65f) : detail==1 ? int(width/1.3f) : 1;
        const float gap=detail==2 ? 0.f : .05f/width;
        for (int i=0;i<strips;++i) {
            const float t0=float(i)/strips+gap,t1=float(i+1)/strips-gap;
            cloth(hang+tip,sill-.6f,t0,t1,{i%2 ? mixColor(enamel.color,color,.30f) : mixColor(enamel.color,color,.62f),.8f,0,.10f});
            cloth(hang,hang+tip,t0,t1,cap);
        }
    }
    // Both cheeks of the gate, from the solid foot back to the edge.
    if (const float gate=park.entrance.y-park.center.y; bay.a.x>0 && std::abs(in.y)<.01f && !bay.mouth) for (float side:{0.f,1.f}) {
        const V2 p=side>0 ? bay.b : bay.a;
        if (std::abs(std::abs(p.y-gate)-StuntPark::EntranceHalfWidth)>.05f) continue;
        const float dark=p.y>gate ? 1.f : -1.f;
        const int n=detail==2 ? 3 : 8;
        for (int i=0;i<n;++i) {
            const float most=bend*(1-std::sin(RimAngle)),u=most*float(i)/n,v=most*float(i+1)/n;
            const auto top=[&](float d) {return std::min(StuntPark::GateHeight,.05f+bend-std::sqrt(std::max(0.f,bend*bend-(bend-d)*(bend-d))));};
            const V3 a{p.x-u,p.y,0},b{p.x-v,p.y,0};
            if (dark>0) g.quad(b,a,a+Up*top(u),b+Up*top(v),solid);
            else g.quad(a,b,b+Up*top(v),a+Up*top(u),solid);
        }
    }
    if (detail<2 && !bay.mouth && !deck && number%3==1 && width>6 && sillA<.06f && sillB<.06f) { // Names for the street.
        const std::string_view name=Sponsors[std::size_t(number/3)%std::size(Sponsors)];
        const V3 board=V3{middle-in*.53f,pad-.85f},read=cross(V3{-in,0},Up),half=read*(.5f*width-.35f),up=Up*.5f;
        g.quad(board+half-up,board-half-up,board-half+up,board+half+up,{0xe9e9e2,.6f,0,.16f});
        g.text(board-V3{in*.02f,0},read,Up,name,std::min(.86f,(width-1.2f)/(.62f*float(name.size()))),{enamel.color,.6f},.60f);
    }

    // The post on the first side.
    const auto rib=[&](V2 q) {return V3{bay.a+bay.inA*q.x,q.y};};
    const auto outward=[&](V2 q) { // From the net to the outside, square to it.
        const float a=q.y<=wall ? 0.f : std::acos(clamp(1-q.x/vault,0,1));
        return V3{bay.inA*-std::cos(a),std::sin(a)};
    };
    std::vector<V2> frame{{0,pad},{0,wall}}; // It stands on the edge, behind the bend.
    for (int i=1,n=detail==2 ? 4 : detail ? 6 : 12;i<=n;++i) {
        const float a=.5f*Pi*i/n;
        frame.push_back({vault*(1-std::cos(a)),wall+vault*std::sin(a)});
    }
    if (!bay.main) {
        for (std::size_t j=1;j<frame.size();++j) {
            if (bay.mouth && j==1) continue;
            g.tube(rib(frame[j-1])+outward(frame[j-1])*.34f,rib(frame[j])+outward(frame[j])*.34f,.085f,enamel,3,false);
        }
        return;
    }
    // A main rib is a truss: two chords and the lacing between them. It thins out towards the roof.
    const bool portal=park.avenueHalf>0 && std::abs(std::abs(bay.a.x)-park.avenueHalf)<.1f; // Stands on the beam over the street.
    const float ground=portal || deck ? StuntPark::Deck : bay.mouth ? StuntPark::GateHeight : 0.f;
    const auto depth=[&](V2 q) {return lerp(1.5f,.45f,sat((q.y-pad)/(wall+vault-pad)));};
    const Mat paint{mixColor(enamel.color,0x9fb0b6,.34f),.45f,.3f,0,Surface::Metal};
    std::vector<V2> knots{{0,ground},{0,pad}};
    const int half=detail ? 1 : 3;
    for (int k=1;k<=half;++k) knots.push_back({0,lerp(pad,wall,float(k)/half)});
    knots.insert(knots.end(),frame.begin()+2,frame.end());
    for (std::size_t j=1;j<knots.size();++j) {
        const V2 p=knots[j-1],q=knots[j];
        const V3 innerA=rib(p)+outward(p)*.4f,innerB=rib(q)+outward(q)*.4f;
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
    if (detail<2) g.ellipsoid(rib({0,wall})+outward({0,wall})*.4f,{.3f,.3f,.3f},lit(color,3.2f),5,3);
}

// The flat part, 50 m up. Clear panels between bright seams, so that the sky stays open.
void cageRoof(Geo g,const Cell& cell,const StuntPark& park,Mat enamel,RGB color,int detail) {
    const V2 low=V2{cell.x*CellSize,cell.y*CellSize}-park.center,high=low+V2{CellSize,CellSize};
    const V2 reach=park.half-V2{StuntPark::NetVault,StuntPark::NetVault},s=park.half-V2{StuntPark::Corner,StuntPark::Corner};
    const float z=StuntPark::NetWall+StuntPark::NetVault;
    const Mat line{mixColor(0xe9eef0,color,.25f),.5f,0,.30f,Surface::Marking},bright{color,.5f,0,.75f,Surface::Marking};
    const V2 a{std::max(low.x,-reach.x),std::max(low.y,-reach.y)},b{std::min(high.x,reach.x),std::min(high.y,reach.y)};
    const Grid columns(s.x),rows(s.y);
    for (int i=-2;i<columns.count+2;++i) for (int j=-2;j<rows.count+2;++j) { // The grid goes on beyond the last seams.
        const V2 p{std::max(a.x,columns.at(i)),std::max(a.y,rows.at(j))},q{std::min(b.x,columns.at(i+1)),std::min(b.y,rows.at(j+1))};
        if (q.x>p.x && q.y>p.y && smoked(i+j+4)) g.quad({p.x,p.y,z},{p.x,q.y,z},{q.x,q.y,z},{q.x,p.y,z},Smoked);
    }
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
            const V3 wide=(alongX ? V3{0,1,0} : V3{-1,0,0})*(main ? .11f : .06f);
            g.quad(p-wide,p+wide,q+wide,q-wide,main ? bright : line);
            if (main) {
                g.tube(p+Up*.4f,q+Up*.4f,.16f,{enamel.color,.5f,.3f,0,Surface::Metal},detail ? 3 : 4,false);
            }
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
    if (!out.mesh.fixturesOnly()) cageRoof(g,cell,park,enamel,color,detail);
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
