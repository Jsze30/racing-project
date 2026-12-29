#include "NSMesh.h"

namespace night {
namespace {

constexpr float Step=.5f;    // Metres between two looks to the side.
constexpr float Yard=7;      // Buildings up to this far behind the line close the course themselves.
constexpr float Behind=56;   // The row behind the starting grid of a sprint.
constexpr float Beyond=10;   // How far the lines go on past the finish of a sprint.
constexpr float Slope=.15f;   // At most this much closer per metre, so that a car slides along.
constexpr float Widen=.06f;   // And this much farther out again.
constexpr float Clear=.4f;    // From the line to a lamp post or kiosk behind it.
constexpr float Lap=.06f;     // It stands this much in front of a wall where the wall begins.
constexpr float Edge=.2f;     // In front of the land of a public place.
constexpr float Relief=.3f;   // Posts and joints of a wall that need no barricade.

// Concrete with or without lit chevrons, plastic full of water, or a steel rail. The variant of a footprint.
enum Kind : std::uint8_t {Block,Leftward,Rightward,Water,Fence};
constexpr std::array<V2,5> Sizes{{{4,1.07f},{4,1.07f},{4,1.07f},{3.66f,.81f},{4,.75f}}}; // Longest piece and height. Water barriers come in pairs, because only pieces over 2 m join.
constexpr float Depth=.3f;    // Of every piece for collisions, so that a car slides from one kind to the next.

// Everything a car runs into near the course, by cells of sixteen metres.
class Walls {
    static constexpr float Bin=16;
    struct Box {
        Footprint f;
        V2 front;
        bool wall; // Closes the course itself. The line passes in front of anything else.
        V2 local(V2 v) const {return {dot(front,v),cross(front,v)};}
        bool stands(float z) const {return f.base.z<z+1 && f.base.z+f.height>z+.4f;}
    };
    std::unordered_map<int,std::vector<Box>> bins;
    static int key(V2 p) {return cellKey(int(std::floor(p.x/Bin)),int(std::floor(p.y/Bin)));}
public:
    void add(const Footprint& box) {
        const float reach=.5f*len(box.size)+1;
        const float large=std::max(box.size.x,box.size.y),small=std::min(box.size.x,box.size.y);
        if (large<.15f) return; // The posts of a railing belong to it.
        const Box entry{box,dir(box.yaw),large>=6 || (large>=1 && small<.5f && box.height<1.5f)};
        for (float y=std::floor((box.base.y-reach)/Bin);y<=std::floor((box.base.y+reach)/Bin);++y)
            for (float x=std::floor((box.base.x-reach)/Bin);x<=std::floor((box.base.x+reach)/Bin);++x)
                bins[key({(x+.5f)*Bin,(y+.5f)*Bin})].push_back(entry);
    }
    bool near(V3 p,float reach) const {
        const auto bin=bins.find(key(p.xy()));
        return bin!=bins.end() && std::ranges::any_of(bin->second,[&](const Box& box) {
            const V2 at=box.local((p-box.f.base).xy());
            const V2 out{std::max(0.f,std::abs(at.x)-.5f*box.f.size.x),std::max(0.f,std::abs(at.y)-.5f*box.f.size.y)};
            return !box.wall && box.stands(p.z) && len2(out)<reach*reach;
        });
    }
    // Metres from a point to the first wall between the two distances, or to what else stands there. Otherwise the far one.
    float ahead(V3 from,V2 along,float low,float high,bool wall,const Footprint** hit=nullptr) const {
        float first=high;
        int last=0;
        for (float t=low;t<high+.5f*Bin;t+=.5f*Bin) {
            const int bin=key(from.xy()+along*std::min(t,high));
            if (bin==last) continue;
            last=bin;
            const auto found=bins.find(bin);
            if (found==bins.end()) continue;
            for (const Box& box:found->second) {
                if (box.wall!=wall || !box.stands(from.z)) continue;
                const V2 half=box.f.size*.5f+(wall ? V2{} : V2{Clear,Clear});
                const V2 start=box.local((from-box.f.base).xy()),way=box.local(along);
                float enter=0,leave=high;
                const auto slab=[&](float p,float v,float half) {
                    if (std::abs(v)<1e-5f) {if (std::abs(p)>half) leave=-1; return;}
                    const float a=(-half-p)/v,b=(half-p)/v;
                    enter=std::max(enter,std::min(a,b));
                    leave=std::min(leave,std::max(a,b));
                };
                slab(start.x,way.x,half.x);
                slab(start.y,way.y,half.y);
                if (enter<leave && leave>low && enter<first) {
                    first=std::max(low,enter);
                    if (hit) *hit=&box.f;
                }
            }
        }
        return first;
    }
};

} // namespace

void buildBarricades(const City& city,Course& course) {
    if (course.closed()) return;
    // Start a fresh line on the road, clear of the merge and Lantern's last 30 m of taper.
    const float from=course.jump ? course.jumpEnd+32.f : course.circuit ? 0 : -Behind;
    const float to=course.length()+(course.circuit ? 0 : Beyond);
    const int count=int((to-from)/Step)+1;
    std::vector<Hit> axis(count);
    std::vector<float> edge(count);
    std::unordered_map<int,std::vector<int>> along;
    for (int i=0;i<count;++i) {
        axis[i]=course.at(from+i*Step);
        edge[i]=axis[i].halfWidth+.4f+city.roads[axis[i].road].edgeRadius()-city.roads[axis[i].road].halfWidth;
        if (i%4==0) along[cellKey(cellCoord(axis[i].p.x*8),cellCoord(axis[i].p.y*8))].push_back(i);
    }
    Walls walls;
    std::vector<int> seen;
    for (int i=0;i<count;i+=64) for (int y=-1;y<=1;++y) for (int x=-1;x<=1;++x) {
        const int key=cellKey(cellCoord(axis[i].p.x)+x,cellCoord(axis[i].p.y)+y);
        if (std::ranges::count(seen,key)) continue;
        seen.push_back(key);
        const auto cell=city.cells.find(key);
        if (cell==city.cells.end()) continue;
        for (const Footprint& box:cell->second.fixtures) if (box.fixture==Fixture::Solid && !box.variant) walls.add(box); // Street trees take no room from a race.
        for (int id:cell->second.lots)
            if (const Lot& lot=city.lots[id]; lot.landmark==Landmark::None) walls.add(lot.solid(lot.base.z));
    }
    // The front of a public place is a facade that cars could drive through, so the line stands along it.
    for (const Lot& lot:city.civic) {
        Footprint front{lot.base,lot.size,lot.yaw,lot.height,Fixture::Barrier};
        front.size.x+=2*Edge;
        walls.add(front);
    }
    // Garage doors stay shut during a race.
    for (const Garage& garage:Garages)
        walls.add({garage.pad.p+V3{dir(garage.pad.yaw)*Garage::door,0},{Depth,Garage::opening.x},garage.pad.yaw,Garage::opening.y,Fixture::Solid});
    // How far out the line runs on either side.
    std::array<std::vector<float>,2> depths;
    std::array<std::vector<bool>,2> stops,corners;
    int start[2]{};
    // Any other part of the course that passes here keeps its room.
    const auto open=[&](V3 p) {
        const int cx=cellCoord(p.x*8),cy=cellCoord(p.y*8);
        for (int y=cy-1;y<=cy+1;++y) for (int x=cx-1;x<=cx+1;++x)
            if (const auto found=along.find(cellKey(x,y)); found!=along.end()) for (int i:found->second)
                if (const float room=std::min({edge[i],depths[0][i],depths[1][i]})-.3f;
                    std::abs(axis[i].p.z-p.z)<4 && len2(axis[i].p.xy()-p.xy())<room*room) return false;
        return true;
    };
    // How much the course turns between two looks, where that is a corner.
    const auto bend=[&](int a,int b) {
        const float turn=cross(unit(axis[a].tangent.xy()),unit(axis[b].tangent.xy()));
        return std::abs(turn)>Step/40 ? turn : 0.f;
    };
    const auto measure=[&](float side) {
        // Where a corner is tighter than the wider of its two streets the line leaves out the bend, and its two arms meet.
        std::vector<float> rim=edge;
        auto& corner=corners[side>0];
        corner.assign(count,false);
        const auto narrow=[&](int i) {return axis[i].halfWidth<city.roads[axis[i].road].halfWidth-.1f;};
        for (int i=1;i<count;++i) {
            if (bend(i-1,i)*side<=0) continue;
            int low=i,high=i;
            float most=0,wide=0;
            for (int j=i;j<std::min(count,high+5);++j) if (const float more=bend(j-1,j)*side; more>0) {most=std::max(most,more); high=j;}
            i=high;
            while (low>1 && narrow(low-1)) --low;
            while (high+2<count && narrow(high+1)) ++high;
            for (int j=low-1;j<=high+1 && j<count;++j) wide=std::max(wide,edge[j]);
            if (most*wide>Step) for (int j=low;j<=high;++j) {rim[j]=wide; corner[j]=true;}
        }
        // To the first wall, or on to the next one along the course where there is none.
        auto& depth=depths[side>0];
        auto& wall=stops[side>0];
        depth.resize(count);
        wall.resize(count);
        std::vector<const Footprint*> fronts(count);
        for (int i=0;i<count;++i) {
            depth[i]=walls.ahead(axis[i].p,right(unit(axis[i].tangent.xy()))*side,axis[i].halfWidth-.1f,rim[i]+Yard,true,&fronts[i]);
            wall[i]=depth[i]<rim[i]+Yard;
        }
        const std::vector<float> face=depth;
        // A circuit is walked round from a wall, so that its line closes.
        const int first=start[side>0]=course.circuit ? int(std::ranges::find(wall,true)-wall.begin())%count : 0;
        const auto look=[&](int k) {return (first+k+count)%count;};
        for (int k=0;k<count;) {
            if (wall[look(k)]) {++k; continue;}
            int end=k;
            while (end<count && !wall[look(end)]) ++end;
            const bool closed=end<count || course.circuit;
            const float a=k ? depth[look(k-1)] : closed ? depth[look(end)] : rim[0],b=closed ? depth[look(end)] : a;
            for (int j=k;j<end;++j) depth[look(j)]=std::clamp(lerp(a,b,float(j-k+1)/float(end-k+1)),rim[look(j)],rim[look(j)]+Yard);
            k=end;
        }
        // In front of what stands on the footway, and of the corner where a wall begins.
        std::vector<bool> stands(count);
        for (int k=0;k<count;++k) {
            const int i=look(k),before=look(k-1);
            const float far=depth[i]+(wall[i] ? -Clear-Relief : Clear); // What stands behind a wall is no matter.
            if (const float near=walls.ahead(axis[i].p,right(unit(axis[i].tangent.xy()))*side,axis[i].halfWidth-.1f,far,false); near<far && !(corner[i] && bend(before,i)*side>0)) {
                depth[i]=std::min(depth[i],std::max(axis[i].halfWidth+.1f,near));
                for (int way:{1,-1}) for (int d=0;d<=40 && !corner[look(k+way*d)];++d) // Also round the bend beside it.
                    rim[look(k+way*d)]=std::min(rim[look(k+way*d)],depth[i]+Slope*Step*float(d));
            }
            if (wall[i] && (!wall[before] || face[i]<face[before]-Relief)) for (int j=k;j<std::min(k+3,count);++j) {
                depth[look(j)]=std::min(depth[look(j)],face[look(j)]-Lap);
                stands[look(j)]=true;
            }
        }
        // Each arm goes on straight to where they meet.
        for (int low=1;low<count;++low) if (corner[low] && !corner[low-1]) {
            int high=low;
            float turn=0;
            for (;high+1<count && corner[high];++high) turn+=std::max(0.f,bend(high-1,high)*side);
            const float reach=float(high-low)*Step/turn;
            for (const auto& [i,other,way]:{std::tuple{low-1,high,1.f},{high,low-1,-1.f}}) {
                const V2 on=unit(axis[i].tangent.xy()),out=right(on)*side;
                for (float d=Step;d<reach-depth[other]+Clear;d+=Step)
                    depth[i]=std::min(depth[i],std::max(axis[i].halfWidth+.1f,walls.ahead(axis[i].p+V3{on*(way*d),0},out,axis[i].halfWidth-.1f,depth[i]+Clear,false)));
            }
        }
        // It widens slowly and narrows gently, like a funnel. What lies behind a corner takes no room before it.
        const int rounds=course.circuit ? 2*count : count;
        for (int way:{1,-1}) {
            bool inside=false,outside=false;
            for (int k=1;k<rounds;++k) {
                const int i=look(way>0 ? k : rounds-1-k),last=look(way>0 ? k-1 : rounds-k);
                // Along a curved rail it may be as steep as the rail.
                const float gentle=(way>0 ? Widen : Slope)*Step,rail=wall[i] && wall[last] ? 1.2f*(face[i]-face[last]) : 0.f;
                const float limit=depth[last]+(rail<.4f*Step ? std::max(gentle,rail) : gentle);
                const float turn=bend(last,i)*side*float(way);
                inside=turn>0 || (inside && depth[i]>limit);
                outside=turn<0 || (outside && depth[i]>limit);
                const float least=inside ? rim[i] : outside || way>0 ? axis[i].halfWidth+.1f : 0.f;
                depth[i]=std::min(depth[i],std::max(least,limit));
            }
        }
        // On a straight city block, let a solid building take the place of the rail.
        // Return both ends to the same facade so the sidewalk never leads around a barrier.
        const auto frontage=[&](int i) {
            const Road& road=city.roads[axis[i].road];
            return fronts[i] && fronts[i]->height>=2 && !corner[i] && road.deck==Deck::Ground &&
                   (road.kind==Street::Local || road.kind==Street::Avenue);
        };
        const auto joins=[&](int i,int j) {
            return frontage(i) && frontage(j) && axis[i].road==axis[j].road &&
                   len2(fronts[i]->base-fronts[j]->base)<.001f && std::abs(face[i]-face[j])<Relief && !bend(i,j);
        };
        int origin=0;
        if (course.circuit) while (origin<count && joins((origin+count-1)%count,origin)) ++origin;
        for (int k=origin;k<origin+count;) {
            int end=k+1;
            while (end<origin+count && joins((end-1)%count,end%count)) ++end;
            const int in=k%count,out=(end-1)%count;
            const float lead=std::max(2.f,face[in]-depth[in]),tail=std::max(2.f,face[out]-depth[out]);
            if ((end-k-1)*Step>=lead+tail+5.f) for (int j=k;j<end;++j) {
                const int i=j%count;
                const float t=std::min({1.f,(j-k)*Step/lead,(end-1-j)*Step/tail});
                depth[i]=lerp(depth[i],face[i],t);
            }
            k=end;
        }
        // A wall closes the course itself. Barricades in front of it go on until they are flush with it.
        for (int i=0;i<count;++i) stands[i]=stands[i] || !wall[i] || fronts[i]->fixture==Fixture::Barrier || depth[i]<face[i]-Relief;
        for (int way:{1,-1}) for (int k=1;k<rounds;++k) {
            const int i=look(way>0 ? k : rounds-1-k),last=look(way>0 ? k-1 : rounds-k);
            if (stands[last] && depth[i]<face[i]-.5f*Lap) stands[i]=true;
        }
        for (int i=0;i<count;++i) wall[i]=!stands[i];
    };
    std::vector<V3> line;
    std::vector<int> order; // The look that each point of the line belongs to.
    const auto place=[&](float side) {
        const auto& depth=depths[side>0];
        const auto& wall=stops[side>0];
        line.clear();
        order.clear();
        for (int k=0;k<count+(course.circuit ? 1 : 0);++k) {
            const int i=(start[side>0]+k)%count;
            const V2 out=right(unit(axis[i].tangent.xy()))*side;
            const V3 p=axis[i].p+V3{out*depth[i],0};
            if (corners[side>0][i] || (!wall[i] && !open(p))) continue;
            line.push_back(p);
            order.push_back(i);
        }
        // On the inside of a corner the two arms meet and end there, longer or shorter than the course is straight.
        const auto turned=[&](std::size_t k) {
            for (int i=order[k]+1;i<order[k+1];++i) if (corners[side>0][i]) return true;
            return false;
        };
        for (std::size_t i=0;i+2<line.size();++i) for (std::size_t j=i+2;j+1<line.size() && j<i+100;++j) {
            const V2 a=line[i].xy(),u=line[i+1].xy()-a,v=(line[j+1]-line[j]).xy(),w=line[j].xy()-a;
            const float turn=cross(u,v);
            if (std::abs(turn)<1e-6f) continue;
            const float s=cross(w,v)/turn,t=cross(w,u)/turn;
            if (s<0 || (s>1 && (s*len(u)>12 || !turned(i+1))) || t>1 || (t<0 && (t*len(v)<-12 || !turned(j-1)))) continue;
            line[i+1]=lerp(line[i],line[i+1],s);
            if (!wall[order[i]]) order[i+1]=order[i];
            line.erase(line.begin()+std::ptrdiff_t(i+2),line.begin()+std::ptrdiff_t(j+1));
            order.erase(order.begin()+std::ptrdiff_t(i+2),order.begin()+std::ptrdiff_t(j+1));
            break;
        }
        const auto bare=[&](std::size_t i) {
            if (wall[order[i]] && wall[order[i+1]]) return false;
            const V3 a=line[i],b=line[i+1];
            for (float t:{.2f,.5f,.8f}) if (!walls.near(lerp(a,b,t),.15f)) return true;
            return false;
        };
        // Chevrons point along the course where it bends away. Water stands on the roadway of a side street, fences on foot ground.
        const auto pick=[&](std::size_t i) {
            const Hit& mark=axis[order[i]];
            if (std::ranges::any_of(course.turns,[&](const Course::Turn& turn) {return turn.angle*side<0 && std::abs(turn.s-mark.s)<25;}))
                return side>0 ? Leftward : Rightward;
            const Road& road=city.roads[mark.road];
            if (road.deck!=Deck::Ground || road.kind==Street::Express || road.kind==Street::Ramp || road.kind==Street::Ridge) return Block;
            const Hit hit=city.sample(line[i]);
            return hit.valid() && hit.distance<hit.halfWidth && std::abs(hit.groundZ-line[i].z)<1 ? Water : Fence;
        };
        for (std::size_t i=0;i+1<line.size();) {
            if (!bare(i)) {++i; continue;}
            std::size_t end=i+1;
            while (end+1<line.size() && bare(end)) ++end;
            if (len(line[end]-line[i])>.6f) for (std::size_t a=i;a<end;) {
                const Kind kind=pick(a);
                const V2 size=Sizes[kind];
                std::size_t b=a+1;
                const auto straight=[&](std::size_t last) {
                    const V2 way=unit((line[last]-line[a]).xy());
                    for (std::size_t k=a+1;k<last;++k) if (std::abs(cross(way,(line[k]-line[a]).xy()))>.5f*Lap) return false;
                    return true;
                };
                while (b<end && len((line[b+1]-line[a]).xy())<size.x && straight(b+1)) ++b;
                const V3 run=line[b]-line[a];
                // The face lies on the line, flush with the walls beside it.
                const V2 back=right(unit(run.xy()))*side;
                V3 base=(line[a]+line[b])*.5f+V3{back*(.5f*Depth),0};
                if (const float ground=city.driveHeight(base,city.sample(base)); std::abs(ground-base.z)<1) base.z=ground; // Not below a deck.
                course.barricades[cellKey(cellCoord(base.x),cellCoord(base.y))].push_back(
                    {base,{Depth,len(run.xy())},heading(-back),size.y,Fixture::Solid,kind});
                a=b;
            }
            i=end;
        }
    };
    for (float side:{-1.f,1.f}) measure(side);
    for (float side:{-1.f,1.f}) place(side);
}

void barricadeGeometry(Mesh& out,const City& city,std::span<const Footprint> pieces) {
    constexpr Mat concrete{0xa9a79f,.86f,0,0,Surface::Concrete},board{0x14181d,.6f};
    constexpr Mat amber=lit(0xffab1a,2.2f),orange{0xf0561a,.42f},white{0xe6e4dc,.42f},stripe=lit(0xfff1d8,.35f);
    for (const Footprint& piece:pieces) {
        // X points to the course, where the face is. The piece lies on the grade.
        const float half=.5f*piece.size.y-(piece.variant==Fence ? 0.f : .012f);
        const V2 out2=dir(piece.yaw),along=right(out2);
        const auto ground=[&](float y) {
            V3 p=piece.base+V3{along*y,0};
            p.z=city.driveHeight(p,city.sample(p));
            return std::abs(p.z-piece.base.z)<.6f ? p : piece.base+V3{along*y,0};
        };
        const V3 a=ground(-half),b=ground(half),y=unit(b-a);
        const float middle=.5f*piece.size.x-(piece.variant==Fence ? .05f : piece.variant==Water ? .23f : .3f);
        Geo g{out,{(a+b)*.5f+V3{out2*middle,0},V3{out2,0},y,unit(cross(V3{out2,0},y))}};
        // The same outline on both faces, pulled along the piece and closed at its ends.
        const auto extrude=[&](std::span<const V2> outline,const Mat& finish,float low,float high) {
            for (std::size_t i=0;i+1<outline.size();++i) {
                const V2 p=outline[i],q=outline[i+1];
                g.quad({p.x,low,p.y},{p.x,high,p.y},{q.x,high,q.y},{q.x,low,q.y},finish,{(high-low)/3,.5f});
                g.quad({-p.x,high,p.y},{-p.x,low,p.y},{-q.x,low,q.y},{-q.x,high,q.y},finish,{(high-low)/3,.5f});
                g.quad({-p.x,high,p.y},{-q.x,high,q.y},{q.x,high,q.y},{p.x,high,p.y},finish);
                g.quad({p.x,low,p.y},{q.x,low,q.y},{-q.x,low,q.y},{-p.x,low,p.y},finish);
            }
            const V2 top=outline.back();
            g.quad({top.x,low,top.y},{top.x,high,top.y},{-top.x,high,top.y},{-top.x,low,top.y},finish);
        };
        switch (piece.variant) {
        case Water: {
            constexpr std::array<V2,5> outline{{{.23f,-.05f},{.23f,.16f},{.17f,.30f},{.12f,.62f},{.09f,.81f}}};
            const int count=half>1.4f ? 2 : 1;
            for (int i=0;i<count;++i) {
                const float low=lerp(-half,half,float(i)/float(count))+.01f,high=low+2*half/float(count)-.02f;
                extrude(outline,i ? white : orange,low,high);
                g.quad({.155f,low+.12f,.40f},{.155f,high-.12f,.40f},{.137f,high-.12f,.52f},{.137f,low+.12f,.52f},stripe);
            }
            break;
        }
        case Fence: {
            // The two folds of the W-beam meet the collision face. Posts sit behind it.
            constexpr Mat rail=steel(0x515a62,.48f),post=steel(0x353c42,.55f),reflector{0xffc46a,.24f};
            const float h=piece.height,span=.5f*len(b-a);
            const std::array<V2,8> outline{{{.025f,h-.32f},{.05f,h-.28f},{.05f,h-.22f},{.025f,h-.19f},
                                            {.025f,h-.13f},{.05f,h-.10f},{.05f,h-.04f},{.025f,h}}};
            extrude(outline,rail,-span,span);
            g.quad({-.025f,-span,h-.32f},{-.025f,span,h-.32f},{.025f,span,h-.32f},{.025f,-span,h-.32f},rail);
            const int count=span>1.f ? 2 : 1;
            for (int i=0;i<count;++i) {
                const float at=lerp(-span,span,(i+.5f)/count);
                g.box({-.125f,at,.5f*(h-.06f)},{.15f,std::min(.11f,2*span),h-.06f},post);
            }
            if (span>1.f)
                g.quad({.031f,-.08f,h-.185f},{.031f,.08f,h-.185f},{.031f,.08f,h-.135f},{.031f,-.08f,h-.135f},reflector);
            break;
        }
        default: {
            constexpr std::array<V2,4> outline{{{.30f,-.12f},{.30f,.08f},{.165f,.33f},{.11f,1.07f}}};
            extrude(outline,concrete,-half,half);
            if (piece.variant==Block) break;
            const auto face=[&](float at,float z,float lift) {return V3{lerp(.165f,.11f,(z-.33f)/.74f)+lift,at,z};};
            g.quad(face(-half+.05f,.42f,.012f),face(half-.05f,.42f,.012f),face(half-.05f,1,.012f),face(-half+.05f,1,.012f),board);
            // Seen from the course, the left is toward positive Y.
            const float way=piece.variant==Leftward ? 1.f : -1.f;
            const int count=std::max(1,int(2*half/1.1f));
            for (int i=0;i<count;++i) {
                const float tip=way*.42f+lerp(-half,half,(float(i)+.5f)/float(count)),width=way*.3f,back=way*.3f;
                for (float end:{.94f,.48f}) {
                    const V3 p=face(tip-back-width,end,.02f),q=face(tip-back,end,.02f),r=face(tip,.71f,.02f),s=face(tip-width,.71f,.02f);
                    if ((end>.71f)==(way>0)) g.quad(p,s,r,q,amber);
                    else g.quad(p,q,r,s,amber);
                }
            }
        }
        }
    }
}

} // namespace night
