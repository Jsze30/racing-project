#include "NSPark.h"
#include "NSMesh.h"

// What makes a place of a stunt park: its painted floor, the street below the deck of Breakwater, and everything
// that stands around it. Nothing here is in the way of a car inside. Heights are above the shelf.
namespace night {

// From the Speedway.
void lowStand(Tile& out,const Frame& at,float length,int rows,float low,int index,int bays,int detail); // The first row stands `low` above the ground on -Y, the others climb along +Y.
void videoBoard(Tile& out,const Frame& at,float width,float height,float foot,std::string_view name,int campaign,int detail); // Looks towards -Y.
void foodStall(Geo g,int kind,unsigned seed,int detail); // Serves towards -Y.

namespace {

// The paint of the floor is cut out of its paving, so every spot has one color and nothing lies on top of anything else.
struct Tone {RGB color; float rubber=0,glow=.2f;};
struct Patch {std::vector<V2> edge; Tone tone; bool fine; V2 low,high;}; // Convex, counterclockwise, in metres from the middle of the park.
// The obstacles carry the strong colors. The floor stays dark and quiet, so that their feet stand out.
struct Palette {RGB base,lane; std::array<RGB,3> mural,cloth;};
constexpr Palette Harbor{0x3b4753,0x4d5c6a,{0x2f5a72,0x3f7a7b,0x94876c},{0x2b9c9a,0xe0823c,0xe9e5d8}},
                  Furnace{0x413d3a,0x55504b,{0x6b392f,0x8a6836,0x2e2c2b},{0x9c3826,0xd89a30,0xe6dac2}};
constexpr float PavingTop=.056f;

float area(const std::vector<V2>& p) {
    float sum=0;
    for (std::size_t i=2;i<p.size();++i) sum+=cross(p[i-1]-p[0],p[i]-p[0]);
    return .5f*sum;
}
std::vector<V2> cut(const std::vector<V2>& p,V2 a,V2 b) { // What lies to the left of the way from a to b.
    std::vector<V2> out;
    for (std::size_t i=0;i<p.size();++i) {
        const V2 &u=p[i],&v=p[(i+1)%p.size()];
        const float du=cross(b-a,u-a),dv=cross(b-a,v-a);
        if (du>=0) out.push_back(u);
        if ((du>=0)!=(dv>=0)) out.push_back(u+(v-u)*(du/(du-dv)));
    }
    return out;
}

struct Painter { // Later patches cover earlier ones.
    const StuntPark& park;
    std::vector<Patch> out{};
    void patch(std::vector<V2> edge,Tone tone,bool fine=false) {
        // An edge without a length cuts nothing off, and the ground below it would show as well.
        const auto same=[](V2 a,V2 b) {return len(a-b)<.001f;};
        edge.erase(std::unique(edge.begin(),edge.end(),same),edge.end());
        if (same(edge.front(),edge.back())) edge.pop_back();
        if (edge.size()<3) return;
        const float size=area(edge);
        if (std::abs(size)<.01f) return;
        if (size<0) std::reverse(edge.begin(),edge.end());
        V2 low=edge[0],high=low;
        for (V2 p:edge) {
            low={std::min(low.x,p.x),std::min(low.y,p.y)};
            high={std::max(high.x,p.x),std::max(high.y,p.y)};
        }
        out.push_back({std::move(edge),tone,fine,low,high});
    }
    // A band between two lines of as many points. Each piece of it may be bent, so it goes in as two triangles there.
    void band(const std::vector<V2>& a,const std::vector<V2>& b,Tone tone,bool fine=false) {
        for (std::size_t i=1;i<a.size();++i) {
            const V2 p=a[i-1],q=a[i],r=b[i],s=b[i-1];
            const float turns[]{cross(q-p,r-q),cross(r-q,s-r),cross(s-r,p-s),cross(p-s,q-p)};
            const auto [least,most]=std::minmax_element(std::begin(turns),std::end(turns));
            if (*least*(*most)>=0) patch({p,q,r,s},tone,fine);
            else {
                patch({p,q,r},tone,fine);
                patch({p,r,s},tone,fine);
            }
        }
    }
    void disc(V2 c,float r,Tone tone) {
        std::vector<V2> edge;
        for (int i=0;i<48;++i) edge.push_back(c+dir(Tau*float(i)/48)*r);
        patch(std::move(edge),tone);
    }
};

struct Lane {V2 foot,way; float half,length; bool open;}; // The way points at the obstacle. Open where nothing stands at the far end.

std::vector<Lane> lanesOf(const StuntPark& park) {
    const ParkLayout& layout=parkLayout(park);
    std::vector<Lane> lanes;
    const auto add=[&](V2 foot,V2 way,float width) {
        Lane lane{foot,way,clamp(.5f*width,3.5f,11.f)+.8f,0,true};
        for (float s=1;s<120;s+=1) {
            const V2 p=foot-way*s;
            if (park.edge(p)<1 || (s>4 && park.rise(p)>.15f)) {
                lane.open=false;
                break;
            }
            lane.length=s;
        }
        if (lane.length<8) return;
        if (lane.open) lane.length=48;
        else lane.length+=2; // On below whatever it leads to.
        lanes.push_back(lane);
    };
    for (const ParkPiece& piece:layout.pieces) {
        if (piece.shape!=ParkPiece::Shape::Run || piece.base>0 || piece.width>100) continue;
        for (bool far:{false,true}) {
            const Knot& foot=far ? piece.line.back() : piece.line.front();
            if (foot.z<.05f) add(piece.world({foot.d,0}),dir(piece.yaw)*(far ? -1.f : 1.f),piece.width);
        }
    }
    for (const ParkTrack& track:layout.tracks) for (bool far:{false,true}) {
        const Frame& end=far ? track.line.back() : track.line.front();
        if (std::abs(end.origin.z)<.3f) add(end.origin.xy(),unit(end.x.xy())*(far ? -1.f : 1.f),2*std::min(track.half,8.f));
    }
    return lanes;
}

// The biggest empty places of a park, as middle and radius, away from obstacles and lanes.
std::vector<std::pair<V2,float>> emptyPlaces(const StuntPark& park,const std::vector<Lane>& lanes,std::size_t most) {
    constexpr float step=4;
    const V2 h=park.half;
    const float apart=.3f*std::max(h.x,h.y); // One in each part of the park.
    const int across=int(2*h.x/step),along=int(2*h.y/step);
    const auto at=[&](int i,int j) {return V2{(float(i)+.5f)*step-h.x,(float(j)+.5f)*step-h.y};};
    std::vector<V2> taken;
    const auto& tracks=parkLayout(park).tracks;
    for (int j=0;j<along;++j) for (int i=0;i<across;++i) {
        const V2 p=at(i,j);
        bool used=park.edge(p)<4 || park.bridges(p) || park.rise(p)>PavingTop+.02f;
        for (const ParkTrack& track:tracks) used|=p.x>track.low.x-2 && p.x<track.high.x+2 && p.y>track.low.y-2 && p.y<track.high.y+2;
        for (const Lane& lane:lanes) {
            const V2 d=p-lane.foot;
            const float back=-dot(d,lane.way);
            used|=back>-2 && back<lane.length && std::abs(cross(lane.way,d))<lane.half;
        }
        if (used) taken.push_back(p);
    }
    std::vector<std::pair<V2,float>> places;
    while (places.size()<most) {
        std::pair<V2,float> best{{},0};
        for (int j=0;j<along;j+=2) for (int i=0;i<across;i+=2) {
            const V2 p=at(i,j);
            float room=44;
            for (const auto& [c,r]:places) room=std::min(room,len(p-c)-r-apart);
            for (std::size_t k=0;k<taken.size() && room>best.second;++k) room=std::min(room,len(p-taken[k])-step);
            if (room>best.second) best={p,room};
        }
        if (best.second<9) break;
        places.push_back(best);
    }
    return places;
}

std::vector<Patch> paintOf(const StuntPark& park) {
    const bool marine=park.avenueHalf>0;
    const Palette& hue=marine ? Harbor : Furnace;
    Painter to{park};
    const V2 h=park.half;
    const std::vector<Lane> lanes=lanesOf(park);
    // Lanes from one obstacle to the next, one step lighter. An open end has a point.
    for (const Lane& lane:lanes) {
        const V2 end=lane.foot-lane.way*lane.length,side=right(lane.way)*lane.half,foot=lane.foot+lane.way*2;
        const Tone tone{hue.lane,std::abs(lane.way.x)>.95f ? .34f : 0.f};
        if (lane.open) to.patch({foot-side,end-side,end-lane.way*lane.half,end+side,foot+side},tone);
        else to.patch({foot-side,end-side,end+side,foot+side},tone);
    }
    // Bright lines only where one takes off or lands.
    const RGB light=marine ? 0x51e5df : 0xff9042;
    for (const Lane& lane:lanes) for (float hand:{-1.f,1.f}) {
        const V2 side=right(lane.way)*hand,a=lane.foot+side*(lane.half-.3f)-lane.way*.4f,b=a-lane.way*std::min(16.f,.5f*lane.length);
        to.patch({a,b,b+side*.3f,a+side*.3f},{0xe7e7d9,0,.3f});
    }
    // A few big murals where nothing else is.
    const auto arch=[](float x) {return std::sqrt(std::max(0.f,1-x*x));};
    for (const auto& [c,r]:emptyPlaces(park,lanes,3)) {
        if (marine) { // Three waves below a sun.
            to.disc(c,r,{hue.mural[0]});
            to.disc(c+V2{.30f*r,.36f*r},.26f*r,{hue.mural[2]});
            for (int k=0;k<3;++k) {
                std::vector<V2> a,b;
                const float y=(.02f-.29f*float(k))*r,reach=arch(std::abs(y)/r+.20f)*r;
                for (int i=0;i<=24;++i) {
                    const float x=reach*(float(i)/12-1),wave=std::sin(float(i)/24*3*Tau+1.3f*float(k));
                    a.push_back(c+V2{x,y+.055f*r*wave});
                    b.push_back(c+V2{x,y+.055f*r*wave-.13f*r*arch(x/reach)});
                }
                to.band(a,b,{hue.mural[1]});
            }
        } else { // The fire in the kiln.
            to.disc(c,r,{hue.mural[2]});
            for (int i=0;i<12;++i) {
                const float a=Tau*(float(i)+.5f)/12;
                const V2 tip=dir(a)*((i%2 ? .74f : .94f)*r),wide=dir(a+.5f*Pi)*(.155f*r),root=dir(a)*(.42f*r);
                to.patch({c+root-wide,c+tip,c+root+wide,c},{hue.mural[i%2 ? 1 : 0]});
            }
            to.disc(c,.40f*r,{hue.mural[2]});
            to.disc(c,.33f*r,{hue.mural[1]});
            to.disc(c,.18f*r,{hue.mural[0]});
        }
    }
    // The way in from the gate.
    const float gate=park.entrance.y-park.center.y;
    for (float side:{-1.f,1.f}) {
        const float y=gate+side*(StuntPark::EntranceHalfWidth-4.75f);
        to.patch({{h.x,y},{h.x-40,y},{h.x-40,y+side*.4f},{h.x,y+side*.4f}},{light,0,.34f});
    }
    // Where somebody turned on the spot.
    unsigned seed=marine ? 77 : 41;
    for (int found=0,tries=0;found<16 && tries<300;++tries) {
        seed=mixBits(seed+19);
        const V2 c{(float(seed&1023)/511.5f-1)*(h.x-34),(float(seed>>10&1023)/511.5f-1)*(h.y-34)};
        const float r=4.5f+float(seed>>20&7)*.5f,from=float(seed>>23&63)*.1f,arc=3.4f+float(seed>>29)*.35f;
        bool level=!park.bridges(c);
        for (int i=0;i<8 && level;++i) level=park.rise(c+dir(Tau*float(i)/8)*(r+2))<PavingTop+.02f;
        if (!level) continue;
        ++found;
        for (float off:{0.f,1.6f}) {
            std::vector<V2> a,b;
            for (int i=0;i<=26;++i) {
                const float t=from+arc*float(i)/26,grow=(r+off)*(1+.05f*float(i)/26);
                a.push_back(c+dir(t)*grow);
                b.push_back(c+dir(t)*(grow+.26f));
            }
            to.band(a,b,{0x1c1e20,0,0},true);
        }
    }
    return to.out;
}

struct Ground { // One tile, in metres from the middle of the park.
    Geo g;
    const Cell& cell;
    const StuntPark& park;
    bool here(V2 p) const {return cell.x==cellCoord(park.center.x+p.x) && cell.y==cellCoord(park.center.y+p.y);}
};

// The street below the deck: light walls, two lines of lamps and a portal at each end.
void tunnel(Tile& out,const Ground& to,Mat enamel,RGB color,int detail) {
    const StuntPark& park=to.park;
    constexpr float bay=16,soffit=StuntPark::Deck-1,skirt=.12f;
    const float w=park.avenueHalf,end=park.half.y;
    const Mat tile{0xc4cac8,.38f,.08f,.05f},dark{0x2b3438,.6f,.1f},lamp=lit(0xfff1da,3.4f),strip=lit(color,1.9f);
    for (float y=-end;y<end-.1f;y+=bay) {
        const V2 middle{0,y+.5f*bay};
        if (!to.here(middle)) continue;
        Geo g=to.g.local({middle,0});
        g.roof({0,0,StuntPark::Deck-.5f},{2*w,bay,1}); // Keeps the camera of a car on the street below it.
        bool fixed=false;
        for (float side:{-1.f,1.f}) fixed|=g.local({side*(w+.3f),0,0}).fixture({.6f,bay},soffit-.3f);
        if (fixed || out.mesh.fixturesOnly()) continue;
        const float half=.5f*bay;
        for (float side:{-1.f,1.f}) {
            const float x=side*(w-skirt);
            const auto wall=[&](float z0,float z1,Mat m,float off=0) {
                const float at=x-side*off;
                if (side<0) g.quad({at,-half,z0},{at,half,z0},{at,half,z1},{at,-half,z1},m,{bay/3,(z1-z0)/3});
                else g.quad({at,half,z0},{at,-half,z0},{at,-half,z1},{at,half,z1},m,{bay/3,(z1-z0)/3});
            };
            wall(0,1.1f,dark);
            wall(1.1f,3.9f,tile);
            wall(3.9f,soffit,dark);
            wall(1.1f,1.26f,strip,.015f);
            if (!detail) for (int i=0;i<4;++i) { // Joints between the panels.
                const float v=-half+4.f*i;
                const float at=x-side*.012f;
                if (side<0) g.quad({at,v,1.26f},{at,v+.05f,1.26f},{at,v+.05f,3.9f},{at,v,3.9f},dark);
                else g.quad({at,v+.05f,1.26f},{at,v,1.26f},{at,v,3.9f},{at,v+.05f,3.9f},dark);
            }
            // Lamps in the ceiling, over the middle of each half of the street.
            const float over=side*.36f*w;
            if (detail<2) g.box({over,0,soffit-.05f},{.62f,bay*.5f+.3f,.10f},dark);
            g.quad({over-.24f,bay*.25f,soffit-.11f},{over+.24f,bay*.25f,soffit-.11f},{over+.24f,-bay*.25f,soffit-.11f},{over-.24f,-bay*.25f,soffit-.11f},lamp);
        }
        if (detail<2 && (int(std::lround((y+end)/bay))&1)==0)
            out.lights.push_back({g.frame.point({0,0,soffit-.3f}),0xfff1da,24,9000,-Up,72,soffit-.3f});
    }
    for (float side:{-1.f,1.f}) {
        const V2 mouth{0,side*end};
        if (!to.here(mouth-V2{0,side}) || out.mesh.fixturesOnly()) continue;
        Geo g=to.g.local({mouth,0},side*.5f*Pi); // +X leaves the park.
        constexpr float top=StuntPark::Deck+.02f;
        // The beam hangs from the deck down to the ceiling of the tunnel, and two pylons carry it.
        g.box({.62f,0,.5f*(soffit+top)},{1.24f,2*w+3.2f,top-soffit},enamel);
        for (float hand:{-1.f,1.f}) {
            g.box({.62f,hand*(w+.8f),.5f*soffit},{1.24f,1.6f,soffit},enamel);
            g.box({1.26f,hand*(w+.14f),.5f*soffit},{.06f,.16f,soffit},strip);
        }
        g.box({1.26f,0,soffit+.09f},{.06f,2*w+.4f,.14f},strip);
        if (detail==2) continue;
        g.text({1.27f,0,.5f*(soffit+top)+.08f},{0,-1,0},Up,"CLEARANCE 5.2 M",.52f,lit(0xffffff,2.1f),.62f);
    }
}

// Where something stands: a side of the park, a station along it and the distance out from the edge. Its +Y leads away.
struct Place {
    V2 out; float along,off; int size=0;
    Frame frame(const StuntPark& park) const {
        const V2 side=-right(out);
        return pose({park.center+V2{out.x*(park.half.x+off),out.y*(park.half.y+off)}+side*along,Shelf},heading(side));
    }
};
constexpr V2 East{1,0},West{-1,0},South{0,-1},North{0,1};
struct Grounds {std::vector<Place> stands,screens,stalls,boxes,towers,trucks;};
// Measured against the streets and the houses around each park.
const Grounds& grounds(bool marine) {
    static const Grounds breakwater{
        {{South,156,2.6f,5},{South,-156,2.6f,5},{North,-56,2.6f,4},{North,100,2.6f,4},{East,-46,2.6f,4},{East,58,2.6f,4}},
        {{West,0,4.2f},{South,222,4.2f},{South,-100,4.2f}},
        {{South,132,21},{South,144,21},{South,156,21},{South,-150,21},{South,-162,21},{North,-50,21},{North,-62,21},{East,-13,9},{East,25,9}},
        {{North,-222,8},{North,-214,8},{South,-206,20},{South,-206,24}},
        {{South,-198,3.4f},{West,40,3.4f}},
        {{South,-216,12},{North,100,19},{East,-84,9}}
    };
    static const Grounds kiln{
        {{East,-48,2.2f,5},{East,112,2.2f,5},{East,62,2.2f,2},{East,-124,2.2f,5},{West,-10,2.6f,6},{West,-190,2.6f,5},{South,0,2.6f,5}},
        {{West,-100,4.2f},{South,-110,4.2f},{North,36,4.2f},{East,-178,4.2f}},
        {{West,-34,21},{West,-22,21},{West,-10,21},{West,2,21},{West,-196,21},{West,-184,21},{South,-6,21},{South,6,21},{East,9,9},{East,46,9}},
        {{South,70,7},{South,78,7},{South,78,11},{West,60,7},{West,60,11}},
        {{East,-86,3.4f},{West,40,3.4f},{North,8,3.4f}},
        {{West,92,10},{West,92,16},{South,52,14},{East,-206,9}}
    };
    return marine ? breakwater : kiln;
}

void banner(Geo g,RGB color,int detail) { // A tall cloth on a mast. It shows above the pads.
    constexpr float height=17;
    if (g.fixture({.3f,.3f},height)) return;
    if (g.mesh.fixturesOnly()) return;
    g.tube({},Up*height,.09f,steel(0xa3afb4,.4f),detail ? 3 : 5,false);
    const Mat cloth{color,.8f,0,.22f};
    const int parts=detail ? 1 : 3;
    const auto edge=[&](int i,float y) {return V3{y*.1f*std::sin(3.f*float(i)/parts),y,height-.3f-7.6f*float(i)/parts};};
    for (int i=0;i<parts;++i) {
        const V3 a=edge(i,.1f),b=edge(i+1,.1f),c=edge(i+1,2.1f),d=edge(i,2.1f);
        g.quad(b,c,d,a,cloth);
        g.quad(c-V3{.02f,0,0},b-V3{.02f,0,0},a-V3{.02f,0,0},d-V3{.02f,0,0},cloth);
    }
}

void judgesTower(Geo g,Mat enamel,RGB color,int detail) { // Looks over the net towards -Y.
    constexpr float floor=11.5f,roof=15.4f;
    if (g.fixture({6.4f,4.8f},roof) || g.mesh.fixturesOnly()) return;
    const Mat steelwork=steel(0x5d6a72,.5f);
    for (float x:{-2.8f,2.8f}) for (float y:{-2.f,2.f}) g.box({x,y,.5f*floor},{.3f,.3f,floor},steelwork);
    if (detail<2) for (int i=0;i<3;++i) for (float y:{-2.f,2.f}) {
        const float a=.4f+3.6f*float(i),side=i%2 ? -2.8f : 2.8f;
        g.beam({-side,y,a},{side,y,a+3.6f},.14f,.14f,steelwork);
    }
    g.box({0,0,floor},{6.6f,5.f,.4f},enamel);
    g.box({0,-.1f,roof},{7.4f,6.f,.35f},enamel);
    g.box({0,1.9f,.5f*(floor+roof)},{6.2f,.2f,roof-floor},enamel);
    for (float x:{-3.1f,3.1f}) g.box({x,0,.5f*(floor+roof)},{.2f,4.4f,roof-floor},enamel);
    g.box({0,-2.35f,floor+.7f},{6.4f,.16f,1.f},{color,.5f,0,.2f});
    g.box({0,-3.12f,roof},{7.4f,.06f,.12f},lit(color,2.4f));
    g.box({0,1.7f,.5f*(floor+roof)+.4f},{5.6f,.06f,2.f},lit(0xffe6c0,1.1f));
    if (detail==2) return;
    g.text({0,-2.45f,floor+.7f},{-1,0,0},Up,"JUDGES",.74f,lit(0xffffff,1.6f));
    if (!detail) for (int i=0;i<3;++i) traveller(g.local({-1.9f+1.9f*float(i),-1.3f,floor+.2f},-.5f*Pi),mixBits(91u+unsigned(i)),false);
}

void lorry(Geo g,RGB color,std::string_view name,unsigned seed,int detail) { // Parked along X.
    if (g.fixture({17,2.6f},4.1f) || g.mesh.fixturesOnly()) return;
    semiTrailer(g.local({.52f,0,0}),Load::Cold,color,name,seed,detail);
    truckCab(g.local({1.f,0,0}),0xe9ecec,seed,true,detail);
}

} // namespace

// The level floor in its colors, and the deck over a street that runs through.
void parkFloor(Geo g,const StuntPark& park,int detail) {
    static const std::array<std::vector<Patch>,2> paints{paintOf(StuntParks[0]),paintOf(StuntParks[1])};
    const auto& paint=paints[std::size_t(&park-StuntParks.data())];
    const Palette& hue=park.avenueHalf>0 ? Harbor : Furnace;
    const V2 cell=g.frame.origin.xy()-park.center;
    const auto lay=[&](const std::vector<V2>& p,float z,Tone tone) {
        // Poured in bays like an airfield, whose runways carry the rubber of the lanes.
        const Mat m{tone.color,.64f,-(tone.rubber>0 ? 5.f : 4.f)-float(Cover::Count)-tone.rubber,tone.glow,Surface::Concrete};
        std::vector<std::uint32_t> at;
        for (V2 v:p) at.push_back(g.vertex({v-cell,z},Up,v*.2f,m));
        for (std::size_t i=2;i<at.size();++i) g.face(at[0],at[i-1],at[i]);
    };
    const auto tile=[&](V2 low,V2 high,float z) {
        if (high.x-low.x<.01f || high.y-low.y<.01f) return;
        std::vector<std::vector<V2>> rest{{low,{high.x,low.y},high,{low.x,high.y}}},next;
        for (auto it=paint.rbegin();it!=paint.rend() && !rest.empty();++it) {
            const Patch& patch=*it;
            if ((detail && patch.fine) || patch.high.x<=low.x || patch.high.y<=low.y || patch.low.x>=high.x || patch.low.y>=high.y) continue;
            next.clear();
            for (std::vector<V2>& whole:rest) {
                std::vector<V2> in=whole;
                const std::size_t n=patch.edge.size();
                for (std::size_t i=0;i<n && in.size()>2;++i) in=cut(in,patch.edge[i],patch.edge[(i+1)%n]);
                if (in.size()<3 || area(in)<.002f) {
                    next.push_back(std::move(whole));
                    continue;
                }
                lay(in,z,patch.tone);
                for (std::size_t i=0;i<n && whole.size()>2;++i) {
                    const V2 a=patch.edge[i],b=patch.edge[(i+1)%n];
                    std::vector<V2> off=cut(whole,b,a);
                    if (off.size()>2 && area(off)>.002f) next.push_back(std::move(off));
                    whole=cut(whole,a,b);
                }
            }
            std::swap(rest,next);
        }
        for (const auto& p:rest) lay(p,z,{hue.base});
    };
    constexpr float step=CellSize/4;
    const float w=park.avenueHalf;
    for (int j=0;j<4;++j) for (int i=0;i<4;++i) {
        V2 low=cell+V2{i*step,j*step},high=low+V2{step,step};
        low={std::max(low.x,-park.half.x),std::max(low.y,-park.half.y)};
        high={std::min(high.x,park.half.x),std::min(high.y,park.half.y)};
        if (w<=0) {
            tile(low,high,PavingTop);
            continue;
        }
        tile(low,{std::min(high.x,-w),high.y},PavingTop);
        tile({std::max(low.x,w),low.y},high,PavingTop);
        const V2 a{std::max(low.x,-w),low.y},b{std::min(high.x,w),high.y};
        if (b.x-a.x<.01f || b.y-a.y<.01f) continue;
        tile(a,b,StuntPark::Deck+PavingTop);
        constexpr float under=StuntPark::Deck-1;
        g.quad({V2{a.x,a.y}-cell,under},{V2{a.x,b.y}-cell,under},{V2{b.x,b.y}-cell,under},{V2{b.x,a.y}-cell,under},laid(Cover::Cast,0x7d8a8b,.67f));
    }
}

void parkScene(Tile& out,const Cell& cell,const StuntPark& park,Mat enamel,RGB color,int detail) {
    const Ground to{{out.mesh,pose({park.center,Shelf},0)},cell,park};
    const bool marine=park.avenueHalf>0;
    if (marine) tunnel(out,to,enamel,color,detail);

    const Grounds& around=grounds(marine);
    const auto here=[&](V3 p) {return cell.x==cellCoord(p.x) && cell.y==cellCoord(p.y);};
    const float wall=park.rise({0,.5f-park.half.y})+1.5f; // The top of the pads. Everybody looks over it.
    for (const Place& place:around.stands) for (int i=0;i<place.size;++i) {
        constexpr float bay=12;
        const Frame at=place.frame(park).compose(pose({bay*(float(i)-.5f*float(place.size-1)),0,0},0));
        if (here(at.origin)) lowStand(out,at,bay,marine ? 9 : 8,std::max(wall,marine ? 7.2f : 10.f)+.7f,i,place.size,detail);
    }
    int which=marine ? 1 : 3;
    for (const Place& place:around.screens) {
        const Frame at=place.frame(park);
        if (here(at.origin)) videoBoard(out,at,30,13,marine ? 10.f : 13.f,park.name,which,detail);
        which+=3;
    }
    unsigned seed=marine ? 5 : 11;
    for (const Place& place:around.stalls) {
        ++seed;
        const Geo g{out.mesh,place.frame(park)};
        if (here(g.frame.origin)) foodStall(g,int(seed),mixBits(seed),detail);
    }
    for (const Place& place:around.boxes) {
        ++seed;
        const Geo g{out.mesh,place.frame(park)};
        if (here(g.frame.origin)) freightBox(g,-1,seed%2 ? color : 0xe4e2d8,false,detail);
    }
    for (const Place& place:around.towers) {
        const Geo g{out.mesh,place.frame(park)};
        if (here(g.frame.origin)) judgesTower(g,enamel,color,detail);
    }
    for (const Place& place:around.trucks) {
        ++seed;
        const Geo g{out.mesh,place.frame(park)};
        if (here(g.frame.origin)) lorry(g,seed%2 ? color : enamel.color,marine ? "WAKEBELL" : "KITE",seed,detail);
    }
    // Banners all the way round, wherever nothing else looks over the net.
    const Palette& hue=marine ? Harbor : Furnace;
    const RGB cloths[]{color,hue.cloth[0],hue.cloth[1],hue.cloth[2]};
    const float gate=park.entrance.y-park.center.y;
    for (V2 side:{East,West,South,North}) {
        const float reach=(side.x!=0 ? park.half.y : park.half.x)-StuntPark::Corner;
        const int count=int(2*reach/15);
        for (int i=0;i<=count;++i) {
            const Place place{side,reach*(2*float(i)/count-1),2.7f};
            const Geo g{out.mesh,place.frame(park)};
            if (!here(g.frame.origin)) continue;
            const V2 at=g.frame.origin.xy()-park.center;
            bool free=std::abs(at.x)>park.avenueHalf+4 && (side.x<=0 || std::abs(at.y-gate)>StuntPark::EntranceHalfWidth+3);
            const auto clear=[&](const std::vector<Place>& others,float half,float each) {
                for (const Place& other:others) if (other.out.x==side.x && other.out.y==side.y)
                    free&=std::abs(other.along-place.along)>half+each*float(other.size);
            };
            clear(around.stands,2,6);
            clear(around.screens,17,0);
            clear(around.towers,6,0);
            clear(around.boxes,6,0);
            if (free) banner(g,cloths[std::size_t(i)%4],detail);
        }
    }
}

} // namespace night
