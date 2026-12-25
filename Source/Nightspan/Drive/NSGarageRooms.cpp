#include "NSGame.h"
#include "NSMesh.h"

namespace night {

Lot Garage::lot() const {
    const V2 in=dir(pad.yaw);
    return {{{pad.p.xy()+in*(door+.5f*outline.x),0},outline,heading(-in),height},zoneAt(pad.p.xy()),
            Landmark::Garage,mixBits(0x6e730200u+unsigned(pad.road))};
}

Footprint Garage::shutter() const {
    return {pad.p+V3{dir(pad.yaw)*(door+.2f),0},{.4f,opening.x},pad.yaw,opening.y};
}

// The kerb is lowered wider than the door, for cars that turn in.
void garageKerbs(City& city) {
    for (const Garage& garage:Garages) {
        const Hit street=city.sample(garage.pad.p,garage.pad.road);
        city.roads[street.road].driveways.push_back({street.s,street.offset>0 ? 1.f : -1.f,garage.kerb()});
    }
}

namespace {

// In the frame of a garage a wall is read along one of these: the street front and the back wall from the
// door, the side walls and the inside of the front from the middle of the room.
constexpr V3 Front{0,1,0},Left{1,0,0},Right{-1,0,0},Rear{0,-1,0};
constexpr float Door=Garage::door,Lining=.4f,Ceiling=5.2f; // Thickness of the front wall and height of the room.
constexpr float Jamb=.5f*Garage::opening.x,Head=Garage::opening.y;
constexpr RGB Amber=0xffc315; // As the pad on the floor.
constexpr Mat Ink{0x0b0c0e,.5f},Board=lit(Amber,1.9f),Tool=steel(0xb4bcc2,.28f),Iron=steel(0x3a4148,.42f);

struct Look {
    Mat wall,dado,floor,ceiling,door,trim;
    RGB light,accent;
};
constexpr Mat plaster(RGB color,float glow=.8f,Surface surface=Surface::Plain) {return {color,.62f,0,glow,surface};}
constexpr std::array<Look,Garages.size()> Looks{{
    {plaster(0xcfc6b8),{0x17191d,.16f,.12f},{0x2b2d31,.13f,.05f},plaster(0x25272b,.3f),{0x15171b,.2f,.35f},{0xc69a52,.24f,.82f,.05f},0xffd9a8,Amber},
    {plaster(0xc6ccc4,.7f,Surface::Metal),{0x2f5058,.5f,.2f},{0x5f6464,.18f,.02f},plaster(0x4d585a,.5f),{0xc0532f,.5f,.3f},{0xe0b23c,.45f,.2f,.06f},0xffdfb4,0xc0532f},
    {plaster(0xc4836a,.8f,Surface::Concrete),{0x3c2b26,.6f},{0x4c4844,.17f,.02f},plaster(0xa06a52,.6f,Surface::Concrete),{0x2d4a43,.42f,.25f},{0xbfa06a,.35f,.6f},0xffcf98,0x2d4a43},
    {plaster(0xc49a6c,.7f),{0x7d776e,.75f,0,.04f,Surface::Concrete},{0x504840,.17f,.02f},plaster(0xa87e54,.55f),{0x6b4728,.45f},{0xd8d2c4,.5f},0xffd29c,0x8a3b2a},
    {plaster(0xd9dfe0,.7f),{0x8fa0a8,.4f,.1f},{0x7f898c,.16f,.02f},plaster(0xb6bfc2,.5f),{0xc9d2d5,.35f,.25f},{0x2f8fc4,.4f,.2f,.08f},0xfff0de,0x2f8fc4},
    {plaster(0xccd2d5,.7f),{0x20262b,.4f,.2f},{0x3a4045,.14f,.05f},plaster(0x1d2226,.2f),{0xd6dbdd,.32f,.2f},{0xff3f55,.4f,.1f,.3f},0xffecd6,0xff3f55}
}};
// What stands in the light of the room: the color of its lamps on it, and enough of it from all sides that nothing goes dark.
Mat lamplit(Mat m,const Look& look) {
    const auto mix=[&](int shift) {return ((m.color>>shift&255)*(look.light>>shift&255)/255)<<shift;};
    m.color=mix(16)|mix(8)|mix(0);
    m.glow=std::max(m.glow,.3f);
    return m;
}
enum Place {Crown,Kiln,Northline,Highbank,Skyport,Speedway};
constexpr float grain(const Mat& m) {return m.surface==Surface::Metal ? 2.4f : 3.f;} // Metres to one picture of its texture.

// A flat rectangle seen with read to the right and up above.
void plate(Geo g,V3 c,V3 read,V3 up,float w,float h,Mat m) {
    const V3 x=read*(.5f*w),y=up*(.5f*h);
    const V2 u=m.surface==Surface::Plain ? V2{} : V2{dot(c,read),-dot(c,up)}/grain(m),v=V2{w,h}*(.5f/grain(m));
    g.panel(c-x-y,c-x+y,c+x+y,c+x-y,m,u+V2{-v.x,v.y},u-v,u+V2{v.x,-v.y},u+v);
}
void plate(Geo g,V3 c,V3 read,float w,float h,Mat m) {plate(g,c,read,Up,w,h,m);}
// The triangle under a pitched roof.
void gable(Geo g,V3 c,V3 read,float half,float rise,Mat m) {
    const V2 u=V2{dot(c,read),-c.z}/grain(m),v=V2{half,rise}/grain(m);
    g.panel(c-read*half,c+Up*rise,c+read*half,c+read*half,m,u-V2{v.x,0},u-V2{0,v.y},u+V2{v.x,0},u+V2{v.x,0});
}

// Phosphor's garage: a gabled house over a sill, with four panes in its door. Drawn on its own 256 units.
void icon(Geo g,V3 c,V3 read,float size,Mat ink) {
    const auto at=[&](float x,float y) {return c+read*(size*(x/256-.5f))+Up*(size*(.5f-y/256));};
    const auto bar=[&](float x0,float y0,float x1,float y1) {g.quad(at(x0,y1),at(x0,y0),at(x1,y0),at(x1,y1),ink);};
    constexpr V2 gable[]{{24,128},{24,98.7f},{26,90.8f},{31.1f,85.4f},{119.1f,26.7f},{128,24},{136.9f,26.7f},{224.9f,85.4f},{230,90.8f},{232,98.7f},{232,128}};
    for (std::size_t i=1;i+1<std::size(gable);++i) g.tri(at(gable[0].x,gable[0].y),at(gable[i].x,gable[i].y),at(gable[i+1].x,gable[i+1].y),ink);
    for (V2 x:{V2{24,64},V2{120,136},V2{192,232}}) bar(x.x,128,x.y,194);
    for (V2 x:{V2{64,120},V2{136,192}}) bar(x.x,152,x.y,168);
    bar(8,192,248,208);
}

// The square board every garage has, whatever it looks like otherwise.
void board(Geo g,V3 c,V3 read,float size,int detail,bool both=false) {
    const V3 out=cross(Up,read);
    const bool deep=std::abs(out.x)>.5f;
    g.box(c,deep ? V3{.2f,size+.16f,size+.16f} : V3{size+.16f,.2f,size+.16f},Ink);
    for (float s:{1.f,-1.f}) {
        if (s<0 && !both) break;
        plate(g,c+out*(s*.105f),read*s,size,size,Board);
        if (detail<2 || size>2) icon(g,c+out*(s*.115f),read*s,size*.8f,Ink);
    }
}

std::string capitals(std::string_view name) {
    std::string out{name};
    for (char& c:out) c=char(std::toupper(static_cast<unsigned char>(c)));
    return out;
}

// What stands along the walls. X runs along the wall as it is read, Y from the wall into the room.
Geo along(Geo g,V3 read,float at) {
    if (read.y>0) return g.local({Garage::room.x,at,0},.5f*Pi);
    if (read.x>0) return g.local({at,-Garage::room.y,0});
    return g.local({at,Garage::room.y,0},Pi);
}

void chests(Geo g,float width,const Look& look) {
    if (g.fixture({width,.8f},1.05f,{0,.4f,0}) || g.mesh.fixturesOnly()) return;
    g.box({0,.4f,.56f},{width,.76f,.92f},look.door);
    g.box({0,.4f,.05f},{width-.1f,.62f,.1f},Ink);
    g.box({0,.41f,1.04f},{width+.04f,.82f,.06f},steel(0x8d979d,.22f));
    const int n=std::max(1,int(width/1.15f));
    const float pitch=width/float(n);
    for (int i=0;i<n;++i) {
        const float x=(float(i)+.5f)*pitch-.5f*width;
        const int rows=i%3==1 ? 2 : 5;
        for (int j=0;j<rows;++j) {
            const float z=.13f+.86f*(float(j)+.5f)/float(rows);
            plate(g,{x,.785f,z},Left,pitch-.05f,.86f/float(rows)-.025f,{tint(look.door.color,1.25f),.3f,.35f,.02f});
            g.box({x,.8f,z+.3f/float(rows)},{pitch-.22f,.035f,.025f},look.trim);
        }
    }
}

// Spanners, screwdrivers and pliers on a lit board, each in its place.
void pegboard(Geo g,float width,const Look& look) {
    if (g.mesh.fixturesOnly()) return;
    g.box({0,.03f,2.05f},{width,.06f,1.5f},{0x23282c,.6f,.1f,.03f});
    g.box({0,.1f,2.88f},{width,.16f,.07f},Iron);
    plate(g,{0,.12f,2.84f},Left,{0,-1,0},width-.1f,.1f,lit(look.light,4.5f));
    Rng rng{unsigned(width*100)};
    float x=-.5f*width+.22f;
    for (int i=0;x<.5f*width-.2f;++i) {
        const float size=.62f-.034f*float(i%9),z=2.36f-.5f*size;
        if (i/9%2==0) {
            g.box({x,.085f,z},{.045f,.03f,size},Tool);
            for (float s:{-1.f,1.f}) g.box({x,.085f,z+s*.5f*size},{.1f,.034f,.09f},Tool);
            x+=.15f;
        } else {
            const Mat grip{i%2 ? look.accent : RGB(Amber),.5f,0,.05f};
            g.box({x,.095f,2.3f},{.05f,.05f,.17f},grip);
            g.box({x,.09f,2.3f-.09f-.14f},{.018f,.018f,.28f},Tool);
            x+=.13f;
        }
    }
    for (float at=-.5f*width+.5f;at<.5f*width-.4f;at+=1.1f) {
        const float r=rng.range(.12f,.17f);
        g.torus({at,.09f,1.55f},{0,1,0},r,.02f,Mat{rng.index(2) ? 0x15181bu : look.accent,.6f},16,4);
    }
}

void tire(Geo g,V3 c,float radius,float width,Mat rim) {
    const V3 half{0,.5f*width,0};
    g.tube(c-half,c+half,radius,rubber(0x17191c),16);
    g.tube(c-half*1.06f,c+half*1.06f,radius*.66f,rim,14);
    g.tube(c-half*1.1f,c+half*1.1f,radius*.16f,Ink,8);
}

// Tires stand in rows on two shelves, new ones with their rims in the middle.
void tireRack(Geo g,float width,const Look& look) {
    if (g.fixture({width,.75f},2.35f,{0,.4f,0}) || g.mesh.fixturesOnly()) return;
    for (float s:{-1.f,1.f}) for (float y:{.1f,.7f}) g.box({s*.5f*width,y,1.2f},{.07f,.07f,2.4f},look.trim);
    constexpr RGB rims[]{0x9aa3a9,0x24282c,0xb58a46};
    for (int row=0;row<3;++row) {
        const float z=.12f+.8f*float(row);
        for (float y:{.16f,.64f}) g.box({0,y,z},{width,.06f,.07f},Iron);
        const int n=int((width-.2f)/.31f);
        for (int i=0;i<n;++i) {
            if (mixBits(unsigned(i+row*37))%7==0) continue;
            Geo at=g.local({(float(i)+.5f)*(width-.16f)/float(n)-.5f*width+.08f,.4f,z+.39f},.5f*Pi);
            tire(at,{},.35f,.25f,steel(rims[(i/4+row)%3],.3f));
        }
    }
}

// Two runways on scissor arms, with a car up on them and a lamp below.
void lift(Geo g,int car,const Look& look) {
    if (g.fixture({4.9f,2.2f},3.1f,{0,1.35f,0}) || g.mesh.fixturesOnly()) return;
    constexpr float deck=1.62f;
    Geo at=g.local({0,1.35f,0});
    g.box({0,1.35f,.05f},{4.4f,2.1f,.1f},Iron);
    for (float s:{-1.f,1.f}) {
        const float y=s*.72f;
        at.box({0,y,deck-.07f},{4.7f,.5f,.14f},look.door);
        at.box({0,y+s*.255f,deck-.07f},{4.7f,.02f,.05f},look.trim);
        for (float a:{-1.f,1.f}) for (float x:{-1.05f,1.05f}) at.beam({x-a*.85f,y,.14f},{x+a*.85f,y,deck-.16f},.09f,.13f,Mat{Amber,.45f,.2f,.05f});
        at.tube({-.3f,y,.25f},{.7f,y,deck-.45f},.055f,Tool,8);
        for (float x:{-1.05f,1.05f}) at.tube({x,y-.1f,.5f*deck},{x,y+.1f,.5f*deck},.07f,Iron,8);
    }
    at.box({.2f,0,.17f},{1.5f,.3f,.12f},Iron);
    plate(at,{.2f,0,.235f},{1,0,0},{0,1,0},1.4f,.2f,lit(look.light,5));
    at.mesh.append(showCar(std::size_t(car)),at.frame.compose(pose({0,0,deck},0)));
}

// A sheet drawn over a car. It rests on the highest points, hangs taut between them and falls to the floor around it.
const Mesh& drape() {
    static const Mesh cloth=[] {
        constexpr int nx=46,ny=26;
        constexpr V2 half{2.62f,1.32f};
        std::array<std::array<float,ny+1>,nx+1> rest{},hang{};
        const auto place=[&](int i,int j) {return V2{half.x*(2*float(i)/nx-1),half.y*(2*float(j)/ny-1)};};
        const Mesh& car=showCar(2);
        for (std::size_t k=0;k+2<car.indices.size();k+=3) {
            const V3 a=car.vertices[car.indices[k]].p,b=car.vertices[car.indices[k+1]].p,c=car.vertices[car.indices[k+2]].p;
            const float area=cross((b-a).xy(),(c-a).xy());
            if (std::abs(area)<1.e-7f) continue;
            const auto cell=[](float v,float reach,int n) {return (v/reach+1)*.5f*float(n);};
            const int x0=std::max(0,int(std::floor(cell(std::min({a.x,b.x,c.x}),half.x,nx)))),x1=std::min(nx,int(std::ceil(cell(std::max({a.x,b.x,c.x}),half.x,nx))));
            const int y0=std::max(0,int(std::floor(cell(std::min({a.y,b.y,c.y}),half.y,ny)))),y1=std::min(ny,int(std::ceil(cell(std::max({a.y,b.y,c.y}),half.y,ny))));
            for (int i=x0;i<=x1;++i) for (int j=y0;j<=y1;++j) {
                const V2 p=place(i,j);
                const float u=cross(b.xy()-p,c.xy()-p)/area,v=cross(c.xy()-p,a.xy()-p)/area;
                if (u<-.02f || v<-.02f || u+v>1.02f) continue;
                rest[i][j]=std::max(rest[i][j],u*a.z+v*b.z+(1-u-v)*c.z);
            }
        }
        for (int i=0;i<=nx;++i) for (int j=0;j<=ny;++j) hang[i][j]=rest[i][j]>.2f ? rest[i][j]+.03f : 0;
        rest=hang;
        for (int pass=0;pass<90;++pass)
            for (int i=1;i<nx;++i) for (int j=1;j<ny;++j)
                hang[i][j]=std::max(rest[i][j],.25f*(hang[i-1][j]+hang[i+1][j]+hang[i][j-1]+hang[i][j+1])-.012f);
        Mesh out;
        Geo g{out};
        const auto height=[&](int i,int j) {
            const V2 p=place(i,j);
            const float z=std::max(.015f,hang[std::size_t(i)][std::size_t(j)]);
            // Folds in the skirt, none where it lies on the car.
            return z+.05f*smooth(.75f,.1f,z)*(.5f+.5f*std::sin(9.f*p.x+7.f*p.y))*smooth(0,.05f,z);
        };
        for (int i=0;i<=nx;++i) for (int j=0;j<=ny;++j) {
            const auto z=[&](int a,int b) {return height(std::clamp(a,0,nx),std::clamp(b,0,ny));};
            const V3 n=unit(V3{-(z(i+1,j)-z(i-1,j))*nx/(4*half.x),-(z(i,j+1)-z(i,j-1))*ny/(4*half.y),1});
            const V2 p=place(i,j);
            g.vertex({p,height(i,j)},n,{},{std::abs(p.y)<.16f ? RGB(Amber) : 0x8e959au,.82f,0,.05f});
        }
        for (int i=0;i<nx;++i) for (int j=0;j<ny;++j) {
            const auto a=std::uint32_t(i*(ny+1)+j),b=a+ny+1;
            g.face(a,b,b+1);
            g.face(a,b+1,a+1);
        }
        return out;
    }();
    return cloth;
}

void covered(Geo g) {
    if (g.fixture({4.9f,2.2f},1.25f,{0,1.38f,0}) || g.mesh.fixturesOnly()) return;
    g.mesh.append(drape(),g.frame.compose(pose({0,1.38f,.012f},0)));
}

void drums(Geo g,const Look& look) {
    if (g.fixture({1.9f,.8f},1,{0,.42f,0}) || g.mesh.fixturesOnly()) return;
    constexpr RGB paints[]{0x2c3338,0x8a2f24,0};
    for (int i=0;i<3;++i) {
        const V3 p{.63f*float(i-1),.42f,0};
        const Mat paint{paints[i] ? paints[i] : look.accent,.4f,.3f,.02f};
        g.tube(p,p+Up*.9f,.29f,paint,14);
        for (float z:{.02f,.3f,.6f,.88f}) g.torus(p+Up*z,Up,.292f,.014f,paint,14,4);
        g.tube(p+V3{.13f,.05f,.9f},p+V3{.13f,.05f,.94f},.04f,Tool,8);
    }
}

// Compressor, trolley jack and a chest on wheels.
void compressor(Geo g,const Look& look) {
    if (g.fixture({1.7f,.8f},1.25f,{0,.42f,0}) || g.mesh.fixturesOnly()) return;
    const Mat red{0xa32a22,.32f,.25f,.03f};
    g.tube({-.6f,.42f,.42f},{.6f,.42f,.42f},.27f,red,14);
    for (float s:{-1.f,1.f}) {
        g.ellipsoid({s*.6f,.42f,.42f},{.13f,.27f,.27f},red,14,6);
        g.box({s*.45f,.42f,.08f},{.08f,.5f,.16f},Ink);
    }
    g.box({-.2f,.42f,.84f},{.5f,.34f,.3f},Iron);
    g.tube({.2f,.3f,.86f},{.2f,.54f,.86f},.2f,look.trim,14);
    for (int i=0;i<4;++i) g.box({-.2f,.42f,1.02f+.05f*float(i)},{.34f,.3f,.02f},Tool);
    g.torus({.52f,.75f,.82f},{0,1,0},.17f,.03f,{0xffc315,.5f},14,5);
}

// The desk where the paperwork is done: a screen with a car's figures and a mug.
void desk(Geo g,const Look& look) {
    if (g.fixture({2.2f,.8f},1.1f,{0,.42f,0}) || g.mesh.fixturesOnly()) return;
    g.box({0,.42f,1.02f},{2.2f,.78f,.07f},look.trim);
    for (float s:{-1.f,1.f}) g.box({s*.95f,.42f,.5f},{.12f,.66f,1},look.dado);
    for (float x:{-.45f,.3f}) {
        g.box({x,.22f,1.42f},{.68f,.05f,.42f},Ink);
        g.box({x,.22f,1.12f},{.06f,.05f,.2f},Iron);
        plate(g,{x,.25f,1.42f},Left,.64f,.38f,{0x0d2430,.4f,0,.6f});
        for (int i=0;i<5;++i) plate(g,{x-.24f+.12f*float(i),.256f,1.29f+.03f*float((i*3+int(x*9)+9)%5)},Left,.07f,.06f+.06f*float((i*3+int(x*9)+9)%5),lit(i%3 ? 0x54d6c4u : Amber,1.6f));
        plate(g,{x,.256f,1.56f},Left,.5f,.03f,lit(0xdfeaf2,1.5f));
    }
    g.tube({.85f,.55f,1.055f},{.85f,.55f,1.16f},.045f,{look.accent,.4f},10);
    g.box({-.05f,.6f,1.07f},{.5f,.17f,.025f},Ink);
}

// A gear seen from the side, with teeth that fit into the next one.
void gear(Geo g,V3 c,float radius,int teeth,float phase,Mat m) {
    Mat dark=m;
    dark.color=tint(m.color,.55f);
    constexpr V3 axis{0,1,0};
    g.tube(c-axis*.06f,c+axis*.06f,radius,m,28);
    g.tube(c+axis*.06f,c+axis*.075f,radius*.8f,dark,28);
    for (int i=0;i<teeth;++i) {
        const float a=phase+2*Pi*float(i)/float(teeth);
        const V3 out{std::cos(a),0,std::sin(a)};
        g.beam(c+out*(radius-.03f),c+out*(radius+.13f),.12f,.12f,m);
    }
    for (int i=0;i<5;++i) {
        const float a=phase+2*Pi*float(i)/5;
        const V3 out{std::cos(a),0,std::sin(a)};
        g.beam(c+axis*.08f+out*radius*.12f,c+axis*.08f+out*radius*.84f,.05f,radius*.13f,m);
    }
    g.tube(c,c+axis*.17f,radius*.2f,m,16);
    g.tube(c,c+axis*.2f,radius*.08f,Ink,10);
}

// One large piece on the long wall tells which part of the city this is.
void emblem(Geo g,const City& city,const Look& look,int index) {
    if (g.mesh.fixturesOnly()) return;
    constexpr float mid=3.05f;
    const auto panel=[&](float w,float h,Mat m) {
        g.box({0,.03f,mid},{w+.12f,.06f,h+.12f},look.trim);
        plate(g,{0,.065f,mid},Left,w,h,m);
    };
    switch (index) {
    case Crown: {
        // The skyline in brass, lit from its foot. Middle, width and height of every tower, then how it ends:
        // flat, stepped or with a spire. The higher ones stand in front.
        struct Tower {float x,wide,tall; int top;};
        constexpr Tower towers[]{{-3,.36f,.55f,0},{-2.62f,.32f,.92f,1},{-2.2f,.44f,.7f,0},{-1.78f,.34f,1.34f,2},{-1.4f,.4f,1,1},{-.98f,.4f,1.55f,1},{-.6f,.3f,.85f,0},
            {-.24f,.36f,1.86f,2},{.24f,.36f,1.72f,2},{.62f,.32f,1.05f,0},{1.02f,.44f,1.38f,1},{1.44f,.34f,.8f,0},{1.8f,.34f,1.6f,2},{2.2f,.4f,.98f,1},{2.62f,.38f,.66f,0},{3,.32f,.9f,1}};
        constexpr float foot=1.8f;
        panel(6.6f,2.7f,{0x101216,.3f,.1f});
        const auto face=[&](float x,float low,float high,float wide,float deep,float shade) {
            Mat m=look.trim;
            m.color=tint(m.color,shade);
            g.box({x,.06f+.5f*deep,.5f*(low+high)},{wide,deep,high-low},m);
        };
        for (std::size_t i=0;i<std::size(towers);++i) {
            const Tower& t=towers[i];
            const float deep=.06f+.05f*t.tall,shade=.62f+.24f*t.tall,roof=foot+t.tall;
            face(t.x,foot,roof,t.wide,deep,shade);
            if (t.top) face(t.x,roof,roof+.13f,t.wide*.62f,deep*.8f,shade);
            if (t.top==2) {
                face(t.x,roof+.13f,roof+.24f,t.wide*.34f,deep*.7f,shade);
                face(t.x,roof+.24f,roof+.52f,.025f,.03f,1.2f);
            }
            // Lit floors, never the same twice.
            for (int k=0;k<int(t.tall/.13f)-1;++k) {
                const unsigned v=mixBits(unsigned(i)*131u+unsigned(k));
                if (v%3) plate(g,{t.x+(float(v>>8&3)-1.5f)*.06f*t.wide,.065f+deep,foot+.16f+.13f*float(k)},Left,t.wide*(.3f+.12f*float(v>>4&3)),.03f,lit(look.light,2.6f));
            }
        }
        plate(g,{0,.2f,foot-.02f},Left,{0,-1,0},6.4f,.16f,lit(look.light,4));
        break;
    }
    case Kiln: {
        const Mat iron{0x2b3237,.5f,.6f,.02f},white{0xe9ece6,.55f,0,.12f},red{0xc0392b,.5f,0,.08f};
        g.tube({0,.16f,2.0f},{0,.16f,4.05f},.085f,iron,10);
        g.torus({0,.16f,4.24f},{0,1,0},.2f,.05f,iron,18,6);
        g.tube({-.75f,.16f,3.72f},{.75f,.16f,3.72f},.06f,iron,10);
        for (float s:{-1.f,1.f}) {
            g.ellipsoid({s*.75f,.16f,3.72f},{.1f,.1f,.1f},iron,10,6);
            // The arms swing up from the foot of the shank to the flukes.
            const auto arm=[&](float t) {return V3{s*1.05f*std::sin(t),.16f,2.98f-1.05f*std::cos(t)};};
            for (int i=0;i<6;++i) g.beam(arm(.21f*float(i)),arm(.21f*float(i+1)+.02f),.15f,.17f-.012f*float(i),iron);
            const V3 tip=arm(1.52f),root=arm(1.05f);
            g.tri(root+V3{-s*.3f,.09f,.1f},s>0 ? root+V3{s*.2f,.09f,-.05f} : tip+Up*.12f,s>0 ? tip+Up*.12f : root+V3{s*.2f,.09f,-.05f},iron);
            // A ring for whoever falls into the harbor.
            const V3 ring{s*2.45f,.14f,mid};
            g.torus(ring,{0,1,0},.56f,.13f,white,24,8);
            for (int k=0;k<4;++k) {
                const float a=.25f*Pi+.5f*Pi*float(k);
                const V3 out{std::cos(a),0,std::sin(a)},side{-out.z,0,out.x};
                g.beam(ring+out*.56f-side*.12f,ring+out*.56f+side*.12f,.29f,.29f,red);
            }
        }
        break;
    }
    case Northline: {
        const Mat iron{0x4b5358,.38f,.8f,.03f},brass=steel(0xc39a52,.28f);
        gear(g,{-1.15f,.12f,2.95f},1.12f,22,0,iron);
        gear(g,{.93f,.12f,3.42f},.82f,16,.18f,brass);
        gear(g,{2.27f,.12f,2.72f},.5f,10,.1f,iron);
        break;
    }
    case Highbank: {
        // Three ridges cut from timber with the sun behind them.
        constexpr RGB wood[]{0x9c744a,0x74502f,0x4a3220};
        constexpr float ridge[3][13]{{1.15f,1.5f,1.3f,1.85f,1.55f,2.05f,1.75f,1.3f,1.7f,1.4f,1.75f,1.35f,1.1f},{.95f,.8f,1.2f,1,1.35f,1.05f,.8f,1.15f,1.4f,1.05f,.85f,1.15f,.9f},{.3f,.55f,.42f,.75f,.5f,.35f,.62f,.45f,.3f,.6f,.8f,.5f,.35f}};
        panel(6.4f,2.6f,{0xd9c39a,.7f,0,.12f});
        g.tube({1.2f,.06f,3.55f},{1.2f,.085f,3.55f},.52f,lit(0xffb45a,2.2f),28);
        for (int k=0;k<3;++k) for (int i=0;i<12;++i) {
            const float y=.12f+.06f*float(k),a=6.4f*(float(i)/12-.5f),b=a+6.4f/12,base=mid-1.3f;
            const Mat m{wood[k],.7f,0,.05f};
            const V3 p{a,y,base+ridge[k][i]},q{b,y,base+ridge[k][i+1]};
            g.quad({a,y,base},p,q,{b,y,base},m);
            g.quad(p,p-V3{0,.055f,0},q-V3{0,.055f,0},q,{tint(wood[k],1.35f),.7f,0,.05f});
        }
        break;
    }
    case Skyport: {
        const Mat blade{0x23292e,.32f,.5f,.02f},tip{Amber,.4f,0,.15f};
        const V3 hub{0,.2f,mid};
        for (int k=0;k<3;++k) {
            const float a=.5f*Pi+2*Pi/3*float(k);
            const V3 out{std::cos(a),0,std::sin(a)},side{out.z,0,-out.x};
            const auto at=[&](float t,float s) {
                const float wide=.17f*std::sqrt(std::max(.02f,std::sin(Pi*std::min(1.f,.12f+.84f*t))));
                return hub+out*(.12f+1.2f*t)+side*(s*wide)+V3{0,s*.09f*(1-.6f*t),0};
            };
            for (int i=0;i<8;++i) {
                const float t=float(i)/8,u=t+.125f;
                g.quad(at(t,-1),at(u,-1),at(u,1),at(t,1),i==7 ? tip : blade);
                g.quad(at(t,1),at(u,1),at(u,-1),at(t,-1),i==7 ? tip : blade);
            }
        }
        g.tube({0,0,mid},{0,.16f,mid},.17f,steel(0x9aa5ab),16);
        g.ellipsoid({0,.2f,mid},{.2f,.34f,.2f},{0xd8dfe2,.22f,.6f,.03f},18,10);
        break;
    }
    case Speedway: {
        // The Speedway itself, as it lies out there, with north at the top.
        V2 low{1.e9f,1.e9f},high{-1.e9f,-1.e9f};
        for (const Road& road:city.roads) if (road.kind==Street::Track) for (V3 p:road.path) {
            low={std::min(low.x,p.x),std::min(low.y,p.y)};
            high={std::max(high.x,p.x),std::max(high.y,p.y)};
        }
        panel(6.4f,2.6f,{0x0d1013,.3f,.1f});
        const V2 span=high-low,center=(low+high)*.5f;
        const float scale=std::min(5.9f/span.x,2.25f/span.y);
        const auto at=[&](V3 p) {return V3{(p.x-center.x)*scale,.08f,mid-(p.y-center.y)*scale};};
        for (const Road& road:city.roads) if (road.kind==Street::Track) {
            const bool oval=road.halfWidth>8;
            V3 last=at(road.path.front());
            for (std::size_t i=1;i<road.path.size();++i) {
                const V3 next=at(road.path[i]);
                if (len(next-last)<.07f && i+1<road.path.size()) continue;
                const V3 along=unit(next-last);
                plate(g,(last+next)*.5f+V3{0,oval ? .004f : 0.f,0},cross(V3{0,1,0},along)*-1.f,along,oval ? .055f : .032f,len(next-last)+.02f,lit(oval ? look.accent : RGB(0xf2f7ff),oval ? 4.f : 3.f));
                last=next;
            }
        }
        break;
    }
    }
}

// The lamps of the room and what carries them, each after its house. Nothing hangs into the open floor.
void ceiling(Tile& out,Geo g,const Look& look,int index) {
    if (g.mesh.layout) return;
    constexpr float half=Garage::room.y,back=Garage::room.x,mid=.5f*(Door+back),run=back-Door;
    constexpr V3 read{0,-1,0},up{1,0,0}; // Seen from below.
    plate(g,{mid,0,Ceiling},read,up,2*half,run,look.ceiling);
    const Mat strip=lit(look.light,5);
    const auto lamp=[&](float x,float y,float along2,float wide) {
        g.box({x,y,Ceiling-.05f},{along2+.12f,wide+.12f,.1f},Ink);
        plate(g,{x,y,Ceiling-.105f},read,up,wide,along2,strip);
    };
    switch (index) {
    case Crown: {
        for (float y:{-8.2f,8.2f}) lamp(.4f,y,14.4f,.24f);
        constexpr V2 frame{5.4f,3.2f};
        for (float s:{-1.f,1.f}) {
            g.box({0,s*frame.y,Ceiling-.09f},{2*frame.x+.3f,.3f,.18f},look.trim);
            g.box({s*frame.x,0,Ceiling-.09f},{.3f,2*frame.y-.3f,.18f},look.trim);
            plate(g,{0,s*frame.y,Ceiling-.185f},read,up,.2f,2*frame.x+.2f,strip);
            plate(g,{s*frame.x,0,Ceiling-.186f},read,up,2*frame.y+.2f,.2f,strip);
        }
        break;
    }
    case Kiln:
        for (int i=0;i<5;++i) {
            const float x=-6.9f+3.7f*float(i);
            g.box({x,0,Ceiling-.05f},{.16f,2*half,.1f},Iron);
            g.box({x,0,Ceiling-.3f},{.12f,2*half,.08f},Iron);
            for (int j=0;j<12;++j) g.beam({x,1.6f*float(j)-half,Ceiling-(j%2 ? .3f : .06f)},{x,1.6f*float(j+1)-half,Ceiling-(j%2 ? .06f : .3f)},.05f,.05f,Iron);
        }
        for (float y:{-7.4f,-2.6f,2.6f,7.4f}) for (float x:{-5.05f,-1.35f,2.35f,6.05f}) {
            g.cone({x,y,Ceiling-.02f},{x,y,Ceiling-.3f},.12f,.36f,look.trim,12,false);
            g.tube({x,y,Ceiling-.3f},{x,y,Ceiling-.27f},.31f,strip,12);
        }
        break;
    case Northline:
        // Shallow brick vaults between iron girders.
        for (int i=0;i<6;++i) {
            const float x=Door+run*float(i)/6,step=run/6;
            g.box({x+(i ? 0.f : .1f),0,Ceiling-.14f},{.2f,2*half,.28f},Iron);
            for (int j=0;j<5;++j) {
                const auto z=[](int k) {return Ceiling-.24f+.23f*std::sin(Pi*float(k)/5);};
                const float a=x+step*float(j)/5,b=a+step/5;
                g.quad({a,half,z(j)},{b,half,z(j+1)},{b,-half,z(j+1)},{a,-half,z(j)},look.ceiling,{6,.4f});
            }
        }
        for (float y:{-7.6f,-3.8f,0.f,3.8f,7.6f}) for (int i=0;i<5;++i) {
            const float x=Door+run*float(i+1)/6;
            g.cone({x,y,Ceiling-.26f},{x,y,Ceiling-.4f},.05f,.3f,look.door,14,false);
            g.ellipsoid({x,y,Ceiling-.36f},{.13f,.13f,.09f},strip,10,5);
        }
        break;
    case Highbank:
        for (int i=0;i<8;++i) g.box({Door+.7f+2.3f*float(i),0,Ceiling-.17f},{.26f,2*half,.34f},{0x6e4a2a,.7f,0,.05f});
        for (float y:{-7.6f,-2.6f,2.6f,7.6f}) lamp(.4f,y,14.6f,.2f);
        break;
    case Skyport:
        for (int i=0;i<5;++i) {
            const float x=-6.8f+3.6f*float(i);
            lamp(x,0,.3f,2*half-.3f);
            for (float s:{-1.f,1.f}) plate(g,{x,s*(half-.02f),.5f*(Ceiling+1.25f)},s>0 ? Right : Left,.3f,Ceiling-1.25f,lit(look.light,2.6f));
        }
        break;
    case Speedway: {
        // A honeycomb of light tubes over the whole floor.
        constexpr float r=1.42f;
        const float dx=1.5f*r,dy=std::sqrt(3.f)*r;
        for (int i=0;i<9;++i) for (int j=-4;j<=4;++j) {
            const V2 c{Door+.75f+dx*float(i),dy*(float(j)+(i%2 ? .5f : 0.f))};
            for (int k=0;k<3;++k) {
                const V2 a=c+dir(Pi/3*float(k))*r,b=c+dir(Pi/3*float(k+1))*r;
                if (std::max(a.x,b.x)>back-.1f || std::max(std::abs(a.y),std::abs(b.y))>half-.1f) continue;
                const V2 m=(a+b)*.5f,d=unit(b-a);
                plate(g,{m,Ceiling-.04f},V3{right(d)*-1.f,0},V3{d,0},.09f,r,lit(look.light,6));
            }
        }
        break;
    }
    }
    // They reach the walls and fade out behind them: nothing in here casts a shadow.
    // The polished floor mirrors the drawn lamps, not these.
    for (float x:{-3.4f,3.8f}) for (float y:{-4.6f,4.6f})
        out.lights.push_back({g.frame.point({x,y,Ceiling-.5f}),look.light,9,3400,-Up,72,0,0});
}

// Floor, lining and everything in the room. Only drawn close by: the door is shut to anybody farther away.
void interior(Tile& out,const City& city,Geo g,const Garage& garage,const Look& look,int index) {
    const float half=Garage::room.y,back=Garage::room.x,mid=.5f*(Door+back),run=back-Door;
    const std::size_t first=g.mesh.vertices.size();
    if (!g.mesh.fixturesOnly()) {
        constexpr float lift=.012f;
        Mat floor=look.floor;
        floor.shelter=255;
        g.quad({Door,-half,lift},{back,-half,lift},{back,half,lift},{Door,half,lift},floor);
        // An inlay follows the edge of the open floor, broken at the door.
        Mat inlay=look.trim;
        inlay.shelter=255;
        const V2 lo=garage.low,hi=garage.high;
        const auto line=[&](V2 a,V2 b) {g.quad({a,lift+.006f},{b.x,a.y,lift+.006f},{b,lift+.006f},{a.x,b.y,lift+.006f},inlay);};
        for (float s:{-1.f,1.f}) line({lo.x,std::min(s*hi.y,s*(hi.y-.09f))},{hi.x,std::max(s*hi.y,s*(hi.y-.09f))});
        line({hi.x-.09f,lo.y},{hi.x,hi.y});
        line({lo.x,lo.y},{lo.x+.09f,-Jamb});
        line({lo.x,Jamb},{lo.x+.09f,hi.y});
        // Walls: a dark foot, a line of trim and light plaster above it.
        const auto wall=[&](V3 c,V3 read,float w) {
            constexpr float foot=1.2f;
            const V3 out2=cross(Up,read);
            plate(g,c+Up*(.5f*foot),read,w,foot,look.dado);
            plate(g,c+Up*(.5f*(foot+Ceiling)),read,w,Ceiling-foot,look.wall);
            plate(g,c+Up*foot+out2*.012f,read,w,.05f,look.trim);
        };
        if (index!=Highbank) wall({back,0,0},Front,2*half);
        else {
            // The valley fills the back of the room.
            plate(g,{back,0,.6f},Front,2*half,1.2f,look.dado);
            plate(g,{back,0,.5f*(4.45f+Ceiling)},Front,2*half,Ceiling-4.45f,look.wall);
            for (float z:{1.22f,4.45f}) g.box({back+.1f,0,z},{.34f,2*half,.12f},look.door);
            for (int i=0;i<=6;++i) g.box({back+.1f,3.2f*float(i-3),2.8f},{.2f,.16f,3.3f},look.door);
        }
        wall({mid,-half,0},Left,run);
        wall({mid,half,0},Right,run);
        if (index==Highbank) for (float s:{-1.f,1.f}) for (int i=0;i<12;++i)
            plate(g,{mid,s*(half-.006f),1.5f+.31f*float(i)},s>0 ? Right : Left,run,.025f,{0x7a5a38,.8f,0,.05f});
        // The garage's own name over the benches.
        const std::string name=capitals(garage.name);
        const V3 read=index==Highbank ? Right : Front,c=index==Highbank ? V3{.75f,half,3.95f} : V3{back,.75f,4.05f};
        const V3 off=cross(Up,read);
        constexpr float size=.78f;
        g.text(c+off*.06f,read,Up,name,size,lit(look.light,3.2f));
        board(g,c+off*.1f-read*(.29f*size*float(name.size())+1.25f*size),read,1.3f*size,0);
    }
    ceiling(out,g,look,index);
    // Every other garage is furnished the other way round.
    const float side=index%2 ? -1.f : 1.f;
    const V3 near=index%2 ? Right : Left,far=index%2 ? Left : Right;
    chests(along(g,Front,-3.1f*side),6.9f,look);
    if (index!=Highbank) {
        pegboard(along(g,Front,-3.1f*side),6.9f,look);
        tireRack(along(g,Front,4.9f*side),6.6f,look);
    } else chests(along(g,Front,4.9f*side),6.6f,look);
    lift(along(g,near,-1.6f),index%4,look);
    drums(along(g,near,2.6f),look);
    tireRack(along(g,near,5.6f),3.4f,look);
    covered(along(g,far,-1.4f));
    emblem(along(g,far,-1.4f),city,look,index);
    compressor(along(g,far,2.5f),look);
    desk(along(g,far,5.2f),look);
    if (g.mesh.fixturesOnly()) return;
    traveller(along(g,far,5.1f).local({0,1.25f,.012f},-.5f*Pi),mixBits(unsigned(index)*977u+5u),false);
    for (Vertex& v:std::span(g.mesh.vertices).subspan(first)) if (v.mat.glow<1) v.mat=lamplit(v.mat,look);
}

// Sills, mullions and the wall between them, with holes to look through. Y runs along the street.
struct Window {float a,b,low,high;};
void street(Geo g,float half,float top,std::span<const Window> windows,Mat stone,Mat inner,Mat bars) {
    const auto slab=[&](float a,float b,float low,float high) {
        if (b-a<.01f || high-low<.01f) return;
        Mat core=stone;
        core.surface=Surface::Plain;
        g.box({Door+.5f*Lining,.5f*(a+b),.5f*(low+high)},{Lining,b-a,high-low},core);
        if (stone.surface!=Surface::Plain) plate(g,{Door-.006f,.5f*(a+b),.5f*(low+high)},Front,b-a,high-low,stone);
        if (low<Ceiling) plate(g,{Door+Lining+.008f,.5f*(a+b),.5f*(low+std::min(high,Ceiling))},Rear,b-a,std::min(high,Ceiling)-low,inner);
    };
    slab(-Jamb,Jamb,Head,top);
    for (float s:{-1.f,1.f}) {
        float from=Jamb;
        for (const Window& w:windows) {
            const auto place=[&](float a,float b,float low,float high) {s>0 ? slab(a,b,low,high) : slab(-b,-a,low,high);};
            place(from,w.a,0,top);
            place(w.a,w.b,0,w.low);
            place(w.a,w.b,w.high,top);
            const int n=std::max(1,int((w.b-w.a)/1.4f));
            for (int i=0;i<=n;++i) g.box({Door+.12f,s*lerp(w.a,w.b,float(i)/float(n)),.5f*(w.low+w.high)},{.1f,.06f,w.high-w.low},bars);
            for (float z:{w.low,w.high}) g.box({Door+.12f,s*.5f*(w.a+w.b),z},{.12f,w.b-w.a,.07f},bars);
            from=w.b;
        }
        s>0 ? slab(from,half,0,top) : slab(-half,-from,0,top);
    }
}

// The shop windows beside the door. From farther away a picture of the room stands in for it.
constexpr Window Panes[]{{4.9f,9.3f,.5f,3.7f}};
void front(Geo g,float half,float top,const Look& look,Mat stone,int detail) {
    if (detail==0) return street(g,half,top,Panes,stone,lamplit(look.wall,look),look.trim);
    plate(g,{Door,0,.5f*top},Front,2*half,top,stone);
    for (float s:{-1.f,1.f}) g.interior({Door-.03f,s*7.1f,2.1f},Front,14,4.4f,3.2f,2.6f);
}

// Black stone and brass at the foot of an office tower, with the room behind its shop windows.
void showroom(Tile& out,const City& city,Geo g,const Garage& garage,const Look& look,int detail) {
    constexpr float top=7.2f;
    const float w=.5f*garage.outline.y,back=Door+garage.outline.x,mid=.5f*(Door+back);
    const Mat stone=look.dado,brass=look.trim;
    front(g,w,top,look,stone,detail);
    for (float s:{-1.f,1.f}) plate(g,{mid,s*w,.5f*top},s>0 ? Left : Right,garage.outline.x,top,stone);
    plate(g,{back,0,.5f*top},Rear,2*w,top,stone);
    // Lines of brass tie the storeys together around all four sides.
    for (float z:{4.62f,top-.1f}) for (float s:{-1.f,1.f}) {
        const float high=z>5 ? .2f : .07f;
        g.box({mid,s*w,z},{garage.outline.x+.12f,.12f,high},brass);
        g.box({s<0 ? Door : back,0,z},{.12f,2*w,high},brass);
    }
    // The tower turns its blank lobby to the street, so the storey over the podium gets windows of its own.
    g.box({Door+.1f,0,top+1.95f},{.3f,2*w,3.9f},stone);
    for (int i=0;i<6;++i) {
        const float y=3.9f*(float(i)-2.5f);
        g.interior({Door-.07f,y,top+1.85f},Front,std::array{0,3,1,2,0,1}[std::size_t(i)],3.5f,2.8f,2.4f);
        if (detail<2) g.box({Door-.12f,y+1.95f,top+1.95f},{.2f,.09f,3.7f},brass);
    }
    if (detail<2) g.box({Door-.12f,-2.5f*3.9f-1.95f,top+1.95f},{.2f,.09f,3.7f},brass);
    if (detail<2) {
        for (float s:{-1.f,1.f}) {
            for (int i=0;i<5;++i) g.box({Door-.09f,s*(9.75f+.5f*float(i)),2.36f},{.18f,.07f,4.4f},brass);
            for (int i=0;i<9;++i) g.box({Door+1.6f+2.6f*float(i),s*(w+.05f),2.36f},{.07f,.1f,4.4f},brass);
        }
        // A thin canopy with light in its edge and under it.
        g.box({Door-.85f,0,4.62f},{1.7f,2*Jamb+2.2f,.14f},Ink);
        g.box({Door-1.7f,0,4.62f},{.06f,2*Jamb+2.26f,.2f},brass);
        plate(g,{Door-.85f,0,4.545f},{0,-1,0},{1,0,0},2*Jamb+1.6f,.16f,lit(look.light,5));
        g.box({Door-.06f,0,Head+.06f},{.16f,2*Jamb+.36f,.14f},brass);
        for (float s:{-1.f,1.f}) g.box({Door-.06f,s*(Jamb+.1f),.5f*Head},{.16f,.2f,Head},brass);
    }
    const std::string name=capitals(garage.name);
    g.text({Door-.07f,.85f,5.85f},Front,Up,name,1.12f,lit(0xffe6bc,3.4f));
    board(g,{Door-.12f,.85f-.29f*1.12f*float(name.size())-1.05f,5.85f},Front,1.35f,detail);
    // The blade over the footway, for cars from both sides.
    for (float z:{6.0f,8.6f}) g.box({Door-1.4f,-10.9f,z},{2.8f,.1f,.1f},Iron);
    board(g,{Door-1.75f,-10.9f,7.3f},Left,2.4f,detail,true);
    Lot tower=garage.lot();
    tower.landmark=Landmark::None;
    tower.base.z=garage.pad.p.z+top;
    tower.height-=top;
    tower.size-=V2{.12f,.12f}; // Its footing stays behind the stone.
    tower.seed=813555090;
    buildingGeometry(out,city,tower,detail);
}

// The name along the street front, centred on the door.
void title(Geo g,const Garage& garage,float x,float z,float size,Mat ink) {g.text({x,0,z},Front,Up,capitals(garage.name),size,ink);}

// A pitched roof along the way in, from the eaves at +-half to the ridge.
void pitched(Geo g,float x0,float x1,float half,float eave,float ridge,float thick,Mat top,Mat edge) {
    const float len2d=std::hypot(half,ridge-eave);
    for (float s:{-1.f,1.f}) {
        const V3 low{.5f*(x0+x1),s*half,eave},high{.5f*(x0+x1),0,ridge},up=unit(high-low),read=s>0 ? Left : Right,out=cross(up,read);
        plate(g,(low+high)*.5f+out*thick,read,up,x1-x0,len2d+.02f,top);
        plate(g,(low+high)*.5f,read*-1.f,up,x1-x0,len2d,edge);
        for (float x:{x0,x1}) g.beam({x,s*half,eave+.5f*thick},{x,0,ridge+.5f*thick},.12f,thick+.1f,edge);
        g.box({.5f*(x0+x1),s*half,eave+.5f*thick},{x1-x0,.1f,thick+.1f},edge);
    }
}

// A corrugated port shed. Its sign hangs from the hook of the crane over the door.
void portShed(Geo g,const Garage& garage,const Look& look,int detail) {
    constexpr float half=12.6f,eave=7.4f,ridge=11,wing=5.7f;
    const float w=.5f*garage.outline.y,back=Door+garage.outline.x,mid=.5f*(Door+back),depth=garage.outline.x;
    const Mat sheet{0x456a70,.52f,.3f,0,Surface::Metal},pale{0x8b9a98,.55f,.3f,0,Surface::Metal},yellow{0xe0b23c,.45f,.2f,.06f};
    front(g,half,eave,look,sheet,detail);
    gable(g,{Door,0,eave},Front,half,ridge-eave,sheet);
    gable(g,{back,0,eave},Rear,half,ridge-eave,sheet);
    plate(g,{back,0,.5f*eave},Rear,2*half,eave,sheet);
    pitched(g,Door-1.1f,back,half+.5f,eave-.14f,ridge,.16f,pale,Iron);
    for (float s:{-1.f,1.f}) {
        const V3 read=s>0 ? Left : Right;
        plate(g,{mid,s*half,.5f*(wing+eave)},read,depth,eave-wing,sheet);
        // The low wings, each with a roller door to its own store.
        const float c=s*.5f*(half+w),span=w-half;
        plate(g,{Door+.5f,c,.5f*wing},Front,span,wing,pale);
        plate(g,{mid+.25f,s*w,.5f*wing},read,depth-.5f,wing,pale);
        plate(g,{back,c,.5f*wing},Rear,span,wing,pale);
        plate(g,{mid+.25f,c,wing},{0,1,0},{1,0,0},span,depth-.5f,Mat{0x59646a,.6f,.2f,0,Surface::Metal});
        plate(g,{Door+.44f,c,1.75f},Front,4,3.5f,Mat{0x59676a,.5f,.3f});
        plate(g,{Door+.43f,c,4.35f},Front,4.2f,.8f,lit(look.light,1.3f));
        if (detail<2) {
            for (int i=0;i<7;++i) g.box({Door+.42f,c,.5f*float(i)+.25f},{.05f,4,.04f},0x3a4648);
            for (int i=-1;i<2;++i) g.box({Door+.4f,c+1.4f*float(i),4.35f},{.08f,.08f,.8f},Iron);
            g.box({Door+.3f,c,wing},{.5f,span+.1f,.2f},Iron);
            g.box({Door+.2f,c,3.7f},{1.1f,4.6f,.1f},Iron);
        }
        Geo box=g.local({mid-1.5f,c,wing},s>0 ? 0.f : Pi);
        freightBox(box,1,s>0 ? 0xb4552f : 0x2f6f78,false,detail);
    }
    // Lit panes high in the gable, either side of the crane.
    for (float s:{-1.f,1.f}) for (int i=0;i<4;++i) {
        const auto edge=[&](float y) {return std::min(9.35f,ridge-.75f-std::abs(y)*(ridge-eave)/half);};
        const float a=1.35f+1.5f*float(i)-.68f,b=a+1.36f,low=7.7f;
        const V3 p{Door-.02f,s*a,low},q{Door-.02f,s*b,low},r{Door-.02f,s*b,edge(b)},t{Door-.02f,s*a,edge(a)};
        const Mat glow=lit(look.light,1.35f);
        s>0 ? g.quad(p,t,r,q,glow) : g.quad(q,r,t,p,glow);
        if (detail==0) g.box({Door-.04f,s*.5f*(a+b),.5f*(low+edge(b))},{.06f,1.36f,.05f},Iron);
    }
    // One word on either side of the board, which hangs in front of the wall.
    const std::string name=capitals(garage.name);
    const auto gap=name.find(' ');
    g.text({Door-.03f,-6.6f,6.15f},Front,Up,name.substr(0,gap),1.45f,lit(0xfff3df,2.4f));
    g.text({Door-.03f,6.9f,6.15f},Front,Up,name.substr(gap+1),1.45f,lit(0xfff3df,2.4f));
    if (detail<2) for (float s:{-1.f,1.f}) {
        g.box({Door-.06f,s*(Jamb+.16f),.5f*Head},{.2f,.32f,Head},yellow);
        for (int i=0;i<5;++i) g.box({Door-.17f,s*(Jamb+.16f),.3f+.86f*float(i)},{.03f,.32f,.36f},Ink);
    }
    constexpr float reach=Door-3.4f,rail=9.35f;
    g.box({.5f*(reach+Door+3),0,rail},{Door+3-reach,.34f,.09f},yellow);
    g.box({.5f*(reach+Door+3),0,rail+.42f},{Door+3-reach,.34f,.09f},yellow);
    g.box({.5f*(reach+Door+3),0,rail+.21f},{Door+3-reach,.08f,.36f},yellow);
    for (float s:{-1.f,1.f}) g.beam({Door,s*2.2f,rail+.9f},{reach+.6f,0,rail+.45f},.07f,.07f,Iron);
    constexpr float hook=Door-1.75f;
    g.box({hook,0,rail-.2f},{.9f,.6f,.34f},look.door);
    g.tube({hook,0,rail-.4f},{hook,0,8.35f},.035f,Iron,6);
    if (detail<2) g.torus({hook,0,8.2f},{0,1,0},.15f,.045f,yellow,12,5);
    board(g,{hook,0,6.75f},Left,2.5f,detail,true);
}

// Half a ring of brick or iron over an opening, read from the street.
void arch(Geo g,V3 c,float inner,float outer,float deep,int parts,Mat m) {
    for (int i=0;i<parts;++i) {
        const float a=Pi*float(i)/float(parts),b=Pi*float(i+1)/float(parts);
        const auto at=[&](float r,float t,float x) {return c+V3{x,-r*std::cos(t),r*std::sin(t)};};
        g.quad(at(inner,a,-deep),at(outer,a,-deep),at(outer,b,-deep),at(inner,b,-deep),m);
        g.quad(at(outer,a,-deep),at(outer,a,0),at(outer,b,0),at(outer,b,-deep),m);
        g.quad(at(inner,b,-deep),at(inner,b,0),at(inner,a,0),at(inner,a,-deep),m);
    }
}
void fanlight(Geo g,V3 c,float r,int parts,Mat light,Mat bars) {
    for (int i=0;i<parts;++i) {
        const float a=Pi*float(i)/float(parts),b=Pi*float(i+1)/float(parts);
        const auto at=[&](float t) {return c+V3{0,-r*std::cos(t),r*std::sin(t)};};
        g.tri(c,at(a),at(b),light);
        if (i) g.beam(c-V3{.04f,0,0},at(a)-V3{.04f,0,0},.07f,.07f,bars);
    }
    arch(g,c-V3{.02f,0,0},.52f*r,.56f*r,.05f,parts,bars);
}

// A brick engine house: round arches over the door and the windows, and the name on its roof.
void engineHouse(Geo g,const Garage& garage,const Look& look,int detail) {
    constexpr float top=9.4f;
    const float w=.5f*garage.outline.y,back=Door+garage.outline.x,mid=.5f*(Door+back),depth=garage.outline.x;
    const Mat brick{0x84452f,.82f,0,.02f,Surface::Concrete},stone{0xc9b79a,.7f,0,.04f,Surface::Concrete},glow=lit(look.light,1.9f);
    front(g,w,top,look,brick,detail);
    for (float s:{-1.f,1.f}) plate(g,{mid,s*w,.5f*top},s>0 ? Left : Right,depth,top,brick);
    plate(g,{back,0,.5f*top},Rear,2*w,top,brick);
    // The stepped gable rises behind the letters.
    for (int i=0;i<3;++i) {
        const float half=7.6f-2.4f*float(i),z=top+.87f*float(i);
        g.box({Door+.2f,0,z+.435f},{.4f,2*half,.87f},{0x84452f,.82f,0,.02f});
        g.box({Door+.2f,0,z+.87f},{.56f,2*half+.2f,.14f},stone);
    }
    const int parts=detail==2 ? 6 : 12;
    fanlight(g,{Door-.03f,0,Head+.12f},Jamb,parts,glow,Iron);
    arch(g,{Door,0,Head+.12f},Jamb,Jamb+.55f,.16f,parts,stone);
    for (float s:{-1.f,1.f}) {
        fanlight(g,{Door-.03f,s*7.1f,3.75f},2.2f,detail==2 ? 4 : 8,glow,Iron);
        arch(g,{Door,s*7.1f,3.75f},2.2f,2.6f,.14f,detail==2 ? 4 : 10,stone);
        g.box({Door-.08f,s*(Jamb+.28f),.5f*Head},{.16f,.56f,Head+.2f},stone);
        g.box({Door-.12f,s*(w-.45f),.5f*top},{.28f,.9f,top},{0x7a3f2b,.82f,0,.02f});
        g.box({Door-.12f,s*7.1f,.42f},{.3f,5,.16f},stone);
    }
    g.box({Door-.1f,0,Head+.06f},{.24f,2*Jamb+1.1f,.16f},Iron);
    g.box({mid,0,top},{depth+.3f,2*w+.3f,.22f},stone);
    plate(g,{mid,0,top+.14f},{0,1,0},{1,0,0},2*w-.9f,depth-.9f,Mat{0x3b3f42,.8f});
    if (detail<2) g.box({mid,0,top-1.05f},{depth+.12f,2*w+.12f,.16f},stone);
    // Letters on a steel frame over the parapet.
    title(g,garage,Door-1.05f,top+1.35f,1.55f,lit(0xffb45a,4));
    for (float z:{top+.45f,top+2.2f}) g.box({Door-.98f,0,z},{.08f,14.6f,.08f},Iron);
    if (detail<2) for (int i=0;i<8;++i) {
        const float y=2.05f*(float(i)-3.5f);
        g.box({Door-.96f,y,top+1.2f},{.07f,.07f,2.3f},Iron);
        g.beam({Door-.96f,y,top+.5f},{Door+.2f,y,top+.2f},.06f,.06f,Iron);
    }
    // The boiler's chimney.
    g.cone({back-2,w-2.2f,top-.4f},{back-2,w-2.2f,19},1.05f,.78f,{0x7a3f2b,.82f,0,.02f},detail==2 ? 8 : 16);
    for (float z:{15.5f,18.8f}) g.tube({back-2,w-2.2f,z},{back-2,w-2.2f,z+.3f},1.02f,stone,detail==2 ? 8 : 16);
    for (float z:{5.9f,8.2f}) g.box({Door-1.35f,-10.9f,z},{2.7f,.1f,.1f},Iron);
    board(g,{Door-1.75f,-10.9f,7.05f},Left,2.1f,detail,true);
    if (detail==0) for (float s:{-1.f,1.f}) for (int i=0;i<4;++i) g.beam({Door,-10.9f+.02f*s,8.25f},{Door-2.6f,-10.9f,8.95f-.05f*float(i)},.03f,.03f,Iron);
}

// A lodge of stone and timber at the edge of the pass, open to the valley behind.
void lodge(Geo g,const Garage& garage,const Look& look,int detail) {
    constexpr float eave=5.7f,ridge=9.6f,foot=-11;
    const float w=.5f*garage.outline.y,back=Door+garage.outline.x,mid=.5f*(Door+back),depth=garage.outline.x;
    const Mat plank{0x8a6038,.75f,0,.03f},stone{0x8d877c,.8f,0,.02f,Surface::Concrete},beam{0x5c3d22,.7f,0,.03f},shingle{0x3a4246,.75f,.05f};
    front(g,w,eave,look,plank,detail);
    for (float s:{-1.f,1.f}) {
        const V3 read=s>0 ? Left : Right;
        plate(g,{mid,s*w,.5f*eave},read,depth,eave,plank);
        plate(g,{mid,s*(w+.02f),.5f*(foot+1.2f)},read,depth,1.2f-foot,stone);
        g.box({Door-.12f,s*(w-.5f),.5f*eave-.4f},{.5f,1.3f,eave+.8f},stone);
        g.box({Door-.16f,s*(Jamb+.2f),.5f*Head},{.36f,.4f,Head},beam);
        if (detail<2) for (int i=0;i<14;++i) plate(g,{mid,s*(w+.006f),1.5f+.31f*float(i)},read,depth,.03f,beam);
    }
    plate(g,{back,0,.5f*(foot+1.2f)},Rear,2*w,1.2f-foot,stone);
    plate(g,{back,0,.5f*(4.45f+eave)},Rear,2*w,eave-4.45f,plank);
    if (detail) plate(g,{back,0,2.8f},Rear,2*w,3.3f,lit(look.light,.9f));
    pitched(g,Door-1.9f,back+1.6f,w+1.1f,eave-.42f,ridge,.24f,shingle,beam);
    // The gables are glass, held by timbers.
    for (float x:{Door,back}) {
        const V3 read=x<0 ? Front : Rear;
        const float out=x<0 ? -1.f : 1.f;
        gable(g,{x+.02f*out,0,eave},read,w,ridge-eave-.05f,lit(look.light,1.25f));
        g.box({x+.12f*out,0,eave},{.4f,2*w+.3f,.42f},beam);
        for (int i=-3;i<=3;++i) {
            const float y=2.5f*float(i),high=(ridge-eave)*(1-std::abs(y)/w);
            g.box({x+.1f*out,y,eave+.5f*high},{.16f,.16f,high},beam);
        }
        g.box({x+.1f*out,0,eave+1.9f},{.14f,2*w*(1-1.9f/(ridge-eave)),.14f},beam);
    }
    g.box({Door-.14f,0,Head+.16f},{.34f,2*Jamb+1,.34f},beam);
    g.box({Door-.4f,0,5.17f},{.14f,9.6f,1.1f},{0x2a1c11,.7f});
    title(g,garage,Door-.48f,5.17f,.9f,lit(0xffe3b5,3.2f));
    // The chimney of its fireplace.
    g.box({mid+3,w-1.6f,8.4f},{1.5f,1.5f,5.4f},stone);
    g.box({mid+3,w-1.6f,11.1f},{1.8f,1.8f,.2f},shingle);
    // Two posts by the road carry the board, seen from both ways along the pass.
    for (float x:{Door-3.05f,Door-1.05f}) g.box({x,-8.4f,2.3f},{.22f,.22f,5.2f},beam);
    g.box({Door-2.05f,-8.4f,4.86f},{2.9f,.3f,.2f},beam);
    board(g,{Door-2.05f,-8.4f,3.6f},Left,1.7f,detail,true);
}

// A small white hangar with a line of light around its arch.
void hangar(Geo g,const Garage& garage,const Look& look,int detail) {
    const float w=.5f*garage.outline.y,back=Door+garage.outline.x,top=garage.height;
    const Mat shell{0xd2d9db,.34f,.1f},seam{0x9aa6ab,.4f,.2f},ice=lit(0x9fe0ff,4.2f);
    const int n=detail==2 ? 8 : detail ? 12 : 20;
    const auto rib=[&](int i,float grow=0) {
        const V2 d=dir(Pi*float(i)/float(n));
        // Rounder than a circle at the shoulders, so the room fits below it.
        const auto swell=[](float v) {return std::copysign(std::pow(std::abs(v),2.f/3),v);};
        return V2{-(w+grow)*swell(d.x),(top+grow)*swell(d.y)};
    };
    const float x0=Door-1.3f;
    for (int i=0;i<n;++i) {
        const V2 a=rib(i),b=rib(i+1),c=rib(i,-.4f),d=rib(i+1,-.4f);
        g.quad({x0,a.x,a.y},{back,a.x,a.y},{back,b.x,b.y},{x0,b.x,b.y},shell);
        g.quad({x0,d.x,d.y},{Door,d.x,d.y},{Door,c.x,c.y},{x0,c.x,c.y},{0xaeb8bc,.5f,0,.2f});
        g.quad({x0,c.x,c.y},{x0,a.x,a.y},{x0,b.x,b.y},{x0,d.x,d.y},ice);
        g.tri({back,0,0},{back,b.x,b.y},{back,a.x,a.y},shell);
        // The front above and beside the wall with the door.
        const V2 p{clamp(a.x,-10,10),Ceiling},q{clamp(b.x,-10,10),Ceiling};
        if (a.y>=Ceiling && b.y>=Ceiling) g.quad({Door,p.x,p.y},{Door,a.x,a.y},{Door,b.x,b.y},{Door,q.x,q.y},shell);
        else g.quad({Door,std::copysign(10.f,a.x+b.x),a.y},{Door,a.x,a.y},{Door,b.x,b.y},{Door,std::copysign(10.f,a.x+b.x),b.y},shell);
    }
    front(g,10,Ceiling,look,shell,detail);
    if (detail<2) for (int k=0;k<4;++k) {
        const float x=Door+1.6f+4.6f*float(k);
        for (int i=0;i<n;++i) {
            const V2 a=rib(i,.05f),b=rib(i+1,.05f);
            g.quad({x,a.x,a.y},{x+.34f,a.x,a.y},{x+.34f,b.x,b.y},{x,b.x,b.y},k%2 ? seam : lit(0xcdeeff,1.5f));
        }
    }
    title(g,garage,Door-.05f,6.35f,1.15f,lit(0x2f9fe0,2.6f));
    if (detail<2) {
        g.box({Door-.05f,0,Head+.1f},{.16f,2*Jamb+.5f,.2f},look.trim);
        for (float s:{-1.f,1.f}) g.box({Door-.05f,s*(Jamb+.13f),.5f*Head},{.16f,.26f,Head},look.trim);
    }
    // A mast beside the way in.
    g.cone({Door-3.4f,-9.3f,0},{Door-3.4f,-9.3f,8.1f},.19f,.12f,shell,detail==2 ? 5 : 10);
    board(g,{Door-3.4f,-9.3f,6.7f},Left,2.3f,detail,true);
}

// A racing team's hall: a dark glass front under a long roof blade, with a checkered band.
void teamHall(Geo g,const Garage& garage,const Look& look,int detail) {
    constexpr float top=7.9f;
    const float w=.5f*garage.outline.y,back=Door+garage.outline.x,mid=.5f*(Door+back),depth=garage.outline.x;
    const Mat shell{0xcfd5d8,.34f,.1f},black{0x14181b,.24f,.2f},coral=lit(look.accent,3.6f);
    front(g,w,top,look,black,detail);
    for (float s:{-1.f,1.f}) {
        const V3 read=s>0 ? Left : Right;
        plate(g,{mid,s*w,.5f*top},read,depth,top,shell);
        plate(g,{mid,s*(w+.012f),1.1f},read,depth,2.2f,black);
        plate(g,{mid,s*(w+.02f),2.3f},read,depth,.16f,coral);
        if (detail<2) g.box({Door-.05f,s*(Jamb+.12f),.5f*Head},{.14f,.14f,Head},coral);
    }
    plate(g,{back,0,.5f*top},Rear,2*w,top,shell);
    if (detail<2) g.box({Door-.05f,0,Head+.12f},{.14f,2*Jamb+.38f,.14f},coral);
    // Two rows of checks right across the front.
    const int columns=detail==2 ? 0 : 60;
    if (!columns) plate(g,{Door-.03f,0,5.2f},Front,2*w,.8f,{0x83888b,.5f});
    for (int i=0;i<columns;++i) for (int j=0;j<2;++j) if ((i+j)%2)
        plate(g,{Door-.03f,-w+.4f*(float(i)+.5f),5+.4f*float(j)},Front,.4f,.4f,{0xf2f4f3,.4f,0,.5f});
    title(g,garage,Door-.05f,6.65f,1.25f,lit(0xffffff,2.8f));
    // The blade reaches out over the apron.
    constexpr float lip=3.2f;
    g.box({mid-.5f*lip+.3f,0,top+.25f},{depth+lip+.6f,2*w+1.6f,.5f},shell);
    plate(g,{Door-lip-.01f,0,top+.25f},Front,2*w+1.6f,.16f,coral);
    for (float s:{-1.f,1.f}) {
        plate(g,{mid-.5f*lip+.3f,s*(w+.81f),top+.25f},s>0 ? Left : Right,depth+lip+.6f,.16f,coral);
        if (detail<2) plate(g,{Door-.5f*lip,s*6.5f,top-.01f},{0,-1,0},{1,0,0},.2f,lip-.8f,lit(look.light,5));
    }
    // Flags of four houses on the roof.
    constexpr RGB cloth[]{0xff3f55,0x26c8f2,0xf2f5f0,0xffb02e};
    for (int i=0;i<4;++i) {
        const V3 foot{Door+1.5f,-w+1.2f+7.2f*float(i),top+.5f};
        g.tube(foot,foot+Up*4.6f,.05f,steel(0x9aa5ab),6);
        g.box(foot+V3{.72f,0,3.9f},{1.4f,.04f,.95f},{cloth[i],.75f,0,.12f});
    }
    if (detail==0) for (float s:{-1.f,1.f}) for (int i=0;i<4;++i) {
        Geo stack=g.local({Door-.7f,s*(w-1),.13f+.27f*float(i)});
        stack.tube({0,0,-.125f},{0,0,.125f},.36f,rubber(0x17191c),16);
        stack.tube({0,0,-.05f},{0,0,.05f},.364f,i%2 ? Mat{0xf2f4f3,.6f,0,.05f} : Mat{look.accent,.6f,0,.05f},16,false);
    }
    g.box({Door-2.5f,-w+.6f,top-.3f},{.1f,.1f,.7f},Iron);
    board(g,{Door-1.75f,-w+.6f,top-1.75f},Left,2.3f,detail,true);
}

// Six leaves on rails that run up the opening and back under the ceiling.
void garageDoor(Geo g,const Garage& garage,float open,int detail) {
    const Look& look=Looks[std::size_t(&garage-Garages.data())];
    constexpr int leaves=6;
    constexpr float pitch=Head/leaves,bend=.56f,face=Door+.26f;
    const auto rail=[&](float s) {
        if (s<Head) return V3{face,0,s};
        const float a=(s-Head)/bend;
        if (a<.5f*Pi) return V3{face+bend*(1-std::cos(a)),0,Head+bend*std::sin(a)};
        return V3{face+bend*(1-.5f*Pi)+s-Head,0,Head+bend};
    };
    const int step=detail ? leaves : 1;
    for (int i=0;i<leaves;i+=step) {
        const V3 a=rail(float(i)*pitch+open*Head),b=rail(float(i+step)*pitch+open*Head),c=(a+b)*.5f,up=unit(b-a),face2=cross(up,Front);
        const float tall=len(b-a);
        plate(g,c,Front,up,2*Jamb,tall-.02f,look.door);
        plate(g,c-face2*.05f,Rear,up,2*Jamb,tall-.02f,lamplit({mixColor(look.door.color,look.wall.color,.12f),.5f,.1f},look));
        if (detail) continue;
        plate(g,c-face2*.02f,Front,up,2*Jamb,tall,Ink);
        plate(g,c-up*(.5f*tall-.05f)+face2*.008f,Front,up,2*Jamb,.03f,look.trim);
        if (i==3) for (int k=0;k<5;++k) {
            const V3 at=c+Front*(1.45f*float(k-2));
            plate(g,at+face2*.01f,Front,up,1.1f,.34f,lit(look.light,1.7f));
            plate(g,at-face2*.06f,Rear,up,1.1f,.34f,{0x1b242b,.12f,.4f});
        }
    }
    if (detail) return;
    for (float s:{-1.f,1.f}) {
        g.box({face+.02f,s*(Jamb-.03f),.5f*Head},{.08f,.06f,Head},Iron);
        g.box({face+bend+2,s*(Jamb-.03f),Head+bend},{4,.06f,.08f},Iron);
    }
}

} // namespace

void garageRoom(Tile& out,const City& city,const Lot& lot,int detail) {
    const auto nearer=[&](const Garage& a,const Garage& b) {return len2(a.pad.p.xy()-lot.base.xy())<len2(b.pad.p.xy()-lot.base.xy());};
    const Garage& garage=*std::min_element(Garages.begin(),Garages.end(),nearer);
    const int index=int(&garage-Garages.data());
    const Look& look=Looks[std::size_t(index)];
    Geo g{out.mesh,pose(garage.pad.p,garage.pad.yaw)};
    if (out.mesh.loose) return;
    const float w=.5f*garage.outline.y,back=Door+garage.outline.x;
    if (out.mesh.layout) {
        for (float s:{-1.f,1.f}) {
            g.fixture({Lining,w-Jamb},Ceiling,{Door+.5f*Lining,s*.5f*(w+Jamb),0});
            g.fixture({garage.outline.x-Lining,w-Garage::room.y},Ceiling,{.5f*(Door+Lining+back),s*.5f*(w+Garage::room.y),0});
        }
        g.fixture({back-Garage::room.x,2*Garage::room.y},Ceiling,{.5f*(back+Garage::room.x),0,0});
        g.fixture({Lining,2*Jamb},Ceiling-Head,{Door+.5f*Lining,0,Head});
        g.fixture(garage.outline,garage.height-Ceiling,{.5f*(Door+back),0,Ceiling});
        interior(out,city,g,garage,look,index);
        // What stands in front of some of them.
        if (index==Highbank) for (float x:{Door-3.05f,Door-1.05f}) g.fixture({.22f,.22f},5,{x,-8.4f,0});
        if (index==Skyport) g.fixture({.38f,.38f},8,{Door-3.4f,-9.3f,0});
        if (index==Speedway) for (float s:{-1.f,1.f}) g.fixture({.72f,.72f},1.1f,{Door-.7f,s*(w-1),0});
        return;
    }
    switch (index) {
    case Crown: showroom(out,city,g,garage,look,detail); break;
    case Kiln: portShed(g,garage,look,detail); break;
    case Northline: engineHouse(g,garage,look,detail); break;
    case Highbank: lodge(g,garage,look,detail); break;
    case Skyport: hangar(g,garage,look,detail); break;
    case Speedway: teamHall(g,garage,look,detail); break;
    }
    // Paving from the door to the street.
    if (garage.apron>0) g.box({Door-.5f*garage.apron,0,-.39f},{garage.apron,2*Jamb+6.8f,.8f},Mat{0x77736b,.8f});
    else if (detail<2) {
        const Hit street=city.sample(garage.pad.p,garage.pad.road);
        const float run=street.distance+Door-city.roads[std::size_t(street.road)].edgeRadius();
        groundPatch(g,city,{Door-.5f*run,0},{run,2*Jamb+1.6f},{0x6f7576,.7f,0,0,Surface::Concrete});
    }
    if (detail==0) interior(out,city,g,garage,look,index);
    else garageDoor(g,garage,0,detail);
}

void garageDoors(Mesh& out,const Game& game,V3 eye) {
    for (std::size_t i=0;i<Garages.size();++i) {
        const float away=len2(Garages[i].pad.p-eye);
        // The nearest tiles leave their doorway to this one.
        if (away<440.f*440.f) garageDoor({out,pose(Garages[i].pad.p,Garages[i].pad.yaw)},Garages[i],smooth(0,1,game.doors[i]),away>90.f*90.f && game.doors[i]==0);
    }
}

} // namespace night
