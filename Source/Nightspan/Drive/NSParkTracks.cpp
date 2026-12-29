#include "NSPark.h"
#include "NSMesh.h"
#include <functional>

namespace night {

// A track that lies flat across, on a truss. In park coordinates.
void parkTrackGeometry(Geo g,const ParkTrack& track,RGB color,bool marine,int detail) {
    const float edge=track.half;
    const int bays=std::max(4,int(std::lround(track.length()/4.6f)));
    const int steps=detail==0 ? 6 : detail==1 ? 4 : 2;
    const int count=bays*steps;
    std::vector<Frame> sections(count+1);
    std::vector<float> distance(count+1);
    for (int i=0;i<=count;++i) {
        Frame& f=sections[i];
        f=track.middle(track.length()*float(i)/count);
        if (i) distance[i]=distance[i-1]+len(f.origin-sections[i-1].origin);
    }

    // Sweep the cross section in perimeter order. The two ends meet separate
    // lanes of the yard, just proud of its finish where the curve runs flat.
    const float lift=detail==0 ? .014f : detail==1 ? .021f : .032f;
    auto strip=[&](V2 a,V2 b,Mat finish,int first,int last) {
        const V3 normal{0,a.y-b.y,b.x-a.x};
        for (int i=first;i<=last;++i) {
            const Frame& f=sections[i];
            const float s=distance[i];
            const V3 n=f.vector(normal);
            auto put=[&](V2 p,float across) {
                Mat mat=finish;
                V2 uv{p.x/4,s/4};
                if (mat.surface==Surface::Asphalt) {
                    // Speedway paving coordinates follow the climb, including
                    // where a projection onto the ground would stand still.
                    mat.glow=14+p.x*.25f;
                    mat.metal=s/128;
                } else if (mat.surface==Surface::Marking) {
                    uv={.336f+.402f*across,s/3.2f};
                } else if (mat.surface==Surface::Wall) {
                    uv=V2{p.x,s}/sheetSize(mat);
                }
                // Curbs grow out of the ribbon at both of its ends.
                if (p.y>lift) p.y=lerp(lift,p.y,sat(std::min(s,distance.back()-s)/ParkTrack::CurbRun));
                return g.vertex(f.point({0,p.x,p.y}),n,uv,mat);
            };
            const auto j=put(a,0);
            put(b,1);
            if (i==first) continue;
            g.face(j-2,j,j+1);
            g.face(j-2,j+1,j-1);
        }
    };

    // Paint replaces the asphalt between the same stations. Even at the
    // crown there is no second layer to flicker or cut through the road.
    constexpr Mat asphalt{0xa5aab0,.46f,0,0,Surface::Asphalt};
    constexpr Mat white{0xece9da,.46f,0,.21f,Surface::Marking};
    const Mat guide{color,.42f,0,.58f,Surface::Marking};
    const Mat concrete=faced(Cover::Cast,marine ? 0xa3b5b5 : 0xbcb2a0,.68f);
    const Mat fascia{marine ? 0x156576u : 0x9c4123u,.43f,.42f};
    const Mat chord{marine ? 0x356372u : 0x764332u,.39f,.56f};
    const Mat enamel=lit(color,1.4f);
    constexpr Mat steelwork=steel(0x858f94,.48f);
    constexpr Mat brace=steel(0xb1b8b8,.4f);
    constexpr float center=.12f;
    const float soffit=-track.thickness;
    const float depth=edge<6 ? 1.5f : 2.2f;
    strip({edge,soffit},{-edge,soffit},concrete,0,count);
    for (int i=0;i<=count;i+=steps) {
        const bool dash=(i/steps)%2==0;
        strip({-center,lift},{center,lift},dash ? white : asphalt,
              std::max(0,i-steps/2),std::min(count,i+steps/2));
    }
    for (int i:{0,count}) {
        Geo joint=g.local(sections[i]);
        const float y=i ? -edge : edge;
        joint.quad({0,-y,soffit},{0,-y,lift},{0,y,lift},{0,y,soffit},steelwork);
    }
    for (float side:{-1.f,1.f}) {
        auto band=[&](V2 a,V2 b,Mat mat) {
            if (side<0) std::swap(a,b);
            strip({a.x*side,a.y},{b.x*side,b.y},mat,0,count);
        };
        band({center,lift},{edge-1.20f,lift},asphalt);
        band({edge-1.20f,lift},{edge-1,lift},white);
        band({edge-1,lift},{edge-.76f,lift},asphalt);
        band({edge-.76f,lift},{edge-.24f,lift},guide);
        if (track.walls) { // The curbs that keep a car on it.
            constexpr float high=ParkTrack::CurbHeight;
            band({edge-.24f,lift},{edge-.20f,high},white);
            band({edge-.20f,high},{edge,high},enamel);
            band({edge,high},{edge,-.13f},enamel);
        } else {
            band({edge-.24f,lift},{edge,lift},concrete);
            band({edge,lift},{edge,-.13f},enamel);
        }
        band({edge,-.13f},{edge,soffit},fascia);

        // A continuous outer chord carries the triangles below each edge.
        // The exposed flange catches the park color all the way around.
        const float inner=edge-.76f,outer=edge-.10f;
        band({inner,-depth+.24f},{outer,-depth+.24f},chord);
        band({outer,-depth+.24f},{outer,-depth-.15f},chord);
        band({outer,-depth-.15f},{outer,-depth-.27f},enamel);
        band({outer,-depth-.27f},{inner,-depth-.27f},fascia);
        band({inner,-depth-.27f},{inner,-depth+.24f},chord);
    }

    // Every rib sits in the local tangent plane and keys into the underside.
    // The braces land inside the rib ends and the opposite chord at mid-bay.
    for (int i=0;i<count;i+=steps) {
        const Frame& f=sections[i];
        const Frame& mid=sections[i+steps/2];
        const Frame& next=sections[i+steps];
        if (i) {
            Geo rib=g.local(f);
            rib.box({0,0,soffit-.19f},{.32f,2*edge-.24f,.48f},steelwork);
            if (!detail) rib.box({0,0,soffit-.43f},{.52f,2*edge-.20f,.085f},chord);
        }
        for (float side:{-1.f,1.f}) {
            const float y=side*(edge-.43f);
            const V3 joint=mid.point({0,y,-depth});
            const int sides=detail ? 4 : 6;
            for (const Frame* end:{&f,&next}) {
                g.tube(end->point({0,y,soffit-.16f}),joint,.155f,brace,sides,false);
            }
        }
    }
}

// A word that follows a surface. `on` gives a point and the normal there, by the meters from the middle of the word to
// the reader's right and up. The letters stand on a hard shadow.
void parkLetters(Geo g,std::string_view word,float high,const std::function<std::pair<V3,V3>(V2)>& on,RGB fill,RGB shadow,int detail) {
    const float wide=.66f*high,lift=detail==0 ? .05f : detail==1 ? .08f : .12f;
    const int down=std::max(1,int(std::ceil(high/(detail ? 1.8f : .9f)))),across=std::max(1,int(std::ceil(wide/(detail ? 2.4f : 1.2f))));
    for (int layer=0;layer<2;++layer) {
        const Mat ink{layer ? fill : shadow,.6f,0,0,Surface::Letters};
        const V2 off=layer ? V2{} : V2{.07f*high,-.07f*high};
        for (std::size_t i=0;i<word.size();++i) {
            if (word[i]==' ') continue;
            const auto code=static_cast<unsigned char>(word[i]);
            const V2 corner{(code%16)/16.f,(code/16)/8.f};
            const auto put=[&](int x,int y) {
                const V2 t{float(x)/across,float(y)/down};
                const auto [p,n]=on(off+V2{(float(i)+t.x-.5f*float(word.size()))*wide,(.5f-t.y)*high});
                return g.vertex(p+n*(lift*(layer ? 1.7f : 1.f)),n,corner+V2{t.x/16,t.y/8},ink);
            };
            for (int x=0;x<across;++x) for (int y=0;y<down;++y) {
                const auto a=put(x,y),b=put(x+1,y),c=put(x+1,y+1),d=put(x,y+1);
                g.face(a,b,c);
                g.face(a,c,d);
            }
        }
    }
}

// A wave that breaks over the car: streaked water inside, white water along its lip, plates and ribs behind.
static void waveGeometry(Geo g,const ParkTrack& track,RGB color,int detail) {
    constexpr RGB foam=0xf0efe4,shallow=0x24b3a8,blue=0x1b79ad,deep=0x134a7a;
    const auto paint=[](RGB c) {return Mat{c,.34f,0,.10f};};
    const float full=*std::max_element(track.curl.begin(),track.curl.end()),length=track.length(); // Where it stands highest.
    const float low=(-track.half-track.foot)*full,crest=(track.half-track.foot)*full;
    struct Coat {float from,sway; Mat mat;};
    // Keep a row exactly at the foot so no triangle bridges the flat apron and the rising wall.
    const std::vector<Coat> water{{low,0,paint(foam)},{low+.12f,.03f,paint(deep)},{0,0,paint(deep)},{.42f,.07f,paint(blue)},{.92f,.075f,paint(foam)},{1.f,.075f,paint(shallow)},
                                  {1.94f,.075f,paint(foam)},{2.02f,.075f,paint(blue)},{2.52f,.05f,paint(shallow)},{crest-.40f,0,lit(color,2.4f)},{crest-.35f,0,paint(foam)}};
    struct Row {float angle,sway; int coat;};
    std::vector<Row> rows;
    const float fine=detail==0 ? .17f : detail==1 ? .28f : .36f;
    for (std::size_t i=0;i<water.size();++i) {
        const bool last=i+1==water.size();
        const float to=last ? crest : water[i+1].from,sway=last ? 0.f : water[i+1].sway;
        const int n=std::max(1,int(std::ceil((to-water[i].from)/fine)));
        for (int k=0;k<n;++k) rows.push_back({lerp(water[i].from,to,float(k)/n),lerp(water[i].sway,sway,float(k)/n),int(i)});
    }
    rows.push_back({crest,0,0});
    const float stride=detail==0 ? track.step : detail==1 ? 2.f : 4.f,lift=detail==0 ? .02f : detail==1 ? .03f : .05f;
    const int n=int(std::ceil(length/stride));
    // The streaks run up the wall along the way through.
    const auto side=[&](const Row& row,float s) {return track.foot+(row.angle+row.sway*std::sin(Tau*s/31+1.3f*row.angle))/full;};
    const float thick=track.thickness;
    for (int i=0;i<n;++i) {
        const float a=length*float(i)/n,b=length*float(i+1)/n;
        for (std::size_t j=1;j<rows.size();++j) {
            const Mat& m=water[std::size_t(rows[j-1].coat)].mat;
            const auto put=[&](float s,const Row& row) {
                const Frame f=track.at(s,side(row,s));
                return g.vertex(f.origin+f.z*lift,f.z,{s/4,row.angle/full/4},m);
            };
            const auto p=put(a,rows[j-1]),q=put(b,rows[j-1]),r=put(b,rows[j]),t=put(a,rows[j]);
            g.face(p,q,r);
            g.face(p,r,t);
        }
        // Behind it: dark at its foot, white over the crest.
        const int back=detail==0 ? 14 : detail==1 ? 10 : 8;
        for (int j=0;j<back;++j) {
            const float u=lerp(track.foot,track.half,float(j)/back),v=lerp(track.foot,track.half,float(j+1)/back);
            const Mat m=paint(j*10<back*5 ? deep : j*10<back*8 ? blue : foam);
            const auto at=[&](float s,float y) {const Frame f=track.at(s,y); return std::pair{f.origin-f.z*thick,-f.z};};
            const auto [pa,na]=at(a,u);
            const auto [pb,nb]=at(b,u);
            const auto [pc,nc]=at(b,v);
            const auto [pd,nd]=at(a,v);
            if (std::max({pa.z,pb.z,pc.z,pd.z})<.06f) continue;
            const auto p=g.vertex(pa,na,{},m),q=g.vertex(pb,nb,{},m),r=g.vertex(pc,nc,{},m),t=g.vertex(pd,nd,{},m);
            g.face(p,r,q);
            g.face(p,t,r);
        }
        const Frame p=track.at(a,-track.half),q=track.at(b,-track.half);
        g.quad(p.origin+p.z*lift,p.origin-p.z*thick,q.origin-q.z*thick,q.origin+q.z*lift,paint(foam));
        const Frame c=track.at(a,track.half),d=track.at(b,track.half);
        g.tube(c.origin-c.z*.14f,d.origin-d.z*.14f,.34f,paint(foam),detail==0 ? 8 : detail==1 ? 5 : 3,i==0 || i+1==n);
    }
    // The cut at each end.
    for (bool far:{false,true}) for (std::size_t j=1;j<rows.size();++j) {
        const float s=far ? length : 0.f;
        const Frame p=track.at(s,side(rows[j-1],s)),q=track.at(s,side(rows[j],s));
        const V3 a=p.origin+p.z*lift,b=q.origin+q.z*lift,c=q.origin-q.z*thick,d=p.origin-p.z*thick;
        if (far) g.quad(a,d,c,b,lit(color,1.7f));
        else g.quad(a,b,c,d,lit(color,1.7f));
    }
    const auto wall=[&](V2 p) {
        const Frame f=track.at(.5f*length-p.x,track.foot+1.48f/full+p.y);
        return std::pair{f.origin+f.z*(detail==2 ? .16f : 0.f),f.z}; // Clear of the coarse plates.
    };
    parkLetters(g,track.label,4.4f,wall,foam,0x0d2c4b,detail);
    if (detail==2) return;
    // Fingers of white water along the lip.
    Rng rng{4711};
    const int fingers=int(length/(detail ? 4.2f : 2.1f));
    for (int i=0;i<fingers;++i) {
        const float s=length*(float(i)+rng.range(.3f,.7f))/fingers,reach=rng.range(.5f,1.7f);
        const Frame f=track.at(s,track.half);
        const V3 from=f.origin-f.z*.14f;
        g.cone(from,from+f.y*reach+f.x*rng.range(-.3f,.3f),rng.range(.24f,.33f),.04f,paint(foam),detail ? 4 : 5,false);
    }
    // Claws of spray that the wind tears off its back, in bunches.
    const int bunches=int(length/(detail ? 8.f : 5.f));
    for (int i=0;i<bunches;++i) {
        const float s=5+(length-10)*(float(i)+rng.range(.2f,.8f))/bunches,high=rng.range(1.f,2.4f);
        for (int k=0;k<3;++k) {
            const Frame f=track.at(s+.8f*float(k-1),track.half-rng.range(1.f,2.6f));
            const V3 from=f.origin-f.z*(.8f*thick),bend=from+f.z*(-.55f*high)+f.y*(.25f*high),tip=bend-f.z*(.12f*high)+f.y*(.55f*high)+f.x*rng.range(-.3f,.3f);
            const float size=high*(k==1 ? 1.f : .7f);
            const V3 knee=lerp(from,bend,size/high),end=knee+(tip-bend)*(size/high);
            g.cone(from,knee,.20f*size,.13f*size,paint(foam),detail ? 4 : 6,false);
            g.cone(knee,end,.13f*size,.02f,paint(foam),detail ? 4 : 6,false);
        }
    }
    // Ribs and stringers behind the plates.
    constexpr Mat rib=steel(0x5d7d8a,.42f);
    const float from=.25f/full+track.foot,to=track.half-.6f/full;
    const int parts=detail ? 5 : 8;
    for (float s=3;s<length-2;s+=6) for (int j=0;j<parts;++j) {
        const Frame p=track.at(s,lerp(from,to,float(j)/parts)),q=track.at(s,lerp(from,to,float(j+1)/parts));
        if (std::min(p.origin.z,q.origin.z)>.5f) g.beam(p.origin-p.z*(thick+.10f),q.origin-q.z*(thick+.10f),.22f,.26f,rib);
    }
    for (float share:{.35f,.62f,.86f}) for (int i=0;i<n;++i) {
        const Frame p=track.at(length*float(i)/n,lerp(from,to,share)),q=track.at(length*float(i+1)/n,lerp(from,to,share));
        g.tube(p.origin-p.z*(thick+.2f),q.origin-q.z*(thick+.2f),.10f,rib,4,false);
    }
}

// A full pipe of steel plates in hoops. Its mouths unroll until they lie on the ground.
// Where a mound covers it, only the inside is drawn.
void parkPipeGeometry(Geo g,const StuntPark& park,const ParkTrack& track,RGB color,int detail) {
    if (track.foot!=0) return waveGeometry(g,track,color,detail);
    const Mat plate{0x9aa3a6,.42f,.55f,0,Surface::Metal},back{0x4a555c,.5f,.5f,0,Surface::Metal};
    const Mat guide{color,.42f,0,.58f,Surface::Marking},ring=lit(color,2.4f);
    constexpr Mat hoop=steel(0x5d6970,.45f);
    constexpr float apart=12,wide=.3f;
    const float stride=detail==0 ? 1.f : detail==1 ? 2.f : 4.f,length=track.length();
    struct Cut {float at; bool mark;}; // What follows it is painted.
    std::vector<Cut> along,across;
    for (float s=0;s<length;s+=apart) {
        const float end=std::min(length,s+apart);
        if (detail<2) along.push_back({s,true});
        const float from=detail<2 ? s+wide : s;
        const int n=std::max(1,int(std::ceil((end-from)/stride)));
        for (int i=0;i<n;++i) along.push_back({lerp(from,end,float(i)/n),false});
    }
    along.push_back({length,false});
    // Lines along the floor, both walls and the crown show the way round.
    const int quarter=detail==0 ? 12 : detail==1 ? 7 : 4;
    const float bow=.5f*track.half,stripe=detail==2 ? 0.f : .16f;
    for (int q=-2;q<2;++q) {
        const float from=bow*q+stripe,to=bow*(q+1)-stripe;
        if (stripe>0) across.push_back({bow*q,true});
        for (int i=0;i<quarter;++i) across.push_back({lerp(from,to,float(i)/quarter),false});
        if (stripe>0) across.push_back({to,true});
    }
    across.push_back({track.half,false});
    const float lift=detail==0 ? .02f : detail==1 ? .03f : .05f; // Its mouths lie on the floor.
    const auto put=[&](float s,float side,float out,Mat m) {
        const Frame f=track.at(s,side);
        return g.vertex(f.origin+f.z*(out>0 ? -out : lift),out>0 ? -f.z : f.z,{side/2.4f,s/2.4f},m);
    };
    const auto covered=[&](float s) {
        const Frame f=track.middle(s);
        const float k=track.curlAt(s);
        return k>0 && park.rise(f.origin.xy())>f.origin.z+2/k;
    };
    for (std::size_t i=1;i<along.size();++i) {
        const float a=along[i-1].at,b=along[i].at;
        const bool hidden=covered(a) && covered(b);
        for (std::size_t j=1;j<across.size();++j) {
            const float u=across[j-1].at,v=across[j].at;
            const Mat m=along[i-1].mark ? ring : across[j-1].mark ? guide : plate;
            const auto p=put(a,u,0,m),q=put(b,u,0,m),r=put(b,v,0,m),t=put(a,v,0,m);
            g.face(p,q,r);
            g.face(p,r,t);
            if (hidden) continue;
            const float depth=track.thickness;
            const auto w=put(a,u,depth,back),x=put(b,u,depth,back),y=put(b,v,depth,back),z=put(a,v,depth,back);
            g.face(w,y,x);
            g.face(w,z,y);
        }
    }
    if (detail==2) return;
    // The rim of each mouth, then the ribs outside.
    const int parts=detail ? 24 : 48;
    const auto hoopAt=[&](float s,float out,float radius,Mat m) {
        for (int j=0;j<parts;++j) {
            const Frame a=track.at(s,lerp(-track.half,track.half,float(j)/parts)),b=track.at(s,lerp(-track.half,track.half,float(j+1)/parts));
            const V3 p=a.origin-a.z*out,q=b.origin-b.z*out;
            if (std::min(p.z,q.z)<.1f) continue;
            g.tube(p,q,radius,m,detail ? 4 : 6,false);
        }
    };
    for (float s:{0.f,length}) hoopAt(s,.07f,.16f,lit(color,1.7f));
    for (float s=apart*.5f;s<length;s+=apart*.5f) if (!covered(s)) hoopAt(s,.3f,.17f,hoop);
}

namespace {

// Whether a column can stand here: on the level floor and clear of every line that somebody drives or flies.
bool freeGround(const StuntPark& park,V2 p) {
    constexpr float room=3.6f,run=28; // From the middle of a column. The run lies before and behind each obstacle.
    if (park.edge(p)<8 || park.rise(p)>.06f) return false;
    const ParkLayout& layout=parkLayout(park);
    for (const ParkPiece& piece:layout.pieces) {
        const V2 q=piece.local(p);
        if (piece.shape==ParkPiece::Shape::Ring) {
            const float out=piece.outline(q);
            if (piece.sweep==Pi ? out<piece.line.back().d+room : std::abs(heading(q))<piece.sweep+room/std::max(1.f,len(q)) &&
                                                                 out>piece.line.front().d-room && out<piece.line.back().d+room) return false;
            continue;
        }
        const float ahead=piece.width<60 && piece.base<1 ? run : room;
        if (std::abs(q.y)<.5f*piece.width+room && q.x>piece.line.front().d-ahead && q.x<piece.line.back().d+ahead) return false;
    }
    for (const ParkTrack& track:layout.tracks) {
        for (float s=0;s<=track.length();s+=2) {
            const Frame f=track.middle(s);
            if (f.origin.z>5+track.half*std::abs(f.y.z)) continue;
            const float wide=track.curlAt(s)>0 ? std::min(track.half,2/track.curlAt(s)) : track.half*len(f.y.xy());
            const V2 way=unit(f.x.xy(),{1,0});
            const V2 gap=p-f.origin.xy();
            if (std::abs(dot(gap,way))<2+room && std::abs(cross(way,gap))<wide+room) return false;
        }
        for (bool out:{false,true}) {
            const Frame& f=out ? track.line.back() : track.line.front();
            const V2 way=unit(f.x.xy())*(out ? 1.f : -1.f),gap=p-f.origin.xy();
            if (dot(gap,way)>-room && dot(gap,way)<45 && std::abs(cross(way,gap))<track.half+room) return false;
        }
    }
    return true;
}

// Brick, 32 m high, with the spiral around it. Its fire burns on top.
constexpr float ChimneyHigh=32;
constexpr float chimneyRadius(float z) {return lerp(9.f,6.4f,z/ChimneyHigh);}

void chimney(Geo g,int detail) {
    // Three tiers of six crossed boxes are a solid with twelve sides.
    constexpr int tiers=3;
    bool told=false;
    for (int t=0;t<tiers;++t) for (int i=0;i<6;++i) {
        const float z=ChimneyHigh*float(t)/tiers,r=chimneyRadius(z);
        told|=g.local({},i*Pi/6).fixture({2*r*std::cos(Pi/12),2*r*std::sin(Pi/12)},ChimneyHigh/tiers,{0,0,z});
    }
    if (told) return;
    const Mat brick=laid(Cover::Brick,0xa5482f,.84f),dark=laid(Cover::Brick,0x3b3230,.86f),cream=laid(Cover::PaintedBrick,0xe8d5a8,.8f,.30f),glowing=lit(0xff6a18,6);
    const int sides=detail==0 ? 36 : detail==1 ? 20 : 10;
    const auto ring=[&](float a,float b,float more,Mat m) {
        const float ra=chimneyRadius(a)+more,rb=chimneyRadius(b)+more;
        for (int i=0;i<sides;++i) {
            const V2 p=dir(Tau*i/sides),q=dir(Tau*(i+1)/sides);
            const auto put=[&](V2 way,float r,float z) {return g.vertex({way*r,z},{way,.08f},{r*Tau*float(i)/sides/2.4f,-z/2.4f},m);};
            const auto k=put(p,ra,a),l=put(q,ra,a),n=put(q,rb,b),o=put(p,rb,b);
            g.face(k,l,n);
            g.face(k,n,o);
            if (more<=0) continue;
            g.quad({p*rb,b},{q*rb,b},{q*(rb-more-.02f),b},{p*(rb-more-.02f),b},m); // The ledge on top of it and the one below.
            g.quad({p*(ra-more-.02f),a},{q*(ra-more-.02f),a},{q*ra,a},{p*ra,a},m);
        }
    };
    struct Band {float from,to,more; const Mat& mat;};
    const std::array<Band,13> bands{{{0,1.4f,.35f,dark},{1.4f,6,0,brick},{6,6.5f,.12f,cream},{6.5f,12.5f,0,brick},{12.5f,13,.12f,cream},{13,19,0,brick},
        {19,19.6f,.18f,glowing},{19.6f,20.2f,0,dark},{20.2f,26.8f,0,cream},{26.8f,28.4f,0,dark},{28.4f,29.4f,.3f,brick},{29.4f,30.6f,.6f,cream},{30.6f,32,.9f,dark}}};
    for (const Band& b:bands) ring(b.from,b.to,b.more,b.mat);
    // Its mouth: the fire bed, and flames in a ring.
    const float mouth=chimneyRadius(ChimneyHigh)+.9f;
    for (int i=0;i<sides;++i) {
        const V2 p=dir(Tau*i/sides),q=dir(Tau*(i+1)/sides);
        g.tri({0,0,31.2f},{p*(mouth-1.f),31.2f},{q*(mouth-1.f),31.2f},lit(0xff7a14,7));
        g.quad({q*(mouth-1.f),31.2f},{p*(mouth-1.f),31.2f},{p*(mouth-1.f),32},{q*(mouth-1.f),32},glowing);
        g.quad({p*mouth,32.01f},{q*mouth,32.01f},{q*(mouth-1.f),32.01f},{p*(mouth-1.f),32.01f},dark);
    }
    Rng rng{909};
    // Two rings of tongues, each yellow at its root and red at its tip. The inner ones stand higher, so one sees them from everywhere.
    const std::array<Mat,3> heat{lit(0xffc02a,10),lit(0xff7a14,8),lit(0xf53a0c,6.5f)};
    for (bool core:{false,true}) for (int i=0,flames=(core ? 5 : 9)-(detail==2 ? 2 : 0);i<flames;++i) {
        const V2 way=dir(Tau*(i+(core ? .5f : 0.f))/flames),along=right(way);
        const float high=core ? rng.range(8.2f,9.2f) : rng.range(5.6f,7.4f),wide=core ? 1.7f : 1.55f,lean=rng.range(.7f,1.2f);
        constexpr std::array<float,5> rise{0,.20f,.44f,.72f,1},girth{.72f,1,.80f,.42f,.02f},sway{0,.05f,-.02f,.08f,.02f};
        const auto on=[&](std::size_t k) {return V3{way*((core ? 1.9f : 4.9f)-.10f*high*rise[k])+along*(high*lean*sway[k]),31.1f+high*rise[k]};};
        for (std::size_t k=1;k<rise.size();++k)
            g.cone(on(k-1),on(k),girth[k-1]*wide,girth[k]*wide,heat[k==1 ? 0 : k==2 ? 1 : 2],detail==0 ? 9 : 6,true);
    }
    for (int i=0;i<3;++i) {
        const float middle=Tau*i/3+.5f;
        parkLetters(g,"KILN",3.9f,[&](V2 p) {
            const float z=23.5f+p.y,r=chimneyRadius(z)+.05f;
            const V2 way=dir(middle-p.x/r); // The reader looks at it, so his right is against the turn.
            return std::pair{V3{way*r,z},V3{way,.08f}};
        },0x93301d,0x2d2a29,detail);
    }
}

} // namespace

// The columns that carry loops, corkscrews and wall rides. A car stops against them, so they are fixtures like the masts.
void parkStands(Tile& out,const Cell& cell,const StuntPark& park,RGB color,int detail) {
    const bool marine=park.avenueHalf>0;
    const Mat paint{marine ? 0x356372u : 0x764332u,.39f,.56f},foot=laid(Cover::Cast,0x838481,.77f);
    constexpr Mat brace=steel(0xb1b8b8,.4f);
    const auto column=[&](V2 p,float yaw,float height,float width) { // False if it belongs to another tile or only had to be told about.
        const V2 at=park.center+p;
        if (cell.x!=cellCoord(at.x) || cell.y!=cellCoord(at.y)) return false;
        Geo g{out.mesh,pose({at,Shelf},yaw)};
        if (g.fixture({width+.5f,width+.5f},height)) return false;
        g.box({0,0,.5f},{width+.5f,width+.5f,1.f},foot);
        g.box({0,0,1.04f},{width+.3f,width+.3f,.08f},brace);
        g.box({0,0,.5f*(1.08f+height)},{.55f*width,.55f*width,height-1.08f},paint);
        for (float x:{-1.f,1.f}) g.box({x*.4f*width,0,.5f*(1.08f+height)},{.2f*width,width,height-1.08f},paint);
        g.box({0,0,2.1f},{width+.06f,width+.06f,.22f},lit(color,1.5f));
        g.box({0,0,height+.06f},{width+.16f,width+.16f,.12f},brace);
        return true;
    };
    for (const ParkTrack& track:parkLayout(park).tracks) {
        if (track.foot!=0) { // Raking struts behind the wave, where it is a full curl.
            const float full=*std::max_element(track.curl.begin(),track.curl.end()),length=track.length();
            Geo g{out.mesh,pose({park.center,Shelf},0)};
            const int n=int((length-52)/11);
            for (int i=0;i<=n;++i) {
                const float s=lerp(26.f,length-26,float(i)/n);
                const Frame f=track.middle(s);
                const V2 p=f.point({0,1/full+4.4f,0}).xy();
                if (park.rise(p)>.06f || !column(p,heading(f.x.xy()),1.35f/full,.6f)) continue;
                for (const V2 way:{V2{.9f,.05f},V2{1.35f,1.f},V2{2.05f,1.f}}) {
                    const Frame on=track.at(s,track.foot+way.x/full);
                    g.tube({p,1.3f+way.y*(1.35f/full-1.5f)},on.origin-on.z*.5f,.13f,brace,detail ? 4 : 6,false);
                }
            }
            continue;
        }
        if (*std::max_element(track.curl.begin(),track.curl.end())>0) continue;
        const float edge=track.half-.43f,depth=(track.half<6 ? 1.5f : 2.2f)+.1f,length=track.length();
        Geo g{out.mesh,pose({park.center,Shelf},0)};
        const V2 way=unit(track.line.front().x.xy()),side=right(way);
        const auto place=[&](V2 from,V2 along,float reach) { // The first free spot on this side.
            for (float d=0;d<=reach;d+=.5f) if (freeGround(park,from+along*d)) return std::pair{true,from+along*d};
            return std::pair{false,V2{}};
        };
        const bool inverted=std::any_of(track.line.begin(),track.line.end(),[](const Frame& f) {return f.z.z<-.9f;});
        float turned=0;
        for (std::size_t i=1;i<track.line.size();++i) turned+=wrapAngle(heading(track.line[i].x.xy())-heading(track.line[i-1].x.xy()));
        if (std::abs(turned)>5) { // A spiral hangs on its chimney and stands on posts outside.
            const Frame a=track.middle(.45f*length),b=track.middle(.55f*length);
            const V2 one=right(unit(a.x.xy())),two=right(unit(b.x.xy()));
            const V2 middle=a.origin.xy()+one*(cross(b.origin.xy()-a.origin.xy(),two)/cross(one,two));
            const V2 owner=park.center+middle;
            const bool mine=cell.x==cellCoord(owner.x) && cell.y==cellCoord(owner.y);
            if (mine) {
                chimney({out.mesh,pose({owner,Shelf},0)},detail);
                if (detail<2 && !out.mesh.fixturesOnly()) out.lights.push_back({{owner,Shelf+36},0xff8a38,110,480000});
            }
            for (int i=0,n=int(length/15);i<=n && mine && !out.mesh.fixturesOnly();++i) {
                const Frame f=track.middle(length*float(i)/n);
                const V2 away=unit(f.origin.xy()-middle);
                if (std::abs(dot(away,unit(f.x.xy())))>.2f) continue; // Not on the straight ways in and out.
                const V3 chord=f.point({0,dot(f.y.xy(),away)<0 ? edge : -edge,-depth});
                if (chord.z<5) continue;
                for (float down:{-.4f,3.4f}) g.tube({middle+away*(chimneyRadius(chord.z-down)-.2f),chord.z-down},chord,.24f,brace,detail ? 4 : 8,false);
            }
            std::vector<V2> posts; // Where the road passes above itself one is enough.
            for (int i=int(length/20),n=i;i>=0;--i) {
                const Frame f=track.middle(length*float(i)/n);
                const V2 away=unit(f.origin.xy()-middle);
                const float outer=dot(f.y.xy(),away)>0 ? edge : -edge;
                const V3 head=f.point({0,outer,-depth}),low=f.point({0,-.1f*outer,-depth});
                if (head.z<4) continue;
                const auto [open,p]=place(head.xy(),away,7);
                if (!open || std::any_of(posts.begin(),posts.end(),[&](V2 q) {return len(q-p)<7;})) continue;
                posts.push_back(p);
                if (!column(p,heading(away),head.z-.3f,.8f)) continue;
                g.tube({p,head.z-.5f},head,.2f,brace,detail ? 4 : 8,false);
                g.tube({p,std::max(1.3f,head.z-5)},low,.17f,brace,detail ? 4 : 8,false);
            }
            continue;
        }
        if (!inverted) {
            // Posts below the upper chord of a wall ride, inside of its lean.
            const int n=std::max(1,int(length/16));
            for (int i=0;i<=n;++i) {
                const Frame f=track.middle(length*(i+.5f)/(n+1));
                const float up=f.y.z>0 ? 1.f : -1.f;
                if (std::abs(f.y.z)<.55f) continue;
                const V3 head=f.point({0,up*edge,-depth}),low=f.point({0,-.2f*up*edge,-depth});
                if (park.rise(head.xy())>.06f || !column(head.xy(),heading(f.x.xy()),head.z,.5f)) continue;
                g.tube({head.xy(),.4f*head.z},low,.13f,brace,detail ? 4 : 6,false);
            }
            continue;
        }
        const float forward=dot((track.line.back().origin-track.line.front().origin).xy(),way);
        const auto arms=[&](V3 post,const Frame& f) {
            for (float y:{-edge,edge}) g.tube(post,f.point({0,y,-depth}),.2f,brace,detail ? 4 : 8,false);
        };
        // A gate across the way, whose beam holds the ribbon from outside.
        const auto portal=[&](const Frame& f,V3 middle,float reach) {
            const auto [a,left]=place(middle.xy()-side*reach,-side,16);
            const auto [b,rightFoot]=place(middle.xy()+side*reach,side,16);
            const float yaw=heading(way);
            const bool drawn=a && column(left,yaw,middle.z+.5f,.9f);
            if (b) column(rightFoot,yaw,middle.z+.5f,.9f);
            if (!drawn) return;
            if (!b) {
                g.beam({left,middle.z},middle,.7f,.9f,paint);
                return arms(middle,f);
            }
            for (float z:{-.55f,.55f}) g.beam({left,middle.z+z-.1f},{rightFoot,middle.z+z-.1f},.5f,.26f,paint);
            const int bays=std::max(2,int(std::lround(len(rightFoot-left)/2.2f)));
            for (int i=0;i<bays && detail<2;++i) {
                const V2 p=lerp(left,rightFoot,float(i)/bays),q=lerp(left,rightFoot,float(i+1)/bays);
                g.tube({p,middle.z+(i%2 ? .4f : -.6f)},{q,middle.z+(i%2 ? -.6f : .4f)},.09f,brace,4,false);
            }
            arms(middle,f);
        };
        if (std::abs(forward)<4) { // A loop, held where it stands upright.
            for (float sign:{1.f,-1.f}) {
                const Frame* best=&track.line.front();
                for (const Frame& f:track.line) if (sign*f.x.z>sign*best->x.z) best=&f;
                portal(*best,best->origin-best->z*(depth+1.3f),track.half+1.5f);
            }
        } else { // A corkscrew: a gate over its crown and one post on each flank.
            const Frame *crown=&track.line.front(),*one=crown,*two=crown;
            for (const Frame& f:track.line) {
                if (f.z.z<crown->z.z) crown=&f;
                if (dot(f.z.xy(),side)<dot(one->z.xy(),side)) one=&f;
                if (dot(f.z.xy(),side)>dot(two->z.xy(),side)) two=&f;
            }
            const float reach=std::hypot(.5f*crown->origin.z,track.half)+1.5f;
            portal(*crown,crown->origin-crown->z*(depth+1.3f),reach);
            for (const Frame* f:{one,two}) {
                const V3 hub=f->origin-f->z*(depth+1.4f);
                const auto [open,p]=place(hub.xy(),unit(-f->z.xy()),10);
                if (!open || !column(p,heading(way),hub.z+track.half*.6f,.9f)) continue;
                for (float z:{-.55f,.55f}) for (float y:{-edge,edge}) if ((f->point({0,y,0}).z>f->origin.z)==(z>0))
                    g.tube({p,hub.z+z*track.half},f->point({0,y,-depth}),.2f,brace,detail ? 4 : 8,false);
            }
        }
    }
    // Hoops to jump through, on wires from the cage. A thick tube in blocks of two colors, and the light inside it marks what counts.
    if (out.mesh.fixturesOnly()) return;
    for (const ParkRing& ring:parkLayout(park).rings) {
        const V2 at=park.center+ring.at.xy();
        if (cell.x!=cellCoord(at.x) || cell.y!=cellCoord(at.y)) continue;
        Geo g{out.mesh,pose({at,Shelf+ring.at.z},heading(ring.way))};
        constexpr float thick=.34f;
        const float middle=ring.radius+.12f+thick;
        const Mat one{marine ? 0xf0efe4u : 0xe39a22u,.45f,0,.55f},two{marine ? 0x134a7au : 0x2d2a29u,.45f,0,.12f};
        const int blocks=12,steps=detail==0 ? 4 : detail==1 ? 2 : 1,parts=blocks*steps;
        const int sides=detail==0 ? 8 : 5;
        for (int i=0;i<parts;++i) for (int k=0;k<sides;++k) {
            const auto put=[&](int along,int around) {
                const V2 way=dir(Tau*float(along)/parts),out=dir(Tau*float(around)/sides);
                const V3 n{out.y,way.x*out.x,way.y*out.x};
                return g.vertex(V3{0,way.x*middle,way.y*middle}+n*thick,n,{},i/steps%2 ? two : one);
            };
            const auto p=put(i,k),q=put(i+1,k),r=put(i+1,k+1),t=put(i,k+1);
            g.face(p,q,r);
            g.face(p,r,t);
        }
        g.torus({},{1,0,0},ring.radius+.16f,.20f,lit(marine ? 0x14cfe0 : 0xff6414,10),parts,detail==0 ? 6 : 4);
        for (float y:{-.7f,.7f}) {
            const V3 hook{0,y*middle,std::sqrt(.51f)*middle+.2f};
            const V2 below=(g.frame.point(hook)-V3{park.center,0}).xy();
            float top=ring.at.z+hook.z;
            V3 inward;
            while (top<StuntPark::NetWall+StuntPark::NetVault && park.net({below,top},inward)>.1f) top+=.25f;
            g.tube(hook,{hook.xy(),top-ring.at.z},.035f,brace,4,false);
        }
    }
}

} // namespace night
