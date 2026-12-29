#include "NSPlanting.h"
#include "NSBayCourse.h"
#include "NSWestside.h"

// The open land west of the water: the cruise and yacht harbour on the West Quay
// coast with its avenues, fairground and park, and the woods, gardens and yards
// outside the streets.
namespace night {
namespace {
using namespace westside;

constexpr Mat Pearl{0xdfe3e4,.38f,.06f,.05f};
constexpr Mat Teak{0xb08a62,.62f};
constexpr Mat Slate=steel(0x35424d,.45f);
constexpr Mat Zinc{0x8d9aa2,.42f,.58f,0,Surface::Metal};
constexpr Mat Plinth{0x8b8d89,.62f,0,0,Surface::Concrete};
constexpr Mat Flags{0xa7a093,.66f,0,0,Surface::Concrete};
constexpr Mat Gravel{0xa3937a,.8f,0,0,Surface::Concrete};
constexpr Mat Tarmac{0x868b92,.48f,0,0,Surface::Asphalt};
constexpr Mat Warm=lit(0xffc27a,2.6f);
constexpr Mat Cyan=lit(0x62dcff,2.6f);
constexpr Mat Rose=lit(0xff4f8b,2.8f);

bool owns(const Cell& cell,V2 p) {return cellCoord(p.x)==cell.x && cellCoord(p.y)==cell.y;}

bool meadow(V2 p) {
    return std::any_of(Meadows.begin(),Meadows.end(),[p](const Field& f) {
        return p.x>=f.lo.x && p.x<f.hi.x && p.y>=f.lo.y && p.y<f.hi.y;
    });
}

bool underDeck(const City& city,V2 p) {
    const auto near=city.nearby.find(cellKey(cellCoord(p.x),cellCoord(p.y)));
    return near!=city.nearby.end() && std::any_of(near->second.begin(),near->second.end(),[&](Span span) {
        const Road& road=city.roads[span.road];
        const V2 a=road.path[span.segment].xy(),d=road.path[span.segment+1].xy()-a;
        return road.deck==Deck::Viaduct && len(p-a-d*sat(dot(p-a,d)/len2(d)))<road.halfWidth+3;
    });
}

// The sea wall runs straight from the ferry basin to the rocks. X points out to
// sea, Y south along the coping, from the middle of the first berth.
const Frame Harbour=pose({-780.339f,1500,0},std::atan2(40.f,1180.f));

// Whether a point lies within `margin` of a lane other than its own, or on its own lane
// around the next bend.
bool onLane(V2 p,float margin,std::size_t own=Lanes.size(),int segment=0) {
    for (std::size_t k=0;k<Lanes.size();++k) {
        const Lane& lane=Lanes[k];
        for (int i=1;i<lane.count;++i) {
            if (k==own && (!segment || i==segment)) continue;
            const V2 a=lane.path[i-1],d=lane.path[i]-a;
            const float reach=lane.half+(k==own ? -.6f : margin);
            if (len2(p-a-d*sat(dot(p-a,d)/len2(d)))<reach*reach) return true;
        }
    }
    return false;
}

// Whether anything of a run from a to b, half as wide as `half`, can reach the cell.
bool near(const Cell& cell,V2 a,V2 b,float half) {
    const V2 middle=cellCenter(cell.x,cell.y),reach{CellSize*.5f+half,CellSize*.5f+half};
    return std::min(a.x,b.x)<middle.x+reach.x && std::max(a.x,b.x)>middle.x-reach.x &&
           std::min(a.y,b.y)<middle.y+reach.y && std::max(a.y,b.y)>middle.y-reach.y;
}

// Pave the lanes and paint their edges on the quay, one owner cell per short panel. The
// edge strips break where another lane crosses, so every junction stays open.
void lanes(Geo g,const Cell& cell,int detail) {
    constexpr Mat ink{0xd9d4c2,.5f,0,.06f,Surface::Marking};
    const Mat strip=lit(0xffb765,1.9f);
    for (std::size_t k=0;k<Lanes.size();++k) {
        const Lane& lane=Lanes[k];
        const float lift=Shelf+.010f+.0004f*float(k),edge=lane.half+lane.verge;
        for (int i=1;i+1<lane.count;++i) {
            // Round off the outside of every sharp bend.
            const V2 at=lane.path[i];
            if (!owns(cell,at) || dot(unit(at-lane.path[i-1]),unit(lane.path[i+1]-at))>.97f) continue;
            for (int j=0;j<12;++j)
                g.tri({at,lift-.0002f},{at+dir(j*Tau/12)*lane.half,lift-.0002f},{at+dir((j+1)*Tau/12)*lane.half,lift-.0002f},Tarmac);
        }
        for (int i=1;i<lane.count;++i) {
            const V2 a=lane.path[i-1],b=lane.path[i],axis=unit(b-a),side=right(axis);
            if (!near(cell,a,b,edge)) continue;
            const float length=len(b-a);
            const int n=std::max(1,int(std::ceil(length/20)));
            for (int j=0;j<n;++j) {
                const float s=length*j/n,e=length*(j+1)/n;
                const V2 mid=a+axis*((s+e)*.5f);
                if (!owns(cell,mid)) continue;
                const auto at=[&](float along,float across,float z) {return V3{a+axis*along+side*across,z};};
                // Lap the first and the last panel under the next bend.
                const float from=j ? s : s-(i>1 ? lane.half*.4f : 0),to=j<n-1 ? e : e+(i+1<lane.count ? lane.half*.4f : 0);
                g.quad(at(from,-lane.half,lift),at(to,-lane.half,lift),at(to,lane.half,lift),at(from,lane.half,lift),
                       Tarmac,{(to-from)/5,lane.half*.4f},{std::fmod(s/5,1.f),0});
                if (lane.verge && !meadow(mid)) g.quad(at(from,-edge,Shelf+.005f),at(to,-edge,Shelf+.005f),at(to,edge,Shelf+.005f),at(from,edge,Shelf+.005f),
                                       Flags,{(to-from)/4,edge*.5f},{std::fmod(s/4,1.f),0});
                if (detail==2) continue;
                for (float t=s;t<e-1;t+=5) for (float y:{-1.f,1.f}) {
                    const float stop=std::min(e,t+5),line=y*(lane.half-.34f);
                    const V2 p=at((t+stop)*.5f,line,0).xy();
                    if (onLane(p,.5f,k,i) || len2(p-Circus)<26*26 || (meadow(p) && launchRoom(p,4))) continue;
                    g.quad(at(t,line-.08f,lift+.007f),at(stop,line-.08f,lift+.007f),at(stop,line+.08f,lift+.007f),at(t,line+.08f,lift+.007f),ink,{.1f,1});
                    // Flush light strips outside the paint guide drivers between the halls.
                    if (int(t-s)%10<5)
                        g.quad(at(t+1.4f,y*(lane.half+.22f)-.05f,lift+.009f),at(t+3.6f,y*(lane.half+.22f)-.05f,lift+.009f),
                               at(t+3.6f,y*(lane.half+.22f)+.05f,lift+.009f),at(t+1.4f,y*(lane.half+.22f)+.05f,lift+.009f),strip);
                }
            }
        }
    }
}

constexpr RGB Crowns[]{0x5d8a55,0x7f9a4c,0x4a7a68,0xa3914a,0x8f5d3f};

// Lamps, trees and planted benches take turns along both verges.
void verges(Geo world,const City& city,const Cell& cell,int detail) {
    for (std::size_t k=0;k<Lanes.size();++k) {
        const Lane& lane=Lanes[k];
        if (!lane.verge) continue;
        for (int i=1;i<lane.count;++i) {
            const V2 a=lane.path[i-1],b=lane.path[i],axis=unit(b-a);
            if (!near(cell,a,b,lane.half+lane.verge)) continue;
            const float length=len(b-a);
            const int n=std::max(1,int(length/(k<12 ? 12 : 16)));
            for (int j=0;j<n;++j) for (int hand=0;hand<2;++hand) {
                const V2 p=a+axis*((j+.5f)*length/n)+right(axis)*((hand ? 1 : -1)*(lane.half+lane.verge*.4f));
                // Quay Boulevard has its own furniture, and the halls open straight onto the lane.
                if (!owns(cell,p) || std::abs(p.x+1493)<53 || onLane(p,2.4f,k) || len2(p-Circus)<CircusRadius*CircusRadius || launchRoom(p,3)) continue;
                if (underDeck(city,p) || (meadow(p) && onLane(p,2.4f,k,i))) continue;
                const V3 berth=Harbour.point({0,0,0});
                if (dot(p-berth.xy(),Harbour.x.xy())>-56 && std::abs(dot(p-berth.xy(),Harbour.y.xy())+30)<96) continue;
                Rng rng{siteSeed(p)};
                Geo g=world.local({p,Shelf},heading(axis)+(hand ? 0 : Pi));
                if ((j+hand)%2==0) quayLamp(g,detail);
                else if ((j+hand)%8==3) gardenBench(g,Zone::WestQuay,rng,detail);
                else {
                    const float h=rng.range(6.6f,9.f);
                    const RGB leaf=Crowns[rng.index(3)];
                    parkTree(g,h,rng,detail,leaf,false,Crown(k%3)); // Every lane has its own kind.
                }
            }
        }
    }
}

} // namespace

void hull(Geo g,std::span<const Rib> ribs,float keel,Mat paint,Mat deck,int parts) {
    // Bend the lines between the ribs without a bulge anywhere: a flat piece stays flat.
    std::vector<Rib> fair{ribs.front()};
    const auto bend=[&](std::size_t i,float t,float Rib::*line) {
        const auto slope=[&](std::size_t k) {return (ribs[k+1].*line-ribs[k].*line)/(ribs[k+1].x-ribs[k].x);};
        const auto tangent=[&](std::size_t k) {
            if (k==0) return slope(0);
            if (k+1==ribs.size()) return slope(k-1);
            const float a=slope(k-1),b=slope(k);
            return a*b<=0 ? 0.f : 2*a*b/(a+b);
        };
        const float run=ribs[i+1].x-ribs[i].x, u=t*t*(3-2*t);
        return lerp(ribs[i].*line,ribs[i+1].*line,u)+run*(tangent(i)*t*(1-t)*(1-t)-tangent(i+1)*t*t*(1-t));
    };
    for (std::size_t i=0;i+1<ribs.size();++i) for (int k=1;k<=parts;++k) {
        const float t=float(k)/float(parts);
        fair.push_back({lerp(ribs[i].x,ribs[i+1].x,t),bend(i,t,&Rib::low),bend(i,t,&Rib::high),bend(i,t,&Rib::top)});
    }
    const std::size_t last=fair.size()-1;
    for (float side:{-1.f,1.f}) {
        const auto foot=[&](std::size_t i) {return V3{fair[i].x,side*fair[i].low,keel};};
        const auto rail=[&](std::size_t i) {return V3{fair[i].x,side*fair[i].high,fair[i].top};};
        const auto face=[&](std::size_t i) {return unit(cross(foot(i+1)-foot(i),rail(i)-foot(i))*-side);};
        for (std::size_t i=0;i<last;++i) {
            // Neighbours share their light unless they meet at a real corner.
            const V3 here=face(i);
            const auto soft=[&](std::size_t k) {const V3 n=face(k); return dot(n,here)>.8f ? unit(n+here) : here;};
            const V3 a=i ? soft(i-1) : here,b=i+1<last ? soft(i+1) : here;
            const float run=(fair[i+1].x-fair[i].x)/4;
            const auto k=g.vertex(foot(i),a,{0,0},paint);
            g.vertex(foot(i+1),b,{run,0},paint);
            g.vertex(rail(i+1),b,{run,fair[i].top/4},paint);
            g.vertex(rail(i),a,{0,fair[i].top/4},paint);
            if (side<0) {g.face(k,k+1,k+2); g.face(k,k+2,k+3);}
            else {g.face(k+1,k,k+3); g.face(k+1,k+3,k+2);}
        }
    }
    for (std::size_t i=0;i<last;++i) {
        const Rib &a=fair[i],&b=fair[i+1];
        g.quad({a.x,-a.high,a.top},{b.x,-b.high,b.top},{b.x,b.high,b.top},{a.x,a.high,a.top},deck);
    }
    const Rib& s=ribs.front();
    g.quad({s.x,s.low,keel},{s.x,-s.low,keel},{s.x,-s.high,s.top},{s.x,s.high,s.top},paint,{s.high/2,s.top/4});
}

namespace {

constexpr Mat White{0xeceeea,.34f,.05f,.2f}; // Floodlit from the quay.

// Cabins on a ship: balcony fronts in white with a lit storey behind each, below an open deck.
void cabins(Geo g,float stern,float bow,float half,float low,int decks,Mat window,int detail) {
    constexpr float storey=2.75f,nose=7,shoulder=.52f;
    const float top=low+storey*decks,mid=(stern+bow)*.5f,length=bow-stern;
    const std::array<V2,6> plan{{{stern,-half},{bow,-half},{bow+nose,-half*shoulder},{bow+nose,half*shoulder},{bow,half},{stern,half}}};
    for (std::size_t i=0;i<plan.size();++i) {
        const V2 a=plan[i],b=plan[(i+1)%plan.size()];
        const float bays=std::max(1.f,std::round(len(b-a)/2.9f));
        if (detail<2) g.quad({a,low},{b,low},{b,top},{a,top},window,{bays/16,-decks/12.f},{0,decks/12.f});
        else {
            // From far away the storeys are bright lines on a white wall.
            g.quad({a,low},{b,low},{b,top},{a,top},White);
            const V2 out=-right(unit(b-a))*.12f;
            for (int k=0;k<decks;++k) {
                const float z=low+storey*k+1.3f;
                g.quad({a+out,z},{b+out,z},{b+out,z+1},{a+out,z+1},lit(window.color,.75f));
            }
        }
    }
    g.quad({stern,-half,top},{bow,-half,top},{bow,half,top},{stern,half,top},Teak,{length/4,half/2});
    g.quad({bow,-half,top},{bow+nose,-half*shoulder,top},{bow+nose,half*shoulder,top},{bow,half,top},Teak);
    if (detail==2) return;
    for (int i=0;i<=decks;++i) {
        const float z=low+storey*i+(i<decks ? .48f : .25f),h=i<decks ? 1.15f : .7f;
        for (float side:{-1.f,1.f}) {
            g.box({mid,side*(half+.34f),z},{length+.4f,.72f,h},White);
            g.beam({bow,side*(half+.1f),z},{bow+nose,side*(half*shoulder+.1f),z},.5f,h,White);
        }
        g.box({bow+nose+.1f,0,z},{.5f,2*half*shoulder,h},White);
        g.box({stern-.2f,0,z},{.5f,2*half,h},White);
    }
    if (detail) return;
    // White party walls divide the balconies.
    for (float x=stern+5.8f;x<bow;x+=5.8f) for (float side:{-1.f,1.f}) g.box({x,side*(half+.3f),(low+top)*.5f},{.16f,.66f,top-low},White);
}

// A liner of 184 m. X points to the bow, the origin floats amidships.
void liner(Geo g,RGB livery,int detail) {
    constexpr std::array<Rib,8> ribs{{{-92,9.5f,12.6f,11},{-84,11.5f,13.5f,11},{-60,13.2f,14,11},{40,13.2f,14,11},
                                      {62,10.5f,13.2f,11.7f},{78,5.5f,9.8f,12.9f},{88,1.4f,4.6f,14},{92,.2f,.4f,14.6f}}};
    constexpr float keel=-.8f,line=3.4f;
    const Mat paint{livery,.27f,.22f};
    // The livery stops at a sharp line above the water.
    std::array<Rib,8> wet=ribs,dry=ribs;
    for (std::size_t i=0;i<ribs.size();++i) {
        const float half=lerp(ribs[i].low,ribs[i].high,(line-keel)/(ribs[i].top-keel));
        wet[i].high=dry[i].low=half;
        wet[i].top=line;
    }
    const int parts=detail==2 ? 1 : detail ? 2 : 5;
    hull(g,wet,keel,paint,paint,parts);
    hull(g,dry,line,White,Teak,parts);
    Mat window{0xffdcae,.3f,.16f,1.1f,Surface::FacadeA};
    window.shelter=std::uint8_t(Cover::Plaster);
    cabins(g,-84,56,13.2f,11,4,window,detail);
    cabins(g,-80,45,11.6f,22,3,window,detail);
    cabins(g,-70,30,9.4f,30.25f,1,{0xbfe9ff,.24f,.2f,1.5f,Surface::FacadeB},detail);
    // The bridge spans the full beam. Its wings overhang the quay.
    g.box({50,0,23.7f},{6,30,2.7f},glass(0x274a5e));
    g.box({49.8f,0,25.2f},{7.4f,30.6f,.36f},White);
    // A raked funnel in the livery with one bright band.
    const std::array<Rib,2> funnel{{{-54,4.6f,3.2f,45},{-39,5.2f,2.4f,47}}},band{{{-54.1f,4.15f,3.75f,41.6f},{-38.9f,4.35f,3.65f,42.4f}}};
    hull(g,funnel,33,paint,Slate);
    hull(g,band,38.6f,lit(0xffa347,1.5f),Slate);
    g.box({22,0,38},{1.1f,1.1f,10},White);
    g.box({22,0,43.4f},{.5f,.5f,.6f},lit(0xff4135,7));
    // One bright line under the rail follows the sheer to the stem.
    for (std::size_t i=1;i<ribs.size();++i) for (float side:{-1.f,1.f}) {
        const auto rail=[&](const Rib& r,float t) {return V3{r.x,side*(lerp(r.low,r.high,t)+.07f),lerp(keel,r.top,t)};};
        V3 a=rail(ribs[i-1],.86f),b=rail(ribs[i],.86f),c=rail(ribs[i],.9f),d=rail(ribs[i-1],.9f);
        if (side<0) g.quad(a,b,c,d,Cyan);
        else g.quad(b,a,d,c,Cyan);
    }
    const auto sheet=[&](float x,float y,V2 size,float z,Mat m) {
        const V2 h=size*.5f;
        g.quad({x-h.x,y-h.y,z},{x+h.x,y-h.y,z},{x+h.x,y+h.y,z},{x-h.x,y+h.y,z},m);
    };
    const Mat pool{0x2bc4d6,.1f,.2f,1.5f,Surface::Water};
    sheet(-8,0,{22,6.8f},33.42f,pool);
    if (detail==2) return;
    // The open deck: a pool under a cinema screen, a slide, a ball court and hot tubs.
    g.box({-8,0,33.1f},{26,9,.5f},White);
    sheet(-8,0,{22,6.8f},33.43f,pool);
    g.poster({-37.6f,0,38.4f},{0,-1,0},3,11,6.2f,3.2f);
    g.box({-38.1f,0,38.4f},{.7f,11.6f,6.8f},Slate);
    sheet(-62.5f,0,{11,15},33.04f,{0x2f7f6a,.7f});
    for (float x:{-67.6f,-62.5f,-57.4f}) sheet(x,0,{.18f,14.4f},33.06f,Pearl);
    for (float y:{-7.1f,7.1f}) sheet(-62.5f,y,{10.4f,.18f},33.06f,Pearl);
    for (float x:{10.f,16.f}) for (float side:{-1.f,1.f}) g.tube({x,side*4.6f,33},{x,side*4.6f,33.6f},1.8f,White,detail ? 6 : 10);
    for (float x:{10.f,16.f}) for (float side:{-1.f,1.f}) sheet(x,side*4.6f,{2.2f,2.2f},33.63f,pool);
    const int turns=detail ? 9 : 18;
    for (int i=0;i<turns;++i) {
        const auto bend=[&](int k) {const float a=2.4f*Tau*k/turns;return V3{-27+3.4f*std::cos(a),3.2f*std::sin(a),43.4f-9.4f*k/turns};};
        g.tube(bend(i),bend(i+1),.75f,i%2 ? lit(0xff4f8b,1.2f) : lit(0xffb347,1.2f),6,false);
    }
    g.box({-27,0,38.2f},{.7f,.7f,10.4f},White);
    // The landing circle on the foredeck.
    for (int i=0;i<16;++i) {
        const auto rim=[&](int k,float r) {return V3{V2{69,0}+dir(k*Tau/16)*r,12.9f};};
        g.quad(rim(i,5.2f),rim(i,5.7f),rim(i+1,5.7f),rim(i+1,5.2f),Pearl);
    }
    for (float side:{-1.f,1.f}) {
        g.quad({-22,side*9.3f,33},{6,side*9.3f,33},{6,side*9.3f,34.7f},{-22,side*9.3f,34.7f},glass(0x4b7f92));
        // Lifeboats hang from the promenade deck.
        for (int i=0;i<9;++i) {
            const float x=-66+13*i;
            lifeboat(g.local({x,side*14.35f,12.1f}),detail);
            if (!detail) for (float d:{-3.1f,3.1f}) {
                g.beam({x+d,side*13.2f,11.7f},{x+d,side*13.9f,15.1f},.24f,.24f,White);
                g.beam({x+d,side*13.9f,15.1f},{x+d,side*14.5f,15.2f},.2f,.2f,White);
                g.beam({x+d,side*14.4f,15.1f},{x+d,side*14.4f,14.2f},.05f,.05f,Slate);
            }
        }
        if (detail) continue;
        for (int i=0;i<13;++i) for (int row=0;row<2;++row) sheet(-19.4f+1.9f*i,side*(5.3f+2*row),{.7f,1.7f},33.4f,i%3 ? White : Mat{0x2f86a8,.7f});
        for (int row=0;row<2;++row) for (int i=0;i<36;++i) {
            const float x=-78+4*i,z=4.6f+2.6f*row,t=(z+.8f)/11.8f,y=side*(lerp(13.2f,14.f,t)+.05f);
            if (x<-60 || x>40 || (i*7+row*3)%11==0) continue;
            const V3 u{-side*.46f,0,0},v{0,side*.03f,.38f};
            g.quad(V3{x,y,z}-u-v,V3{x,y,z}+u-v,V3{x,y,z}+u+v,V3{x,y,z}-u+v,lit(0xffd9a0,1.5f));
        }
        // Lines ashore, over the quay side only.
        if (side>0) for (float x:{-88.f,-70.f,64.f,82.f}) g.beam({x,8,10.4f},{x+(x<0 ? -8.f : 8.f),18.6f,Shelf+.5f},.12f,.12f,{0xc9bf9f,.8f});
    }
    // Festoon lights from the stem over mast and funnel to the stern.
    constexpr std::array<V3,5> stays{{{91,0,15},{22,0,43},{-46,0,46.6f},{-84,0,23},{-91,0,12}}};
    for (std::size_t i=1;i<stays.size();++i) {
        const int n=detail ? 6 : 16;
        for (int j=0;j<n;++j) {
            const float t=(j+.5f)/n;
            const V3 p=lerp(stays[i-1],stays[i],t)-Up*(8*t*(1-t));
            g.box(p,{.5f,.5f,.34f},j%3 ? Warm : Rose);
        }
    }
}

// One of three terminal halls under a rolling roof. X faces the ship across the quay.
void terminal(Geo g,const Cell& cell,int gate,int detail) {
    constexpr float depth=32,length=54,floor=Shelf,eaves=18.4f;
    if (g.mesh.layout) {
        g.fixture({depth,length},14,{0,0,floor});
        for (float x:{17.6f,31.4f}) g.fixture({.9f,.9f},6.6f,{x,0,floor});
        return;
    }
    const Mat glow{0xffd3a0,.26f,.2f,1.9f,Surface::FacadeB};
    const Mat hall{0x9ed6ea,.2f,.3f,1.1f,Surface::FacadeB};
    const V2 h{depth*.5f,length*.5f};
    const auto roof=[&](float y) {return eaves+4.6f*std::sin(Pi*(y+h.y)/length)*(gate==1 ? 1.25f : 1.f);};
    for (int i=0;i<4;++i) {
        Geo side=g.local({},i*Pi*.5f);
        const float out=i%2 ? h.y : h.x,half=i%2 ? h.x : h.y;
        side.quad({out,-half,floor},{out,half,floor},{out,half,12},{out,-half,12},hall,{half/30,-.075f},{0,.3f});
        side.quad({out,-half,13},{out,half,13},{out,half,eaves},{out,-half,eaves},glow,{half/30,-.05f},{0,.55f});
        side.box({out+.25f,0,12.5f},{.9f,2*half+1.4f,1},Zinc);
        side.box({out+.2f,0,floor+.35f},{.5f,2*half+.8f,.7f},Plinth);
    }
    // The gable glass follows the same curve as the roof.
    const int strips=detail==2 ? 4 : detail ? 8 : 14;
    for (int i=0;i<strips;++i) {
        const float a=lerp(-h.y-3,h.y+3,float(i)/strips),b=lerp(-h.y-3,h.y+3,float(i+1)/strips);
        const float za=roof(clamp(a,-h.y,h.y)),zb=roof(clamp(b,-h.y,h.y)),l=-h.x-4.5f,r=h.x+7;
        g.quad({l,a,za+.5f},{r,a,za+.5f},{r,b,zb+.5f},{l,b,zb+.5f},Zinc,{(r-l)/2.4f,(b-a)/2.4f});
        g.quad({l,b,zb},{r,b,zb},{r,a,za},{l,a,za},{0xf3c48c,.6f,0,.62f});
        for (float x:{l,r}) {
            const Mat edge=x<0 ? Warm : Cyan;
            if (x<0) g.quad({x,b,zb-.1f},{x,a,za-.1f},{x,a,za+.55f},{x,b,zb+.55f},edge);
            else g.quad({x,a,za-.1f},{x,b,zb-.1f},{x,b,zb+.55f},{x,a,za+.55f},edge);
        }
        const float u=std::max(a,-h.y),v=std::min(b,h.y);
        if (u>=v) continue;
        g.quad({h.x,u,eaves},{h.x,v,eaves},{h.x,v,roof(v)},{h.x,u,roof(u)},glow,{.1f,-.06f},{0,.2f});
        g.quad({-h.x,v,eaves},{-h.x,u,eaves},{-h.x,u,roof(u)},{-h.x,v,roof(v)},glow,{.1f,-.06f},{0,.2f});
    }
    for (float y:{-h.y-3,h.y+3}) g.box({1.25f,y,eaves+.2f},{depth+11.5f,.3f,.9f},Zinc);
    // A glazed boarding bridge over the quay lane.
    g.box({24.5f,0,14.2f},{17.4f,3.4f,.35f},Zinc);
    g.box({24.5f,0,12.4f},{17.4f,3.4f,.4f},Zinc);
    for (float side:{-1.f,1.f}) {
        const float y=1.6f*side;
        V3 a{15.8f,y,12.6f},b{33.2f,y,12.6f};
        if (side>0) std::swap(a,b);
        g.quad(a,b,b+Up*1.5f,a+Up*1.5f,lit(0xbfeaff,1.3f));
    }
    for (float x:{17.6f,31.4f}) g.box({x,0,(floor+12.4f)*.5f},{.9f,.9f,12.4f-floor},Zinc);
    if (detail==2) return;
    constexpr std::array<std::string_view,3> names{"PACIFIC GATE","WEST QUAY CRUISES","ISLAND GATE"};
    const std::string_view name=names[std::size_t(gate)];
    g.text({-h.x-1.1f,0,15.7f},{0,1,0},Up,name,3.1f,Warm,.8f);
    g.text({h.x+1.1f,0,15.7f},{0,-1,0},Up,name,2.5f,Cyan,.8f);
    // Doors, columns and the lit arrivals hall on the street side.
    Geo street=g.local({-h.x,0,0},Pi);
    for (int i=-4;i<=4;++i) {
        const float y=5.9f*i;
        if (!detail) {
            street.interior({.12f,y,floor+2.5f},{0,-1,0},std::array{14,3,9,8}[std::size_t((i+4)%4)],5,4.4f,2.6f);
            street.box({1.7f,y+2.95f,floor+3.1f},{.5f,.5f,6.2f},Zinc);
        }
    }
    street.box({1.6f,0,12.1f},{4.6f,length*.8f,.35f},Zinc);
    street.quad({-.4f,-length*.38f,11.9f},{-.4f,length*.38f,11.9f},{3.6f,length*.38f,11.9f},{3.6f,-length*.38f,11.9f},lit(0xffcf96,1.2f));
    if (owns(cell,g.frame.origin.xy()) && !detail)
        for (float side:{-1.f,1.f}) street.box({4.6f,side*8,floor+.45f},{1.2f,9,.9f},Plinth);
}

} // namespace

void yacht(Geo g,Rng rng,int detail) {
    const float length=rng.range(7,15),beam=length*rng.range(.26f,.32f),half=beam*.5f,l=length*.5f;
    const bool sail=rng.value()<.55f;
    const RGB paints[]{0xe6e8e6,0xe6e8e6,0x1d3550,0xc9d4d8,0x7f2730,0x20444a};
    const Mat paint{paints[rng.index(6)],.25f,.12f};
    const float rail=.09f*length+.35f;
    if (g.mesh.layout) {
        // A metre of each reaches below the water. The bow narrows, so two boxes follow the outline.
        g.fixture({1.45f*l,.94f*beam},rail+(sail ? 1.6f : 2.3f),{-.275f*l,0,-1});
        g.fixture({.5f*l,.6f*beam},rail+1.1f,{.7f*l,0,-1});
        if (sail) {
            Rng after=rng; // The mast's own draw follows the one for the window.
            after.next();
            g.fixture({.4f,.4f},length*after.range(1.12f,1.3f)+1,{.1f*l,0,-1});
        }
        return;
    }
    const std::array<Rib,4> ribs{{{-l,half*.72f,half*.86f,rail*.86f},{0,half*.86f,half,rail*.92f},
                                  {l*.58f,half*.5f,half*.74f,rail*1.06f},{l,.04f,.07f,rail*1.24f}}};
    hull(g,detail==2 ? std::span<const Rib>(ribs).last<2>() : std::span<const Rib>(ribs),-.25f,paint,Teak,detail ? 1 : 4);
    if (detail==2) {
        g.box({-l*.35f,0,rail*.5f},{length*.65f,beam,rail},paint);
        if (sail) g.quad({.1f*l,0,rail},{.1f*l+.16f,0,rail},{.1f*l+.16f,0,length*1.2f},{.1f*l,0,length*1.2f},Pearl);
        return;
    }
    const float house=sail ? .62f : 1.35f;
    g.box({-.08f*l,0,rail+house*.5f},{length*.42f,beam*.62f,house},Pearl);
    const Mat pane=rng.index(3) ? glass(0x20404f) : lit(0xffcf8e,1.5f);
    for (float side:{-1.f,1.f}) {
        const float y=side*(beam*.31f+.02f);
        V3 a{-.42f*l,y,rail+house*.42f},b{.26f*l,y,rail+house*.42f};
        if (side>0) std::swap(a,b);
        g.quad(a,b,b+Up*(house*.38f),a+Up*(house*.38f),pane);
    }
    if (sail) {
        const float mast=length*rng.range(1.12f,1.3f),x=.1f*l;
        g.beam({x,0,rail},{x,0,mast},.13f,.13f,Pearl);
        g.beam({x,0,rail+1.7f},{x-.86f*l,0,rail+1.6f},.3f,.3f,{0x31587a,.7f});
        if (!detail) {
            g.beam({x,0,mast},{l*.96f,0,rail*1.2f},.03f,.03f,Zinc);
            g.beam({x,0,mast},{-l*.97f,0,rail},.03f,.03f,Zinc);
            for (float side:{-1.f,1.f}) g.beam({x,side*half*.7f,mast*.62f},{x,0,mast*.62f},.05f,.05f,Zinc);
        }
        g.box({x,0,mast+.1f},{.16f,.16f,.2f},lit(0xfff1cf,4));
    } else {
        g.box({-.12f*l,0,rail+house+.5f},{length*.24f,beam*.5f,.16f},Pearl);
        g.quad({.26f*l,-beam*.3f,rail+house*.4f},{.26f*l,beam*.3f,rail+house*.4f},
               {.16f*l,beam*.26f,rail+house+.45f},{.16f*l,-beam*.26f,rail+house+.45f},glass(0x2a4a59));
        if (!detail) for (float side:{-1.f,1.f}) g.beam({-.2f*l,side*beam*.24f,rail+house},{-.26f*l,side*beam*.24f,rail+house+.5f},.08f,.08f,Zinc);
    }
}

namespace {

constexpr int Pontoons=6;
constexpr float PontoonPitch=44,FirstPontoon=132;

// Floating pontoons with finger berths, a gangway down from the quay and a lit rail.
void pontoon(Geo g,int detail) {
    constexpr float reach=50,deck=.62f;
    const bool drawn=!g.mesh.layout;
    if (!drawn) {
        g.fixture({44,3},deck+1,{28,0,-1});
        g.fixture({6.5f,2.2f},4.1f,{8.7f,0,-1}); // Below the low end of the gangway.
        for (float side:{-1.f,1.f}) g.fixture({.5f,.5f},4.3f,{reach-.6f,side*2.4f,-1});
    }
    if (drawn) g.box({28,0,deck*.5f-.1f},{44,3,deck+.2f},Teak);
    if (drawn) g.beam({-1.2f,0,Shelf+.05f},{12,0,deck+.1f},2.2f,.18f,Zinc);
    Rng rng{siteSeed(g.frame.origin.xy())};
    for (int i=0;i<6;++i) for (float side:{-1.f,1.f}) {
        const float x=13+7.2f*i;
        Rng berth{rng.next()};
        if (!drawn) g.fixture({.9f,9.4f},deck+1,{x+3.6f,side*6.2f,-1});
        else if (detail<2) g.box({x+3.6f,side*6.2f,deck*.5f-.1f},{.9f,9.4f,deck},Teak);
        if (berth.value()>.84f) continue;
        yacht(g.local({x+berth.range(-.3f,.3f),side*10.2f,0},side*Pi*.5f*(berth.index(4) ? 1.f : -1.f)),berth,detail);
    }
    if (!drawn) return;
    if (detail==2) {
        g.box({28,0,deck+.12f},{44,.2f,.12f},Warm);
        return;
    }
    for (int i=0;i<7;++i) for (float side:{-1.f,1.f}) {
        const V3 p{8+7.f*i,side*1.35f,deck+.32f};
        g.box(p,{.16f,.16f,.62f},Slate);
        g.box(p+Up*.37f,{.2f,.2f,.14f},i%3==2 ? Cyan : Warm);
    }
    for (float side:{-1.f,1.f}) {
        g.beam({-1.2f,side*1.05f,Shelf+1.1f},{12,side*1.05f,deck+1.1f},.07f,.07f,Zinc);
        g.tube({reach-.6f,side*2.4f,-.5f},{reach-.6f,side*2.4f,3.2f},.24f,Zinc,6);
        g.box({reach-.6f,side*2.4f,3.3f},{.4f,.4f,.2f},Warm);
    }
}

// The aquarium: a faceted glass dome, lit from the tanks inside.
constexpr V3 Aquarium{-936,1777,Shelf};
constexpr float DomeRadius=27;

void aquarium(Geo g,int detail) {
    if (g.mesh.layout) {
        for (int i=0;i<4;++i) g.local({},i*Pi*.25f).fixture({DomeRadius*1.85f,DomeRadius*.77f},17);
        g.fixture({11,13},6,{DomeRadius+3,0,0});
        return;
    }
    const int sides=detail==2 ? 10 : 20,rings=detail==2 ? 3 : 6;
    const auto shell=[&](int ring,int side,float grow) {
        const float t=float(ring)/rings*Pi*.5f;
        const V2 d=dir((side+.5f*(ring%2))*Tau/sides);
        return V3{d*((DomeRadius+grow)*std::cos(t)),1.8f+(21+grow)*std::sin(t)};
    };
    g.cone({},Up*1.9f,DomeRadius+1.1f,DomeRadius+.6f,Plinth,detail==2 ? 10 : 30,false);
    // Alternate rings turn by half a pane, so the shell folds into triangles.
    Rng rng{0x4151u};
    for (int j=0;j<rings;++j) for (int i=0;i<sides;++i) {
        const auto pane=[&] {
            return Mat{mixColor(0x0f5f86,0x39d3cc,rng.value()),.12f,.35f,rng.range(.35f,1.25f)};
        };
        const int k=i+j%2;
        const V3 a=shell(j,i,0),b=shell(j,i+1,0),c=shell(j+1,k,0),d=shell(j+1,k+1,0);
        g.tri(a,b,c,pane());
        if (j<rings-1) g.tri(b,d,c,pane());
        if (detail) continue;
        const V3 u=shell(j,i,.12f),v=shell(j,i+1,.12f),w=shell(j+1,k,.12f);
        g.beam(u,v,.26f,.22f,Pearl);
        g.beam(u,w,.26f,.22f,Pearl);
        g.beam(v,w,.26f,.22f,Pearl);
    }
    // The entrance hall faces the terminal lane.
    g.box({DomeRadius+3,0,3},{11,13,6},Zinc);
    g.box({DomeRadius+8.6f,0,2.6f},{.2f,10.6f,4.4f},lit(0x9fe9ff,1.5f));
    if (detail<2) g.text({DomeRadius+8.8f,0,6.9f},{0,-1,0},Up,"AQUARIUM",2.1f,Cyan,.8f);
    g.box({DomeRadius+8.4f,0,5.6f},{.6f,13.4f,.3f},Cyan);
    // Paved ways in from the water and from Harbour Avenue, edged with light.
    const auto way=[&](Geo at,float from,float to,float half) {
        at.quad({from,-half,.006f},{to,-half,.006f},{to,half,.006f},{from,half,.006f},Flags,{(to-from)/4,half*.5f});
        if (detail<2) for (float side:{-half,half}) at.quad({from,side-.09f,.012f},{to,side-.09f,.012f},{to,side+.09f,.012f},{from,side+.09f,.012f},Cyan);
    };
    way(g,DomeRadius+8.7f,79,6.6f);
    way(g.local({},-Pi*.5f),DomeRadius+1.2f,65,4);
}

// The fairground at the south end of the quay: the big wheel, a coaster, a carousel and stalls.
constexpr V3 BigWheel{-1046,1990,Shelf};
constexpr float WheelRadius=33,WheelHub=39,WheelYaw=.5f;

void bigWheel(Geo g,int detail) {
    if (g.mesh.layout) {
        g.fixture({15,24},1.5f);
        for (float x:{-1.f,1.f}) for (float y:{-1.f,1.f}) g.fixture({1.6f,1.6f},9,{4.4f*x,13.5f*y,0});
        return;
    }
    const V3 hub{0,0,WheelHub};
    g.box({0,0,.75f},{15,24,1.5f},Plinth);
    g.box({0,0,1.62f},{15.2f,24.2f,.16f},Rose);
    for (float x:{-1.f,1.f}) for (float y:{-1.f,1.f}) g.beam({4.4f*x,13.5f*y,0},hub+V3{2.6f*x,0,0},1.1f,1.1f,White);
    g.tube(hub-V3{3.4f,0,0},hub+V3{3.4f,0,0},1.7f,White,detail ? 6 : 12);
    for (float x:{-3.5f,3.5f}) g.box(hub+V3{x,0,0},{.2f,1.9f,1.9f},Cyan);
}

// The rim, the spokes and the cabins, which stay level as they go round.
void wheelRim(Geo g,float turn,int detail) {
    const V3 hub{0,0,WheelHub};
    constexpr int seats=24;
    const auto rim=[&](int k,float r) {const V2 d=dir(turn+k*Tau/seats)*r;return hub+V3{0,d.x,d.y};};
    for (float x:{-1.5f,1.5f}) for (int i=0;i<seats;++i) {
        const V3 off{x,0,0};
        g.beam(rim(i,WheelRadius)+off,rim(i+1,WheelRadius)+off,.42f,.42f,i%2 ? Rose : lit(0x8d6bff,2.6f));
        if (detail<2 && i%(detail+1)==0) g.beam(hub+off,rim(i,WheelRadius)+off,.12f,.12f,i%4>1 ? lit(0x62dcff,1.1f) : lit(0xff4f8b,1.1f));
    }
    for (int i=0;i<seats;++i) {
        const V3 p=rim(i,WheelRadius+.2f)-Up*1.9f;
        g.box(p,{2.5f,2.3f,2},detail ? lit(0xffd9a4,1.2f) : glass(0x2d5668));
        if (detail) continue;
        g.box(p+Up*1.1f,{2.6f,2.4f,.3f},White);
        g.box(p-Up*1.05f,{2.5f,2.3f,.2f},lit(0xffd9a4,2));
    }
}

constexpr V3 Coaster{-1118,2106,Shelf};
constexpr float CoasterCrest=33.5f;
struct Rail {V3 p,x,up;float when;}; // `when` is the second at which the front of the train comes by.

// Station, lift hill, drop, loop and two runs home, sampled about every 2.4 m.
const std::vector<Rail>& coasterTrack() {
    static const std::vector<Rail> track=[] {
        constexpr V3 loop{56,-16,14.6f};
        constexpr float radius=10.8f;
        std::vector<V3> knots{{26,20,3.6f},{6,20,3.6f},{-14,20,3.6f},{-35,18.6f,4.2f},{-50,10,6},{-55,-4,9},{-48,-16,13},{-32,-21,19.5f},
                              {-12,-22,27},{4,-22,32.5f},{14,-21.5f,CoasterCrest},{24,-21,29},{34,-20,17},{44,-18,6.4f}};
        const auto first=knots.size();
        for (int i=0;i<=8;++i) {
            const float a=Tau*i/8;
            knots.push_back(loop+V3{radius*std::sin(a),5*a/Tau,-radius*std::cos(a)});
        }
        const auto last=knots.size()-1;
        for (V3 p:{V3{69,-8,5},V3{77,1,8},V3{76,12,11.5f},V3{65,18.4f,12.5f},V3{51,15.5f,10.5f},V3{37,12,13},V3{21,9.5f,8},V3{5,7.5f,4.4f},V3{-11,5.5f,8.4f},
                   V3{-26,1.6f,9.6f},V3{-35,-5.5f,8},V3{-28,-13,6},V3{-13,-13,4.6f},V3{3,-9.5f,7.4f},V3{19,-6,5},V3{36,-2.5f,4.2f},V3{52,2.5f,5},V3{61,11,4.6f},V3{56,19,3.8f},V3{42,20,3.6f}})
            knots.push_back(p);
        std::vector<Rail> out;
        const auto n=knots.size();
        for (std::size_t i=0;i<n;++i) {
            const V3 a=knots[(i+n-1)%n],b=knots[i],c=knots[(i+1)%n],d=knots[(i+2)%n];
            const int steps=std::max(2,int(std::lround(len(c-b)/2.4f)));
            for (int j=0;j<steps;++j) {
                const float t=float(j)/steps;
                const V3 p=(b*2+(c-a)*t+(a*2-b*5+c*4-d)*(t*t)+(b*3-a-c*3+d)*(t*t*t))*.5f;
                // Inside the loop the riders' heads point to its middle.
                out.push_back({p,{},i>=first && i<last ? unit(V3{loop.x-p.x,0,loop.z-p.z}) : V3{},0});
            }
        }
        const auto count=out.size();
        for (std::size_t i=0;i<count;++i) out[i].x=unit(out[(i+1)%count].p-out[(i+count-1)%count].p);
        float clock=0;
        for (std::size_t i=0;i<count;++i) {
            Rail& r=out[i];
            const V3 bend=out[(i+1)%count].x-out[(i+count-1)%count].x;
            const float fall=2*9.81f*(CoasterCrest-r.p.z);
            if (len2(r.up)==0) r.up=Up*9.81f+V3{bend.xy()*(fall*.55f/4.8f),0};
            r.up=unit(r.up-r.x*dot(r.up,r.x));
            r.when=clock;
            const bool lift=i<std::size_t(count/3) && r.x.z>-.05f && r.p.x<16;
            const float speed=lift ? 4.5f : std::max(5.f,std::sqrt(fall)*.86f);
            clock+=len(out[(i+1)%count].p-r.p)/(r.p.z<3.7f ? 3.4f : speed);
        }
        out.push_back(out.front());
        out.back().when=clock;
        return out;
    }();
    return track;
}

// A square bar along the track, offset across and above it.
void trackBar(Geo g,const Rail& a,const Rail& b,float across,float rise,float width,float height,Mat m,bool flat=false) {
    const auto at=[&](const Rail& r,float y,float z) {return r.p+cross(r.up,r.x)*(across+y)+r.up*(rise+z);};
    const float w=width*.5f,h=height*.5f;
    constexpr V2 ring[]{{-1,-1},{1,-1},{1,1},{-1,1}};
    for (int i=0;i<4;++i) {
        if (flat && i%2) continue;
        const V2 p=ring[i],q=ring[(i+1)%4];
        g.quad(at(a,p.x*w,p.y*h),at(a,q.x*w,q.y*h),at(b,q.x*w,q.y*h),at(b,p.x*w,p.y*h),m);
    }
}

void coaster(Geo g,const Cell& cell,int detail) {
    const auto& track=coasterTrack();
    const std::size_t n=track.size()-1,step=detail==2 ? 3 : detail ? 2 : 1;
    const Mat glow=lit(0xff4f8b,1.5f);
    for (std::size_t i=0;i<n;i+=step) {
        const Rail &a=track[i],&b=track[std::min(i+step,n)];
        if (!owns(cell,g.frame.point(a.p).xy())) continue;
        // Posts stand where nothing passes underneath and the riders are upright.
        if (i%(4*step)==0 && a.p.z>3.7f && a.up.z>.55f) {
            const bool free=std::none_of(track.begin(),track.end(),[&](const Rail& r) {return r.p.z<a.p.z-1.5f && len2((r.p-a.p).xy())<4;});
            const V3 foot{a.p.xy(),0};
            if (free && !g.fixture({.6f,.6f},std::min(a.p.z,6.f),foot)) g.beam(foot,a.p-a.up*.7f,.46f,.46f,White);
        }
        if (g.mesh.layout) continue;
        trackBar(g,a,b,0,-.55f,detail==2 ? .9f : .5f,detail==2 ? .9f : .4f,glow);
        if (detail==2) continue;
        for (float side:{-1.f,1.f}) trackBar(g,a,b,side*.62f,0,.16f,.18f,White,detail>0);
        if (detail) continue;
        const V3 y=cross(a.up,a.x)*.62f,x=a.x*.12f,low=a.p-a.up*.1f;
        g.quad(low-y-x,low-y+x,low+y+x,low+y-x,Zinc);
    }
    if (!owns(cell,g.frame.point({6,20,0}).xy())) return;
    Geo station=g.local({6,20,0});
    station.fixture({40,2.6f},3,{0,-2.6f,0});
    if (station.fixture({40,2.6f},3,{0,2.6f,0})) return;
    for (float side:{-1.f,1.f}) {
        station.box({0,side*2.6f,1.5f},{40,2.6f,3},Plinth);
        station.box({0,side*1.34f,3.02f},{40,.12f,.1f},Cyan);
        if (detail<2) for (float x=-18;x<=18;x+=9) station.box({x,side*3.6f,4.9f},{.24f,.24f,4},White);
    }
    for (float side:{-1.f,1.f}) {
        const float x=-21*side;
        station.quad({x,-side*4.6f,6.6f},{-x,-side*4.6f,6.6f},{-x,0,8.4f},{x,0,8.4f},{0x7a4fa3,.5f,.2f,.35f});
    }
    station.quad({21,-4.6f,6.58f},{-21,-4.6f,6.58f},{-21,4.6f,6.58f},{21,4.6f,6.58f},lit(0xffd9a4,.9f));
    if (detail<2) for (float side:{-1.f,1.f}) station.text({0,side*4.7f,9.4f},{side,0,0},Up,"TIDEBREAKER",2.6f,Cyan,.8f);
}

void coasterTrain(Geo g,double time,int detail) {
    const auto& track=coasterTrack();
    const float period=track.back().when;
    const float front=float(std::fmod(time,double(period)));
    // Cars follow at fixed distances, so step back along the samples rather than in time.
    std::size_t i=std::size_t(std::upper_bound(track.begin(),track.end(),front,[](float t,const Rail& r) {return t<r.when;})-track.begin())-1;
    float t=(front-track[i].when)/std::max(.001f,track[i+1].when-track[i].when);
    for (int car=0;car<6;++car) {
        const Rail &a=track[i],&b=track[i+1];
        const V3 x=unit(lerp(a.x,b.x,t)),up=unit(lerp(a.up,b.up,t)),y=cross(up,x);
        Geo body{g.mesh,g.frame.compose({lerp(a.p,b.p,t)+up*.2f,x,y,up})};
        body.box({0,0,.42f},{2.3f,1.3f,.7f},car%2 ? lacquer(0xff5a2e) : lacquer(0xffb52e));
        body.box({0,0,.82f},{2.32f,1.34f,.09f},Warm);
        if (!detail) for (float s:{-.5f,.6f}) for (float side:{-.32f,.32f}) body.ellipsoid({s,side,1.2f},{.17f,.17f,.42f},{Crowns[(car*4+int(s>0)*2+int(side>0))%5],.8f},5,3);
        float back=2.55f;
        while (back>0) {
            const float span=len(track[i+1].p-track[i].p),here=t*span;
            if (here>=back) {t-=back/span;break;}
            back-=here;
            i=i ? i-1 : track.size()-2;
            t=1;
        }
    }
}

constexpr V3 Carousel{-1088,2030,Shelf};
void carousel(Geo g,int detail) {
    g.local({},Pi*.25f).fixture({9.8f,9.8f},4.4f);
    if (g.fixture({9.8f,9.8f},4.4f)) return;
    constexpr int sides=16;
    g.cone({},Up*.5f,6.2f,5.9f,Plinth,sides);
    g.cone(Up*.5f,Up*5,.9f,.9f,lit(0xffcf8a,1.1f),8,false);
    for (int i=0;i<sides;++i) {
        const V3 a{dir(i*Tau/sides)*6.6f,4.7f},b{dir((i+1)*Tau/sides)*6.6f,4.7f};
        g.tri(a,b,{0,0,7.4f},i%2 ? Mat{0xf4efe2,.6f,0,.25f} : Mat{0xd8354f,.6f,0,.25f});
        g.quad(a-Up*.7f,b-Up*.7f,b,a,i%2 ? Warm : Rose);
        if (detail<2) g.quad(b,a,{0,0,4.75f},{0,0,4.75f},lit(0xffd9a4,.8f));
    }
    g.box({0,0,7.7f},{.5f,.5f,.8f},Rose);
}
void horses(Geo g,double time) {
    const float turn=float(std::fmod(time*.42,double(Tau)));
    constexpr RGB coats[]{0xf4efe2,0x8a5a3c,0x2b2f38,0xd8b27a};
    for (int i=0;i<12;++i) {
        const float a=turn+i*Tau/12,z=1.7f+.28f*std::sin(turn*6+i*2.1f);
        Geo ride=g.local({dir(a)*(i%2 ? 5.f : 3.7f),0},a+Pi*.5f);
        ride.box({0,0,2.6f},{.07f,.07f,4.2f},Warm);
        const Mat coat{coats[i%4],.4f,0,.1f};
        ride.box({0,0,z},{1.25f,.34f,.46f},coat);
        ride.box({.68f,0,z+.42f},{.3f,.22f,.62f},coat);
        ride.box({0,0,z+.25f},{.42f,.4f,.1f},Rose);
    }
}

// A stall under a striped awning. The counter faces +X.
void stall(Geo g,std::uint32_t seed,int detail) {
    for (int i=0;i<2+int(seed>>10)%2;++i) person(g.local({3.1f+.5f*(i%2),-1.1f+1.2f*i,0},Pi+.4f*(i-1)),mixBits(seed+unsigned(i)));
    if (g.fixture({2.8f,4.2f},2.9f)) return;
    constexpr RGB stripes[]{0xd8354f,0x1f8f8a,0xe59a2c,0x5a4bb0};
    constexpr std::string_view goods[]{"NOODLES","COCOA","PRIZES","CRAB ROLLS","DUMPLINGS","SORBET","RECORDS","TEA"};
    const Mat cloth{stripes[seed%4],.8f,0,.18f};
    g.box({-.2f,0,1.3f},{2.2f,4,2.6f},{0x394650,.6f});
    g.box({1.15f,0,.55f},{.5f,4.1f,1.1f},Teak);
    g.quad({.92f,-1.8f,1.15f},{.92f,1.8f,1.15f},{.92f,1.8f,2.4f},{.92f,-1.8f,2.4f},lit(0xffd9a4,1.7f));
    for (int i=0;i<7;++i) {
        const float y=-2.1f+.6f*i;
        const Mat m=i%2 ? Mat{0xf4efe2,.8f,0,.18f} : cloth;
        g.quad({2.2f,y,2.35f},{2.2f,y+.6f,2.35f},{-1.4f,y+.6f,3},{-1.4f,y,3},m);
        if (detail<2) g.quad({2.2f,y,2.1f},{2.2f,y+.6f,2.1f},{2.2f,y+.6f,2.35f},{2.2f,y,2.35f},m);
    }
    if (detail==2) return;
    g.text({1.1f,0,3.25f},{0,-1,0},Up,goods[(seed>>4)%8],.62f,(seed>>8)%2 ? Cyan : Warm);
    lightPool(g.local({2.6f,0,0}),4.6f,0xffcf96,.3f,10);
}

// Under the bypass its pillars wear bands of light. A night market fills four of the bays
// between them, stalls back to back.
constexpr V3 NightMarket{-1245,1350,Shelf};

void nightMarket(Geo g,const Cell& cell,int detail) {
    constexpr float bay=38;
    const auto own=[&](V2 p) {return owns(cell,g.frame.point({p,0}).xy());};
    const bool drawn=!g.mesh.fixturesOnly();
    for (int k=-6;k<=2;++k) {
        const float x=bay*k;
        if (drawn && own({x,0})) {
            const RGB glow=k%2 ? 0xff4f8b : 0x62dcff;
            for (float z:{3.4f,3.9f,6.9f}) g.box({x,0,z},{2.2f,4.5f,.16f},lit(glow,3));
            if (detail<2) lightPool(g.local({x,0,0}),13,glow,.3f,14);
        }
        if (k<-2 || k==2) continue;
        for (int i=0;i<5;++i) for (float side:{-1.f,1.f}) {
            const V2 p{x+7+6.f*i,side*1.55f};
            const std::uint32_t seed=siteSeed(g.frame.point({p,0}).xy());
            // Cars can cross in the middle of every other bay.
            if (own(p) && seed%6 && !(i==2 && k%2)) stall(g.local({p,0},side*Pi*.5f),seed,detail);
        }
        if (!drawn || detail==2 || !own({x+bay*.5f,0})) continue;
        for (float side:{-1.f,1.f}) {
            constexpr int lanterns=12;
            const auto line=[&](int i) {const float u=float(i)/lanterns;return V3{x+1.2f+u*(bay-2.4f),side*3.4f,6.6f-4.8f*u*(1-u)};};
            for (int i=0;i<lanterns;++i) {
                g.beam(line(i),line(i+1),.04f,.04f,Slate);
                if (i) g.box(line(i)-Up*.32f,{.38f,.38f,.46f},i%3 ? Warm : Rose);
            }
        }
    }
    for (float side:{-1.f,1.f}) if (drawn && own({side*(2*bay+1.4f),0})) {
        Geo sign=g.local({side*(2*bay+1.4f),0,5.4f},side>0 ? 0 : Pi);
        sign.box({},{.4f,8.4f,1.7f},Slate);
        sign.text({.23f,0,0},{0,-1,0},Up,"NIGHT MARKET",1.05f,Rose,.62f);
    }
}

// Twin pylons and a lit beam over the way in from Quay Boulevard.
void gate(Geo g,int detail) {
    for (float side:{-1.f,1.f}) {
        if (g.fixture({2.2f,2.2f},14,{0,side*13.2f,0})) continue;
        g.box({0,side*13.2f,7},{2.2f,2.2f,14},Slate);
        for (float x:{-1.12f,1.12f}) g.box({x,side*13.2f,7.4f},{.06f,.5f,12.4f},Cyan);
        g.box({0,side*13.2f,14.3f},{2.6f,2.6f,.5f},Warm);
    }
    if (g.mesh.layout) return;
    g.box({0,0,11},{1.2f,24.4f,2.8f},Slate);
    for (float z:{9.5f,12.5f}) g.box({0,0,z},{1.3f,24.4f,.14f},Warm);
    if (detail==2) return;
    for (float side:{-1.f,1.f}) g.text({side*.64f,0,11},{0,-side,0},Up,"WEST QUAY HARBOUR",1.9f,Warm,.62f);
}

// Rings of light in the crossing, with pylons that mark the start of the boulevard's long straight.
void circus(Geo g,int detail) {
    for (float deg:{40.f,62.f,84.f,152.f,220.f,242.f,264.f,332.f}) {
        Geo post=g.local({dir(radians(deg))*31.f,0},radians(deg));
        if (post.fixture({1.2f,1.2f},9)) continue;
        post.cone({},Up*9,.85f,.34f,White,4,false);
        post.box({0,0,9.2f},{.7f,.7f,.5f},Rose);
        if (detail<2) for (float y:{-1.f,1.f}) post.beam({-.62f,.62f*y,.4f},{-.26f,.26f*y,8.8f},.09f,.09f,Rose);
    }
    if (g.mesh.layout) return;
    const int sides=detail==2 ? 24 : 60;
    for (int i=0;i<sides;++i) for (V2 band:{V2{23.4f,23.8f},V2{24.6f,25.6f}}) {
        const V2 a=dir(i*Tau/sides),b=dir((i+1)*Tau/sides);
        const float z=.030f;
        g.quad({a*band.x,z},{a*band.y,z},{b*band.y,z},{b*band.x,z},band.x<24 ? Cyan : Mat{0xd9d4c2,.5f,0,.1f,Surface::Marking});
    }
}

// Convex ground cover, cut at the cell's edges and shaded square by square.
template<class Finish> void cover(Geo g,const Cell& cell,std::span<const V2> outline,float lift,float square,Finish finish) {
    const V2 lo{cell.x*CellSize,cell.y*CellSize};
    const int n=int(CellSize/square);
    std::vector<V2> shape,cut;
    for (int j=0;j<n;++j) for (int i=0;i<n;++i) {
        shape.assign(outline.begin(),outline.end());
        const V2 a=lo+V2{i*square,j*square};
        for (int side=0;side<4 && !shape.empty();++side) {
            const V2 out=dir(side*Pi*.5f);
            const float edge=side==0 ? a.x+square : side==1 ? a.y+square : side==2 ? -a.x : -a.y;
            cut.clear();
            V2 p=shape.back();
            for (V2 q:shape) {
                const float u=edge-dot(p,out),v=edge-dot(q,out);
                if (u*v<0) cut.push_back(lerp(p,q,u/(u-v)));
                if (v>=0) cut.push_back(q);
                p=q;
            }
            shape.swap(cut);
        }
        if (shape.size()<3) continue;
        const auto first=std::uint32_t(g.mesh.vertices.size());
        for (std::size_t k=0;k<shape.size();++k) {
            const V2 p=shape[k];
            g.vertex({p,Shelf+lift},Up,(p-lo)*(4*TurfGrain),finish(p));
            if (k>1) g.face(first,first+std::uint32_t(k)-1,first+std::uint32_t(k));
        }
    }
}

// Drives and walks through the park, curved ones as chords.
const std::vector<std::vector<V2>>& walks() {
    static const std::vector<std::vector<V2>> paths=[] {
        const auto curve=[](std::initializer_list<V2> knots) {
            std::vector<V2> out;
            const V2* k=knots.begin();
            const int n=int(knots.size());
            for (int i=0;i+1<n;++i) for (int j=0;j<8;++j) {
                const V2 a=k[std::max(0,i-1)],b=k[i],c=k[i+1],d=k[std::min(n-1,i+2)];
                const float t=j/8.f;
                out.push_back((b*2+(c-a)*t+(a*2-b*5+c*4-d)*(t*t)+(b*3-a-c*3+d)*(t*t*t))*.5f);
            }
            out.push_back(k[n-1]);
            return out;
        };
        std::vector<V2> ring;
        for (int i=0;i<=40;++i) {const V2 d=dir(i*Tau/40);ring.push_back(Lake+V2{d.x*(LakeSize.x+11),d.y*(LakeSize.y+11)});}
        return std::vector<std::vector<V2>>{ring,
            curve({{-1246,1900},{-1252,1965},{-1246,2028}}),
            curve({{-1317,2076},{-1352,2104},{-1392,2120},{-1440,2112},{-1500,2070},{-1540,2060}}),
            curve({{-1175,2076},{-1150,2050},{-1118,2040},{-1062,2042},{-1000,2036},{-930,2050},{-860,2058},{-813,2066}}),
            curve({{-1246,2124},{-1236,2160},{-1206,2190},{-1160,2216},{-1140,2229}}),
            curve({{-816,2064},{-900,2106},{-1040,2181},{-1140,2229},{-1260,2293},{-1400,2368},{-1465,2396},{-1530,2392},{-1542,2300},{-1520,2200},{-1470,2150},{-1440,2112}}),
            curve({{-1090,1900},{-1100,1940},{-1118,1980},{-1118,2040}}),
            curve({{-1392,1900},{-1410,1960},{-1392,2030},{-1392,2120}})};
    }();
    return paths;
}
constexpr float WalkHalf=2.5f;

void park(Geo g,const Cell& cell,int detail) {
    if (g.mesh.layout) {
        // A kerb keeps cars out of the lake. The boat slip is the way out for one that fell in.
        constexpr int sides=28;
        for (int i=1;i<sides;++i) {
            const auto rim=[&](int k) {const V2 d=dir(k*Tau/sides);return Lake+V2{d.x*LakeSize.x,d.y*LakeSize.y};};
            const V2 a=rim(i),b=rim(i+1),mid=(a+b)*.5f;
            if (owns(cell,mid)) g.local({mid,Shelf},heading(b-a)).fixture({len(b-a)+.6f,.9f},.5f);
        }
        return;
    }
    for (const auto& path:walks()) for (std::size_t i=1;i<path.size();++i) {
        const V2 a=path[i-1],b=path[i],mid=(a+b)*.5f;
        if (!owns(cell,mid)) continue;
        const auto edge=[&](std::size_t k) {
            const V2 back=path[k ? k-1 : k],ahead=path[std::min(k+1,path.size()-1)];
            return right(unit(ahead-back));
        };
        const V2 u=edge(i-1),v=edge(i);
        const float z=Shelf+.014f;
        g.quad({a-u*WalkHalf,z},{b-v*WalkHalf,z},{b+v*WalkHalf,z},{a+u*WalkHalf,z},Gravel,{len(b-a)/4,1.2f});
        if (detail==2) continue;
        for (float side:{-1.f,1.f}) {
            const float r=side*(WalkHalf+.1f);
            g.quad({a+u*(r-.09f),z+.004f},{b+v*(r-.09f),z+.004f},{b+v*(r+.09f),z+.004f},{a+u*(r+.09f),z+.004f},Plinth);
            // Low lights take turns along the edges.
            if (int(i)%2==(side>0)) {
                const V3 p{mid+u*(side*(WalkHalf+.5f)),Shelf};
                g.box(p+Up*.2f,{.16f,.16f,.42f},Slate);
                g.box(p+Up*.45f,{.2f,.2f,.14f},Warm);
                Geo spot=g.local(p);
                lightPool(spot,2.6f,0xffc98c,.26f,8);
            }
        }
    }
    if (!owns(cell,Lake)) return;
    const int sides=detail==2 ? 20 : 56;
    const auto rim=[&](int k,float grow,float z) {const V2 d=dir(k*Tau/sides);return V3{Lake+V2{d.x*(LakeSize.x+grow),d.y*(LakeSize.y+grow)},Shelf+z};};
    constexpr Mat water{0x16384a,.08f,.1f,0,Surface::Water};
    for (int i=0;i<sides;++i) {
        g.tri({Lake,Shelf+.09f},rim(i,-.4f,.09f),rim(i+1,-.4f,.09f),water);
        if (detail<2 && i<2) {
            g.quad(rim(i,-4,.1f),rim(i,1.5f,.02f),rim(i+1,1.5f,.02f),rim(i+1,-4,.1f),Teak);
            continue;
        }
        g.quad(rim(i,-.4f,.5f),rim(i,.5f,.5f),rim(i+1,.5f,.5f),rim(i+1,-.4f,.5f),Plinth);
        g.quad(rim(i,.5f,0),rim(i+1,.5f,0),rim(i+1,.5f,.5f),rim(i,.5f,.5f),Plinth);
        g.quad(rim(i+1,-.4f,.05f),rim(i,-.4f,.05f),rim(i,-.4f,.5f),rim(i+1,-.4f,.5f),lit(0x4fd6ff,1.4f));
    }
    // Fountains in a line, lit from below.
    for (int i=-2;i<=2;++i) {
        const V3 p{Lake+V2{15.f*i,0},Shelf+.1f};
        const float h=9.f-2.2f*std::abs(i);
        const Geo jet{g.mesh,pose(p,float(i))};
        const auto spout=[](float body,float opacity) {return torn(0xd4f0ff,3.6f,opacity,body,3.6f);};
        // Up in the middle, over the top and down around it, thinner all the way.
        sleeve(jet,std::array<std::pair<V2,Mat>,4>{{{{.12f,0},spout(1,.95f)},{{.20f,.5f*h},spout(.95f,.9f)},{{.34f,.85f*h},spout(.75f,.8f)},{{.40f,h},spout(.3f,.7f)}}},detail==2 ? 5 : 8,{2,.22f});
        sleeve(jet,std::array<std::pair<V2,Mat>,5>{{{{.18f,.90f*h},spout(.5f,.8f)},{{.60f,.97f*h},spout(.72f,.7f)},{{1.05f,.80f*h},spout(.55f,.6f)},{{1.45f,.45f*h},spout(.40f,.5f)},{{1.70f,.03f*h},spout(.24f,.4f)}}},detail==2 ? 6 : 12,{4,.22f});
        if (detail<2) {
            const auto foam=[](float body) {return torn(0xd4f0ff,3.4f,.75f,body,-1.7f);};
            sleeve(jet,std::array<std::pair<V2,Mat>,3>{{{{.1f,.012f},foam(.9f)},{{1.6f,.012f},foam(.7f)},{{3.1f,.012f},foam(0)}}},12,{5,.5f});
        }
        if (detail<2) lightPool({g.mesh,pose(p,0)},8,0x8fe4ff,.5f,14);
    }
}

// A mast with floodlights, +X towards the field.
void floodmast(Geo g,int detail) {
    if (g.fixture({1.2f,1.2f},26)) return;
    g.cone({},Up*24,.44f,.2f,Zinc,detail==2 ? 3 : 8,false);
    g.box({.1f,0,25.2f},{.3f,6.6f,3.3f},Slate);
    if (detail==2) return facePanel(g,{.27f,0,25.2f},6,2.6f,lit(0xeaf4ff,4));
    for (int j=0;j<3;++j) for (int i=0;i<5;++i) facePanel(g,{.27f,(i-2)*1.24f,24.2f+j},.96f,.74f,lit(0xf2f8ff,7));
}

// The grandstand looks towards +X. The roof leans out over the rows.
void grandstand(Geo g,int detail) {
    constexpr float length=64;
    g.roof({0,0,9.6f},{11,length,1.6f});
    if (g.fixture({10.4f,length},4.6f)) return;
    const int rows=detail==2 ? 1 : 8;
    for (int i=0;i<rows;++i) {
        if (detail==2) {
            g.quad({5.2f,-length*.5f,.7f},{5.2f,length*.5f,.7f},{-4.4f,length*.5f,4.6f},{-4.4f,-length*.5f,4.6f},{0x3b6f8e,.6f});
            break;
        }
        const float x=4.6f-1.2f*i,h=.6f+.5f*i;
        g.box({x,0,h*.5f},{1.2f,length,h},Plinth);
        for (int k=0;k<4;++k) g.box({x-.25f,(k-1.5f)*15.8f,h+.22f},{.5f,14.4f,.44f},{(i+k)%3 ? 0x2f7fa8u : 0xe0e4e2u,.5f});
    }
    g.box({-4.9f,0,4.6f},{.4f,length,9.2f},Slate);
    g.quad({6.4f,-length*.5f,10.9f},{6.4f,length*.5f,10.9f},{-5.2f,length*.5f,9.3f},{-5.2f,-length*.5f,9.3f},Pearl);
    g.quad({-5.2f,-length*.5f,9.2f},{-5.2f,length*.5f,9.2f},{6.4f,length*.5f,10.8f},{6.4f,-length*.5f,10.8f},{0x8fa3ad,.6f,0,.16f});
    facePanel(g,{6.45f,0,10.7f},length,.5f,Cyan);
    if (detail<2) for (int i=0;i<7;++i) g.beam({-4.6f,(i-3)*10.4f,9},{5.6f,(i-3)*10.4f,10.5f},.22f,.3f,Zinc);
    g.text({-5.13f,0,6.4f},{0,1,0},Up,"HARBOUR ATHLETIC",3.f,Warm,.62f);
}

// An athletics ground beside the western expressway: eight lanes around a floodlit pitch.
// X runs along the pitch, the grandstand is at -Y.
constexpr V3 Athletics{-3058,1400,Shelf};
constexpr float HalfStraight=42.2f,InnerBend=36.5f,TrackWidth=9.8f;

bool onTrack(V2 p) {
    const V2 d{std::max(0.f,std::abs(p.y-Athletics.y)-HalfStraight),p.x-Athletics.x};
    const float r=len(d);
    return r<InnerBend+TrackWidth+.3f && (r>InnerBend-.3f || (std::abs(p.y-Athletics.y)<51 && std::abs(d.y)<33));
}

void athletics(Geo g,const Cell& cell,int detail) {
    const auto own=[&](V2 p) {return owns(cell,g.frame.point({p,0}).xy());};
    for (float x:{-58.f,58.f}) for (float y:{-49.5f,49.2f})
        if (own({x,y})) floodmast(g.local({x,y,0},heading(V2{-x*.55f,-y})),detail);
    if (own({0,-54})) grandstand(g.local({0,-54,0},Pi*.5f),detail);
    const float board=-HalfStraight-InnerBend-TrackWidth-4;
    if (own({board,0})) {
        Geo sign=g.local({board,0,0});
        bool down=false;
        for (float y:{-5.f,5.f}) down|=sign.fixture({.5f,.5f},9,{0,y,0});
        if (!down) {
            for (float y:{-5.f,5.f}) sign.box({0,y,3},{.4f,.4f,6},Zinc);
            sign.box({0,0,7},{.5f,14,4.6f},Slate);
            sign.text({.27f,0,8.1f},{0,-1,0},Up,"WEST QUAY  2:1  KILN",1.25f,Warm,.62f);
            sign.text({.27f,0,6.2f},{0,-1,0},Up,"78:24",1.9f,Rose,.62f);
        }
    }
    for (float x:{-50.f,50.f}) for (float y:{-3.7f,3.7f}) if (own({x,y})) {
        if (g.local({x,y,0}).fixture({.16f,.16f},2.5f) || detail==2) continue;
        g.box({x,y,1.25f},{.12f,.12f,2.5f},Pearl);
        g.box({x,y*.5f,2.5f},{.12f,3.8f,.12f},Pearl);
        g.beam({x,y,2.45f},{x+std::copysign(2.f,x),y,.05f},.06f,.06f,Pearl);
    }
    if (g.mesh.fixturesOnly()) return;
    // Walk around the ring once: along one side, through a bend, back and through the other.
    struct Step {float x,turn;};
    const int bend=detail==2 ? 6 : 14,run=detail==2 ? 1 : 4;
    std::vector<Step> ring;
    for (float side:{1.f,-1.f}) {
        for (int i=0;i<=run;++i) ring.push_back({side*HalfStraight*(2.f*i/run-1),side*Pi*.5f});
        for (int i=1;i<bend;++i) ring.push_back({side*HalfStraight,side*Pi*.5f-Pi*i/bend});
    }
    ring.push_back(ring.front());
    ring.back().turn-=Tau;
    constexpr Mat clay{0x9a4a36,.72f,0,0,Surface::Concrete};
    constexpr Mat chalk{0xe8e6dc,.5f,0,.08f,Surface::Marking};
    const auto at=[](const Step& s,float r,float z) {return V3{V2{s.x,0}+dir(s.turn)*r,z};};
    for (std::size_t i=1;i<ring.size();++i) {
        const Step& a=ring[i-1];
        const Step& b=ring[i];
        if (!own(((at(a,InnerBend,0)+at(b,InnerBend,0))*.5f).xy())) continue;
        const auto band=[&](float r,float width,float z,Mat m) {
            g.quad(at(a,r,z),at(b,r,z),at(b,r+width,z),at(a,r+width,z),m,{len(at(b,r,0)-at(a,r,0))/4,width/4});
        };
        band(InnerBend,TrackWidth,.012f,clay);
        for (int k=0;k<=8;k+=detail ? 8 : 1) band(InnerBend+1.21f*k,.09f,.018f,chalk);
        if (detail==2) continue;
        band(InnerBend-.34f,.16f,.02f,Cyan);
    }
    // Mown stripes and the lines of the pitch.
    for (int i=0;i<10;++i) if (own({10.f*i-45,0}))
        g.quad({10.f*i-50,-32,.012f},{10.f*i-40,-32,.012f},{10.f*i-40,32,.012f},{10.f*i-50,32,.012f},{i%2 ? 0x3f7a36u : 0x2f652fu,.84f,0,0,Surface::Concrete},{3,20});
    if (detail==2) return;
    const auto line=[&](V2 a,V2 b) {
        if (!own((a+b)*.5f)) return;
        const V2 side=right(unit(b-a))*.07f;
        g.quad({a-side,.018f},{b-side,.018f},{b+side,.018f},{a+side,.018f},chalk);
    };
    line({0,-32},{0,32});
    for (float s:{-1.f,1.f}) {
        line({-50,32*s},{0,32*s});
        line({0,32*s},{50,32*s});
        line({50*s,-32},{50*s,32});
        for (V2 box:{V2{16.5f,20.15f},V2{5.5f,9.15f}}) {
            line({s*(50-box.x),-box.y},{s*(50-box.x),box.y});
            for (float y:{-box.y,box.y}) line({s*50,y},{s*(50-box.x),y});
        }
    }
    for (int i=0;i<24;++i) line(dir(i*Tau/24)*9.15f,dir((i+1)*Tau/24)*9.15f);
    for (float x:{-25.f,25.f}) for (float y:{-16.f,16.f}) if (own({x,y})) lightPool(g.local({x,y,0}),36,0xe6f2ff,.34f,16);
}

// A drive-in cinema on the south shore. X runs from the screen out over the rows of cars.
constexpr V3 DriveIn{-2798,2354,Shelf};
constexpr float ScreenWidth=36,ScreenHeight=15.4f,ScreenFoot=5;

bool onStalls(V2 p) {
    const V2 d=p-DriveIn.xy();
    return d.x>2 && d.x<152 && std::abs(d.y)<38.5f;
}

void driveIn(Geo g,const City& city,const Cell& cell,int detail) {
    const auto own=[&](V2 p) {return owns(cell,g.frame.point({p,0}).xy());};
    if (own({})) {
        if (!g.fixture({1.8f,ScreenWidth+1},ScreenFoot+ScreenHeight)) {
            const float top=ScreenFoot+ScreenHeight,mid=ScreenFoot+ScreenHeight*.5f;
            g.box({-.5f,0,mid},{.7f,ScreenWidth+1.4f,ScreenHeight+1},Slate);
            facePanel(g,{-.12f,0,mid},ScreenWidth,ScreenHeight,{0x241a3c,.6f,0,.5f});
            for (float z:{ScreenFoot-.75f,top+.75f}) facePanel(g,{-.1f,0,z},ScreenWidth+1.6f,.22f,Rose);
            for (float side:{-1.f,1.f}) facePanel(g,{-.1f,side*(ScreenWidth*.5f+.75f),mid},.22f,ScreenHeight+1.5f,Rose);
            for (int i=0;i<(detail==2 ? 2 : 5);++i) {
                const float y=detail==2 ? 17.f*(2*i-1) : 8.5f*(i-2);
                g.box({-.5f,y,ScreenFoot*.5f},{.6f,.6f,ScreenFoot},Zinc);
                g.beam({-6.5f,y,0},{-.9f,y,top-2},.36f,.36f,Zinc);
                if (detail<2) g.beam({-3.7f,y,top*.46f},{-.8f,y,ScreenFoot},.22f,.22f,Zinc);
            }
            if (detail<2) {
                g.text({-.88f,0,mid+2.2f},{0,1,0},Up,"MOONLIGHT",5.2f,Cyan,.62f);
                g.text({-.88f,0,mid-3.2f},{0,1,0},Up,"DRIVE-IN",3.4f,Rose,.62f);
            }
        }
        for (float side:{-17.f,17.f}) g.local({-6.5f,side,0}).fixture({.7f,.7f},2);
    }
    if (own({102,0})) { // Snacks and the projector.
        Geo booth=g.local({102,0,0},Pi);
        if (!booth.fixture({6,9},3.6f)) {
            booth.box({0,0,1.8f},{6,9,3.6f},{0x7a2f4a,.5f});
            booth.box({0,0,3.75f},{7,10,.3f},Pearl);
            facePanel(booth,{3.02f,0,1.9f},7.6f,1.5f,lit(0xffd9a0,1.7f));
            facePanel(booth,{3.53f,0,3.75f},10,.16f,Rose);
            booth.box({-1,0,4.6f},{2.4f,2.4f,1.5f},Slate);
            facePanel(booth,{.22f,0,4.7f},.6f,.6f,lit(0xf4f0ff,7));
            if (detail<2) for (int i=0;i<4;++i) { // A box sign that reads from every row.
                Geo side=booth.local({1.7f,0,4.6f},i*Pi*.5f);
                side.box({1.5f,0,0},{.12f,3.12f,1.3f},Slate);
                side.text({1.58f,0,0},{0,-1,0},Up,"SNACKS",.74f,Warm,.62f);
            }
        }
    }
    if (own({176,0})) { // The sign over the way in.
        Geo sign=g.local({176,0,0});
        bool down=false;
        for (float y:{-8.f,8.f}) down|=sign.fixture({.9f,.9f},8,{0,y,0});
        if (!down) {
            for (float y:{-8.f,8.f}) {
                sign.box({0,y,4.6f},{.7f,.7f,9.2f},Slate);
                sign.box({0,y,9.4f},{1,1,.3f},Rose);
            }
            sign.box({0,0,7},{.6f,16,2.8f},Slate);
            for (float side:{-1.f,1.f}) {
                Geo face=sign.local({},side>0 ? 0 : Pi);
                face.text({.33f,0,7.5f},{0,-1,0},Up,"MOONLIGHT DRIVE-IN",1.35f,Cyan,.62f);
                if (detail<2) face.text({.33f,0,6.2f},{0,-1,0},Up,"TONIGHT: LAST FERRY",.8f,Warm,.62f);
            }
        }
    }
    const bool drawn=!g.mesh.fixturesOnly();
    if (drawn) for (int i=0;i<10;++i) for (float y:{-19.f,19.f}) if (own({9.5f+15*i,y}))
        g.quad({2.f+15*i,y-19,.010f},{17.f+15*i,y-19,.010f},{17.f+15*i,y+19,.010f},{2.f+15*i,y+19,.010f},Tarmac,{3,7});
    if (drawn && detail<2 && own({30,0})) lightPool(g.local({26,0,0}),34,0xb48cff,.3f,18);
    // Every row is an arc around the screen, with a lane for a car between two rows.
    constexpr RGB coats[]{0x23272e,0xd4d6d3,0x8d2f2a,0x2f4f73,0xc79a3a,0x3f5b48,0x7a7f86,0x5a2f58};
    constexpr float bay=3.4f;
    for (int row=0;row<7;++row) {
        const float r=44+14.5f*row;
        const int bays=2*int(std::asin(36/r)*r/bay);
        for (int i=0;i<bays;++i) {
            const float turn=(i+.5f-bays*.5f)*bay/r;
            const V2 p=dir(turn)*r;
            if (!own(p) || std::abs(p.y)<3.6f || (row>3 && std::abs(p.y)<8)) continue;
            Rng rng{siteSeed(p)};
            Geo spot=g.local({p,0},turn+Pi+rng.range(-.03f,.03f));
            if (drawn && !detail) for (float y:{-.5f*bay,.5f*bay})
                spot.quad({-2.5f,y-.05f,.016f},{2.5f,y-.05f,.016f},{2.5f,y+.05f,.016f},{-2.5f,y+.05f,.016f},{0xd9d4c2,.5f,0,.08f,Surface::Marking});
            if (rng.value()>.66f) continue;
            TrafficCar car;
            const int pick=rng.index(10);
            car.style=pick<4 ? 0 : pick<7 ? 3 : pick<9 ? 4 : 1;
            car.color=tint(coats[rng.index(8)],rng.range(.87f,1.05f));
            parkedCar(spot,city,car,detail ? 2 : i%3==0 ? 0 : 1);
        }
    }
}

// What is on tonight: a drive into the sunset, a chase past the skyline and the title.
void film(Geo g,double time) {
    // Panels by their middle, X to the viewer's right, over the screen's lower edge.
    const auto panel=[&](float x,float y,float width,float height,int layer,Mat m) {
        const float left=std::max(x-width*.5f,-ScreenWidth*.5f),end=std::min(x+width*.5f,ScreenWidth*.5f);
        const float low=std::max(0.f,y-height*.5f),high=std::min(ScreenHeight,y+height*.5f);
        if (end>left && high>low) facePanel(g,{.02f*layer,-(left+end)*.5f,ScreenFoot+(low+high)*.5f},end-left,high-low,m);
    };
    const auto car=[&](float x,float y,float size,Mat body) {
        panel(x,y+.55f*size,4.4f*size,.7f*size,8,body);
        panel(x-.2f*size,y+1.1f*size,2.3f*size,.6f*size,8,body);
        panel(x-.2f*size,y+1.12f*size,1.9f*size,.4f*size,9,lit(0x74d8ff,1.2f));
        for (float w:{-1.4f,1.4f}) panel(x+w*size,y+.2f*size,.8f*size,.4f*size,9,{0x07060c,.8f});
    };
    const float t=float(std::fmod(time,30.));
    const Mat ink{0x0b0716,.7f,0,.2f};
    if (t<13) {
        panel(0,10.4f,ScreenWidth,10,0,lit(0x3a1468,.9f));
        panel(0,2.7f,ScreenWidth,5.4f,0,lit(0x140a2c,.8f));
        constexpr float radius=4.8f,horizon=5.4f;
        for (int i=0;i<9;++i) { // The sun, cut into bars towards the horizon.
            const float y=horizon-1.2f+i*.66f,h=y-(horizon+.6f);
            if (y<horizon) continue;
            panel(0,y,2*std::sqrt(std::max(0.f,radius*radius-h*h)),.3f+.04f*i,1,lit(mixColor(0xff3f8f,0xffd257,i/8.f),2));
        }
        panel(0,horizon,ScreenWidth,.12f,2,lit(0xff7ad0,2));
        for (int i=0;i<8;++i) { // Lines and lamps come up from the horizon.
            const float near=std::pow(float(std::fmod(i/8.+time*.32,1.)),2.4f),y=horizon*(1-near);
            panel(0,y,ScreenWidth,.03f+.1f*near,2,lit(0x7a3cff,1.3f));
            panel(0,y,.08f+.6f*near,.08f+.8f*near,3,lit(0xffe3a8,2));
            for (float side:{-1.f,1.f}) {
                const float x=side*(1.2f+20*near),tall=.5f+9*near;
                panel(x,y+tall*.5f,.04f+.36f*near,tall,4,ink);
                panel(x-side*(.1f+1.3f*near),y+tall,.2f+2.6f*near,.05f+.3f*near,4,lit(0x62dcff,1.8f));
            }
        }
        car(1.8f*std::sin(t*.7f),.7f,1.5f,lit(0xc21d4a,.8f));
        for (float side:{-1.f,1.f}) panel(1.8f*std::sin(t*.7f)+side*2.6f,1.6f,1.1f,.26f,10,lit(0xff2a3c,4));
    } else if (t<25) {
        panel(0,ScreenHeight*.5f,ScreenWidth,ScreenHeight,0,lit(0x10284e,.9f));
        for (int layer=0;layer<2;++layer) for (int i=0;i<15;++i) {
            const std::uint32_t seed=mixBits(std::uint32_t(i*7+layer*131));
            const float x=float(std::fmod(i*2.9+60-t*(layer ? 3.2 : 1.1),43.5))-21.75f,h=(layer ? 3.5f : 6.f)+float(seed%50)*.1f;
            panel(x,2.6f+h*.5f,2.4f,h,1+2*layer,lit(layer ? 0x0a1228 : 0x1c3f74,.8f));
            for (int k=0;k<3;++k) panel(x+.6f*((seed>>(k*3))%3)-.6f,3.4f+h*.27f*k,.36f,.5f,2+2*layer,lit(seed&(1u<<k) ? 0xffc27a : 0x62dcff,1.8f));
        }
        panel(0,1.3f,ScreenWidth,2.6f,5,lit(0x0a0c18,.6f));
        for (int i=0;i<7;++i) panel(float(std::fmod(i*6.2+60-t*17,43.4))-21.7f,1.1f,2.6f,.16f,6,lit(0xffe3a8,1.8f));
        const float lead=5+1.5f*std::sin(t*.9f),gap=8+1.8f*std::sin(t*1.3f);
        car(lead,1.5f+.05f*std::sin(t*31),1.5f,lit(0xffa52a,1.1f));
        panel(lead+7.3f,2.4f,7.4f,.5f,7,lit(0xfff2c8,1.1f));
        car(lead-gap,1.4f+.05f*std::sin(t*27),1.4f,lit(0x3a4a66,.9f));
        panel(lead-gap-.4f,3.6f,.8f,.3f,10,lit(int(t*7)%2 ? 0xff2a3c : 0x2a6bff,5));
    } else {
        panel(0,ScreenHeight*.5f,ScreenWidth,ScreenHeight,0,lit(0x090512,.6f));
        g.text({.1f,0,ScreenFoot+9.3f},{0,-1,0},Up,"LAST FERRY",4.4f,lit(0xff4f8b,2.6f),.62f);
        g.text({.1f,0,ScreenFoot+4.6f},{0,-1,0},Up,"A FILM BY THE RACING PROJECT",1.4f,lit(0xffe3a8,2),.62f);
        for (float y:{2.6f,12.9f}) panel(0,y,28,.14f,1,lit(0x62dcff,2));
    }
}

// A beach hut, its door towards +X.
void hut(Geo g,std::uint32_t seed,int detail) {
    if (g.fixture({2.6f,2.3f},2.4f)) return;
    constexpr RGB paints[]{0x3f8f9b,0xd8735e,0xe6c35c,0xe9e4d6,0x5f7fb8,0xc77fa8};
    const Mat wall{paints[seed%6],.6f,0,.05f},roof{0xe9e4d6,.6f,0,.05f};
    g.box({0,0,1.1f},{2.6f,2.3f,2.2f},wall);
    for (float side:{-1.f,1.f}) {
        const V3 a{-1.5f*side,side*1.36f,2.08f},b{1.5f*side,side*1.36f,2.08f},c{1.5f*side,0,3.1f},d{-1.5f*side,0,3.1f};
        g.quad(b,a,d,c,roof);
        g.tri({side*1.3f,-1.15f*side,2.2f},{side*1.3f,1.15f*side,2.2f},{side*1.3f,0,3.f},wall);
    }
    if (detail==2) return;
    facePanel(g,{1.32f,0,.98f},.92f,1.9f,Pearl);
    facePanel(g,{1.33f,0,2.42f},.5f,.24f,(seed>>4)%4 ? Warm : Cyan);
}

// The grass of the meadows and the park, with tufts close to the driver, the beds of the
// run-ups that cross it and the edge of the south shore.
void lawns(Geo g,const City& city,const Cell& cell,int detail) {
    const V2 lo{cell.x*CellSize,cell.y*CellSize},hi=lo+V2{CellSize,CellSize};
    const float square=detail==2 ? 64.f : 16.f;
    const auto turf=[](V2) {return MownGrass;};
    bool green=false;
    for (const Field& f:Meadows) {
        if (f.lo.x>=hi.x || f.hi.x<=lo.x || f.lo.y>=hi.y || f.hi.y<=lo.y) continue;
        const std::array<V2,4> outline{{f.lo,{f.hi.x,f.lo.y},f.hi,{f.lo.x,f.hi.y}}};
        cover(g,cell,outline,.0025f,square,turf);
        green=true;
    }
    if (lo.x>=-1664 && hi.x<=-768 && lo.y>=1792) {
        cover(g,cell,ParkLawn,.0025f,square,turf);
        green=true;
    }
    if (!green) return;
    if (hi.y==CityEdge) for (int i=0;i<16;++i) {
        // The coping of the sea wall and a line of light along it.
        const float x=lo.x+8.f*i;
        if (!meadow({x+4,CityEdge-1})) continue;
        g.quad({x,CityEdge-1.7f,Shelf+.012f},{x+8,CityEdge-1.7f,Shelf+.012f},{x+8,CityEdge,Shelf+.012f},{x,CityEdge,Shelf+.012f},Plinth,{4,1});
        g.quad({x+1,CityEdge-.95f,Shelf+.02f},{x+7,CityEdge-.95f,Shelf+.02f},{x+7,CityEdge-.8f,Shelf+.02f},{x+1,CityEdge-.8f,Shelf+.02f},Cyan);
    }
    if (detail) return;
    std::vector<Footprint> built;
    for (int y=cell.y-1;y<=cell.y+1;++y) for (int x=cell.x-1;x<=cell.x+1;++x) {
        const auto near=city.cells.find(cellKey(x,y));
        if (near==city.cells.end()) continue;
        for (const Lot& tower:near->second.towers) built.push_back(tower);
        for (int id:near->second.lots) built.push_back(city.lots[id]);
        for (const Lot& yard:near->second.yards) if (yard.use!=Lot::Use::Green) built.push_back(yard);
    }
    std::erase_if(built,[&](const Footprint& box) {
        const V2 d=box.base.xy()-(lo+hi)*.5f;
        const float reach=.5f*(CellSize+len(box.size))+2;
        return std::max(std::abs(d.x),std::abs(d.y))>reach;
    });
    grass(g,cell,1500,[&](V2 p,float& z) {
        z=Shelf-.005f;
        return westside::lawn(p,.6f) && std::none_of(built.begin(),built.end(),[p](const Footprint& box) {
            const V2 d=rotate(p-box.base.xy(),-box.yaw);
            return std::abs(d.x)<.5f*box.size.x+1.2f && std::abs(d.y)<.5f*box.size.y+1.2f;
        });
    });
}

template<class Draw>
void harbour(const Cell& cell,Geo world,Draw draw) {
    const Geo quay=world.local(Harbour);
    const auto part=[&](V2 at,float yaw,auto body) {
        Geo g=quay.local({at,0},yaw);
        if (owns(cell,g.frame.origin.xy())) body(g);
    };
    draw(part);
}

} // namespace

bool westside::lawn(V2 p,float reach) {
    const bool wild=meadow(p);
    if (!wild) for (std::size_t i=0;i<ParkLawn.size();++i)
        if (cross(ParkLawn[(i+1)%ParkLawn.size()]-ParkLawn[i],p-ParkLawn[i])<0) return false;
    if (onLane(p,wild ? reach : 5) || p.y>CityEdge-1.8f) return false;
    const V3 shore=V3{p,0}-Harbour.origin;
    const V2 yard{dot(shore,Harbour.x),dot(shore,Harbour.y)};
    if (yard.x>DockYard.lo.x-reach && yard.x<DockYard.hi.x+reach && yard.y>DockYard.lo.y-reach && yard.y<DockYard.hi.y+reach) return false;
    for (const auto& path:walks()) for (std::size_t i=1;i<path.size();++i) {
        const V2 a=path[i-1],d=path[i]-a;
        if (len2(p-a-d*sat(dot(p-a,d)/len2(d)))<(WalkHalf+.3f)*(WalkHalf+.3f)) return false;
    }
    const V2 pond{(p.x-Lake.x)/(LakeSize.x+1),(p.y-Lake.y)/(LakeSize.y+1)};
    return len2(pond)>=1 && !onTrack(p) && !onStalls(p) && !launchRoom(p,2.4f);
}

void westsideGeometry(Tile& out,const City& city,const Cell& cell,int detail) {
    Geo g{out.mesh};
    const V2 middle=cellCenter(cell.x,cell.y);
    if (middle.x>-640 || middle.y<-1024 || middle.y>CityEdge) return;
    if (!out.mesh.fixturesOnly()) {
        lawns(g,city,cell,detail);
        lanes(g,cell,detail);
    }
    verges(g,city,cell,detail);
    const auto stand=[&](V3 p,float yaw,auto body) {if (owns(cell,p.xy())) body(g.local(p,yaw));};
    if (middle.x<-2432) {
        athletics(g.local(Athletics,Pi*.5f),cell,detail);
        driveIn(g.local(DriveIn),city,cell,detail);
        for (int i=0;i<122;++i) if (i%9<6) {
            const V3 p{-2978+3.6f*i,2408.4f,Shelf};
            stand(p,Pi*.5f,[&](Geo at) {hut(at,siteSeed(p.xy()),detail);});
        }
        // Piers for small boats, X out to sea.
        if (!out.mesh.loose) for (float x:{-2905.f,-2820.f,-2735.f,-2650.f})
            stand({x,CityEdge-1,0},Pi*.5f,[&](Geo at) {pontoon(at.local({1,0,0}),detail);});
    }
    if (middle.x<-1664 || middle.y<1024) return;
    park(g,cell,detail);
    coaster(g.local(Coaster),cell,detail);
    stand(Aquarium,.03f,[&](Geo at) {aquarium(at,detail);});
    for (int i=0;i<8;++i) {
        const V3 p=Aquarium+V3{45.f+10*(i/2),i%2 ? 9.5f : -9.5f,0};
        stand(p,0,[&](Geo at) {
            if (i%4==0 || i%4==3) quayLamp(at,detail);
            else broadleaf(at,8,Rng{siteSeed(p.xy())},detail,Crowns[1]);
        });
    }
    stand(BigWheel,WheelYaw,[&](Geo at) {bigWheel(at,detail);});
    stand(Carousel,0,[&](Geo at) {carousel(at,detail);});
    stand({-1437,1700,Shelf},0,[&](Geo at) {gate(at,detail);});
    stand({Circus,Shelf},0,[&](Geo at) {circus(at,detail);});
    for (int i=0;i<12;++i) {
        const V3 p{-1082.f+7.6f*i,2050.f,Shelf};
        stand(p,-Pi*.5f,[&](Geo at) {stall(at,siteSeed(p.xy()),detail);});
    }
    nightMarket(g.local(NightMarket),cell,detail);
    harbour(cell,g,[&](auto part) {
        for (int i=0;i<3;++i) part({-33,-92+62.f*i},0,[&](Geo hall) {terminal(hall,cell,i,detail);});
        if (out.mesh.layout) {
            for (int i=-1;i<=1;++i) part({16.4f,-36+61.f*i},0,[&](Geo side) {side.fixture({27,61},14);});
        } else part({16.4f,-36},Pi*.5f,[&](Geo ship) {liner(ship,0x14294a,detail);});
        if (!out.mesh.loose) for (int i=0;i<Pontoons;++i) part({2,FirstPontoon+PontoonPitch*i},0,[&](Geo pier) {pontoon(pier,detail);});
    });
}

void westsideMotion(Mesh& out,V3 observer,double time,int detail) {
    Geo g{out};
    if (len2(observer.xy()-DriveIn.xy())<800*800) film(g.local(DriveIn),time);
    const float away=len(observer.xy()-BigWheel.xy());
    if (away>2600) return;
    const int level=std::min(2,detail+(away>700 ? 2 : away>260 ? 1 : 0));
    wheelRim(g.local(BigWheel,WheelYaw),float(std::fmod(time/96,1.)*Tau),level);
    if (level<2) coasterTrain(g.local(Coaster),time,level);
    if (!level) horses(g.local(Carousel),time);
}

namespace {
// What a stretch of open land becomes. Shares are out of 100, the rest is planted.
struct Plan {
    int town,court,parking;
    float low,storey; // The lowest roof and the height of one more floor.
    int floors;
    std::uint8_t planting; // 0 wood, 1 park, 2 garden.
};

// How far the land drops over 24 m, uphill.
V2 fall(V2 p) {
    return {terrainAt(p+V2{12,0})-terrainAt(p-V2{12,0}),terrainAt(p+V2{0,12})-terrainAt(p-V2{0,12})};
}

Plan planFor(V2 p) {
    const float cluster=patchy(p+V2{811,377},150);
    if (p.x<-3075 || p.x>3200 || p.y<-2560) return {0,0,0,0,0,0,0};
    // Northline has estates of flats around their courts, and real woods in between.
    if (p.x>-600 && p.y>-2400 && p.y<-1100 && cluster>.45f) return {46,18,10,9.6f,3.2f,5,2};
    // Villas gather on the terraces of the hills, with gardens between them. Woods take the slopes.
    if (p.y<-1100) return cluster>.5f && len2(fall(p))<16 ? Plan{56,0,0,6.4f,3.2f,2,2} : Plan{0,0,0,0,0,0,0};
    if (meadow(p)) {
        // Woods along the outer edge. A small house, a court or a car park stands in some clearings.
        if (p.x<-3160 || cluster>.62f) return {0,0,0,0,0,0,0};
        return p.y<128 && p.x>-2816 ? Plan{0,14,4,0,0,0,1} : Plan{10,17,13,7.2f,3.6f,3,1};
    }
    if (p.x<-2920) return {26,20,16,7.2f,3.6f,2,1};
    switch (zoneAt(p)) {
    case Zone::WestQuay: return {40,24,17,7.2f,3.6f,cluster>.55f ? 7 : 3,2};
    case Zone::Lantern: return {58,16,9,9.9f,3.3f,3,2};
    case Zone::Kiln: return {44,18,16,8,4,3,1};
    default: return {48,16,14,15.6f,3.9f,6,1};
    }
}

// Kept for the depots and solar fields of NSEastside, between the belt road and the edge.
constexpr std::array<Field,2> WorksGround{{{{-3196,-374},{-3088,64}},{{-3196,590},{-3092,1160}}}};
bool isWorks(V2 p) {
    return std::any_of(WorksGround.begin(),WorksGround.end(),[p](const Field& f) {
        return p.x>=f.lo.x && p.x<f.hi.x && p.y>=f.lo.y && p.y<f.hi.y;
    });
}

bool wooded(V2 p) {
    const Plan plan=planFor(p);
    return plan.town+plan.court+plan.parking==0 && !plan.planting;
}

// Build, pave or plant one piece of a grid by the plan for its place. The longer side faces a lane.
bool develop(const OpenLand& land,const Frame& grid,V2 mid,V2 size,float lane) {
    const V2 p=grid.point({mid,0}).xy();
    const std::uint32_t seed=siteSeed(p);
    Rng rng{seed};
    const Plan plan=planFor(p);
    const int draw=rng.index(100),built=plan.town+plan.court+plan.parking;
    const bool town=draw<plan.town;
    // A house fills its own piece. The caller splits what is too large for one.
    const V2 most=p.y<-1100 && p.x<-600 ? V2{18,24} : plan.floors>4 ? V2{36,45} : V2{27,36};
    if (town && (std::min(size.x,size.y)>most.x || std::max(size.x,size.y)>most.y)) return false;
    Lot lot{{{p,0},size}};
    lot.seed=mixBits(seed^0x5e771eu);
    const bool turned=size.x>size.y;
    if (turned) std::swap(lot.size.x,lot.size.y);
    lot.yaw=heading(grid.x.xy())+(turned ? Pi*.5f : 0.f)+(rng.index(2) ? Pi : 0.f);
    if (draw<built) {
        lot.use=town ? Lot::Use::Infill : draw<plan.town+plan.court ? Lot::Use::Court : Lot::Use::Parking;
        if (town) lot.height=plan.low+plan.storey*float(rng.index(plan.floors));
        if ((town || lot.size.x>=16) && land.place(lot,(town ? 1.6f : 1.2f)+lane)) return true;
        if (std::max(size.x,size.y)>24) return false; // Trees take the steep and narrow rest.
    }
    lot.use=Lot::Use::Green;
    lot.variant=plan.planting;
    return land.place(lot,.6f+lane);
}

// Look for room between lo and hi, large pieces first. Slower than settling, but it
// finds the odd corners behind a street wall.
void fill(const OpenLand& land,const Frame& grid,V2 lo,V2 hi) {
    struct Piece {V2 size;float lane;};
    constexpr Piece pieces[]{{{33,45},1.8f},{{45,30},1.8f},{{27,33},1.8f},{{24,18},1.2f},{{16,21},.6f},{{12,15},.2f}};
    for (const auto& [size,lane]:pieces)
        for (float y=lo.y+size.y*.5f;y<=hi.y-size.y*.5f;y+=5)
            for (float x=lo.x+size.x*.5f;x<=hi.x-size.x*.5f;x+=5)
                if (develop(land,grid,{x,y},size,lane)) x+=size.x;
}

} // namespace

// Split a site until every piece fits between what already stands. Large pieces
// leave a lane between them that a car can take, small ones a passage. Woods close up.
void settle(const OpenLand& land,V2 lo,V2 hi) {
    const V2 size=hi-lo,mid=(lo+hi)*.5f;
    if (std::min(size.x,size.y)<12) return;
    if (std::max(size.x,size.y)<=48 && develop(land,{},mid,size,0)) return;
    Rng rng{siteSeed(mid)+1};
    const bool across=size.x>size.y;
    const float run=across ? size.x : size.y,gap=wooded(mid) ? 2.2f : run>64 ? 7.5f : run>30 ? 3.f : 1.5f;
    const float cut=run*(run>64 ? .5f : rng.range(.42f,.58f));
    V2 a=hi,b=lo;
    (across ? a.x : a.y)=(across ? lo.x : lo.y)+cut-gap*.5f;
    (across ? b.x : b.y)=(across ? lo.x : lo.y)+cut+gap*.5f;
    settle(land,lo,a);
    settle(land,b,hi);
}

void westsideLots(const OpenLand& land) {
    // Leave the lanes, the halls and the other pieces of the harbour alone.
    for (const Lane& lane:Lanes) for (int i=1;i<lane.count;++i) {
        const V2 a=lane.path[i-1],b=lane.path[i];
        land.keep({{(a+b)*.5f,Shelf},{len(b-a)+2*lane.half,2*(lane.half+lane.verge)+1},heading(b-a)});
    }
    for (const auto& path:walks()) for (std::size_t i=1;i<path.size();++i)
        land.keep({{(path[i-1]+path[i])*.5f,Shelf},{len(path[i]-path[i-1])+2,2*WalkHalf+2.6f},heading(path[i]-path[i-1])});
    const float along=heading(Harbour.x.xy());
    land.keep({Harbour.point({-24,-30,Shelf}),{48,194},along});
    for (int i=0;i<Pontoons;++i) land.keep({Harbour.point({-3,FirstPontoon+PontoonPitch*i,Shelf}),{8,6},along});
    land.keep({Harbour.point({(DockYard.lo+DockYard.hi)*.5f,Shelf}),DockYard.hi-DockYard.lo,along});
    land.keep({Aquarium,{2*DomeRadius+26,2*DomeRadius+8}});
    land.keep({Aquarium+V3{61,1,0},{44,24}});
    land.keep({Aquarium-V3{0,46,0},{14,40}});
    land.keep({BigWheel,{30,44},WheelYaw});
    land.keep({Coaster+V3{11,-.5f,0},{140,52}});
    land.keep({Carousel,{17,17}});
    land.keep({{-1040,2050,Shelf},{96,9}});
    land.keep({NightMarket,{160,13}});
    land.keep({{Lake,Shelf},LakeSize*2.f+V2{4,4}});
    land.keep({{Circus,Shelf},{2*CircusRadius,2*CircusRadius}});
    land.keep({{-1437,1700,Shelf},{5,32}});
    land.keep({Athletics+V3{3,-2,0},{112,190}});
    land.keep({DriveIn+V3{86,0,0},{196,82}});
    land.keep({{-2759,2408.4f,Shelf},{446,6}});
    // Hotels stand behind the marina and look out over it.
    constexpr std::array<std::uint32_t,4> suites{3,4,9,13};
    for (std::size_t i=0;i<suites.size();++i) {
        Lot lot{{Harbour.point({-85.5f,std::array{118.f,166.f,232.f,316.f}[i],0}),{30,std::array{39.f,36.f,36.f,42.f}[i]},along,
                 std::array{50.4f,36.f,64.8f,43.2f}[i]}};
        lot.seed=suites[i];
        land.place(lot,1.1f);
    }
    for (const Lane& lane:Lanes) for (int i=1;i<lane.count;++i) {
        const V2 a=lane.path[i-1];
        V2 b=lane.path[i];
        // The boulevard's street wall ends at the park.
        if (b.y>1900) b=lerp(a,b,(1874-a.y)/(b.y-a.y));
        const float setback=lane.half+lane.verge+1.7f;
        if (lane.fronts&2) land.frontage(a,b,setback);
        if (lane.fronts&1) land.frontage(b,a,setback);
    }
    // Trees gather in groves on the park's lawns, with a few on their own in between.
    const auto groves=[&](V2 lo,V2 hi,float least) {
        constexpr float pitch=8.5f;
        for (float y=lo.y;y<hi.y;y+=pitch) for (float x=lo.x;x<hi.x;x+=pitch) {
            Rng rng{siteSeed({x,y})};
            const V2 p{x+rng.range(-3.f,3.f),y+rng.range(-3.f,3.f)};
            if (rng.value()>least+(.94f-least)*smooth(.46f,.62f,patchy(p,58))) continue;
            Lot tree{{{p,0},{4,4},rng.range(0,Tau)}};
            tree.use=Lot::Use::Green;
            tree.variant=3;
            tree.seed=rng.next();
            land.place(tree,.2f);
        }
    };
    groves({-1560,1908},{-806,2420},.04f);
    // Along the boulevard and the promenade the grid turns with them.
    const Lane& boulevard=Lanes[0];
    const Frame run=pose({boulevard.path[0],0},heading(boulevard.path[1]-boulevard.path[0]));
    for (float side:{-1.f,1.f}) fill(land,run,{0,side*68-20},{860,side*68+20});
    fill(land,Harbour,{-46,99},{-12,389});
    fill(land,Frame{},{-1458,1398},{-852,1886});
    // Villas look for clearings between the trees of the hills and turn their front to the view,
    // before the new woods close in.
    for (float y=-2660;y<-1190;y+=30) for (float x=-3164;x<-616;x+=34) {
        Rng rng{siteSeed({x,y})+7};
        const V2 up=fall({x,y});
        if (patchy(V2{x,y}+V2{811,377},150)<.48f || len2(up)>16) continue;
        Lot villa{{{},{},len2(up)>.25f ? heading(-up) : rng.index(4)*Pi*.5f}};
        villa.use=Lot::Use::Infill;
        villa.seed=rng.next();
        for (int i=0;i<12;++i) {
            villa.base={V2{x,y}+V2{rng.range(-14.f,14.f),rng.range(-12.f,12.f)},0};
            villa.size={3.f*(4+rng.index(3)),3.f*(4+rng.index(4))};
            villa.height=6.4f+3.2f*float(rng.index(2));
            if (land.place(villa,2.6f)) break;
        }
    }
    // Everywhere else lanes on a grid part the open land into blocks.
    constexpr V2 pitch{104,84};
    for (float y=-2690;y<2420;y+=pitch.y) for (float x=-3196;x<-600;x+=pitch.x) {
        const V2 mid=V2{x,y}+pitch*.5f;
        const float lane=wooded(mid) ? 1.1f : 3.75f;
        const V2 lo{x+lane,y+lane},hi{std::min(x+pitch.x,-600.f)-lane,std::min(y+pitch.y,2421.f)-lane};
        // The harbour and its park are laid out above. Depots and solar fields take their own places.
        if ((lo.x>-1560 && lo.y>1390) || isWorks(mid)) continue;
        settle(land,lo,hi);
    }
    // The wedges between the motorway ramps are too narrow for anything but single trees.
    for (const Field& loop:std::span(Meadows).last<2>()) groves(loop.lo,loop.hi,.3f);
}

void broadleaf(Geo g,float h,Rng rng,int detail,RGB leaf,bool flowering) {parkTree(g,h,rng,detail,leaf,flowering,Crown::Round);}

void parkTree(Geo g,float h,Rng rng,int detail,RGB leaf,bool flowering,Crown form) {
    const float stout=form==Crown::Broad ? 1.35f : form==Crown::Birch ? .7f : 1.f,trunk=.022f*stout*h;
    if (g.fixture({2*trunk,2*trunk},h*.4f)) return;
    const Mat bark=form==Crown::Birch ? Mat{0xcfcabd,.7f} : Mat{0x544b40,.82f};
    const float lean=(form==Crown::Column ? .3f : 1.f)*rng.range(-.05f,.05f)*h;
    const float wide=form==Crown::Column ? .15f : form==Crown::Broad ? .43f : form==Crown::Birch ? .22f : .31f;
    const float tall=form==Crown::Column ? .43f : form==Crown::Broad ? .27f : form==Crown::Birch ? .34f : .32f;
    const float middle=form==Crown::Column ? .56f : form==Crown::Birch ? .64f : .68f;
    const V3 fork{lean,0,h*(form==Crown::Broad ? .40f : .52f)},crown{h*wide*rng.range(.87f,1.16f),h*wide*rng.range(.87f,1.16f),h*tall};
    if (detail>=2) {
        // Two crossed sprays keep the outline from any side.
        g.bough({lean,0,h*(middle-.06f)},V3{crown.x*1.15f,0,0},{0,.1f*h,crown.z*1.18f},flowering ? Picture::Bloom : Picture::Crown,mixColor(leaf,0xffffff,.7f));
        g.bough({lean,0,h*(middle-.06f)},V3{0,crown.y*1.15f,0},{.1f*h,0,crown.z*1.18f},flowering ? Picture::Bloom+1 : Picture::Crown+1,mixColor(leaf,0xffffff,.7f));
        return;
    }
    g.cone({0,0,-.3f},fork,trunk,.013f*stout*h,bark,detail ? 3 : 6,false);
    if (form==Crown::Broad && !detail) {
        // Three limbs carry a crown each, so the outline has hollows with sky in them.
        const float turn=rng.range(0,Tau);
        for (int i=0;i<3;++i) {
            const V2 out=dir(turn+Tau*float(i)/3+rng.range(-.3f,.3f));
            const V3 end{fork.xy()+out*(crown.x*.55f),h*rng.range(.60f,.70f)};
            g.cone(fork-Up*(.03f*h),end,.014f*h,.005f*h,bark,4,false);
            g.leafCluster(end,{crown.x*.62f,crown.x*.62f,crown.z*.70f},0,tint(leaf,.92f+.08f*float(i)),Rng{rng.next()},0,flowering);
        }
        return g.leafCluster({fork.xy(),h*.80f},{crown.x*.60f,crown.x*.60f,crown.z*.62f},0,tint(leaf,1.06f),rng,0,flowering);
    }
    if (!detail && form!=Crown::Column) for (float side:{-1.f,1.f}) g.cone(fork-Up*(.06f*h),{lean+side*crown.x*.6f,side*crown.y*.3f,h*.72f},.013f*stout*h,.004f*h,bark,3,false);
    if (form==Crown::Column && !detail) {
        g.leafCluster({lean,0,h*.36f},{crown.x,crown.y,h*.24f},0,tint(leaf,.93f),Rng{rng.next()},0,flowering);
        return g.leafCluster({lean,0,h*.72f},{crown.x*.84f,crown.y*.84f,h*.28f},0,leaf,rng,0,flowering);
    }
    g.leafCluster({lean,0,h*middle},crown,0,leaf,rng,detail,flowering);
}

// Planted ground of any size. The variant picks a wood of firs, a park of broad crowns, a garden or a single tree.
void greenGeometry(Tile& out,const City& city,const Lot& lot,int detail) {
    if (lot.variant>=4) return promenadeLot(out,city,lot,detail);
    Geo site{out.mesh,pose({lot.base.xy(),0},lot.yaw)};
    if (lot.variant==3) {
        Rng rng{lot.seed};
        const V3 foot{lot.base.xy(),city.landHeight(lot.base.xy())};
        // Pines keep to the shore, blossom to the lake.
        const float shore=dot(lot.base.xy()-V2{-800,2080},V2{.471f,.882f});
        if (rng.value()<(shore>-60 ? .5f : .08f)) return fir(Geo{out.mesh},foot,rng.range(8.f,14.f),detail,rng);
        const bool bloom=len2(lot.base.xy()-Lake)<120*120 && rng.index(3);
        const float h=rng.range(6.5f,11.f);
        return parkTree(Geo{out.mesh,pose(foot,lot.yaw)},h,rng,detail,Crowns[rng.index(4)],bloom,bloom ? Crown::Round : Crown((lot.seed>>9)%4));
    }
    const bool wood=lot.variant==0,garden=lot.variant==2;
    // Beyond the paved city the ground is green already, and trees stand in groves.
    const bool isle=lot.base.y>CityEdge,open=meadow(lot.base.xy()) || lot.base.y<-1180 || isle,bed=!open;
    const V2 half=lot.size*.5f;
    const auto ground=[&](V2 at) {return city.landHeight(site.frame.point({at,0}).xy());};
    // A lawn with room for it has a second path across, and benches where the two meet.
    const bool kept=bed && !wood && std::min(lot.size.x,lot.size.y)>=20,crossing=kept && lot.size.x>=27 && city.landHeight(lot.base.xy())==Shelf;
    const V2 seats[]{{2.6f,3.4f},{-2.6f,-3.4f}};
    if (crossing) for (int i=0;i<2;++i) {
        Geo g=site.local({seats[i],ground(seats[i])},i ? 0 : Pi);
        const unsigned who=mixBits(lot.seed+77u*unsigned(i));
        if (who%3==0) person(g.local({.04f,who%2 ? .5f : -.5f,0}),who>>3,true);
        seat(g,city,{0x8a6644,.6f},lit(0xffdfad,1.2f),detail);
    }
    if (!out.mesh.fixturesOnly()) {
        const float moss=patchy(lot.base.xy(),90);
        const Mat floor=wood ? Mat{mixColor(0x26302a,0x3f4a33,moss),.92f,0,0,Surface::Rock}
                             : Mat{mixColor(0x33482c,0x5d6f3c,moss),.88f,0,0,Surface::Rock};
        if (bed) groundPatch(site,city,{},lot.size,floor,2,.012f);
        if (bed && !wood && detail<2) for (float side:{-1.f,1.f}) {
            constexpr Mat stone{0xb4ad9d,.6f,0,0,Surface::Concrete};
            groundPatch(site,city,{side*(half.x-.14f),0},{.28f,lot.size.y},stone,2,.034f);
            groundPatch(site,city,{0,side*(half.y-.14f)},{lot.size.x,.28f},stone,2,.034f);
        }
        if (kept && detail<2) {
            // A pale path crosses every lawn, edged with low lights.
            constexpr Mat gravel{0x9c9484,.7f,0,0,Surface::Concrete};
            groundPatch(site,city,{},{2.6f,lot.size.y},gravel,3,.018f);
            if (crossing) {
                groundPatch(site,city,{},{lot.size.x,2.2f},gravel,3,.022f);
                groundPatch(site,city,{},{7,9.4f},gravel,3,.026f);
            }
            for (int i=0;i<int(lot.size.y/6);++i) for (float side:{-1.f,1.f}) {
                const V2 at{side*1.6f,(i+.5f)*6-int(lot.size.y/6)*3.f};
                site.box({at,ground(at)+.16f},{.14f,.14f,.34f},Slate);
                site.box({at,ground(at)+.38f},{.18f,.18f,.12f},(lot.seed>>8)%5 ? Warm : Cyan);
            }
        }
    }
    const float pitch=wood ? 6.2f : garden ? 7.f : 9.f;
    const int nx=std::max(1,int(lot.size.x/pitch)),ny=std::max(1,int(lot.size.y/pitch));
    const V2 step{lot.size.x/nx,lot.size.y/ny};
    Rng stand{lot.seed},low{lot.seed^0x7a3u};
    const RGB leaf=Crowns[lot.seed%5];
    const bool bloom=garden && (lot.seed>>4)%4==0;
    const Crown habit=bloom ? Crown::Round : wood ? Crown::Birch : Crown((lot.seed>>9)%4); // One kind sets the tone, others stand between.
    for (int j=0;j<ny;++j) for (int i=0;i<nx;++i) {
        Rng rng{stand.next()};
        const float sway=garden ? .12f : .34f;
        V2 at{(i+.5f+rng.range(-sway,sway))*step.x-half.x,(j+.5f+rng.range(-sway,sway))*step.y-half.y};
        const float fill=rng.value(),h=rng.range(wood ? 8.f : garden ? 3.6f : 6.5f,wood ? 16.f : garden ? 5.2f : 11.f);
        const float dense=open ? (isle ? .3f : .06f)+(isle ? .66f : .9f)*smooth(.44f,.6f,patchy(site.frame.point({at,0}).xy(),58)) : garden ? .8f : .62f;
        if (fill>(wood ? .93f : dense)) continue;
        // Keep the path and its lights free.
        if (bed && !wood && std::abs(at.x)<3) at.x=std::copysign(3.f+rng.value(),at.x);
        if (crossing && std::abs(at.y)<2.6f) at.y=std::copysign(2.6f,at.y);
        if (crossing && std::abs(at.x)<5.2f && std::abs(at.y)<6.4f) continue;
        // From far away every other tree stands for its neighbours.
        if (detail==2 && (i+j)%2) continue;
        const bool rim=i==0 || j==0 || i==nx-1 || j==ny-1;
        const int level=std::min(2,detail+(wood && !rim ? 1 : 0));
        const V3 foot{site.frame.point({at,0}).xy(),ground(at)};
        if (wood && rng.value()<.86f) fir(Geo{out.mesh},foot,h,level,rng);
        else {
            const float turn=rng.range(0,Tau);
            const unsigned seed=rng.next();
            const bool other=!bloom && seed%4==0;
            parkTree(Geo{out.mesh,pose(foot,turn)},h,Rng{seed},detail,other ? Crowns[(seed>>5)%3] : leaf,bloom,other ? Crown((seed>>3)%4) : habit);
        }
        if (!detail && !out.mesh.fixturesOnly()) for (int k=0;k<3;++k) {
            const V2 p=at+dir(low.range(0,Tau))*low.range(.5f,wood ? 3.f : 1.2f);
            if (std::abs(p.x)<half.x-.6f && std::abs(p.y)<half.y-.6f)
                clump(site,{p,ground(p)},low.range(.2f,.5f),wood && !k ? Picture::Shrub : Picture::Tuft,low,0);
        }
    }
    if (detail || !(bed || isle) || out.mesh.fixturesOnly()) return;
    if (kept) {
        // Flowers in drifts of one color line the path, and a clipped hedge stands along both long sides. A car drives through both.
        constexpr RGB blooms[]{0xf4efe4,0xd86a72,0xe8b84a,0xa88ad8};
        const RGB bloomed=blooms[(lot.seed>>6)%4];
        const float clear=crossing ? 5.6f : 0;
        for (float side:{-1.f,1.f}) {
            for (float y=-half.y+1.4f;y<half.y-1.4f;y+=low.range(.42f,.62f)) {
                if (std::abs(y)<clear) continue;
                const V2 p{side*low.range(1.95f,2.55f),y};
                const float h=low.range(.28f,.44f);
                const RGB tone=int((y+half.y)/4)%2 ? bloomed : mixColor(bloomed,0xffffff,.55f);
                const V2 turn=dir(low.range(0,Pi));
                for (V2 across:{turn,right(turn)}) plantSheet(site,{p,ground(p)-.05f},{p,ground(p)+h},{across*(h*.62f),0},Picture::Bloom+low.index(2),tone);
            }
            const float x=side*(half.x-.75f);
            for (float y=-half.y+1.2f;y<half.y-1.2f;y+=.95f) {
                if (std::abs(y)<clear*.45f || int((y+half.y)/9)%3==2) continue; // Gaps to walk through.
                const float z=ground({x,y}),shade=low.range(.86f,1.1f);
                for (float face:{-1.f,1.f}) plantSheet(site,{x+.24f*face,y,z-.05f},{x+.14f*face,y,z+.78f},{0,low.index(2) ? .84f : -.84f,0},
                                                    Picture::Shrub+low.index(2),tint(mixColor(leaf,0xffffff,.45f),shade));
            }
        }
    }
    // Mowers and feet leave the rim alone.
    for (int i=0;i<int((lot.size.x+lot.size.y)*(wood ? 1.5f : .9f));++i) {
        const bool bush=low.index(wood ? 4 : 7)==0,end=low.value()*(half.x+half.y)<half.x;
        const float size=bush ? low.range(.4f,.9f) : low.range(.16f,wood ? .55f : .36f),in=size+low.range(0,wood ? 2.f : .5f);
        const float along=low.range(-1,1),across=low.index(2) ? 1.f : -1.f;
        const V2 p=end ? V2{along*(half.x-in),across*(half.y-in)} : V2{across*(half.x-in),along*(half.y-in)};
        if (wood || std::abs(p.x)>2+size) clump(site,{p,ground(p)},size,bush ? Picture::Shrub : Picture::Tuft,low,0);
    }
}

} // namespace night
