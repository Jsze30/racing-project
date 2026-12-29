#include "NSPark.h"
#include "NSMesh.h"

// The meshes of the pieces. Every edge of a mesh lies on an edge of the shape that carries the wheels.
namespace night {

void parkLetters(Geo g,std::string_view word,float high,const std::function<std::pair<V3,V3>(V2)>& on,RGB fill,RGB shadow,int detail);

namespace {

struct Finish {Mat top,side,edge,lip;};

// Concrete poured in bays, as on the airfield. Where cars take off and land along X its fraction draws their rubber.
constexpr float Bays=-4.f-float(Cover::Count),Rubbed=-5.f-float(Cover::Count);
constexpr Mat Coping=steel(0xd3d9db,.26f),White{0xece9da,.46f,0,.24f,Surface::Marking};

// The Breakwater is painted like the sea, the Kiln like a fire.
constexpr RGB Foam=0xf0efe4,Sand=0xdfb873,Shallow=0x24b3a8,Blue=0x1b79ad,Deep=0x134a7a;
constexpr RGB Cream=0xf0dcae,Ochre=0xe39a22,Ember=0xd24a1a,Brick=0x93301d,Charcoal=0x2d2a29;
constexpr std::string_view ParkTitle="THE RACING PROJECT";

// Its glow stands for the lamps that are too far away to be real ones, as on the floor.
Mat poured(RGB color,float rough) {return {color,rough,Bays,.10f,Surface::Concrete};}

Finish finishOf(const ParkPiece& piece,RGB color,bool marine) {
    const RGB accent=piece.accent ? piece.accent : color;
    const Mat edge{accent,.45f,0,.62f,Surface::Marking},lip=lit(accent,1.7f);
    const Mat wall=marine ? laid(Cover::Cast,0x2b6f95,.72f) : laid(Cover::Brick,0xa5482f,.84f);
    switch (piece.skin) {
    case Skin::Timber:    return {planked(0xa9743c),{0x3d3228,.85f},edge,lip};
    case Skin::Steel:     return {{0xa9b4b8,.36f,.6f,0,Surface::Metal},{mixColor(0x3a444a,accent,.35f),.5f,.5f,0,Surface::Metal},edge,lip};
    case Skin::Painted:   return {poured(mixColor(0x8b8b86,accent,.88f),.5f),laid(Cover::Cast,mixColor(0x8b8b86,accent,.72f),.7f),edge,lip};
    case Skin::Container: return {{mixColor(accent,0x30363a,.30f),.6f,.25f,0,Surface::Metal},{accent,.5f,.3f},White,lip};
    default:              return {poured(marine ? Sand : Charcoal,.6f),wall,edge,lip};
    }
}

// Flat coats of paint. They meet along lines of equal height, which rise into waves or flames.
struct Mural {
    std::vector<float> at; // How deep below the crown the next coat begins, as a share of the height.
    std::vector<Mat> coats;
    float sway=0,pitch=0;  // How high the waves reach, as a share as well, and about how far they are apart.
};
struct Murals {Mural in,out;}; // Before the crown and behind it.

Mural paint(std::vector<float> at,std::initializer_list<RGB> colors,float sway=0,float pitch=0) {
    Mural m{std::move(at),{},sway,pitch};
    for (RGB color:colors) m.coats.push_back(poured(color,.58f));
    return m;
}

// Falls to nothing at every whole number, so neighbors meet without a step.
float swell(bool marine,float t) {
    const float whole=std::floor(t),f=t-whole;
    if (marine) return .5f-.5f*std::cos(Tau*(f+.07f*std::sin(Tau*f)));
    const float tongue=1-std::abs(2*f-1);
    return (.55f+.45f*float(mixBits(unsigned(int(whole))*77u+5)%100)/100)*std::pow(tongue,1.5f);
}

Murals muralsOf(const StuntPark& park,const ParkPiece& piece) {
    const bool marine=park.avenueHalf>0,ring=piece.shape==ParkPiece::Shape::Ring;
    if (piece.skin==Skin::Painted) {
        const RGB color=piece.accent ? piece.accent : marine ? Shallow : Ochre;
        const Mural plain=paint({.04f},{mixColor(color,0x14181b,.38f),color});
        return {plain,plain};
    }
    if (piece.skin==Skin::Asphalt) { // Waves with foam on their crests, or coals that glow on top.
        const Mural row=marine ? paint({.16f,.55f},{Foam,Shallow,Blue}) : paint({.16f,.55f},{Ochre,Brick,Charcoal});
        return {row,row};
    }
    if (piece.skin==Skin::Steel) { // A dark plate to grind on, between bright flanks.
        Mural plate=marine ? paint({.03f,.12f,.58f},{0,Foam,Shallow,Blue}) : paint({.03f,.12f,.58f},{0,Cream,Ochre,Brick});
        plate.coats.front()={0x4c565c,.40f,.6f,0,Surface::Metal};
        return {plate,plate};
    }
    if (piece.skin!=Skin::Concrete) return {};
    const bool wide=ring || (piece.across.empty() && piece.width>40);
    const float peak=std::max_element(piece.line.begin(),piece.line.end(),[](const Knot& a,const Knot& b) {return a.z<b.z;})->z;
    const float small=piece.reach()<24 ? 9.f : marine ? 24.f : 15.f;
    // The sea lies at the foot of a wall and deepens toward its lip. A flame does the opposite and cools on its way up.
    const Mural wall=marine ? paint({.30f,.56f,.80f,.87f},{Deep,Blue,Shallow,Foam,Sand},.20f,small)
                            : paint({.30f,.56f,.80f},{Charcoal,Brick,Ember,Ochre},.28f,small);
    const Mural slope=marine ? paint({.24f,.30f,.60f,.84f},{Sand,Foam,Shallow,Blue,Deep},wide ? .16f : 0.f,small)
                             : paint({.05f,.10f,.42f,.78f},{Charcoal,Cream,Ember,Brick,Charcoal});
    if (!ring) return {piece.rim || (piece.line.front().z<.01f && wide && piece.width<200) ? wall : slope,piece.rim ? wall : slope};
    if (piece.sweep<Pi) {
        if (piece.fade==0 || marine) return {wall,wall};
        return {paint({.10f,.16f,.58f,.80f},{Brick,Cream,Charcoal,Ember,Ochre},.10f,15),paint({.36f,.60f,.82f},{Charcoal,Brick,Ember,Ochre},.32f,15)};
    }
    if (piece.blend>0) return marine ? Murals{paint({.10f,.36f,.70f},{Foam,Shallow,Blue,Deep},0,12),slope}
                                     : Murals{paint({.26f,.52f,.78f},{Charcoal,Brick,Ember,Ochre},.24f,12),paint({.30f,.36f},{Charcoal,Cream,Brick})};
    if (!marine && piece.line.front().z>.01f && piece.line.front().z<peak) { // Lava runs down from the crater.
        const Mural lava=paint({.0f,.12f},{Ochre,Ember,Charcoal},-.62f,8);
        return {lava,lava};
    }
    return {slope,slope};
}

// Where to cut a profile: at every knot, and often enough between them for its bend.
std::vector<float> stations(const Profile& line,int detail) {
    std::vector<float> at{line.front().d};
    const float gap=detail==0 ? .016f : detail==1 ? .06f : .22f; // The most that a chord may miss the curve by.
    for (std::size_t i=1;i<line.size();++i) {
        const Knot &a=line[i-1],&b=line[i];
        if (b.d<=a.d) {
            at.push_back(b.d);
            continue;
        }
        const float grade=(b.z-a.z)/(b.d-a.d);
        const float bend=std::abs(std::atan(a.out)-std::atan(grade))+std::abs(std::atan(b.in)-std::atan(grade));
        const int n=std::max({1,int(std::lround(std::sqrt((b.d-a.d)*std::hypot(1.f,grade)*bend/(8*gap)))),int(std::ceil((b.d-a.d)/(bend>.02f ? 4.f : 12.f)))});
        for (int k=1;k<=n;++k) at.push_back(k==n ? b.d : lerp(a.d,b.d,float(k)/n));
    }
    return at;
}

struct Sheet { // Emits strips of one material each, in the frame of the piece.
    Geo g;
    std::function<float(float)> wear{}; // Rubber on the concrete, by the distance along the piece.
    void quad(V3 a,V3 b,V3 c,V3 d,V3 na,V3 nb,V3 nc,V3 nd,Mat m) const {
        auto put=[&](V3 p,V3 n) {
            Mat at=m;
            if (wear && m.surface==Surface::Concrete && m.metal==Bays) at.metal=Rubbed-wear(p.x);
            Geo to=g;
            return to.vertex(p,n,p.xy()/(m.surface==Surface::Metal ? 2.4f : 4.f),at);
        };
        const auto i=put(a,na),j=put(b,nb),k=put(c,nc),l=put(d,nd);
        Geo to=g;
        if (len2(cross(b-a,c-a))>1.e-8f) to.face(i,j,k);
        if (len2(cross(c-a,d-a))>1.e-8f) to.face(i,k,l);
    }
    struct Corner {V3 p,n; float deep;};
    // A coat whose edge waves from the first side of the face to the other one. Only a face that an edge crosses gets more columns.
    template <class Wave> void coat(const std::array<Corner,4>& q,const Mural& paint,int columns,Wave wave) const {
        const auto across=[&](int c) {
            const float t=float(c)/float(columns),up=paint.sway*wave(t);
            const auto on=[&](const Corner& a,const Corner& b) {return Corner{lerp(a.p,b.p,t),unit(lerp(a.n,b.n,t)),lerp(a.deep,b.deep,t)+up};};
            return std::pair{on(q[0],q[3]),on(q[1],q[2])};
        };
        std::vector<std::pair<Corner,Corner>> sides;
        for (int c=0;c<=columns;++c) sides.push_back(across(c));
        const auto layer=[&](const Corner& at) {return std::upper_bound(paint.at.begin(),paint.at.end(),at.deep);};
        if (std::all_of(sides.begin(),sides.end(),[&](const auto& k) {return layer(k.first)==layer(sides[0].first) && layer(k.second)==layer(sides[0].first);}))
            return coat({{sides.front().first,sides.front().second,sides.back().second,sides.back().first}},paint);
        for (int c=0;c<columns;++c) coat({{sides[std::size_t(c)].first,sides[std::size_t(c)].second,sides[std::size_t(c+1)].second,sides[std::size_t(c+1)].first}},paint);
    }
    // The same face, cut where one coat ends and the next begins. Neighbors cut a shared edge in the same point.
    void coat(const std::array<Corner,4>& q,const Mural& paint) const {
        const auto layer=[&](float deep) {return std::size_t(std::upper_bound(paint.at.begin(),paint.at.end(),deep)-paint.at.begin());};
        const std::size_t first=layer(q[0].deep);
        if (std::all_of(q.begin(),q.end(),[&](const Corner& c) {return layer(c.deep)==first;}))
            return quad(q[0].p,q[1].p,q[2].p,q[3].p,q[0].n,q[1].n,q[2].n,q[3].n,paint.coats[first]);
        // Where the depth rises and falls once around the four corners they can be cut in one go.
        int turns=0;
        for (std::size_t i=0;i<4;++i) turns+=(q[(i+1)%4].deep>q[i].deep)!=(q[(i+2)%4].deep>q[(i+1)%4].deep);
        for (int half=0;half<(turns>2 ? 2 : 1);++half) {
            const std::vector<Corner> face=turns>2 ? std::vector<Corner>{q[0],q[std::size_t(1+half)],q[std::size_t(2+half)]} : std::vector<Corner>(q.begin(),q.end());
            for (std::size_t k=0;k<paint.coats.size();++k) {
                std::vector<Corner> shape=face;
                for (float sign:{1.f,-1.f}) {
                    if (sign>0 ? k==0 : k==paint.at.size()) continue;
                    const float bound=sign>0 ? paint.at[k-1] : paint.at[k];
                    std::vector<Corner> cut;
                    for (std::size_t i=0;i<shape.size();++i) {
                        const Corner &a=shape[i],&b=shape[(i+1)%shape.size()];
                        const float da=sign*(a.deep-bound),db=sign*(b.deep-bound);
                        if (da>=0) cut.push_back(a);
                        if ((da>0 && db<0) || (da<0 && db>0)) {
                            const Corner &low=a.deep<b.deep ? a : b,&high=a.deep<b.deep ? b : a;
                            const float t=(bound-low.deep)/(high.deep-low.deep);
                            cut.push_back({lerp(low.p,high.p,t),unit(lerp(low.n,high.n,t)),bound});
                        }
                    }
                    shape=std::move(cut);
                }
                for (std::size_t i=2;i<shape.size();i+=2) {
                    const Corner &a=shape[0],&b=shape[i-1],&c=shape[i],&d=shape[std::min(i+1,shape.size()-1)];
                    quad(a.p,b.p,c.p,d.p,a.n,b.n,c.n,d.n,paint.coats[k]);
                }
            }
        }
    }
};

// Upright faces. Their frame has X to the viewer's right and Y toward the viewer, its origin on the floor.
struct Span {float a,b,za,zb;}; // The upper edge from a to b.

void upright(Geo w,float a,float lowA,float highA,float b,float lowB,float highB,float y,Mat m) {
    if (highA-lowA<.004f && highB-lowB<.004f) return;
    const float size=sheetSize(m);
    w.panel({a,y,lowA},{a,y,highA},{b,y,highB},{b,y,lowB},m,{a/size,-lowA/size},{a/size,-highA/size},{b/size,-highB/size},{b/size,-lowB/size});
}

float edgeAt(std::span<const Span> top,float s) {
    for (const Span& t:top) if (s<=t.b) return lerp(t.za,t.zb,sat((s-t.a)/std::max(1.e-4f,t.b-t.a)));
    return top.back().zb;
}

// The largest line of this shape (width over height) that fits below the edge. Returns its middle and its height.
V3 roomFor(std::span<const Span> top,float foot,float shape,float most) {
    constexpr int n=28;
    const float from=top.front().a,step=(top.back().b-from)/n;
    std::array<float,n> room;
    for (int i=0;i<n;++i) {
        room[std::size_t(i)]=1e9f;
        for (int k=0;k<=4;++k) room[std::size_t(i)]=std::min(room[std::size_t(i)],edgeAt(top,from+step*(i+.25f*k))-foot);
    }
    V3 best{};
    const float centre=.5f*(from+top.back().b);
    for (int i=0;i<n;++i) {
        float low=1e9f;
        for (int j=i;j<n;++j) {
            low=std::min(low,room[std::size_t(j)]);
            const float high=std::min({.62f*low,.86f*step*float(j-i+1)/shape,most});
            const float middle=from+step*.5f*float(i+j+1);
            if (high>best.z+.001f || (high>best.z-.001f && std::abs(middle-centre)<std::abs(best.x-centre))) best={middle,foot+.48f*low,high};
        }
    }
    return best;
}

RGB inkOn(RGB color) {return .30f*float(color>>16)+.59f*float(color>>8&255)+.11f*float(color&255)>135 ? 0x15191cu : 0xf1eee2u;}

// A name across the wall, each letter at its own height, with a thick outline and a block shadow.
void graffiti(Geo w,V3 room,std::string_view name,unsigned seed,int detail) {
    struct Colors {RGB fill,block,cloud;};
    constexpr Colors sets[]{{0xffd23f,0xd7263d,0x1b4965},{0x21d4c4,0x5b2a86,0xf2efe4},{0xff6b35,0x14213d,0xf4d35e},{0xf7f4ea,0xe0245e,0x101820},{0x9bdb2f,0x14342b,0xf06ba8}};
    const Colors& use=sets[seed%std::size(sets)];
    const float high=room.z,wide=high*.74f,left=room.x-.5f*wide*float(name.size()),layer=detail ? .05f : .022f;
    const auto disc=[&](V2 at,float r,float y,RGB color) {
        const int sides=detail ? 8 : 18;
        for (int i=0;i<sides;++i) {
            const V2 p=at+dir(-Tau*i/sides)*r,q=at+dir(-Tau*(i+1)/sides)*r;
            w.tri({at.x,y,at.y},{p.x,y,p.y},{q.x,y,q.y},{color,.75f});
        }
    };
    Rng rng{seed*7919u+11};
    const int puffs=int(name.size())+1;
    for (int i=0;i<puffs;++i) {
        const float r=high*rng.range(.50f,.60f);
        disc({left+wide*float(i),room.y+high*rng.range(-.08f,.08f)},r,layer+.0015f*float(i),use.cloud);
    }
    upright(w,left,room.y-.36f*high,room.y+.36f*high,left+wide*float(name.size()),room.y-.36f*high,room.y+.36f*high,layer,{use.cloud,.75f});
    for (std::size_t i=0;i<name.size();++i) {
        if (name[i]==' ') continue;
        const float tilt=rng.range(-.11f,.11f),hop=high*rng.range(-.07f,.07f);
        const V3 read{std::cos(tilt),0,std::sin(tilt)},up{-std::sin(tilt),0,std::cos(tilt)};
        const V3 at{left+wide*(float(i)+.5f),0,room.y+hop};
        const auto put=[&](V2 off,float y,RGB color) {
            w.text(at+V3{off.x*high,y,off.y*high},read,up,name.substr(i,1),high,{color,.6f},.80f);
        };
        const int depth=detail ? 2 : 4;
        for (int k=depth;k>0;--k) put({.028f*float(k)*4/depth,-.028f*float(k)*4/depth},layer*(2+float(depth-k)/depth),use.block);
        if (!detail) for (int k=0;k<8;++k) put(dir(Tau*k/8)*.026f,layer*3.2f+.001f*float(k),0x0d1013);
        put({},layer*4.4f,use.fill);
    }
}

void word(Geo w,std::span<const Span> top,float foot,std::string_view text,RGB wall,float most) {
    const V3 at=roomFor(top,foot,.62f*float(text.size()),most);
    if (at.z>=.34f) w.text({at.x,.03f,at.y},{1,0,0},Up,text,at.z,{inkOn(wall),.6f},.62f);
}

// What stands below the edge of a piece. Nothing of it reaches more than a few centimetres out of the plane that stops a car.
void upright(Geo w,std::span<const Span> top,float foot,const ParkPiece& piece,const Finish& skin,bool end,int detail) {
    float peak=foot;
    for (const Span& t:top) peak=std::max({peak,t.za,t.zb});
    const float tall=peak-foot,from=top.front().a,to=top.back().b;
    if (tall<.03f) return;
    const float cap=std::min(.16f,.5f*tall);
    const Mat rim=(end && tall>.5f) || tall>2.4f ? skin.lip : skin.edge;
    const bool framed=piece.skin==Skin::Timber && !detail && tall>.6f,boxed=piece.skin==Skin::Container && !detail && tall>1;
    const auto under=[&](float z) {return std::max(foot,z-cap);};
    constexpr float deep=.15f;
    for (const Span& t:top) {
        const float la=under(t.za),lb=under(t.zb);
        upright(w,t.a,la,t.za,t.b,lb,t.zb,0,rim);
        if (framed) {
            upright(w,t.a,foot,la,t.b,foot,lb,-deep,skin.side);
            w.panel({t.a,0,la},{t.b,0,lb},{t.b,-deep,lb},{t.a,-deep,la},skin.side,{},{1,0},{1,1},{0,1});
        } else if (!boxed) {
            Mat face=skin.side;
            if (piece.skin==Skin::Container) face=laid(Cover::Sheet,face.color,.55f);
            if (piece.skin==Skin::Timber) face.color=0x6f5a41;
            const float plinth=detail==0 && tall>1.6f && piece.skin!=Skin::Container ? .3f : 0.f;
            const float pa=std::min(la,foot+plinth),pb=std::min(lb,foot+plinth);
            if (plinth>0) upright(w,t.a,foot,pa,t.b,foot,pb,0,{0x4b4d4d,.8f});
            upright(w,t.a,pa,la,t.b,pb,lb,0,face);
        }
    }
    if (framed) {
        constexpr Mat stud{0xa98a5e,.8f};
        const int bays=std::max(1,int(std::lround((to-from)/2.4f)));
        const auto high=[&](float s) {return edgeAt(top,s)-cap;};
        const auto at=[&](int i) {return lerp(from+.08f,to-.08f,float(i)/bays);};
        for (int i=0;i<=bays;++i) if (const float z=high(at(i)); z-foot>.1f) w.box({at(i),-.10f,.5f*(foot+z)},{.16f,.16f,z-foot},stud);
        for (int i=0;i<bays;++i) {
            const float a=at(i)+.08f,b=at(i+1)-.08f,za=high(a),zb=high(b);
            if (std::min(za,zb)-foot<.7f) continue;
            const bool rising=i%2;
            w.beam({a,-.075f,rising ? foot+.1f : za-.1f},{b,-.075f,rising ? zb-.1f : foot+.1f},.08f,.12f,stud);
        }
    }
    if (boxed) {
        // Rails, a post wherever two boxes meet, and between them either a pressed wall or doors.
        const Mat paint=skin.side,rail{mixColor(paint.color,0x101417,.35f),.55f,.3f};
        const int boxes=std::max(1,int(std::lround((to-from)/(end ? 2.44f : 12.2f))));
        V2 level{to,from}; // Where it stands at its full height.
        for (const Span& t:top) {
            if (std::min(t.za,t.zb)>=peak-.02f) level={std::min(level.x,t.a),std::max(level.y,t.b)};
            const float la=under(t.za),lb=under(t.zb),ra=std::min(la,foot+.16f),rb=std::min(lb,foot+.16f);
            upright(w,t.a,foot,ra,t.b,foot,rb,0,rail);
            if (std::min(t.za,t.zb)<peak-.02f) upright(w,t.a,ra,la,t.b,rb,lb,0,paint); // The curved ends are plain plates.
        }
        for (int i=0;i<boxes;++i) {
            float a=lerp(from,to,float(i)/boxes),b=lerp(from,to,float(i+1)/boxes);
            a=std::max(a,level.x);
            b=std::min(b,level.y);
            if (b-a<1) continue;
            const float low=foot+.16f,high=peak-cap,post=.14f;
            for (float s:{a,b-post}) upright(w,s,low,high,s+post,low,high,0,rail);
            for (float s:{a+.09f,b-.09f}) for (float z:{foot+.09f,peak-.11f}) w.box({s,.005f,z},{.18f,.05f,.18f},{0x2a2f33,.5f,.5f});
            a+=post;
            b-=post;
            constexpr float in=.055f;
            if (end) {
                const float middle=.5f*(a+b);
                for (float s:{a,middle+.02f}) {
                    upright(w,s,low,high,s+middle-a-.02f,low,high,-in,paint);
                    for (float share:{.28f,.72f}) {
                        const float x=s+(middle-a)*share;
                        w.tube({x,-in+.05f,low+.05f},{x,-in+.05f,high-.05f},.024f,Coping,4,false);
                        w.box({x,-in+.06f,lerp(low,high,.42f)},{.20f,.04f,.05f},Coping);
                    }
                }
                upright(w,middle-.02f,low,high,middle+.02f,low,high,-in-.02f,{0x111416,.8f});
                w.panel({a,0,low},{a,-in,low},{a,-in,high},{a,0,high},rail,{},{},{},{});
                w.panel({b,-in,low},{b,0,low},{b,0,high},{b,-in,high},rail,{},{},{},{});
                continue;
            }
            if (high-low>1) {
                const unsigned number=mixBits(unsigned(i*37+int(piece.at.x)+(w.frame.y.y>0 ? 500 : 0)));
                const std::string code="TRPU "+std::to_string(100000+number%900000)+" "+std::to_string(number/7%10);
                const float height=std::min(.22f,(b-a-.12f)/(.58f*float(code.size())));
                w.text({a+std::min(1.35f,.5f*(b-a)),.02f,high-.17f},{1,0,0},Up,code,height,{inkOn(paint.color),.6f});
            }
            const int waves=std::max(1,int(std::lround((b-a)/.56f)));
            const float pitch=(b-a)/waves;
            for (int k=0;k<waves;++k) {
                const float s=a+pitch*k;
                const std::array<V2,5> bend{{{0,0},{.32f,0},{.5f,-in},{.82f,-in},{1,0}}};
                for (std::size_t j=1;j<bend.size();++j) {
                    const V2 p=bend[j-1],q=bend[j];
                    w.panel({s+p.x*pitch,p.y,low},{s+p.x*pitch,p.y,high},{s+q.x*pitch,q.y,high},{s+q.x*pitch,q.y,low},paint,{},{},{},{});
                }
            }
        }
    }
    // Nobody lands on this side: a striped board across the back of a ramp.
    if (end && piece.skin==Skin::Timber && tall>1.2f && detail<2) {
        const float low=foot+.55f,high=low+.5f,slant=.35f;
        const int n=std::max(2,int(std::lround((to-from-.4f)/.7f)));
        const float pitch=(to-from-.4f-slant)/n;
        for (int i=0;i<n;++i) {
            const float s=from+.2f+pitch*float(i);
            w.panel({s,.03f,low},{s+slant,.03f,high},{s+slant+pitch,.03f,high},{s+pitch,.03f,low},i%2 ? Mat{0x16191b,.6f} : White,{},{0,.2f},{.2f,.2f},{.2f,0});
        }
    }
}

// The part of a convex shape on the ground between two distances along the piece.
std::vector<V2> between(std::vector<V2> shape,float from,float to) {
    for (float sign:{1.f,-1.f}) {
        const float bound=sign>0 ? from : -to;
        std::vector<V2> cut;
        for (std::size_t i=0;i<shape.size();++i) {
            const V2 a=shape[i],b=shape[(i+1)%shape.size()];
            const float da=sign*a.x-bound,db=sign*b.x-bound;
            if (da>=0) cut.push_back(a);
            if ((da>0 && db<0) || (da<0 && db>0)) cut.push_back(lerp(a,b,da/(da-db)));
        }
        shape=std::move(cut);
    }
    return shape;
}

// Both arms of a chevron. Its tip points along X, or against it.
std::array<std::vector<V2>,2> chevron(float at,float y,float way,float wing) {
    const float sweep=.62f*wing,stroke=.24f*wing;
    std::array<std::vector<V2>,2> arms;
    for (int i=0;i<2;++i) {
        const float side=i ? 1.f : -1.f;
        arms[std::size_t(i)]={{at-way*sweep,y+side*wing},{at,y},{at+way*stroke,y},{at-way*(sweep-stroke),y+side*wing}};
        if (side*way<0) std::reverse(arms[std::size_t(i)].begin(),arms[std::size_t(i)].end());
    }
    return arms;
}

constexpr float lifted(int detail) {return detail==0 ? .02f : detail==1 ? .035f : .06f;}

bool openFloor(const StuntPark& park,V2 p) {
    if (park.edge(p)<4 || park.rise(p)>.06f) return false;
    for (const ParkTrack& track:parkLayout(park).tracks) {
        float s=-1,side;
        if (track.find({p,0},s,side,2)) return false;
    }
    return true;
}

// Three marks on the floor that lead up to a foot at the origin. X points at the obstacle.
void runUp(Geo g,const StuntPark& park,V2 foot,V2 way,float wing,Mat m,int detail) {
    if (detail==2) return;
    for (float at:{-6.f,-13.f,-20.f}) {
        bool open=true;
        for (float x:{-wing,0.f,.3f*wing}) for (float y:{-wing,0.f,wing}) open&=openFloor(park,foot+way*(at+x)+right(way)*y);
        if (!open) break;
        for (const auto& arm:chevron(at,0,1,wing)) {
            const auto p=[&](std::size_t i) {return V3{arm[i],lifted(detail)};};
            g.quad(p(0),p(1),p(2),p(3),m);
        }
    }
}

// The height to draw. A foot runs out into the floor, so it stays a hair above to keep the two from flickering.
float drawn(const ParkPiece& piece,float height,int detail) {
    const float lift=detail==0 ? .014f : detail==1 ? .025f : .05f;
    return piece.base>0 ? piece.base+height+lift : std::max(height,lift);
}

void stairGeometry(Geo g,const ParkPiece& piece,const Finish& skin,int detail) {
    const float half=.5f*piece.width,from=piece.line.front().d,length=piece.line.back().d-from,high=piece.line.back().z;
    const int n=detail==2 ? 4 : std::max(3,int(std::lround(high/.175f)));
    std::vector<Span> left,rightSide;
    for (int k=1;k<=n;++k) {
        const float x=from+length*k/n,next=from+length*std::min(k+1,n)/n,z=piece.base+high*k/n,below=piece.base+high*(k-1)/n;
        if (next<=x) break; // The last riser belongs to whatever the stairs lead up to.
        g.panel({x,half,below},{x,-half,below},{x,-half,z},{x,half,z},skin.side,{},{1,0},{1,1},{0,1});
        const float nose=std::min(x+.10f,next);
        g.quad({x,-half,z},{nose,-half,z},{nose,half,z},{x,half,z},White);
        g.quad({nose,-half,z},{next,-half,z},{next,half,z},{nose,half,z},skin.top);
        rightSide.push_back({x,next,z,z});
        left.insert(left.begin(),{-next,-x,z,z});
    }
    for (const Span& t:rightSide) upright(g.local({0,half,0}),t.a,0,t.za,t.b,0,t.zb,0,skin.side);
    for (const Span& t:left) upright(g.local({0,-half,0},Pi),t.a,0,t.za,t.b,0,t.zb,0,skin.side);
    // A rail to grind along both edges, low enough to belong to the wall below it.
    if (detail<2) for (float side:{-1.f,1.f})
        g.tube({from+.6f,side*(half-.08f),piece.base+high*.6f/length+.10f},{from+length,side*(half-.08f),piece.base+high+.10f},.07f,Coping,detail ? 4 : 8);
}

// What years of grinding leave on the flat top of a ledge: joints between its plates, scratches along it and bright bolts.
void grindMarks(Geo g,const ParkPiece& piece,float from,float to,float half,float z) {
    const auto mark=[&](float x0,float x1,float ya,float yb,float wide,float up,Mat m) { // From ya to yb, this wide.
        const float h=.5f*wide;
        g.quad({x0,ya-h,z+up},{x1,yb-h,z+up},{x1,yb+h,z+up},{x0,ya+h,z+up},m);
    };
    const Mat joint{0x1c2124,.7f,.3f},bright=steel(0xb9c2c6,.24f),bolt=steel(0xd9e0e2,.22f);
    const float length=to-from;
    const int plates=std::max(1,int(std::lround(length/3)));
    for (int i=1;i<plates;++i) {
        const float x=lerp(from,to,float(i)/plates);
        mark(x-.015f,x+.015f,0,0,2*half-.02f,.010f,joint);
    }
    for (int i=0;i<plates;++i) for (float t:{.12f,.88f}) for (float side:{-1.f,1.f}) {
        const float x=lerp(from,to,(float(i)+t)/plates),y=side*(half-.16f);
        mark(x-.045f,x+.045f,y,y,.09f,.030f,bolt);
    }
    Rng rng{mixBits(unsigned(std::int32_t(piece.at.x*3))*31u+unsigned(std::int32_t(piece.at.y*5)))};
    for (int i=0,n=int(length*.9f);i<n;++i) {
        const float x=rng.range(from+.1f,to-3.f),y=rng.range(-half+.3f,half-.3f),run=rng.range(.7f,2.8f);
        mark(x,x+run,y,y+rng.range(-.10f,.10f),rng.range(.012f,.035f),.020f,bright);
    }
}

void runGeometry(Geo g,const StuntPark& park,const ParkPiece& piece,float y0,float y1,RGB color,int detail) {
    const bool marine=park.avenueHalf>0;
    const Finish skin=finishOf(piece,color,marine);
    if (piece.skin==Skin::Stairs) return stairGeometry(g,piece,skin,detail);
    const Profile& line=piece.line;
    const float half=.5f*piece.width,start=line.front().d,end=line.back().d;
    // Nothing hangs through a deck, and what stands level on another piece ends on top of it.
    const bool level=piece.base>0 && std::min(park.rise(piece.world({start-.3f,0})),park.rise(piece.world({end+.3f,0})))>piece.base-.05f;
    const float foot=level ? piece.base : piece.base>1 ? piece.base-.9f : 0.f;
    auto xs=stations(line,detail);
    Murals murals=muralsOf(park,piece);
    const bool timber=piece.skin==Skin::Timber && detail<2,rim=piece.rim;
    if (timber) {
        const Mural worn{{.30f},{planked(0xd9b98c),skin.top},0,0};
        murals={worn,worn};
        for (float x=start+.8f;x<end-.4f;x+=detail ? 2.2f : 1.2f) xs.push_back(x);
        std::sort(xs.begin(),xs.end());
    }
    const int waves=murals.in.pitch>0 && detail<2 ? std::max(1,int(std::lround(piece.width/murals.in.pitch))) : 0;

    // Bright bands along every edge that throws a car or lets it fall, and a white one at each foot.
    struct Band {float from,to; bool foot;};
    std::vector<Band> bands;
    const auto band=[&](float a,float b,bool low=false) {
        a=std::max(a,start);
        b=std::min(b,end);
        if (b-a>.03f && (bands.empty() || a>=bands.back().to)) bands.push_back({a,b,low});
    };
    if (detail<2) {
        for (std::size_t i=0;i<line.size();++i) {
            const bool first=i==0,last=i+1==line.size();
            const Knot& k=line[i];
            const float z=piece.base+k.z;
            if (first && k.z<.05f && piece.base==0) band(start,start+.16f,true);
            else if (first || (line[i-1].d==k.d && line[i-1].z<k.z)) band(k.d,k.d+.34f);
            else if (last && k.z<.05f && piece.base==0) band(end-.16f,end,true);
            else if (last || (line[i+1].d==k.d && line[i+1].z<k.z)) band(k.d-.34f,k.d);
            else if (z>.3f && line[i-1].d<k.d && line[i+1].d>k.d) {
                const auto flat=[&](const Knot& a,const Knot& b) {return std::abs(a.z-b.z)<.001f && std::abs(a.out)+std::abs(b.in)<.01f && b.d-a.d>1.5f;};
                if (k.in-k.out>.2f || flat(line[i-1],k)!=flat(k,line[i+1])) band(k.d-.14f,k.d+.14f);
            }
        }
        for (const Band& b:bands) for (float x:{b.from,b.to}) if (x>start && x<end) xs.push_back(x);
        std::sort(xs.begin(),xs.end());
        // A face keeps both of its stations, everything else stays apart.
        for (std::size_t i=1;i+1<xs.size();) {
            const bool knot=std::any_of(line.begin(),line.end(),[&](const Knot& k) {return k.d==xs[i];});
            const bool mark=std::any_of(bands.begin(),bands.end(),[&](const Band& b) {return b.from==xs[i] || b.to==xs[i];});
            if (!knot && !mark && (xs[i]-xs[i-1]<.02f || xs[i+1]-xs[i]<.02f)) xs.erase(xs.begin()+std::ptrdiff_t(i));
            else ++i;
        }
    }

    Sheet sheet{g};
    if (std::abs(std::sin(piece.yaw))<.1f) {
        std::vector<float> marks;
        for (const Knot& k:line) if (std::abs(k.in-k.out)>.15f) marks.push_back(k.d);
        sheet.wear=[marks](float x) {
            float most=0;
            for (float at:marks) most=std::max(most,.42f*sat(1-std::abs(x-at)/9));
            return most;
        };
    }
    // The height where a stretch ends, below a face that may stand there.
    const auto before=[&](float x) {
        for (std::size_t i=1;i<line.size();++i) if (line[i].d==x) return line[i].d==line[i-1].d ? line[i-1].z : line[i].z;
        return profileHeight(line,x);
    };
    const auto limit=[&](float y,float* hip=nullptr) {return piece.across.empty() ? 1e9f : profileHeight(piece.across,half-std::abs(y),hip);};
    // The rows across: hips get their own, and so does the bright edge.
    std::vector<float> ys{y0,y1};
    if (rim) {} // It has no sides of its own.
    else if (piece.across.empty()) for (float y:{.45f-half,half-.45f}) {if (y>y0 && y<y1) ys.push_back(y);}
    else for (float d:stations(piece.across,detail)) for (float y:{d-half,half-d}) if (y>y0+.01f && y<y1-.01f) ys.push_back(y);
    if (!piece.across.empty() && detail<2 && piece.base==0) for (float y:{.16f-half,half-.16f}) if (y>y0 && y<y1) ys.push_back(y);
    if (timber && piece.across.empty() && half>2) for (float in:{.9f,1.5f}) for (float y:{in-half,half-in}) if (y>y0 && y<y1) ys.push_back(y);
    if (piece.twist!=0) for (float y=std::ceil(y0);y<y1;y+=1) ys.push_back(y);
    for (int k=1,n=waves*4;k<n;++k) {
        const float y=lerp(-half,half,float(k)/n);
        if (y>y0+.6f && y<y1-.6f) ys.push_back(y);
    }
    if (!piece.floor.empty()) for (float d:stations(piece.floor,detail)) if (const float y=d-half; y>y0+.01f && y<y1-.01f) ys.push_back(y);
    std::sort(ys.begin(),ys.end());
    // A single hump lets each row be cut where its hip meets the profile.
    float peak=-1e9f,summit=start;
    for (float x:xs) if (const float z=profileHeight(line,x); z>peak) {peak=z; summit=x;}
    const auto meet=[&](float y,bool front) {
        const float z=limit(y);
        if (z>=peak) return summit;
        float a=front ? start : end,b=summit;
        if (profileHeight(line,a)>=z) return a;
        for (int i=0;i<22;++i) {
            const float m=.5f*(a+b);
            if (profileHeight(line,m)<z) a=m;
            else b=m;
        }
        return a;
    };
    for (std::size_t r=1;r<ys.size();++r) {
        const float a=ys[r-1],b=ys[r],middle=.5f*(a+b);
        const bool border=!rim && piece.across.empty() && std::abs(middle)>half-.46f && piece.width>2;
        const bool hem=!piece.across.empty() && detail<2 && piece.base==0 && std::abs(middle)>half-.16f;
        const float a0=meet(a,true),b0=meet(b,true),a1=meet(a,false),b1=meet(b,false);
        for (std::size_t i=1;i<xs.size();++i) {
            if (xs[i]<=xs[i-1]) continue;
            const float u=xs[i-1],v=xs[i],inside=.5f*(u+v);
            const bool front=inside<summit;
            const auto hold=[&](float x,float from,float to) {return front ? std::min(x,from) : std::max(x,to);};
            const float ua=hold(u,a0,a1),va=hold(v,a0,a1),ub=hold(u,b0,b1),vb=hold(v,b0,b1);
            const auto at=[&](float x,float y) {
                const float nudge=std::min(.002f,.25f*(v-u));
                float slope;
                profileHeight(line,clamp(x,u+nudge,v-nudge),&slope);
                float z=x>=v ? before(v) : profileHeight(line,x);
                if (std::abs(z-limit(y))<1.e-3f) z=limit(y); // Meets the hip in the same point as its neighbor.
                float climb=0;
                if (!piece.floor.empty()) profileHeight(piece.floor,y+half,&climb);
                return std::pair{V3{x,y,drawn(piece,std::min(z,limit(y))*piece.tilt(y),detail)+piece.under(y)-piece.base},
                                 unit(V3{-slope*piece.tilt(y),-climb-2*z*piece.twist/piece.width,1})};
            };
            const auto [pa,na]=at(ua,a);
            const auto [qa,ma]=at(va,a);
            const auto [qb,mb]=at(vb,b);
            const auto [pb,nb]=at(ub,b);
            const auto on=std::find_if(bands.begin(),bands.end(),[&](const Band& k) {return inside>k.from && inside<k.to;});
            const Mural& paint=front ? murals.in : murals.out;
            if (hem || on!=bands.end() || border || paint.coats.empty()) {
                sheet.quad(pa,qa,qb,pb,na,ma,mb,nb,hem ? White : on!=bands.end() ? on->foot ? White : skin.edge : border ? skin.edge : skin.top);
                continue;
            }
            const auto deep=[&](V3 p,float x) {
                if (timber) return std::min(half-.45f-std::abs(p.y),1.f)+.5f*float(mixBits(unsigned(int(x*10))*31u+unsigned(int(p.y*10+999)))%100)/100-.2f;
                return (peak+piece.under(p.y)-p.z)/std::max(.01f,peak);
            };
            sheet.coat({{{pa,na,deep(pa,u)},{qa,ma,deep(qa,v)},{qb,mb,deep(qb,v)},{pb,nb,deep(pb,u)}}},paint,waves ? detail ? 2 : 3 : 1,
                       [&](float t) {return waves ? swell(marine,(lerp(a,b,t)+half)/piece.width*waves) : 0.f;});
        }
        if (!piece.across.empty() && (a1>a0 || b1>b0)) {
            float ha,hb;
            const float za=std::min(peak,limit(a,&ha)),zb=std::min(peak,limit(b,&hb));
            const float sign=middle<0 ? 1.f : -1.f,slope=za==zb ? 0.f : sign*(zb-za)/(b-a)*sign;
            const V3 n=unit(V3{0,-slope,1});
            const float ga=drawn(piece,za,detail),gb=drawn(piece,zb,detail);
            const Mural& paint=murals.out;
            if (hem || paint.coats.empty()) {
                sheet.quad({a0,a,ga},{a1,a,ga},{b1,b,gb},{b0,b,gb},n,n,n,n,hem ? White : skin.top);
                continue;
            }
            const auto deep=[&](float z) {return (peak+piece.base-z)/std::max(.01f,peak);};
            sheet.coat({{{{a0,a,ga},n,deep(ga)},{{a1,a,ga},n,deep(ga)},{{b1,b,gb},n,deep(gb)},{{b0,b,gb},n,deep(gb)}}},paint);
        }
    }
    // A bright line up every hip and along the top between them.
    if (!piece.across.empty() && detail<2 && piece.bore==0) {
        const float in=piece.across.back().d;
        for (float side:{-1.f,1.f}) {
            const float ridge=side*(half-in);
            if (ridge<y0 || ridge>y1) continue;
            const auto on=[&](float y,bool front) {return V3{meet(y,front),y,drawn(piece,std::min(peak,limit(y)),detail)};};
            for (bool front:{true,false}) for (int i=0;i<10;++i)
                g.tube(on(side*(half-in*float(i)/10),front),on(side*(half-in*float(i+1)/10),front),.05f,skin.lip,4,false);
            g.tube(on(ridge*.999f,true),on(ridge*.999f,false),.05f,skin.lip,4,false);
        }
    }
    if (piece.skin==Skin::Steel && !piece.across.empty() && !detail && y0==-half) {
        const float in=piece.across.back().d;
        grindMarks(g,piece,start+in,end-in,half-in,drawn(piece,peak,detail));
    }
    // Paint that lies on the facets of the surface and not on the curve they stand for.
    const auto drape=[&](const std::vector<V2>& shape,Mat m) {
        for (std::size_t i=1;i<xs.size();++i) {
            const float u=xs[i-1],v=xs[i];
            if (v<=u) continue;
            const auto cut=between(shape,u,v);
            if (cut.size()<3) continue;
            const float zu=profileHeight(line,u),zv=before(v);
            const V3 n=unit(V3{(zu-zv)/(v-u),0,1});
            const auto put=[&](V2 p) {
                const V3 on=V3{p,lerp(drawn(piece,zu*piece.tilt(p.y),detail),drawn(piece,zv*piece.tilt(p.y),detail),(p.x-u)/(v-u))}+n*lifted(detail);
                Geo to=g;
                return to.vertex(on,n,p/3.2f,m);
            };
            const auto first=put(cut[0]);
            auto last=put(cut[1]);
            for (std::size_t k=2;k<cut.size();++k) {
                const auto next=put(cut[k]);
                Geo to=g;
                to.face(first,last,next);
                last=next;
            }
        }
    };
    // Chevrons climb the way up. Whatever only comes down has white bars across.
    struct Face {float from,to,rise,steep;};
    std::vector<Face> faces;
    for (std::size_t i=1;i<xs.size() && detail<2;++i) {
        const float u=xs[i-1],v=xs[i];
        if (v<=u) continue;
        const float rise=profileHeight(line,v-.001f)-profileHeight(line,u+.001f),slope=rise/(v-u);
        if (std::abs(slope)<.1f) continue;
        if (faces.empty() || faces.back().to<u-.001f || faces.back().rise*rise<0) faces.push_back({u,v,0,0});
        faces.back().to=v;
        faces.back().rise+=rise;
        faces.back().steep=std::max(faces.back().steep,std::abs(slope));
    }
    bool even=true;
    for (int i=0;i<12;++i) {
        const float t=(end-start)*(i+.5f)/24;
        even&=std::abs(profileHeight(line,start+t)-profileHeight(line,end-t))<.05f;
    }
    const float wing=clamp(.5f*piece.width-1.6f,0,3.f);
    const bool lane=wing>1.4f && piece.bore==0 && faces.size()<=6 && (piece.across.empty() || limit(wing)>=peak-.05f);
    if (lane) for (const Face& face:faces) {
        if (std::abs(face.rise)<.55f || face.steep>.8f) continue;
        const float length=face.to-face.from;
        const auto lanes=[&](auto draw) {
            if (piece.width<60) return draw(0.f);
            for (float y=-half+18;y<half-10;y+=36) if (y>=y0 && y<y1) draw(y);
        };
        if ((face.rise>0 || even) && std::abs(face.rise)<10) {
            const float way=face.rise>0 ? 1.f : -1.f;
            const int n=std::clamp(int(length/6),1,3);
            for (int i=0;i<n;++i) lanes([&](float y) {
                for (const auto& arm:chevron(lerp(face.from,face.to,(i+.62f)/n)+(way<0 ? -.24f*length/n : 0.f),y,way,std::min(wing,.9f*length/n))) drape(arm,murals.in.coats.empty() || timber ? skin.edge : White);
            });
        } else {
            const int n=std::clamp(int(length/6),1,14);
            for (int i=0;i<n;++i) lanes([&](float y) {
                const float x=lerp(face.from,face.to,(i+.5f)/n);
                for (float side:{-1.f,1.f}) {
                    const float a=y+side*1.f,b=y+side*(1.f+wing);
                    drape({{x-.14f,std::min(a,b)},{x+.14f,std::min(a,b)},{x+.14f,std::max(a,b)},{x-.14f,std::max(a,b)}},White);
                }
            });
        }
    }
    // Big words on the slopes, for whoever drives toward them.
    constexpr std::array<std::string_view,6> sea{ParkTitle,"RIPTIDE","DEEP END","TIDAL","UNDERTOW","SURGE"},fire{ParkTitle,"FURNACE","KILN","HOT LINE","BURN","EMBER"};
    const auto sign=[&](V2 at,V2 rise,float high,float room,unsigned pick) {
        std::string_view name=(marine ? sea : fire)[pick%sea.size()];
        if (name==ParkTitle && room>0) high=std::min(high,room/(.66f*float(name.size())+.14f)); // Include the offset shadow.
        else if (.66f*high*float(name.size())>room) name=marine ? "TIDE" : "KILN";
        if (.66f*high*float(name.size())>room) return;
        const auto z=[&](V2 p) { // On the facets, which its letters would cut into otherwise.
            std::size_t i=1;
            while (i+1<xs.size() && xs[i]<p.x) ++i;
            const float u=xs[i-1],v=xs[i];
            return std::min(lerp(profileHeight(line,u),before(v),v>u ? sat((p.x-u)/(v-u)) : 0.f),limit(p.y));
        };
        const float grade=(z(at+rise*.5f)-z(at-rise*.5f)),flat=1/std::sqrt(1+grade*grade);
        for (int i=-4;i<=4;++i) for (float v:{-.5f,0.f,.5f}) { // Not where something else stands on it.
            const V2 on=at+right(rise)*(.083f*float(i)*high*float(name.size()))+rise*(v*high*flat);
            if (park.rise(piece.world(on))>piece.base+z(on)+.12f) return;
        }
        parkLetters(g,name,high,[&](V2 p) {
            const V2 on=at+right(rise)*p.x+rise*(p.y*flat);
            const V2 slope{z(on+V2{.2f,0})-z(on-V2{.2f,0}),z(on+V2{0,.2f})-z(on-V2{0,.2f})};
            return std::pair{V3{on,drawn(piece,z(on),detail)},unit(V3{slope*-2.5f,1})};
        },marine ? Foam : Cream,marine ? 0x0d2c4bu : 0x17110fu,detail);
    };
    const auto where=[&](float share) { // Along X, on the way up.
        for (std::size_t i=1;i<xs.size();++i) if (profileHeight(line,xs[i])>=share*peak) return xs[i];
        return start;
    };
    const unsigned part=unsigned(std::int32_t(std::floor((y0+half)/40)))+unsigned(std::int32_t(piece.at.x+piece.at.y));
    if (piece.skin==Skin::Concrete && !piece.across.empty() && peak>3) {
        const float in=piece.across.back().d,run=meet(half-.5f*in,false)-meet(half-.5f*in,true);
        for (float side:{-1.f,1.f}) if (const float y=side*(half-.52f*in); y>=y0 && y<y1)
            sign({.5f*(meet(y,true)+meet(y,false)),y},{0,-side},std::min(11.f,.42f*in*std::sqrt(1+peak*peak/(in*in))),run-6,piece.bore>0 ? 0 : side>0 ? 2 : 3);
    } else if (piece.skin==Skin::Concrete && piece.width>60 && piece.across.empty()) {
        if (rim) {
            if (y1-y0>30 && part%2==0 && std::max(piece.under(y0),piece.under(y1))<.01f) sign({where(marine ? .56f : .44f),.5f*(y0+y1)},{1,0},marine ? 3.2f : 4.4f,y1-y0-4,part/2);
        } else for (int k=1;36*k<piece.width-24;++k) if (const float y=36*k-half; y>=y0 && y<y1) sign({where(marine ? .36f : .5f),y},{1,0},4.6f,27,unsigned(k)+unsigned(std::int32_t(piece.at.x+piece.at.y)));
    }
    if (lane && piece.base==0 && piece.width<60 && peak>1.4f && y0==-half) for (bool back:{false,true}) {
        if ((back ? line.back().z : line.front().z)>.05f || (back && !even)) continue;
        const float x=back ? end : start;
        runUp(g.local({x,0,0},back ? Pi : 0),park,piece.world({x,0}),dir(piece.yaw+(back ? Pi : 0)),wing,skin.edge,detail);
    }

    // Upright faces at both ends and wherever the profile steps.
    constexpr std::string_view words[]{ParkTitle,"SEND IT","FULL SEND","NO BRAKES","BIG AIR","FLAT OUT","HANG TIME"};
    const unsigned seed=mixBits(unsigned(std::int32_t(piece.at.x*3))*31u+unsigned(std::int32_t(piece.at.y*5)));
    const auto written=[&](Geo w,std::span<const Span> top,float low,unsigned side) {
        const V2 middle{.5f*(top.front().a+top.back().b),0};
        const Frame& f=w.frame;
        const V2 before=(f.origin+f.x*middle.x+f.y*1.2f).xy()-park.center;
        if (piece.width>100 || detail==2 || park.edge(before)<3 || park.rise(before)>.4f) return;
        if (!piece.label.empty() && side%2==0) return word(w,top,low,piece.label,skin.side.color,6);
        if (piece.skin!=Skin::Concrete && piece.skin!=Skin::Painted && piece.skin!=Skin::Container) return;
        const unsigned pick=mixBits(seed+side*97);
        std::string_view name=words[pick%std::size(words)];
        V3 room=roomFor(top,low,.80f*float(name.size()),9);
        if (name==ParkTitle && room.z<.95f) {
            name="TRP";
            room=roomFor(top,low,.74f*float(name.size())+1.2f,9); // Leave room for the clouds at both ends.
        }
        if (room.z>=.95f) graffiti(w,room,name,pick>>4,detail);
    };
    const auto wall=[&](float x,float low,float high,bool behind,unsigned side) {
        if (high-low<.06f) return;
        Geo w=g.local({x,0,0},behind ? -.5f*Pi : .5f*Pi); // It counts Y, or against it.
        if (piece.bore>0) { // Around the mouth of the pipe, above and below it.
            for (std::size_t r=1;r<ys.size();++r) {
                const float a=ys[r-1],b=ys[r];
                const int parts=std::max(1,int(std::ceil((b-a)/(detail ? 1.5f : .6f))));
                for (int i=0;i<parts;++i) {
                    float u=lerp(a,b,float(i)/parts),v=lerp(a,b,float(i+1)/parts);
                    if (behind) {
                        std::swap(u,v);
                        u=-u;
                        v=-v;
                    }
                    const auto arch=[&](float y) {return std::sqrt(std::max(0.f,piece.bore*piece.bore-y*y));};
                    const float hu=std::min(high,piece.base+limit(u)),hv=std::min(high,piece.base+limit(v)),cap=.3f;
                    const float eu=std::max(0.f,hu-cap),ev=std::max(0.f,hv-cap);
                    if (std::abs(u+v)*.5f>=piece.bore) upright(w,u,0,eu,v,0,ev,0,skin.side);
                    else {
                        upright(w,u,0,piece.bore-arch(u),v,0,piece.bore-arch(v),0,skin.side);
                        const float au=piece.bore+arch(u),av=piece.bore+arch(v);
                        upright(w,u,std::min(eu,au),eu,v,std::min(ev,av),ev,0,skin.side);
                        if (detail<2) w.tube({u,.03f,au+.12f},{v,.03f,av+.12f},.14f,skin.lip,detail ? 4 : 6,false);
                    }
                    upright(w,u,eu,hu,v,ev,hv,0,skin.edge);
                }
            }
            return;
        }
        std::vector<Span> top;
        for (std::size_t r=1;r<ys.size();++r) {
            const float a=ys[r-1],b=ys[r],za=std::min(high,drawn(piece,std::min(peak,limit(a)),detail)),zb=std::min(high,drawn(piece,std::min(peak,limit(b)),detail));
            if (behind) top.insert(top.begin(),{-b,-a,zb,za});
            else top.push_back({a,b,za,zb});
        }
        if (piece.twist!=0) for (Span& t:top) {
            t.za=low+(high-low)*piece.tilt(behind ? -t.a : t.a);
            t.zb=low+(high-low)*piece.tilt(behind ? -t.b : t.b);
        }
        else if (piece.across.empty()) top={{top.front().a,top.back().b,high,high}};
        upright(w,top,low,piece,skin,true,detail);
        written(w,top,low,side);
    };
    if (!rim) wall(start,foot,drawn(piece,line.front().z,detail),false,3);
    for (std::size_t i=1;i<line.size();++i) if (line[i].d==line[i-1].d) {
        const float a=drawn(piece,line[i-1].z,detail),b=drawn(piece,line[i].z,detail);
        wall(line[i].d,std::min(a,b),std::max(a,b),a>b,3);
    }
    if (!rim) wall(end,foot,drawn(piece,line.back().z,detail),true,3);
    // Both long sides.
    for (float side:{-1.f,1.f}) {
        if ((side<0 ? y0>-half+.01f : y1<half-.01f)) continue;
        const float low=limit(half);
        if (low<.02f) continue;
        std::vector<Span> top;
        for (std::size_t i=1;i<xs.size();++i) {
            if (xs[i]<=xs[i-1]) continue;
            const float u=xs[i-1],v=xs[i];
            const float zu=drawn(piece,std::min(low,profileHeight(line,u))*piece.tilt(side*half),detail),zv=drawn(piece,std::min(low,before(v))*piece.tilt(side*half),detail);
            if (side>0) top.push_back({u,v,zu,zv});
            else top.insert(top.begin(),{-v,-u,zv,zu});
        }
        const Geo w=g.local({0,side*half,0},side>0 ? 0 : Pi);
        upright(w,top,foot,piece,skin,false,detail);
        written(w,top,foot,side>0 ? 0 : piece.label.empty() ? 1 : 2);
    }
    // Coping where a slope ends in a deck.
    if (detail<2) for (std::size_t i=1;i+1<line.size();++i) if (line[i].in-line[i].out>.35f && line[i+1].d>line[i].d && line[i].d>line[i-1].d) {
        const auto z=[&](float y) {return drawn(piece,line[i].z*piece.tilt(y),detail);};
        if (piece.across.empty()) g.tube({line[i].d,y0,z(y0)-.05f},{line[i].d,y1,z(y1)-.05f},.085f,Coping,detail ? 4 : 8,false);
    }
}

void ringGeometry(Geo g,const StuntPark& park,const ParkPiece& piece,float from,float to,RGB color,int detail) {
    const bool marine=park.avenueHalf>0;
    const Finish skin=finishOf(piece,color,marine);
    const Murals murals=muralsOf(park,piece);
    const Knot crown=*std::max_element(piece.line.begin(),piece.line.end(),[](const Knot& a,const Knot& b) {return a.z<b.z;});
    const Sheet sheet{g};
    auto ds=stations(piece.line,detail);
    const auto edge=[&](float d) {return std::any_of(piece.line.begin(),piece.line.end(),[&](const Knot& k) {return k.in-k.out>.35f && d<k.d && d>k.d-.36f;});};
    // Two lines along a banked corner show how it bends and how steep it gets.
    std::array<float,2> lines{1e9f,1e9f};
    if (piece.sweep<Pi && piece.fade>0) lines={lerp(piece.line[0].d,piece.line[1].d,.42f),lerp(piece.line[0].d,piece.line[1].d,.72f)};
    const auto lined=[&](float d) {return std::any_of(lines.begin(),lines.end(),[&](float at) {return std::abs(d-at)<.13f;});};
    if (detail<2) {
        if (lines[0]<1e8f) for (float at:lines) for (float side:{-.13f,.13f}) ds.push_back(at+side);
        for (const Knot& k:piece.line) if (k.in-k.out>.35f) ds.push_back(k.d-.36f);
        if (piece.line.back().z<.05f) ds.push_back(piece.line.back().d-.16f);
        std::sort(ds.begin(),ds.end());
    }
    const float reach=piece.reach();
    const int n=std::max(1,int(std::ceil((to-from)*reach/((detail==0 ? 1.f : detail==1 ? 2.f : 4.5f)*(piece.lobes.size()>1 ? 1.7f : std::max(1.7f,.23f*std::sqrt(reach)))))));
    // Find each height line along the way out from a lobe. Where another lobe is nearer, that one draws on.
    const auto radius=[&](V2 from,V2 way,float d,float most) {
        float a=0,b=most;
        if (piece.outline(from)>=d) return 0.f;
        if (piece.outline(from+way*most)<d) return most;
        for (int i=0;i<24;++i) {
            const float m=.5f*(a+b);
            if (piece.outline(from+way*m)<d) a=m;
            else b=m;
        }
        return .5f*(a+b);
    };
    const auto outermost=[&](V2 way,float d) {
        float a=reach;
        while (a>0 && piece.outline(way*a)>=d) a-=.5f;
        return std::max(0.f,a)+radius(way*std::max(0.f,a),way,d,.5f);
    };
    const auto share=[&](int lobe,V2 way) {
        const V2 middle=piece.lobes[std::size_t(lobe)].at;
        float a=0,b=2*reach;
        if (piece.nearest(middle+way*b)==lobe) return b;
        for (int i=0;i<24;++i) {
            const float m=.5f*(a+b);
            if (piece.nearest(middle+way*m)==lobe) a=m;
            else b=m;
        }
        return b;
    };
    const bool hem=detail<2 && piece.line.back().z<.05f;
    struct Rib {std::vector<V3> p,n;};
    const float waves=murals.in.pitch>0 ? std::max(1.f,std::round(2*piece.sweep*reach/murals.in.pitch)) : 0.f;
    const auto corner=[&](const Rib& rib,std::size_t i) {
        return Sheet::Corner{rib.p[i],rib.n[i],(crown.z+piece.base-rib.p[i].z)/std::max(.01f,crown.z)};
    };
    for (int lobe=0;lobe<int(piece.lobes.size());++lobe) {
        const V2 center=piece.lobes[std::size_t(lobe)].at;
        std::vector<Rib> ribs(std::size_t(n+1));
        for (int k=0;k<=n;++k) {
            const float angle=lerp(from,to,float(k)/n);
            const V2 way=dir(angle);
            const float most=share(lobe,way);
            for (std::size_t i=0;i<ds.size();++i) {
                const float out=radius(center,way,ds[i],most);
                const V2 at=center+way*out;
                float z;
                V2 slope;
                // Step a hair to the inside, so that rounding cannot fall off the outer edge.
                const V2 near=center+way*(out*(1-1.e-4f));
                if (!piece.height(piece.world(near),z,&slope)) z=piece.base+piece.line.back().z;
                slope=rotate(slope,-piece.yaw);
                if (out<most && !(piece.sweep<Pi && piece.fade>0)) z=piece.base+profileHeight(piece.line,ds[i]+(i+1<ds.size() && ds[i+1]==ds[i] ? -.002f : 0.f));
                ribs[k].p.push_back({at,drawn(piece,z-piece.base,detail)});
                ribs[k].n.push_back(unit(V3{-slope,1}));
            }
        }
        for (int k=1;k<=n;++k) for (std::size_t i=1;i<ds.size();++i) {
            const auto &a=ribs[k-1],&b=ribs[k];
            if (piece.lobes.size()>1 && len(a.p[i]-a.p[i-1])+len(b.p[i]-b.p[i-1])<.001f) continue;
            const Knot* lip=nullptr;
            for (const Knot& knot:piece.line) if (knot.d==ds[i] && knot.in-knot.out>.35f) lip=&knot;
            const bool bright=edge(.5f*(ds[i-1]+ds[i])) || lined(.5f*(ds[i-1]+ds[i])),last=hem && i+1==ds.size();
            const Mural& paint=ds[i]<=crown.d ? murals.in : murals.out;
            if (bright || last || paint.coats.empty()) sheet.quad(a.p[i-1],a.p[i],b.p[i],b.p[i-1],a.n[i-1],a.n[i],b.n[i],b.n[i-1],bright ? skin.edge : last ? White : skin.top);
            else sheet.coat({{corner(a,i-1),corner(a,i),corner(b,i),corner(b,i-1)}},paint,waves>0 && detail<2 ? 2 : 1,
                            [&](float t) {return waves>0 ? swell(marine,(lerp(from,to,(float(k-1)+t)/n)+piece.sweep)/(2*piece.sweep)*waves) : 0.f;});
            if (lip && detail<2) g.tube(a.p[i]-Up*.05f,b.p[i]-Up*.05f,.085f,Coping,detail ? 4 : 8,false);
        }
        const float middle=drawn(piece,piece.line.front().z,detail),foot=drawn(piece,piece.line.back().z,detail);
        if (piece.base+piece.line.front().z>.02f) for (int k=1;k<=n;++k) sheet.quad({center,middle},ribs[k-1].p[0],ribs[k].p[0],{center,middle},Up,Up,Up,Up,piece.lobes.size()==1 && piece.sweep==Pi && detail<2 ? lit(skin.edge.color,1.1f) : murals.in.coats.empty() ? skin.top : piece.line.front().z>.5f*crown.z ? murals.in.coats.front() : murals.in.coats.back()); // The crater glows.
        if (foot>.06f && !piece.rim) for (int k=1;k<=n;++k) {
            const V3 a=ribs[k-1].p.back(),b=ribs[k].p.back();
            g.panel({a.xy(),0},{b.xy(),0},b,a,skin.side,{0,0},{len(b-a)/3,0},{len(b-a)/3,-foot/3},{0,-foot/3});
        }
    }
    // Marks on the way up from outside, all round.
    if (detail<2 && piece.sweep==Pi && piece.line.back().z<.05f && piece.base==0) {
        float low=piece.line.back().d,high=low;
        float peak=0;
        for (const Knot& k:piece.line) if (k.z>=peak) {
            peak=k.z;
            high=k.d;
        }
        const float at=lerp(high,low,.55f),wing=std::min(2.6f,.4f*(low-high));
        const int count=std::clamp(int(reach/5),6,12);
        const Mat& ink=murals.out.coats.empty() ? skin.edge : White;
        for (int i=0;i<count;++i) {
            const float angle=Tau*(i+.5f)/count;
            if (angle-Pi<from || angle-Pi>=to) continue;
            const V2 way=dir(angle-Pi),out=right(way);
            const auto put=[&](float d,float y) {
                const V2 p=way*outermost(way,d)+out*y;
                float z;
                V2 slope;
                if (!piece.height(piece.world(p),z,&slope)) z=0;
                const V3 n=unit(V3{-rotate(slope,-piece.yaw),1});
                return V3{p,drawn(piece,z,detail)}+n*(lifted(detail)+.02f);
            };
            for (float side:{-1.f,1.f}) for (int k=0;k<4;++k) {
                const float u=.25f*k,v=u+.25f,sweep=.62f*wing,stroke=.26f*wing;
                const V3 a=put(at+sweep*u,side*wing*u),b=put(at+sweep*v,side*wing*v),c=put(at+sweep*v+stroke,side*wing*v),d=put(at+sweep*u+stroke,side*wing*u);
                if (side>0) g.quad(a,d,c,b,ink);
                else g.quad(a,b,c,d,ink);
            }
        }
    }
    // A big word on the back of a banked corner, on the side of the gate.
    if (!marine && piece.sweep<Pi && piece.fade>0) {
        const V2 gate=piece.local(park.entrance-park.center);
        const float facing=clamp(heading(gate),-piece.sweep+.7f,piece.sweep-.7f),half=.5f*(crown.d+piece.line.back().d),high=crown.z>9 ? 6.2f : 4.4f;
        const std::string_view name=crown.z>9 ? piece.at.x>0 ? ParkTitle : "FURNACE" : "KILN";
        const float round=radius({},dir(facing),half,reach+.1f);
        const auto on=[&](V2 p) { // The reader looks at its middle, so his right is against the turn.
            const float flat=high/std::hypot(high,.7f*high);
            return dir(facing-p.x/round)*(round-p.y*flat);
        };
        const auto height=[&](V2 q,V2* slope=nullptr) {
            float z;
            return piece.height(piece.world(q),z,slope) ? z : -1.f;
        };
        bool open=facing>=from && facing<to;
        for (int i=-4;i<=4 && open;++i) for (float v:{-.5f,0.f,.5f}) {
            const V2 q=on({.083f*float(i)*high*float(name.size()),v*high});
            open&=park.rise(piece.world(q))<height(q)+.12f;
        }
        if (open) parkLetters(g,name,high,[&](V2 p) {
            const V2 q=on(p);
            V2 slope;
            const float z=height(q,&slope);
            return std::pair{V3{q,drawn(piece,z,detail)},unit(V3{-rotate(slope,-piece.yaw),1})};
        },Cream,0x17110f,detail);
    }
}

} // namespace

void parkTrackGeometry(Geo g,const ParkTrack& track,RGB color,bool marine,int detail);
void parkPipeGeometry(Geo g,const StuntPark& park,const ParkTrack& track,RGB color,int detail);

namespace {
void trackGeometry(Tile& out,V3 floor,const StuntPark& park,const ParkTrack& track,RGB color,bool marine,int detail) {
    Geo g{out.mesh,pose(floor,0)};
    const RGB accent=track.accent ? track.accent : color;
    if (std::any_of(track.curl.begin(),track.curl.end(),[](float k) {return k!=0;})) {
        parkPipeGeometry(g,park,track,accent,detail);
        // Lamps under the crown, wherever the pipe has closed.
        if (detail<2 && track.foot!=0) for (float s=12;s<track.length()-8;s+=16) { // Under the lip of the wave.
            const Frame f=track.at(s,track.half-.6f/track.curlAt(s));
            out.lights.push_back({g.frame.point(f.origin+f.z),0xd8fbff,30,42000});
        }
        else if (detail<2) for (float s=18;s<track.length();s+=24) if (const float k=track.curlAt(s); k*track.half>.95f*Pi)
            out.lights.push_back({g.frame.point(track.middle(s).origin+Up*(1.7f/k)),0xfff0dc,30,42000});
    }
    else parkTrackGeometry(g,track,accent,marine,detail);
}
} // namespace

// Pieces are cut into lengths, each of which belongs to the tile under its middle.
void parkPieces(Tile& out,const Cell& cell,const StuntPark& park,RGB color,int detail) {
    const auto owns=[&](V2 p) {return cell.x==cellCoord(park.center.x+p.x) && cell.y==cellCoord(park.center.y+p.y);};
    const V3 floor{park.center,Shelf+.056f};
    const ParkLayout& layout=parkLayout(park);
    for (const ParkPiece& piece:layout.pieces) {
        const Geo g{out.mesh,pose({floor.xy()+piece.at,floor.z},piece.yaw)};
        if (piece.shape==ParkPiece::Shape::Run) {
            const float half=.5f*piece.width,middle=.5f*(piece.line.front().d+piece.line.back().d);
            const int count=std::max(1,int(std::ceil(piece.width/48)));
            for (int i=0;i<count;++i) {
                const float a=lerp(-half,half,float(i)/count),b=lerp(-half,half,float(i+1)/count);
                if (owns(piece.world({middle,.5f*(a+b)}))) runGeometry(g,park,piece,a,b,color,detail);
            }
        } else {
            const int count=std::max(1,int(std::ceil(2*piece.sweep*piece.reach()/90)));
            for (int i=0;i<count;++i) {
                const float a=lerp(-piece.sweep,piece.sweep,float(i)/count),b=lerp(-piece.sweep,piece.sweep,float(i+1)/count);
                if (owns(piece.world(dir(.5f*(a+b))*(.7f*piece.reach())))) ringGeometry(g,park,piece,a,b,color,detail);
            }
        }
    }
    for (const ParkTrack& track:layout.tracks) {
        if (!owns(track.middle(.5f*track.length()).origin.xy())) continue;
        trackGeometry(out,{park.center,Shelf},park,track,color,park.avenueHalf>0,detail);
        const Frame& in=track.line.front();
        if (track.curl.front()==0) runUp({out.mesh,pose({floor.xy()+in.origin.xy(),floor.z},heading(in.x.xy()))},park,in.origin.xy(),unit(in.x.xy()),
                                         std::min(3.f,.5f*track.half),{track.accent ? track.accent : color,.45f,0,.62f,Surface::Marking},detail);
    }
}

} // namespace night
