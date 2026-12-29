#include "NSGame.h"
#include "NSSpeedway.h"

namespace night {
namespace {

constexpr Mat graphite{0x101923,.52f,.14f};
constexpr Mat yellow=lit(0xffc315,1.15f);
constexpr Mat pearl=lit(0xfff9e7,.86f);
constexpr RGB way=0xffc315,mint=0x2fe6bd; // Ahead, and the line to drive or a gate that is done.
constexpr Mat enamel{0xffc51b,.54f,0,.57f,Surface::Marking};
constexpr float inkLift=.026f;

// Both the pavement and the two faces of a flag use adjoining tiles, with
// no second sheet of ink competing for depth at a shallow viewing angle.
void checks(Geo g,V3 origin,V3 a,V3 b,int rows,int columns,Mat light) {
    for (int i=0;i<rows;++i) {
        for (int j=0;j<columns;++j) {
            const V3 p=origin+a*float(i)+b*float(j);
            g.quad(p,p+a,p+a+b,p+b,(i+j)%2 ? graphite : light);
        }
    }
}

void flag(Geo post,float side,Mat light) {
    const float y=-side*.48f;
    post.box({0,y,3.49f},{.11f,1.24f,.94f},graphite);
    post.box({0,y,4.f},{.13f,1.24f,.08f},yellow);
    for (float face:{-1.f,1.f})
        checks(post,{-.059f*face,y-face*.55f,3.16f},Up*.22f,{0,face*.22f,0},3,5,light);
}

// Anchor each foot separately. The crown slopes in opposite directions
// either side of the centre, even on roads with no bank at the centreline.
Geo roadside(Geo g,const Road& road,float s,float offset,float travel) {
    const V3 foot=road.surface(s,offset);
    const V3 along=road.tangent(s)*travel;
    const V3 across=(foot-road.at(s))*(travel/offset);
    const V3 normal=unit(cross(along,across));
    return g.local({foot,along,cross(normal,along),normal});
}

// Lamps have to compete with the sun.
Mat lamp(const Game& game,RGB color,float power) {return lit(color,power*(1+2.6f*game.daylight()));}

// A temporary sign has no collision fixture to shorten the chase boom.
// Hide only the board beside the lens, leaving its road paint in place.
bool besideLens(const Geo& sign,V3 eye,float width) {
    const V3 d=eye-sign.frame.origin;
    return std::abs(dot(d,sign.frame.x))<1.65f && std::abs(dot(d,sign.frame.y))<width+.35f &&
           std::abs(dot(d,sign.frame.z)-2.f)<2.5f;
}

// The brackets and noses at both ends of the box to stop in.
void padEnds(Geo g,const auto& point) {
    for (float end:{-1.f,1.f}) {
        auto p=[&](float x,float y){return point(end*x,end*y);};
        g.quad(p(1.2f,-1.2f),p(3.25f,-1.2f),p(3.25f,-.97f),p(1.2f,-.97f),enamel);
        g.quad(p(1.2f,.97f),p(3.25f,.97f),p(3.25f,1.2f),p(1.2f,1.2f),enamel);
        g.quad(p(3.25f,-1.2f),p(3.85f,-.82f),p(3.85f,.82f),p(3.25f,1.2f),enamel);
        g.quad(p(4.09f,-.8f),p(4.28f,-.68f),p(4.28f,.68f),p(4.09f,.8f),enamel);
    }
}

// On a garage's floor, with its icon the right way up for whoever drives in.
void garagePad(Geo g,const Spawn& pad,V3 eye) {
    if (len2(pad.p-eye)>105.f*105.f) return;
    Geo floor=g.local(pad.p,pad.yaw);
    padEnds(floor,[](float x,float y) {return V3{x,y,inkLift};});
    constexpr float unit=2.4f/240;
    const auto at=[&](V2 p) {return V3{(118.5f-p.y)*unit,(p.x-128)*unit,inkLift};};
    floor.tri(at(GarageRoof[0]),at(GarageRoof[1]),at(GarageRoof[2]),enamel);
    for (const auto& [a,b]:GarageWalls) floor.quad(at(a),at({b.x,a.y}),at(b),at({a.x,b.y}),enamel);
}

// Phosphor Airplane Fill on its 256-unit grid, X to starboard of the middle. Only the right half, the left one mirrors it.
constexpr std::array<std::array<V2,4>,5> PlaneHalf{{{{{0,18},{14,20},{28,44},{0,44}}},{{{0,44},{28,44},{28,186},{0,186}}},
    {{{28,89},{112,132},{112,176},{28,161}}},{{{0,184},{28,184},{48,206},{0,206}}},{{{0,206},{48,206},{48,240},{0,224}}}}};

// The large pads: a yellow frame with an arrow at the way out. The one for boats is a floating boom that follows the swell,
// open toward the sea.
void craftPad(Geo g,const Game& game,Mode mode,V3 eye) {
    if (mode==Mode::Plane && game.pilot.active && skyport::rotorcraft(game.pilot.plane.craft)) return;
    const CraftPad pad=Game::craftPad(mode);
    const float far=len(pad.p-eye);
    if (far>3000) return;
    const V2 half=CraftPad::half(game.craftSize(mode));
    const bool afloat=mode==Mode::Boat;
    // From the air it stays wider than a pixel and clear of the paving.
    const float wide=std::max(clamp(.09f*half.y,.35f,1.1f),.0011f*far),lift=inkLift+.00025f*far;
    const auto at=[&](V2 q,float up=0) {
        const V2 p=pad.p.xy()+rotate(q,pad.yaw);
        return V3{p,(afloat ? game.sea.at(p).z : pad.p.z+lift)+up};
    };
    // Any outline with its corners in order, seen from above. Afloat it stands on walls that reach below the troughs.
    const auto slab=[&](V2 a,V2 b,V2 c,V2 d) {
        const std::array<V2,4> q{a,b,c,d};
        constexpr float top=.26f,keel=-.7f;
        g.quad(at(a,afloat*top),at(b,afloat*top),at(c,afloat*top),at(d,afloat*top),enamel);
        if (afloat) for (int i=0;i<4;++i) g.quad(at(q[(i+1)%4],top),at(q[i],top),at(q[i],keel),at(q[(i+1)%4],keel),enamel);
    };
    const auto strip=[&](V2 a,V2 b) {
        const V2 side=right(unit(b-a))*(.5f*wide);
        const int steps=afloat ? std::max(1,int(std::ceil(len(b-a)/2))) : 1;
        for (int i=0;i<steps;++i) {
            const V2 u=lerp(a,b,float(i)/float(steps)),v=lerp(a,b,float(i+1)/float(steps));
            slab(u-side,v-side,v+side,u+side);
        }
    };
    for (float s:{-1.f,1.f}) {
        strip({-half.x,s*half.y},{half.x,s*half.y});
        if (!afloat || s<0) {
            const float gap=afloat ? 0.f : .35f*half.y;
            strip({s*half.x,-half.y-.5f*wide},{s*half.x,-gap});
            strip({s*half.x,gap},{s*half.x,half.y+.5f*wide});
        }
        // Lamps at the corners find the pad at night, a few pixels wide from far away.
        for (float t:{-1.f,1.f}) {
            const float size=.16f+.0018f*far;
            g.box(at({s*half.x,t*half.y},.3f*afloat+.5f*size),{size,size,size},lit(0xffc315,2.2f+5*(1-game.daylight())));
        }
    }
    if (afloat) return;
    // Which way is out.
    const float size=std::min(half.y,.35f*half.x);
    const V2 tip{half.x+wide+size,0};
    for (float s:{-1.f,1.f}) strip({half.x+wide,s*.8f*size},tip);
    const float unit=1.5f*std::min(half.x,half.y)/256;
    for (const auto& q:PlaneHalf) for (float s:{-1.f,1.f}) {
        const auto point=[&](int i) {return V2{(128-q[i].y)*unit,s*q[i].x*unit};};
        if (s>0) slab(point(0),point(1),point(2),point(3));
        else slab(point(3),point(2),point(1),point(0)); // Mirrored, the corners run the other way round.
    }
}

void entryPad(Geo g,const City& city,const Spawn& pad,V3 eye) {
    if (pad.road<0 || len2(pad.p-eye)>185.f*185.f) return;
    const Hit hit=city.sample(pad.p,pad.road);
    if (hit.road!=pad.road) return;
    const Road& road=city.roads[hit.road];
    for (float side:{-1.f,1.f}) {
        Geo post=roadside(g,road,hit.s,side*(road.halfWidth-.14f),1);
        if (!besideLens(post,eye,1.1f)) {
            post.box({0,0,1.55f},{.12f,.16f,3.16f},graphite);
            post.box({0,0,2.03f},{.14f,.17f,1.93f},yellow);
            flag(post,side,yellow);
        }

        // Mark both approach lanes. A GPS route can reach the opposite lane.
        if (len2(eye-hit.p)>105.f*105.f) continue;
        const float lane=side*std::abs(hit.offset);
        auto point=[&](float x,float y) {
            return road.surface(hit.s+x,lane+y)+Up*inkLift;
        };
        padEnds(g,point);
        const V3 first=point(-1.2f,-1.2f);
        checks(g,first,(point(1.2f,-1.2f)-first)/3,(point(-1.2f,1.2f)-first)/4,3,4,enamel);
    }
}

// A gate's frame stands across the road, level with its two kerbs. Looking
// along the course, x is ahead and the columns stand at left and right.
struct Portal {
    static constexpr float clear=5.6f; // Trucks and buses pass under the beam.
    Frame frame;
    float left,right;
    bool stripe;
    float jumpEdge=0; // Clear half-width on a launch or receiving deck.
    float half() const {return stripe ? .4f : .3f;}
    float height() const {return stripe ? 1.45f : .95f;} // Of the beam.
};

// Where the player should drive: in the lane, easing into a clean arc through
// each junction. Uniform stations keep the look-ahead cheap.
struct Lane {
    static constexpr float Step=2.f;
    struct Point {
        V3 p,side; // On the pavement, and one metre to the right along it.
        float bend;
    };
    // A lit sign, pointing the way the course goes. A straight arrow is up.
    struct Board {
        V3 foot;
        V2 facing;
        float station,first,angle,reach; // Shown until station, from the start of its turn. The arm reaches right.
        int order,count;
    };
    std::vector<Point> points;
    std::vector<Board> boards;
    std::vector<Portal> portals; // The grid, then every checkpoint.
    const V3* source=nullptr;
    float length=0,step=Step;

    Point at(float s) const {
        const float x=clamp(s/step,0.f,float(points.size()-1)-.001f);
        const int i=int(x);
        const float t=x-float(i);
        const Point& a=points[i];
        const Point& b=points[i+1];
        return {lerp(a.p,b.p,t),lerp(a.side,b.side,t),lerp(a.bend,b.bend,t)};
    }
    void build(const City& city,const Course& course);
    void place(const City& city,const Course& course);
};

void Lane::build(const City& city,const Course& course) {
    struct Slot {V3 axis;V2 side;float low,high,lane,offset;};
    source=course.route.line.data();
    length=course.length();
    const int n=std::max(8,int(length/Step)),last=course.circuit ? n-1 : n;
    step=length/float(n);
    const auto index=[&](int i) {return course.circuit ? (i%n+n)%n : std::clamp(i,0,n);};
    std::vector<Slot> slots(n+1);
    std::vector<Hit> axes(n+1);
    int firstRoad=0;
    for (int i=0;i<=n;++i) {
        const Hit axis=axes[i]=course.at(std::min(length,float(i)*step));
        // The jump path already traces the driving line, including the merge.
        // Its road ID may refer to a different street or a deck below.
        if (course.jump && axis.s<course.jumpEnd) {
            slots[i]={axis.p,right(unit(axis.tangent.xy())),0,0,0,0};
            firstRoad=i+1;
            continue;
        }
        const Road& road=city.roads[axis.road];
        const float edge=std::max(0.f,std::min(axis.halfWidth,road.halfWidth)-1.5f);
        const float lane=city.branch(road) ? 0.f : std::min(edge,road.laneOffset());
        slots[i]={axis.p,right(unit(axis.tangent.xy())),city.branch(road) ? -edge : lane-.45f,edge,lane,lane};
    }
    const auto bend=[&](int i,int reach,float scale) {
        const auto point=[&](int j) {const Slot& p=slots[index(j)];return p.axis.xy()+p.side*(p.offset*scale);};
        const V2 a=point(i)-point(i-reach),b=point(i+reach)-point(i);
        return 2.f*cross(a,b)/std::max(.01f,len(a)*len(b)*len(a+b));
    };
    const auto spread=[&](auto ease) {
        for (int k=0;k<4*n;++k) {
            const int i=k<2*n ? k : 4*n-k,before=i+(k<2*n ? -1 : 1);
            if (course.circuit || (i<=n && i>=0 && before>=0 && before<=n)) ease(slots[index(i)],slots[index(before)]);
        }
    };
    // Reach a ramp from the lane, well clear of the oncoming side.
    spread([&](Slot& p,const Slot& before) {p.low=std::min(p.high,std::max(p.low,before.low-.06f*step));});
    for (int i=firstRoad;i<=last;++i) {
        const float turn=bend(i,2,0);
        if (std::abs(turn)<.02f) continue;
        // Swing out to the middle for a junction and use its rounded corner,
        // but never cut a left turn.
        Slot& p=slots[i];
        p.low=std::min(p.low,turn>0 ? 0.f : .2f);
        if (turn>0) p.high=std::max(p.low,std::min(2.7f,.6f/turn));
    }
    spread([&](Slot& p,const Slot& before) {
        p.high=std::min(p.high,before.high+.3f*step);
        p.low=std::min(p.low,before.low+.12f*step);
    });
    for (auto& p:slots) p.offset=clamp(p.lane,p.low,p.high);
    for (int stride=8;stride>0;stride/=2) for (int pass=0;pass<40;++pass) for (int i=firstRoad;i<=last;++i) {
        if (!course.circuit && (i<stride || i+stride>last)) continue;
        const auto point=[&](int j) {const Slot& p=slots[index(j)];return p.axis.xy()+p.side*p.offset;};
        Slot& p=slots[i];
        const V2 even=(4.f*(point(i-stride)+point(i+stride))-point(i-2*stride)-point(i+2*stride))/6.f;
        p.offset=clamp(lerp(dot(even-p.axis.xy(),p.side),p.lane,stride==8 ? .03f : 0.f),p.low,p.high);
    }
    // Round off the places where the edge of the lane held the line.
    for (int pass=0;pass<6;++pass) {
        float before=slots[index(firstRoad-1)].offset;
        for (int i=firstRoad;i<=last;++i) {
            const float here=slots[i].offset;
            slots[i].offset=.25f*(before+2*here+slots[index(i+1)].offset);
            before=here;
        }
    }
    if (course.circuit) slots[n]=slots[0];

    points.resize(n+1);
    Game::TireTrail pavement;
    for (int i=0;i<=n;++i) {
        const Slot& p=slots[i];
        V3 at=p.axis+V3{p.side*p.offset,0};
        V2 grade{};
        if (i>=firstRoad) {
            const Hit hit=city.sample(at,axes[i].road);
            if (hit.valid() && std::abs(hit.groundZ-at.z)<2.f) at.z=pavement.height(city,at,hit,grade);
        }
        points[i]={at,{p.side,dot(grade,p.side)},bend(i,2,1)};
    }
    place(city,course);
}

bool standsClear(const City& city,V3 p,float radius) {
    for (int x=-1;x<=1;++x) for (int y=-1;y<=1;++y) {
        const auto cell=city.cells.find(cellKey(cellCoord(p.x)+x,cellCoord(p.y)+y));
        if (cell==city.cells.end()) continue;
        const auto hits=[&](const Footprint& f) {
            const V2 d=rotate(p.xy()-f.base.xy(),-f.yaw);
            return std::abs(p.z-f.base.z)<8.f && std::abs(d.x)<.5f*f.size.x+radius && std::abs(d.y)<.5f*f.size.y+radius;
        };
        for (int id:cell->second.lots) if (hits(city.lots[id])) return false;
        for (const auto& f:cell->second.fixtures) if (hits(f)) return false;
    }
    return true;
}

bool paved(const City& city,V3 p) {
    const Hit hit=city.sample(p);
    return hit.valid() && hit.distance<hit.halfWidth && std::abs(hit.groundZ-p.z)<1.5f;
}

// Kerbs and run-off beside the infield circuit belong to its drivers as well.
bool drivable(const City& city,const Road& road,V3 p) {
    return paved(city,p) || (road.kind==Street::Track && road.halfWidth<speedway::Oval::halfWidth && speedway::grip(p.xy())==1.f);
}

// Lamps and masts reach over the road, so a beam cannot share their place.
bool roomForBeam(const City& city,V3 centre,V2 ahead,float halfWidth) {
    for (int x=-1;x<=1;++x) for (int y=-1;y<=1;++y) {
        const auto cell=city.cells.find(cellKey(cellCoord(centre.x)+x,cellCoord(centre.y)+y));
        if (cell==city.cells.end()) continue;
        for (const auto& f:cell->second.fixtures) {
            const V3 d=f.base-centre;
            if (f.height>5 && std::abs(d.z)<4 && std::abs(dot(d.xy(),ahead))<.85f && std::abs(cross(ahead,d.xy()))<halfWidth+4) return false;
        }
    }
    return true;
}

Portal portalAt(const City& city,const Hit& mark,bool stripe) {
    // Course metres can run backwards along a road or begin mid-span.
    const Hit hit=city.sample(mark.p,mark.road);
    if (!hit.valid()) return {};
    const Road& road=city.roads[hit.road];
    const float travel=dot(mark.tangent,hit.tangent)<0 ? -1.f : 1.f;
    // On a street the columns stand on the kerb, elsewhere behind the barrier.
    // The big arch of Sounding Bridge fills that place, so there they use the shoulder.
    const bool track=road.kind==Street::Track,oval=track && road.halfWidth==speedway::Oval::halfWidth;
    const bool kerb=road.deck==Deck::Ground && road.kind!=Street::Ridge && !track;
    const bool arch=road.sounding() && hit.s>Road::archStart-6 && hit.s<Road::archEnd+6;
    const std::array<float,3> beyond=arch ? std::array{-.4f,-.4f,-.4f} : kerb ? std::array{.55f,.7f,.85f} : std::array{.85f,1.05f,1.25f};
    Portal result;
    float best=-1;
    for (float shift:{0.f,1.f,-1.f,1.6f,-1.6f,2.2f,-2.2f,3.f,-3.f,4.f,-4.f}) {
        const float s=clamp(hit.s+shift,0,road.length());
        const V3 centre=road.at(s);
        const V2 side=right(unit(road.tangent(s).xy()))*travel;
        Portal portal;
        portal.stripe=stripe;
        std::array<V3,2> feet;
        bool clear=true;
        for (int i=0;i<2;++i) {
            const float sign=i ? 1.f : -1.f;
            bool stands=false;
            const V3 edge=road.surface(s,sign*travel*road.halfWidth);
            const bool foot=oval && sign*travel<0; // Of the banking, where the road levels out into the apron.
            const auto at=[&](float out) {
                const V3 p=edge+V3{side*(sign*out),0};
                return foot ? V3{p.xy(),city.landHeight(p.xy())} : p;
            };
            // Where another road still shares the pavement, span that as well.
            // On the oval, stand behind the outer wall and inside the apron.
            float shared=!oval ? 0 : foot ? speedway::Apron-road.halfWidth : speedway::OuterWall+speedway::WallDepth-road.halfWidth;
            while (shared<30 && drivable(city,road,at(shared+.4f))) shared+=.5f;
            // Over a narrow street the frame spans the free ground on both sides, too.
            if (kerb) while (road.halfWidth+shared<8.f && standsClear(city,at(shared+1.2f),.6f) &&
                             std::abs(city.landHeight(at(shared+1.2f).xy())-edge.z)<.4f) shared+=.5f;
            for (float out:beyond) {
                feet[i]=at(shared+out);
                (i ? portal.right : portal.left)=sign*(road.halfWidth+shared+out);
                if ((stands=standsClear(city,feet[i],stripe ? .7f : .6f))) break;
            }
            clear&=stands;
        }
        const float width=portal.right-portal.left;
        clear&=roomForBeam(city,centre,unit(road.tangent(s).xy()),.5f*width);
        const V3 y=unit(feet[1]-feet[0]),x=unit(cross(y,Up));
        // The banking lies in a hollow, so there the beam keeps its height over the line between the feet.
        portal.frame={oval ? lerp(feet[0],feet[1],-portal.left/width) : centre,x,y,cross(x,y)};
        const float worth=clear ? width : 0.f;
        if (worth>best+.4f) {best=worth;result=portal;}
        if (clear && road.halfWidth>=8.f) break;
    }
    return result;
}

void Lane::place(const City& city,const Course& course) {
    boards.clear();
    const auto portal=[&](float s,bool stripe) {
        const Hit mark=course.at(s);
        if (!course.jump || s>=course.jumpEnd) return portalAt(city,mark,stripe);
        // All jump gates sit on level straights. On Tidemark the posts
        // straddle the rails, with the paint ending at their inside faces.
        const Jump& jump=*course.jump;
        const float u=dot(mark.p.xy()-jump.toe.xy(),jump.direction);
        float lo,hi,z,slope;
        const bool bridge=jump.extension(city,u,lo,hi,z,slope);
        const float edge=bridge ? .5f*(hi-lo)-.47f : .5f*jump.width;
        const float post=bridge ? edge+.47f : edge+.95f;
        return Portal{{mark.p,{jump.direction,0},{right(jump.direction),0},Up},-post,post,stripe,edge};
    };
    portals.assign(1,portal(0,true));
    for (float s:course.checkpoints) portals.push_back(portal(s,s==course.checkpoints.back()));
    for (const auto& turn:course.turns) {
        if (course.jump && turn.s<course.jumpLand) continue;
        const float side=turn.angle>0 ? 1.f : -1.f,sharp=std::abs(turn.angle);
        float bend=0;
        for (float x=-16;x<=16;x+=2) bend=std::max(bend,std::abs(at(clamp(turn.s+x,0,length)).bend));
        const Hit in=course.at(std::max(0.f,turn.s-24.f));
        const V2 facing=unit(in.tangent.xy());
        if (bend>.03f) {
            // Across the junction, on the outside corner, with the arrows over
            // the street the course does not take.
            const Hit out=course.at(std::min(length,turn.s+24.f));
            if (course.jump && out.s<course.jumpEnd) continue;
            const int road=course.jump && turn.s<course.jumpEnd ? out.road : turn.road;
            if (road<0) continue;
            const V2 centre=course.at(turn.s).p.xy();
            const float reach=sharp>130 ? 9.6f : sharp>60 ? 7.4f : 5.2f;
            const V3 arm{right(facing)*(side*reach),0};
            V3 foot{};
            int best=0;
            for (int tries=0;tries<120 && best<2;++tries) {
                const float away=out.halfWidth+1.1f+.8f*float(tries%10),aside=in.halfWidth+.9f+.8f*float(tries/10);
                V3 stand{centre+facing*away-right(facing)*(side*aside),in.p.z};
                const Hit hit=city.sample(stand,road);
                if (hit.valid() && std::abs(hit.groundZ-stand.z)<4.f) stand.z=hit.groundZ;
                const int fit=drivable(city,city.roads[road],stand) || !standsClear(city,stand,.35f) ? 0 :
                    standsClear(city,stand+arm*.5f,.3f) && standsClear(city,stand+arm,.3f) ? 2 : 1;
                if (fit>best || tries==0) {best=fit;foot=stand;}
            }
            boards.push_back({foot,facing,turn.s+12.f,turn.s,turn.angle,side*reach,0,1});
        } else if (sharp<=30) {
            // Drive under the arrows of a slight fork.
            const float s=std::min(length-1,turn.s+4.f);
            if (course.jump && s<course.jumpEnd) continue;
            const Hit axis=course.at(s);
            const V2 forward=unit(axis.tangent.xy());
            const Hit hit=city.sample(axis.p,axis.road);
            if (!hit.valid()) continue;
            const float across=dot(hit.tangent.xy(),forward)<0 ? -1.f : 1.f;
            V3 foot=city.roads[hit.road].surface(hit.s,side*across*(hit.halfWidth+.4f));
            float reach=hit.halfWidth;
            for (;reach<30 && paved(city,foot);reach+=.5f) foot+=V3{right(forward)*(side*.5f),0};
            boards.push_back({foot,forward,s,turn.s,turn.angle,-side*std::min(reach,9.f),0,1});
        } else {
            // Follow a long bend along its outside edge.
            const float span=clamp(radians(sharp)/std::max(.001f,bend),40.f,130.f);
            const int count=int(span/15.f);
            for (int i=0;i<count;++i) {
                const float s=turn.s-20.f+15.f*float(i);
                if (s<0 || s>length || (course.jump && s<course.jumpEnd)) continue;
                const Hit axis=course.at(s);
                const Hit hit=city.sample(axis.p,axis.road);
                if (!hit.valid()) continue;
                const float across=dot(hit.tangent,axis.tangent)<0 ? -1.f : 1.f;
                const float edge=hit.halfWidth==speedway::Oval::halfWidth ? speedway::OuterWall+.1f : hit.halfWidth-.14f;
                const V3 foot=city.roads[hit.road].surface(hit.s,-side*across*edge);
                if (city.sample(foot).road!=hit.road) continue; // Another road runs there.
                if (std::any_of(course.checkpoints.begin(),course.checkpoints.end(),[&](float gate) {return std::abs(gate-s)<4;})) continue;
                boards.push_back({foot,unit(course.at(std::max(0.f,s-45.f)).tangent.xy()),s,turn.s,turn.angle,0,i,count});
            }
        }
    }
}

const Lane& laneFor(const City& city,const Course& course) {
    thread_local Lane lane;
    if (lane.source!=course.route.line.data() || lane.length!=course.length()) lane.build(city,course);
    return lane;
}

// Paint the way on the asphalt.
void drivingLine(Geo g,const Game& game,const Course& course,const Lane& lane,float progress,bool again,float age,V3 eye) {
    constexpr float Spacing=5.f;
    const float speed=len(game.player.velocity.xy());
    const float nose=progress+spec(game.player.model).nose;
    const float end=std::min(nose+std::max(300.f,6.f*speed),course.length()*(again ? 2.f : 1.f)-Spacing);
    const float first=std::max(1.f,std::ceil((nose+2.f)/Spacing))*Spacing;
    for (float s=first;s<=end;s+=Spacing) {
        if (course.jump && s>course.jumpLip && s<course.jumpLand) continue;
        const auto spot=[&](float x,float y,float lift) {
            const float metres=s+x;
            // A two-metre lane sample can straddle the lip or the far sill.
            if (course.jump && (std::abs(metres-course.jumpLip)<lane.step || std::abs(metres-course.jumpLand)<lane.step))
                return course.at(metres).p+V3{right(course.jump->direction)*y,lift};
            const Lane::Point p=lane.at(metres<=course.length() ? metres : metres-course.length());
            return p.p+p.side*y+Up*lift;
        };
        const float distance=len(spot(0,0,0)-eye);
        // A crossed gate sends its light down the road ahead of the car.
        const float wave=smooth(1.f,.4f,age)*smooth(50,10,std::abs(s-nose-15.f-190.f*age));
        // Far away the gaps close, so nothing can flicker.
        const float merge=smooth(80,200,distance),grow=smooth(-1.f,8.f,s-nose);
        const float wing=lerp(.95f,1.15f,merge)*grow*(1+.4f*wave);
        const float stroke=lerp(1.8f,Spacing,merge)*grow,run=lerp(2.7f,1.6f,merge)*grow;
        if (course.jump && s>=course.jumpLand && s-run-stroke<course.jumpLand) continue;
        const float lift=inkLift+.0005f*distance;
        const Mat ink{mint,.5f,0,(.6f+.9f*game.daylight())*smooth(0,.25f,grow)+3.f*wave,Surface::Marking};
        const V3 tip=spot(0,0,lift),heel=spot(-stroke,0,lift);
        g.quad(spot(-run-stroke,-wing,lift),spot(-run,-wing,lift),tip,heel,ink);
        g.quad(heel,tip,spot(-run,wing,lift),spot(-run-stroke,wing,lift),ink);
    }
}

// One solid chevron on a sign, seen from -X, pointing along the given angle.
void arrow(Geo sign,V3 centre,float angle,float size,Mat light) {
    const V3 forward{0,std::sin(angle),std::cos(angle)},across{0,std::cos(angle),-std::sin(angle)};
    const V3 tip=centre+forward*(.25f*size),back=centre-forward*(.25f*size);
    for (float side:{-1.f,1.f}) {
        const V3 end=back+across*(side*.5f*size);
        const V3 over=unit(tip-end)*(.09f*size);
        sign.beam(end-over*.45f,tip+over*1.05f,.16f,.33f*size,graphite);
        sign.beam(end,tip+over,.24f,.21f*size,light);
    }
}

// How steeply the arrows of a sign lean for a turn. Straight on is up.
float lean(float turn) {
    const float sharp=std::abs(turn);
    return sharp==0 ? 0.f : std::copysign(sharp<=30 ? radians(35.f) : sharp<60 ? radians(60.f) : .5f*Pi,turn);
}

void turnBoard(Geo g,const Game& game,const Lane::Board& board,V3 eye) {
    Geo sign=g.local(board.foot,heading(board.facing));
    // Light runs the way the turn goes, twice in three seconds.
    const auto sweep=[&](float at) {
        const float phase=float(game.seconds)*.7f-at;
        const float wave=phase-std::floor(phase);
        return lerp(.8f,2.6f,smooth(0,.12f,wave)*smooth(.62f,.18f,wave));
    };
    if (board.reach==0) {
        if (besideLens(sign,eye,1.3f)) return;
        sign.box({0,0,1.5f},{.13f,.13f,3.f},graphite);
        arrow(sign,{0,0,2.9f},std::copysign(.5f*Pi,board.angle),1.75f,lamp(game,way,sweep(float(board.order)/std::max(3.f,float(board.count)))));
        return;
    }
    const float sharp=std::abs(board.angle),side=board.reach>0 ? 1.f : -1.f;
    const float angle=lean(board.angle);
    const int count=sharp>130 ? 4 : sharp>60 ? 3 : 2;
    // Far boards are drawn larger, so they can be read five seconds away.
    const float scale=1+.9f*smooth(50,300,len(board.foot-eye));
    const float size=2.5f*scale,pitch=(sharp<60 ? 1.55f : 2.2f)*scale,height=5.2f+.55f*size;
    const float width=std::max(std::abs(board.reach),sharp<=30 ? 0.f : pitch*float(count)+.4f);
    sign.box({.2f,0,.5f*(height+1.1f)},{.24f*scale,.24f*scale,height+1.1f},graphite);
    sign.box({.2f,side*.5f*width,height},{.16f,width,.16f*scale},graphite);
    const V3 forward{0,std::sin(angle),std::cos(angle)};
    const V3 centre{0,side*(sharp<=30 ? .5f*width : width-.5f*pitch*float(count)),height};
    for (int i=0;i<count;++i)
        arrow(sign,centre+forward*((float(i)-.5f*float(count-1))*pitch),angle,size,lamp(game,way,sweep(float(i)*.17f)));
}

enum class Gate { Ahead, Next, Passed };

// The line of a gate on the road.
void gateLine(Geo g,const auto& surface,float edge,bool stripe,bool finish,bool passed,float flash) {
    const Mat paint=passed ? Mat{mint,.54f,0,.4f+5.f*flash,Surface::Marking} : enamel;
    for (float side:{-1.f,1.f}) {
        const float offset=side*edge,start=offset<0 ? 1.f : 0.f,end=1-start;
        const auto point=[&](float x,float fraction) {return surface(x,offset*fraction)+Up*inkLift;};
        const auto line=[&](float a,float b) {g.quad(point(a,start),point(b,start),point(b,end),point(a,end),paint);};
        if (stripe) {
            // Even columns keep the checks alternating across the crown.
            const int columns=2*int(std::round(edge/1.08f));
            const V3 p=point(-.56f,start);
            checks(g,p,(point(.56f,start)-p)*.5f,(point(-.56f,end)-p)/float(columns),
                   2,columns,finish && !passed ? pearl : paint);
            line(-.85f,-.68f);
            line(.68f,.85f);
        } else line(-.2f,.2f);
    }
}

// A frame to drive through, lit along its inside edge. Its screen shows the
// next turn, and the beam of the lap line and the finish is checked.
// Age counts the seconds since the player crossed it.
void gate(Geo g,const Game& game,const Hit& mark,const Portal& portal,V3 eye,bool finish,Gate state,float turn,float age) {
    const City& city=*game.city;
    const float distance=len(mark.p-eye);
    if (distance>(state==Gate::Passed ? 350.f : 800.f)) return;
    const bool passed=state==Gate::Passed,stripe=portal.stripe;
    const float flash=passed ? smooth(stripe ? 1.5f : 1.1f,.12f,age)*(stripe ? 1.3f : 1.f) : 0.f;
    bool track=false;
    if (portal.jumpEdge>0) {
        const auto surface=[&](float x,float y) {return portal.frame.point({x,y,0});};
        if (distance<200.f) gateLine(g,surface,portal.jumpEdge,stripe,finish,passed,flash);
    } else {
        const Hit hit=city.sample(mark.p,mark.road);
        if (!hit.valid()) return;
        const Road& road=city.roads[hit.road];
        const auto surface=[&](float x,float y) {return road.surface(hit.s+x,y);};
        if (distance<200.f) gateLine(g,surface,std::min(mark.halfWidth,road.halfWidth),stripe,finish,passed,flash);
        track=road.kind==Street::Track;
        if (stripe && track && !game.race.tag()) return; // The start gantry of the arena stands there.
    }
    // The crossing sends a wave from the road up the columns to the middle of the beam.
    const auto light=[&](float along) {
        const float wave=passed ? smooth(.3f,0,std::abs(age-.04f-.42f*along)) : 0.f;
        const float power=state==Gate::Next ? lerp(1.2f,2.4f,smooth(40,220,distance)) : state==Gate::Ahead ? .25f : .4f;
        return lamp(game,passed ? mixColor(mint,0xd8fff4,.7f*wave) : finish ? 0xfff9e7 : way,power+4.f*flash+7.f*wave*flash);
    };

    constexpr Mat shell{0x18212c,.42f,.6f},armour{0x3a4756,.38f,.7f};
    Geo frame=g.local(portal.frame);
    const float half=portal.half(),depth=stripe ? .95f : .72f,height=portal.height();
    const float top=Portal::clear+height,bar=.19f+(state==Gate::Next ? .0032f : .0017f)*std::min(distance,300.f);
    // One light rail along each inside edge, with a dark channel between them.
    constexpr float rail=.2f;
    const std::array<float,2> rails{-.5f*depth+.06f,.5f*depth-.06f};
    const int pieces=distance<200 ? 6 : 2,spans=distance<200 ? 10 : 4;
    const float sink=track ? 3.f : .8f; // The ground falls away behind the banking.
    for (float side:{-1.f,1.f}) {
        const float y=side<0 ? portal.left : portal.right,inner=y-side*half;
        Geo post=frame.local({0,y,0});
        if (besideLens(post,eye,half)) continue;
        post.box({0,0,.5f*(top-sink)},{depth,2*half,top+sink},shell);
        post.box({0,0,.2f},{depth+.4f,2*half+.3f,1.3f},armour);
        post.box({0,side*.12f,3.2f},{depth+.1f,half,2.6f},armour);
        // Brackets carry the beam. They stay above the traffic, by the kerb.
        frame.beam({0,inner+side*.1f,Portal::clear-1.15f},{0,inner-side*1.15f,Portal::clear+.1f},.5f*depth,.26f,armour);
        const float piece=(Portal::clear-.9f)/float(pieces);
        for (int i=0;i<pieces;++i) for (float x:rails)
            frame.box({x,inner+side*(.5f*bar-.03f),.9f+piece*(float(i)+.5f)},{rail,bar,piece},light(.5f*float(i)/float(pieces)));
    }
    const float width=portal.right-portal.left,middle=.5f*(portal.left+portal.right);
    frame.box({0,middle,Portal::clear+.5f*height},{.86f*depth,width,height},shell);
    const float span=(width-2*half)/float(spans);
    for (int i=0;i<spans;++i) {
        const float t=(float(i)+.5f)/float(spans);
        for (float x:rails)
            frame.box({x,portal.left+half+span*(float(i)+.5f),Portal::clear+.5f*bar-.03f},{rail,span,bar},light(1-std::abs(t-.5f)));
    }
    if (stripe) {
        const float tile=.5f*(height-.4f);
        const int columns=2*int(std::round(.5f*(width-2*half)/tile));
        for (float face:{-1.f,1.f}) {
            const V3 corner=frame.frame.point({face*(.43f*depth+.02f),face<0 ? portal.left+half : portal.right-half,Portal::clear+.3f});
            checks(g,corner,frame.frame.z*tile,frame.frame.y*(-face*(width-2*half)/float(columns)),2,columns,light(.75f));
        }
    } else {
        frame.box({0,middle,Portal::clear+.72f},{depth+.12f,4.7f,1.75f},shell);
        frame.box({0,middle,Portal::clear+1.56f},{depth+.18f,4.8f,.09f},armour);
        const float size=std::abs(turn)<=30 && turn!=0 ? 1.f : 1.2f;
        for (int i=-1;i<=1;++i) {
            const float phase=float(game.seconds)*.7f-.17f*float(i)*(turn<0 ? -1.f : 1.f),wave=phase-std::floor(phase);
            const float sweep=state==Gate::Next ? .8f+1.4f*smooth(0,.12f,wave)*smooth(.62f,.18f,wave) : .3f;
            arrow(frame,{-.5f*depth-.08f,middle+1.45f*float(i),Portal::clear+.76f},lean(turn),size,
                  passed ? light(1) : lamp(game,way,sweep));
        }
    }
}

// Light above the next gate, over the roofs. It stays a few pixels wide far
// away and is gone once the gate itself is in plain sight.
void column(Geo g,const Game& game,V3 foot,V3 eye,bool finish,float flash) {
    const float distance=len((foot-eye).xy());
    const float strength=flash>0 ? 4.f*flash : smooth(90,260,distance);
    if (strength<=0) return;
    const float power=1.6f*strength*(1+4.f*game.daylight());
    const V3 side{right(unit((foot-eye).xy()))*(.35f+.0032f*distance),0};
    const RGB color=flash>0 ? mint : finish ? 0xfff9e7 : way;
    constexpr std::array<float,5> across{-1.f,-.35f,0,.35f,1.f},weight{0,.55f,1.f,.55f,0};
    constexpr std::array<V2,4> rows{V2{7.5f,0},V2{16,1},V2{330,.8f},V2{620,0}};
    int previous=-1;
    for (V2 row:rows) {
        const int start=int(g.mesh.vertices.size());
        for (int i=0;i<5;++i)
            g.vertex(foot+Up*row.x+side*across[i],Up,{},{color,.5f,0,power*row.y*weight[i],Surface::Spill});
        if (previous>=0) for (int i=0;i<4;++i) {
            g.face(previous+i,previous+i+1,start+i+1);
            g.face(previous+i,start+i+1,start+i);
        }
        previous=start;
    }
}

// Gate zero is the grid. Each full group ends at the lap stripe.
void gate(Geo g,const Game& game,const Course& course,const Lane& lane,int number,V3 eye,Gate state,float age=60) {
    const int count=int(course.checkpoints.size()),index=number==0 ? 0 : (number-1)%count+1;
    const float metres=index==0 ? 0.f : course.checkpoints[index-1];
    float turn=0;
    for (const auto& next:course.turns)
        if (next.s>metres && next.s<metres+300.f) {turn=next.angle;break;}
    gate(g,game,course.at(metres),lane.portals[index],eye,number==course.laps*count,state,turn,age);
}

} // namespace

std::vector<Footprint> gatePosts(const City& city,const Course& course,V3 near,float range) {
    std::vector<Footprint> posts;
    const Lane& lane=laneFor(city,course);
    const auto stand=[&](V3 foot,V2 size,float yaw,float height) {
        if (len2(foot-near)<range*range) posts.push_back({foot,size,yaw,height});
    };
    for (const Portal& gate:lane.portals) for (const float y:{gate.left,gate.right})
        stand(gate.frame.point({0,y,0}),{gate.stripe ? .95f : .72f,2*gate.half()},heading(gate.frame.x.xy()),Portal::clear+gate.height());
    for (const Lane::Board& board:lane.boards) stand(board.foot,{.4f,.4f},heading(board.facing),5);
    return posts;
}

void raceGeometry(Mesh& out,const Game& game,V3 eye) {
    if (!game.city) return;
    const City& city=*game.city;
    const Race& race=game.race;
    if (race.active && race.craft) return;
    Geo g{out};
    if (!race.active) {
        if (game.mode()==Mode::Road) for (const Course& course:city.courses) entryPad(g,city,course.pad,eye);
        for (const Garage& garage:GaragePads) garagePad(g,garage.pad,eye);
        for (const Mode mode:{Mode::Plane,Mode::Boat}) craftPad(g,game,mode,eye);
        return;
    }
    if (race.tag()) {
        Hit mark=city.sample(race.line.p,race.line.road);
        if (!mark.valid()) return;
        if (dot(mark.tangent.xy(),dir(race.line.yaw))<0) mark.tangent=-mark.tangent;
        gate(g,game,mark,portalAt(city,mark,true),eye,false,Gate::Next,0,60);
        return;
    }
    if (race.course<0 || race.course>=int(city.courses.size())) return;
    const Course& course=city.courses[race.course];
    const Race::Progress& player=race.player;
    const int count=int(course.checkpoints.size());
    if (!count || course.length()<=0) return;

    const Lane& lane=laneFor(city,course);
    const int last=course.laps*count;
    const int lap=int(player.splits.size());
    const int next=std::clamp(player.next,0,count);
    const int passed=lap*count+next;
    const float age=race.elapsed-player.passed;
    // What is done on this lap stays mint. The stripe is the last thing to go out.
    for (int number=std::max(1,std::min(lap*count,passed)+(next ? 1 : 0));number<=passed;++number)
        gate(g,game,course,lane,number,eye,Gate::Passed,number==passed ? age : 60.f);
    if (passed>0) {
        const float flash=smooth(1.1f,.1f,age);
        const float at=course.checkpoints[(passed-1)%count];
        if (flash>0) column(g,game,course.at(at).p,eye,false,flash);
    }
    if (race.finished()) return;
    const float progress=player.distance-float(lap)*course.length();
    if (passed==0 && progress<14.f) gate(g,game,course,lane,0,eye,Gate::Next);
    for (int i=1;i<=2 && passed+i<=last;++i)
        gate(g,game,course,lane,passed+i,eye,i==1 ? Gate::Next : Gate::Ahead);
    column(g,game,course.at(course.checkpoints[next%count]).p,eye,passed+1==last,0);

    const bool again=lap+1<course.laps;
    drivingLine(g,game,course,lane,progress,again,age,eye);
    const float reach=std::max(320.f,7.f*len(game.player.velocity.xy()));
    for (const auto& board:lane.boards) {
        const float ahead=progress-board.station>20 && again ? course.length() : 0.f;
        if (board.station+ahead-progress>-4 && board.first+ahead-progress<reach) turnBoard(g,game,board,eye);
    }
}

} // namespace night
