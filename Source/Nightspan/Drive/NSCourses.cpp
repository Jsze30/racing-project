#include "NSGame.h"
#include "NSSpeedway.h"

namespace night {
namespace {

// A signed road is the direction on the actual city graph. Start, entry and
// finish stations always use the road's native distance from its A junction.
void trace(City& city, Zone zone, std::string_view name, std::string_view story,
           int rating, int laps, float pad, float start, float finish,
           std::initializer_list<int> itinerary,const Jump* jump=nullptr) {
    auto& c=city.courses.emplace_back();
    c.name=name;
    c.story=story;
    c.zone=zone;
    c.rating=rating;
    c.laps=laps;
    c.circuit=finish<0;
    c.itinerary=itinerary;
    c.jump=jump;
    c.pad=jump ? laneSpawn(city,jump->road,pad,jump!=&Jumps[4]) :
          laneSpawn(city,std::abs(*itinerary.begin()),pad,*itinerary.begin()>0);

    auto& route=c.route;
    auto add=[&](V3 point,int id,float width,float bank=0) {
        if (!route.line.empty()) {
            const float step=len(point-route.line.back());
            if (step<.01f) return;
            route.distance+=step;
        }
        route.line.push_back(point);
        route.roads.push_back(id);
        c.arc.push_back(route.distance);
        c.width.push_back(width);
        c.bank.push_back(bank);
    };
    std::vector<int> roads(itinerary);
    if (c.circuit) roads.push_back(roads.front());
    float begin=start;
    if (jump) {
        // The start parameter is the distance from the stripe to the toe.
        // The chord across the gap only measures progress. The vehicle flies
        // its own trajectory until its wheels find the road again.
        const Jump& j=*jump;
        const int id=j.landing.road;
        const Road& road=city.roads[id];
        const auto sample=[](float from,float to,const auto& point) {
            const int steps=int(std::ceil((to-from)/2.f));
            for (int k=0;k<=steps;++k) point(lerp(from,to,float(k)/steps));
        };
        sample(-start,j.length,[&](float u){add(j.at(u),j.road,.5f*j.width);});
        c.jumpLip=route.distance;
        const bool gap=jump==&Jumps[0],rise=jump==&Jumps[1];
        const float receive=gap ? 158.f : rise ? 94.f : j.length+j.landing.from;
        const auto deck=[&](float u) {
            float lo,hi,z=j.landing.z,slope;
            j.extension(city,u,lo,hi,z,slope);
            V3 p{j.at(u).xy(),z};
            if (rise) p.y+=10.5f*smooth(320.f,540.f,u);
            return p;
        };
        const V3 lip=j.at(j.length),landing=deck(receive);
        sample(j.length,receive,[&](float u) {
            add(lerp(lip,landing,(u-j.length)/(receive-j.length)),id,.5f*j.width);
        });
        c.jumpLand=route.distance;
        if (gap) {
            // Follow the actual bridge all the way down to the street.
            const auto bridge=[&](float u) {add(deck(u),id,lerp(11.f,3.f,sat((u-858.f)/130.f)));};
            sample(receive,520,bridge);
            c.checkpoints.push_back(route.distance);
            sample(520,1001,bridge);
            const V3 corner=road.at(112.35f);
            const V3 approach{j.at(1014).xy(),corner.z};
            sample(1001,1014,[&](float u){add(lerp(deck(1001),approach,(u-1001)/13),id,3.1f);});
            begin=122.35f;
            const float turn=route.distance;
            for (int k=1;k<=20;++k) {
                const float t=k/20.f;
                add(lerp(lerp(approach,corner,t),lerp(corner,road.at(begin),t),t),id,road.halfWidth);
            }
            c.turns.push_back({.5f*(turn+route.distance),90,0,id});
        } else if (rise) {
            sample(receive,540,[&](float u) {add(deck(u),id,lerp(6.f,road.halfWidth,smooth(320,540,u)));});
            begin=284.095f+(540-94)*1.0005186f;
        } else {
            // Match the bearing of the jump, then straighten into the motorway.
            const float from=dot(landing.xy()-road.at(0).xy(),road.tangent(0).xy());
            begin=260;
            sample(from,begin,[&](float s) {
                const V3 straight=landing+V3{j.direction*(s-from),0};
                add(lerp(straight,road.at(s),smooth(from,begin,s)),id,road.halfWidth);
            });
        }
        c.jumpEnd=route.distance;
        c.checkpoints.push_back(c.jumpEnd+55.f);
    }
    for (int i=0;i<int(roads.size());++i) {
        const int id=std::abs(roads[i]);
        const Road& road=city.roads[id];
        const float sign=roads[i]>0 ? 1.f : -1.f;
        const bool last=i+1==int(roads.size());
        const float end=last ? (c.circuit ? start : finish) : sign>0 ? road.length() : 0.f;
        const int next=last ? id : std::abs(roads[i+1]);
        const Road& out=city.roads[next];
        const float nextSign=last || roads[i+1]>0 ? 1.f : -1.f;
        const float departure=nextSign>0 ? 0.f : out.length();
        const V2 a=road.tangent(end).xy()*sign, b=out.tangent(departure).xy()*nextSign;
        const float angle=last ? 0.f : degrees(std::atan2(cross(a,b),dot(a,b)));
        // Round sharp junctions inside the drivable return. Leave room for
        // the inside grid column and the outside car's front overhang.
        const float width=std::min(road.halfWidth,out.halfWidth);
        const float radius=std::abs(angle)>12.f ? std::min({1.58f*width,16.f,
                           .35f*std::abs(end-begin),.35f*out.length()}) : 0.f;
        const float before=end-sign*radius;
        const int steps=std::max(1,int(std::ceil(std::abs(before-begin)/2.5f)));
        for (int n=0;n<=steps;++n) {
            const float s=lerp(begin,before,float(n)/steps);
            add(road.at(s),id,road.halfWidth,sign*road.bank(s));
        }
        if (last) break;
        route.nodes.push_back(sign>0 ? road.b : road.a);
        begin=departure+radius*nextSign;
        const float join=route.distance;
        if (radius>0) {
            const V3 p=road.at(before),q=road.at(end),r=out.at(begin);
            const int count=std::max(12,int(radius*2.f));
            for (int j=1;j<=count;++j) {
                const float t=float(j)/count;
                const V3 v=lerp(lerp(p,q,t),lerp(q,r,t),t);
                add(v,t<.5f ? id : next,width);
            }
        }
        const float station=.5f*(join+route.distance);
        if (radius>0) c.turns.push_back({station,angle,0,next});
        else if (out.kind==Street::Ramp && road.kind!=Street::Ramp) {
            // Most ramps leave to the right, but one from a street can also bend left.
            const V3 ahead=out.at(clamp(departure+100.f*nextSign,0.f,out.length()));
            const float side=cross(a,(ahead-road.at(end)).xy());
            c.turns.push_back({station,std::copysign(25.f,side),0,next});
        }
        if (radius>0 || out.kind==Street::Ramp || road.kind==Street::Ramp)
            c.checkpoints.push_back(route.distance+24.f);
    }

    const int count=int(c.arc.size());
    c.curvature.resize(count);
    c.pace.resize(count);
    // Curvature on the 3D alignment controls braking and the arrows for
    // continuous bends like Highbank, where there is no turn at a node.
    for (int i=0;i<count;++i) {
        const float s=c.arc[i];
        const V2 p=route.line[i].xy();
        const V2 a=p-c.at(s-4).p.xy(),b=c.at(s+4).p.xy()-p;
        const float curvature=2.f*cross(a,b)/std::max(.01f,len(a)*len(b)*len(a+b));
        c.curvature[i]=curvature;
        const float slope=std::copysign(std::tan(c.bank[i]),c.bank[i]*curvature);
        c.pace[i]=std::min(120.f,std::sqrt(bankedCorner(1.27f,slope)/std::max(.0001f,std::abs(curvature))));
    }
    // A second sweep looks through the stripe into the next lap.
    for (int lap=0;lap<(c.circuit ? 2 : 1);++lap) {
        if (c.circuit) c.pace.back()=std::min(c.pace.back(),c.pace.front());
        for (int i=count-2;i>=0;--i) c.pace[i]=std::min(c.pace[i],
            std::sqrt(c.pace[i+1]*c.pace[i+1]+2*10.f*(c.arc[i+1]-c.arc[i])));
    }
    // Take one direction cue per continuous sweeping bend. Avoid doubling
    // up the spoken-style turn call where a street turn is already marked.
    const float bend=c.closed() ? .003f : .0048f;
    for (int i=1;i<count-1;) {
        if (std::abs(c.curvature[i])<bend) {++i;continue;}
        const int first=i;
        int last=i;
        const float sign=std::copysign(1.f,c.curvature[i]);
        for (;i<count-1 && c.arc[i]-c.arc[last]<26.f;++i) {
            if (c.curvature[i]*sign<-bend) break;
            if (c.curvature[i]*sign>.6f*bend) last=i;
        }
        const V2 in=c.at(c.arc[first]-4).tangent.xy(),out=c.at(c.arc[last]+4).tangent.xy();
        float degreesTurn=degrees(std::atan2(cross(in,out),dot(in,out)));
        // A loop past 180 degrees still turns the way it bends.
        if (std::abs(degreesTurn)>90.f && degreesTurn*sign<0) degreesTurn+=360.f*sign;
        if (std::abs(degreesTurn)<22.f || c.arc[last]-c.arc[first]<20.f) continue;
        const float s=c.arc[first]+std::min(32.f,.35f*(c.arc[last]-c.arc[first]));
        if (std::none_of(c.turns.begin(),c.turns.end(),[&](const auto& turn){return std::abs(turn.s-s)<100.f;}))
            c.turns.push_back({s,degreesTurn,0,route.roads[first]});
    }
    std::sort(c.turns.begin(),c.turns.end(),[](const auto& a,const auto& b){return a.s<b.s;});
    for (auto& turn:c.turns) {
        turn.speed=c.targetSpeed(turn.s);
        for (int n=1;n<=12;++n) turn.speed=std::min(turn.speed,c.targetSpeed(turn.s+3.f*n));
    }
    std::vector<float> gates;
    float last=0;
    auto span=[&](float to) {
        const float length=to-last;
        const int splits=jump && last<c.jumpEnd ? 1 : std::max(1,int(std::ceil(length/330.f)));
        for (int n=1;n<splits;++n) {
            float s=lerp(last,to,float(n)/splits);
            for (const auto& t:c.turns)
                if (std::abs(t.s-s)<24.f) s=t.s+27.f;
            if (s>last+48.f && s<to-48.f && (gates.empty() || s-gates.back()>48.f)) gates.push_back(s);
        }
        gates.push_back(to);
        last=to;
    };
    if (c.closed()) {
        // A few seconds between gates on the banking, and as close as on a street in the infield.
        float time=0;
        for (float s=0;s<c.length()-330.f;s+=10.f) {
            time+=10.f/c.targetSpeed(s);
            if (time<8.f || s-last<240.f || std::any_of(c.turns.begin(),c.turns.end(),[&](const auto& t){return std::abs(t.s-s)<27.f;})) continue;
            gates.push_back(last=s);
            time=0;
        }
        gates.push_back(c.length());
    } else {
        for (float s:c.checkpoints) if (s-last>48.f && s<c.length()-48.f) span(s);
        span(c.length());
    }
    c.checkpoints=std::move(gates);
}

int segmentAt(const Course& course,float s) {
    const auto& a=course.arc;
    return std::clamp(int(std::upper_bound(a.begin(),a.end(),s)-a.begin())-1,0,int(a.size())-2);
}

} // namespace

bool Course::closed() const {return zone==Zone::Speedway;}

bool Course::leaves(int node,int road) const {
    return std::ranges::count(route.nodes,node) &&
        std::ranges::none_of(itinerary,[&](int id) {return std::abs(id)==road;});
}

Hit Course::at(float s) const {
    if (s<0 && closed()) {
        // The grid stands on the last metres of the lap, which can bend.
        Hit grid=at(s+length());
        grid.s=s;
        return grid;
    }
    Hit result;
    const int i=segmentAt(*this,s);
    const auto& line=route.line;
    const float t=(s-arc[i])/(arc[i+1]-arc[i]);
    result.segment=i;
    result.road=route.roads[t<.5f ? i : i+1];
    result.s=s;
    result.p=lerp(line[i],line[i+1],t);
    const int before=std::max(0,i-1),after=std::min(int(line.size())-1,i+2);
    const V3 tangent=unit(line[i+1]-line[i]);
    result.tangent=unit(lerp(unit(line[i+1]-line[before]),unit(line[after]-line[i]),sat(t)));
    if (s<0 || s>length()) result.tangent=tangent;
    result.halfWidth=lerp(width[i],width[i+1],sat(t));
    result.bank=lerp(bank[i],bank[i+1],sat(t));
    result.distance=0;
    result.groundZ=result.p.z;
    return result;
}

float Course::targetSpeed(float s)const {
    const int i=segmentAt(*this,s);
    return lerp(pace[i],pace[i+1],sat((s-arc[i])/(arc[i+1]-arc[i])));
}

void buildCourses(City& city) {
    city.courses.clear();
    trace(city,Zone::Crown,"Crown Encore","The Saltglass valets run one lap for each tower.",
          1,2,84,84,-1,{30,-20,19,-9,-6,-4,5,-15,16,28});
    trace(city,Zone::Lantern,"Three Ladles Circuit","Last one back to the quay buys broth for the auction crew.",
          3,1,86,86,-1,{102,119,135,138,154,156,-142,141,-126,-304,-302,219,-90,-88,89,-103,-101});
    trace(city,Zone::WestQuay,"The Last Sailing","Race to the railway refuge where Iona Venn's convoy found shelter.",
          3,1,65,65,108,{179,-166,-149,-132,-129,-113,-96,-79,-76,297,299,300,-64,63,-57,-48,-45,241,242});
    trace(city,Zone::Breakwater,"Manual Release","The night shift starts at the handwheel stamped 00:29.",
          2,1,215,140,660,{-251,253,284,271,272,279,224,225,-316,388,-389});
    trace(city,Zone::Kiln,"Rimehook Return","The road belongs to the drivers when the last fish bin comes back.",
          3,1,80,144,-1,{200,209,-214,-213,310,-313,-319,-211,-202,-199});
    trace(city,Zone::Helix,"Double Reading","The lab crew clocks you out of Bay Tunnel. The gate crew clocks you on Tidemark.",
          5,1,118,118,279,{263,-232,-73,-66,-63,64,-300,-299,-297,-218});
    trace(city,Zone::Northline,"Ticket 814","Race down to the railway refuge where the night clerk counted 814 arrivals.",
          4,1,1560,1560,108,{-402,385,-307,-308,-243,-47,-45,241,242});
    trace(city,Zone::Highbank,"Bronze Headlight","Climb for the drivers who lit the bends. Turn at Beacon Line for Crown.",
          3,1,1900,1900,1160,{401,398});
    trace(city,Zone::Lantern,"Supper Ice","Bring the evening ice down Wick Terrace before the fish stalls run warm.",
          3,1,400,400,110,{-376,178,-164,163,-149,148,150,153});
    trace(city,Zone::Highbank,"Last Lamp Down","The drivers who lit the blind turns were the last ones home.",
          3,1,1640,1640,270,{-401,400,-372});
    trace(city,Zone::Kiln,"One Empty Seat","Kiln van crews carry the anniversary's empty seat home to West Quay.",
          4,1,90,90,140,{338,-313,-311,-212,-203,350,351,392,14,27,298,-297,76,78,81,98,114,116,-102,101,103,105,-91,90,-303,304,126,143,305,316,-225,-224,-223,247});
    trace(city,Zone::Crown,"White Square","A white square on the door meant a free ride home from Crown to Kiln.",
          3,1,676,676,2400,{256,367,366,361,-358,370,-351,-350,-201,202,-208,209,-214,381,405});
    trace(city,Zone::Northline,"Warm Coat","The depot laundry keeps one dry coat for the first driver back from Helix.",
          3,2,150,150,-1,{49,51,53,-384,383,-237,-69,-61,-58,-50});
    trace(city,Zone::Helix,"Slow Cooling","The Anneal Street glass crew makes the lab's tide tubes and races while each batch cools.",
          3,2,400,400,-1,{-315,-239,-317,-238,-333,-383,384,62,71,321});
    trace(city,Zone::WestQuay,"Eleven Minutes","Cross High Bridge the way Iona Venn did, before the ferry board reads 00:40.",
          2,1,512,512,620,{-229,318,-302,-44,-37,36,226,332,227,290,-274,277,278,-272,-271,281,255,-252});
    trace(city,Zone::Crown,"Brass Letters","Iona Venn's name is set in brass on the climb off the waterfront.",
          5,1,400,400,-1,{-312,393,394,395,10,374,400,-372,109,-304,-318});
    trace(city,Zone::Kiln,"Black Clay","The brick crews ran wet clay up from the channel. The last cart home swept the kiln.",
          4,1,720,720,-1,{-338,-342,-345,348,340,193,201,-194,309,212,311,313});
    trace(city,Zone::Northline,"Dry Room Key","The night clerk sends one spare key across the bay before the Crown hotel fills.",
          4,1,120,120,90,{326,327,244,306,307,-51,52,60,62,237,-335,-336,-477,-334,-226,-25,-23,24,-34,-32});
    trace(city,Zone::Kiln,"Over the Blue Band","Cross high above the flood line, then bring the catch in by the market's upper lane.",
          2,1,4020,4020,1300,{353,-371,-360,364,357,356,406,-316,-322,185,377});
    trace(city,Zone::Helix,"Seven Dry Days","Helix crews race to the Exchange and back to check Crown's seven days of backup power.",
          3,1,2630,2630,-1,{-351,-350,-194,309,-210,-208,-200,-197,-189,-186,-301,-299,-298,39,-29,-26,391});

    // The oval's three roads follow each other from the pit entry. The infield circuit replaces the middle one.
    const auto named=[&](std::string_view name) {return int(std::ranges::find(city.roads,name,&Road::name)-city.roads.begin());};
    const int stretch=named("Sable Speedway"),infield=named("Infield Circuit");
    const float line=-speedway::PitIn;
    trace(city,Zone::Speedway,"Left at the Lights","The dock pilots settled one argument here in five laps, and nobody lifted first.",
          4,5,line,line,-1,{stretch,stretch+1,stretch+2});
    trace(city,Zone::Speedway,"Paddock Keys","The last crew back to the paddock locks up for everyone.",
          3,3,line-40,line,-1,{stretch,infield,stretch+2});

    trace(city,Zone::Crown,"Quay Dash","The fish vans get a clear run up the boulevard before dawn.",
          1,1,90,90,120,{-221,-220,-33,-20,-7});
    trace(city,Zone::Crown,"Closing Bell","The brokers bet on who can clear Crown first when the Exchange closes.",
          1,1,90,90,190,{28,30,32,34,36,226});
    trace(city,Zone::Crown,"Cinder Sweep","Follow the coal carts around the long bend into Lantern.",
          2,1,90,90,390,{43,44,302,304});
    trace(city,Zone::Crown,"Small Change","The Mint couriers race for loose change all the way to Shore Street.",
          3,1,90,90,110,{-23,-21,-19,-17,-5,-2,3,16,29,-39,218});
    trace(city,Zone::Helix,"Supper Bell","Reach North Bank before the canteen rings the supper bell.",
          1,1,150,150,330,{63,65,-59,-50,-47,-45,-314,-217});
    trace(city,Zone::Helix,"Glass Duty","Two laps around campus settle who washes the glassware.",
          4,2,130,130,-1,{58,61,70,-74,-73,-72,-64,-55,54,57,65,-59});
    trace(city,Zone::Kiln,"By Ear","The Flint Street crew can tell who's driving by the sound coming off Temper Road.",
          3,2,136,136,-1,{192,309,-210,-208,-200,199,-193});
    trace(city,Zone::Helix,"First Crate","Thread the side streets to Port Road before the fish trucks line up.",
          5,1,156,156,155,{-60,61,69,71,-75,-74,232,233,-188,189,-195,196,204,207,214,215,216});
    trace(city,Zone::Highbank,"First Light","The early shift takes Beacon Line to see the sun rise over Northline.",
          1,1,120,120,300,{396,-403});
    trace(city,Zone::Highbank,"Half Squares","Follow the white half-squares down the switchbacks to Crown.",
          4,1,490,490,140,{-354,-355,-366,-367,-256,-228,-227,-332,-226});
    trace(city,Zone::Highbank,"Scenic Fare","Northline cabbies take the long way home over Signal Hill.",
          5,1,440,440,1140,{259,-239,-323,337,246,306});
    trace(city,Zone::Northline,"Tunnel Choir","The night crew can name every engine before it clears the west portal.",
          1,1,560,560,1150,{-325,-482,-324,-264,-276});
    trace(city,Zone::Northline,"Crew Bus","Beat the crew bus across Lodestar Bridge to the Skyport.",
          3,1,105,105,550,{343,344,345,342,413,414,415,416,417,418,-419});
    trace(city,Zone::Helix,"Two Crossings","The Helix crew takes Sounding Bridge out and Crown Gallery home.",
          4,1,1200,1200,2200,{353,-371,-360,-365,-359,-358,370});
    trace(city,Zone::Skyport,"Rush Bag","The last bag off the plane belongs to a deckhand on Tideway.",
          3,1,210,210,130,{443,451,-416,-415,-414,-413,338,-310,-205,-196});
    trace(city,Zone::Breakwater,"Gate Watch","The gate crew takes the long way to breakfast on Port Road.",
          3,1,800,800,150,{251,389,390,-311,-216});
    trace(city,Zone::WestQuay,"Shift Whistle","The fitters race from Outer Quay to Survey Road before the shift whistle blows.",
          3,1,350,350,130,{406,-225,278,-272,-271,-270,-269,285,-235,-234,215,-211,210,-203});
    trace(city,Zone::WestQuay,"Two Tides","The quay pilots race once for the flood tide and once for the ebb.",
          4,2,120,120,-1,{274,291,-332,334,477,336,335,333,294,267,268,269,270,271,272,273});
    trace(city,Zone::Northline,"Night Mail","Bring the second load of air mail back before the Northline train pulls out.",
          5,2,120,120,-1,{265,266,267,287,235,236,-338,413,414,415,416,417,426,436,437,-440,-431,-430,423,-411,-410,-409,-408,-407,-356,-357,-229,-312,-228,-227,292,276,264,324,482,325});

    // These three grids start on the powered run-ups, with the first gate after landing.
    trace(city,Zone::Lantern,"Platform Rush","Jump onto Sable and beat the station whistle to Platform Street.",
          3,1,441,88,300,{275,276,264,324,485,-242,245},&Jumps[4]);
    trace(city,Zone::Crown,"The Kiln Ledger","The tally clerk left the ledger across the water. Get it back before the first load rolls out.",
          4,1,340,174,710,{301,186,189,197,200,208,-202,201,203,212,311},&Jumps[0]);
    trace(city,Zone::WestQuay,"Above the Sound","The pilots on Sounding Bridge flash their lights when the first car clears the rise.",
          4,1,292,102,1400,{363,360,371,-353},&Jumps[1]);
    for (Course& course:city.courses) {
        buildBarricades(city,course);
        shutStreets(city,course);
    }
}

} // namespace night
