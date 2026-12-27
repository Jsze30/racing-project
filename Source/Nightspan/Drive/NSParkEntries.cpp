#include "NSMesh.h"

namespace night {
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
    sign.box({},{.92f,size.y,size.z},enamel);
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

constexpr int turnBays=16;
V2 turnRadial(int i) {return dir(Pi*(.5f+float(i)/turnBays));}

// The loop exit runs west. Split it into two lanes only after the rider
// clears the yard, then lead the inside lane back east around the end net.
void runoutPaint(Geo g,float straight,float radius,RGB color,int detail) {
    constexpr float floor=.006f,paint=.032f;
    const float edge=radius-4;
    const Mat stripe{color,.51f,0,.54f,Surface::Marking};
    g.quad({0,-radius,floor},{straight,-radius,floor},{straight,radius,floor},{0,radius,floor},
           apron,{straight/5,2*radius/5},{0,-radius/5});
    auto pave=[&](V2 p){return g.vertex({p,floor},Up,p/5,apron);};
    const auto center=pave({});
    auto previous=pave({0,radius});
    for (int i=1;i<=turnBays;++i) {
        const V2 a=turnRadial(i-1),b=turnRadial(i);
        const auto next=pave(b*radius);
        g.face(center,previous,next);
        previous=next;
        g.quad({a*(edge-.24f),paint},{a*(edge+.24f),paint},
               {b*(edge+.24f),paint},{b*(edge-.24f),paint},stripe);
        // Face the approaching driver above the sill, inside the net's footprint.
        if (i%2==0) {
            Geo board=g.local({(a+b)*(.5f*radius),2.65f},heading(b-a));
            board.box({0,.15f,0},{2.8f,.16f,2.2f},steel(0x303b44,.52f));
            for (float z:{-.84f,.84f})
                board.quad({-.96f,.25f,0},{-.22f,.25f,0},{.96f,.25f,z},{.22f,.25f,z},lit(color,1.7f));
        }
    }
    auto line=[&](V2 a,V2 b,float width,Mat m) {
        const V2 d=right(unit(b-a))*(width*.5f);
        g.quad({a-d,paint},{b-d,paint},{b+d,paint},{a+d,paint},m,{len(b-a)/3,width/3});
    };
    for (float side:{-1.f,1.f}) line({0,side*edge},{straight,side*edge},.48f,stripe);
    if (detail==2) return;
    for (float x=0;x<straight-28;x+=10) line({x,0},{x+5,0},.28f,white);
    auto arrow=[&](V2 p,V2 forward) {
        for (float side:{-1.f,1.f})
            line(p-forward*1.4f+right(forward)*(side*3.6f),p+forward*1.4f,.68f,white);
    };
    for (float x=12;x<straight-24;x+=36)
        for (float side:{-1.f,1.f}) arrow({x,side*edge*.55f},{side,0});
    for (int i=1;i<4;++i) {
        const V2 radial=turnRadial(i*turnBays/4);
        arrow(radial*(edge*.55f),-right(radial));
    }
}

void parkPerimeter(Tile& out,const Cell& cell,const StuntPark& park,V2 gate,Mat enamel,RGB color,int detail) {
    auto owns=[&](V2 p){return cell.x==cellCoord(p.x) && cell.y==cellCoord(p.y);};
    // Choose the same joints and owner tiles at every detail level and in
    // the city's fixture pass. The camera sweeps these same solid bays.
    auto fence=[&](V2 a,V2 b,float height,bool endPost=true) {
        const float length=len(b-a);
        const int count=int(std::ceil(length/14.f));
        const V2 step=(b-a)/float(count);
        for (int i=0;i<count;++i) {
            const V2 middle=a+step*(i+.5f);
            if (!owns(middle)) continue;
            Geo g{out.mesh,pose({middle,Shelf},heading(step))};
            fenceBay(g,length/count,height,enamel,color,endPost && i==count-1,detail);
        }
    };

    const V2 lo=park.center-park.half,hi=park.center+park.half;
    // The launches run across the yard. Taller nets back the landings,
    // leaving the street through Breakwater and both signed aprons open.
    constexpr float backstop=36.f;
    for (float side:{-1.f,1.f}) {
        const float y=park.center.y+side*park.half.y;
        if (park.avenueHalf>0) {
            fence({lo.x,y},{park.center.x-park.avenueHalf,y},18);
            fence({park.center.x+park.avenueHalf,y},{hi.x,y},18);
        } else fence({lo.x,y},{hi.x,y},backstop);
        const V2 mouth{hi.x,gate.y+side*StuntPark::EntranceHalfWidth};
        fence({hi.x,y},mouth,backstop);
        fence(mouth,{gate.x,gate.y+side*gatePost},7,false);
    }
    if (park.runout<=0) {
        fence({lo.x,lo.y},{lo.x,hi.y},backstop);
        return;
    }

    // Leave the full width of the loop exit clear all the way into the turn.
    const Footprint lane=park.runoutLane();
    const float radius=lane.size.y*.5f;
    const V2 turn{lo.x-lane.size.x+radius,lane.base.y};
    for (float side:{-1.f,1.f}) {
        const V2 shoulder{lo.x,turn.y+side*radius};
        fence({lo.x,park.center.y+side*park.half.y},shoulder,backstop);
        fence(shoulder,{turn.x,shoulder.y},14,side<0);
    }
    V2 last{turn.x,turn.y+radius};
    for (int i=1;i<=turnBays;++i) {
        const V2 next=turn+turnRadial(i)*radius;
        fence(last,next,14,false);
        last=next;
    }
    if (!out.mesh.fixturesOnly() && owns(lane.base.xy()))
        runoutPaint({out.mesh,pose({turn,Shelf},0)},lane.size.x-radius,radius,color,detail);
}

} // namespace

void parkEntries(Tile& out,const City& city,const Cell& cell,int detail) {
    for (const StuntPark& park:StuntParks) {
        if (!park.reserves(cellCenter(cell.x,cell.y),CellSize*.5f)) continue;
        // Split the apron evenly between the street turn and the yard approach.
        const float yard=park.center.x+park.half.x;
        const float street=park.entrance.x-city.roads[park.road].edgeRadius();
        const V2 gate{(yard+street)*.5f,park.entrance.y};
        const bool marine=zoneAt(park.center)==Zone::Breakwater;
        const RGB color=marine ? 0x51e5df : 0xff9042;
        const Mat enamel{marine ? 0x103e44u : 0x322f30u,.43f,.33f,0,Surface::Metal};
        parkPerimeter(out,cell,park,gate,enamel,color,detail);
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
                const float y=side*(StuntPark::LoopHalfWidth-offset),r=width*.5f;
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
