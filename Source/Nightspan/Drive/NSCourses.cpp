#include "NSGame.h"
#include "NSSpeedway.h"

namespace night {
namespace {

// A signed road is the direction on the actual city graph. Start, entry and
// finish stations always use the road's native distance from its A junction.
void trace(City& city, Zone zone, std::string_view name, std::string_view story,
           int rating, int laps, float pad, float start, float finish,
           std::initializer_list<int> itinerary) {
    auto& c=city.courses.emplace_back();
    c.name=name;
    c.story=story;
    c.zone=zone;
    c.rating=rating;
    c.laps=laps;
    c.circuit=finish<0;
    c.itinerary=itinerary;
    c.pad=laneSpawn(city,std::abs(*itinerary.begin()),pad,*itinerary.begin()>0);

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
        const int splits=std::max(1,int(std::ceil(length/330.f)));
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
    for (Course& course:city.courses) {
        buildBarricades(city,course);
        shutStreets(city,course);
    }
}

} // namespace night
