#include "NSRoads.h"
#include "NSSkyport.h"
#include "NSSpeedway.h"
#include <cassert>

// The Skyport's road plan. Everything mirrors about the middle of the terminal, except the direction of the
// one-way ramps. Three levels cross at each end of the terminal: arrivals and the side roads on the ground,
// departures above them, and the expressway over both.
namespace night {
namespace {
using namespace skyport;
constexpr float Middle=Terminal.center.x;
constexpr float Trunk=placed(3880), TrunkLevel=21.5f; // Expressway between the bridges.
constexpr float Kerbside=placed(4035), Airside=placed(3520);  // Ground avenues south and north of the interchange.
constexpr float Ground=6, Upper=Departures.z;
constexpr float Landfall=2340; // The bridges cross the bay due south from here.
constexpr float CrestLevel=34, Bend=460; // As high as a climb under 9 percent allows, and straight past the last stay.

constexpr float across(float side,float reach) {return Middle+side*reach;}
constexpr float Fork=1430, Hub=900, Turnoff=560; // From the middle to each junction.

void trunk(City& city) {
    constexpr std::string_view name="Skyport Expressway";
    for (float side:{-1.f,1.f}) {
        const std::string_view bridge=side<0 ? "Halyard Bridge" : "Lodestar Bridge";
        const float x=side*Landfall,fork=across(side,Fork);
        if (side<0) splitStreet(city,{x,2200,Ground},true);
        greenWave(city.nodes[roadNode(city,{x,2200,Ground})],0);
        expressApproach(city,bridge,{x,2200},{x,2252});
        auto path=fillets({{x,2252},{x,Trunk},{fork,Trunk}},Bend);
        static_assert(Trunk-Bend>SkyportCrest+300);
        for (float y:{CityEdge,SkyportCrest-150,SkyportCrest,SkyportCrest+150,SkyportCrest+300}) tangentVertex(path,{x,y,Ground});
        const float length=float(horizontalLength(path));
        liftPath(path,[=](float s) {
            constexpr float crest=SkyportCrest-2252,rise=CrestLevel-Ground;
            return rise*gradeFraction(s-20,crest-20,140)
                 - (CrestLevel-TrunkLevel)*gradeFraction(s-crest,length-crest-115,300);
        });
        path.back().z=TrunkLevel;
        auto at=[&](float y) {
            return std::find_if(path.begin(),path.end(),[=](V3 p) {return p.x==x && p.y==y;});
        };
        const auto shore=at(CityEdge),far=at(SkyportCrest+300);
        addRoad(city,bridge,Street::Express,Deck::Viaduct,{path.begin(),shore+1});
        addRoad(city,bridge,Street::Express,Deck::HighBridge,{shore,far+1});
        addRoad(city,bridge,Street::Express,Deck::Viaduct,{far,path.end()});
        addRoad(city,name,Street::Express,Deck::Viaduct,
                fillets({{fork,Trunk},{across(side,Hub+350),Trunk}},500,TrunkLevel));
        addRoad(city,name,Street::Express,Deck::Viaduct,
                fillets({{across(side,Hub+350),Trunk},{across(side,Hub-350),Trunk}},500,TrunkLevel));
    }
    // Rise once more in front of the terminal, for the view over the runways to the skyline.
    auto view=fillets({{across(-1,Hub-350),Trunk},{across(1,Hub-350),Trunk}},500,TrunkLevel);
    liftPath(view,[length=float(horizontalLength(view))](float s) {
        return 8*smooth(110,length*.5f,std::min(s,length-s));
    });
    addRoad(city,name,Street::Express,Deck::Viaduct,std::move(view));
    for (float side:{-1.f,1.f})
        diamond(city,side<0 ? "SW" : "SE",{across(side,Hub),Trunk},{1,0},[](float s) {
            return Ground+(TrunkLevel-Ground)*gradeFraction(350-s,275,50);
        });
}

void groundRoads(City& city) {
    constexpr float ringOut=515,ringIn=345,bay=placed(3750.2f); // Around each garage. The gates' forecourts start behind the walk.
    for (float side:{-1.f,1.f}) {
        const float hub=across(side,Hub),out=across(side,ringOut),in=across(side,ringIn);
        const std::string_view name=side<0 ? "West Concourse" : "East Concourse";
        street(city,{hub,Kerbside},{hub,Trunk+75},name,Street::Avenue);
        street(city,{hub,Trunk+75},{hub,Trunk-75},name,Street::Avenue);
        greenWave(city.nodes[roadNode(city,{hub,Kerbside,Ground})],0);
        addRoad(city,"Airfield Road",Street::Avenue,Deck::Ground,
                fillets({{hub,Trunk-75},{hub,Airside},{out,Airside}},60)).limit=70/3.6f;
        street(city,{out,Airside},{in,Airside},"Airfield Road",Street::Avenue);
        constexpr std::string_view ring="Garage Row";
        constexpr float lane=4;
        street(city,{out,Airside},placed(out,3710),ring).halfWidth=lane;
        addRoad(city,ring,Street::Local,Deck::Ground,
                fillets({placed(out,3710),{out,bay},{in,bay},{in,Airside}},18)).halfWidth=lane;
    }
    street(city,{across(-1,ringIn),Airside},{across(1,ringIn),Airside},"Airfield Road",Street::Avenue).limit=70/3.6f;

    const float west=across(-1,Hub),east=across(1,Hub);
    addRoad(city,"Arrivals",Street::Avenue,Deck::Ground,
            fillets({{west,Kerbside},{west+160,Kerbside},{west+240,Arrivals.y},{east-240,Arrivals.y},
                     {east-160,Kerbside},{east,Kerbside}},150,Arrivals.z)).halfWidth=Arrivals.halfWidth;
    addRoad(city,"Perimeter Road",Street::Avenue,Deck::Ground,
            fillets({{west,Kerbside},{-1870,Kerbside},placed(-1870,4600),placed(1930,4600),{1930,Kerbside},{east,Kerbside}},110)).limit=100/3.6f;
}

void upperRoads(City& city) {
    constexpr float spurY=placed(3780); // Where the northern ramps meet the spurs.
    Road& deck=addRoad(city,"Departures",Street::Avenue,Deck::Viaduct,
                       fillets({{across(-1,Turnoff),Departures.y},{across(1,Turnoff),Departures.y}},100,Upper));
    deck.halfWidth=Departures.halfWidth;
    deck.levelShoulder=true;
    for (float side:{-1.f,1.f}) {
        const float x=across(side,Turnoff);
        const V3 kerb{x,Departures.y,Upper},spur{x,spurY,Upper},fork{across(side,Fork),Trunk,TrunkLevel};
        constexpr std::string_view name="Skyport Loop";
        addRoad(city,name,Street::Avenue,Deck::Viaduct,fillets({kerb.xy(),spur.xy()},100,Upper));

        // Wind down once around, pass beneath the spur and land beside the garage.
        constexpr float turn=68,row=placed(3710);
        const V3 landing{across(side,515),row,Ground};
        auto loop=fillets({spur.xy(),{x,row-2*turn},{x+side*2*turn,row-2*turn},{x+side*2*turn,row},landing.xy()},turn,Upper);
        liftPath(loop,[length=float(horizontalLength(loop))](float s) {
            return (Ground-Upper)*gradeFraction(s-90,length-160,90);
        });
        loop.back()=landing;
        addRoad(city,name,Street::Avenue,Deck::Viaduct,std::move(loop)).limit=50/3.6f;

        // Straight onto departures from the expressway, and back onto it, without a signal in the city's way.
        for (bool north:{true,false}) {
            const bool entering=north==(side<0);
            const V3 end=north ? spur : kerb;
            auto path=rampFork(fork,{-side,0},side*(fork.y-end.y),54);
            const auto tail=fillets({path.back().xy(),end.xy()},100,TrunkLevel);
            path.insert(path.end(),tail.begin()+1,tail.end());
            liftPath(path,[length=float(horizontalLength(path))](float s) {
                return (Upper-TrunkLevel)*gradeFraction(s-280,length-280-120,120);
            });
            path.back()=end;
            if (entering) std::reverse(path.begin(),path.end());
            addRoad(city,entering ? "City Flyover" : "Departures Flyover",Street::Ramp,Deck::Viaduct,std::move(path)).limit=80/3.6f;
        }
        greenWave(city.nodes[roadNode(city,kerb)],0);
        greenWave(city.nodes[roadNode(city,spur)],0);
    }
}
} // namespace

// Lowered kerbs, wherever cars leave the road for the paving beside it.
void skyportKerbs(City& city) {
    auto open=[&](V2 p,float width,float z=Ground) {
        const Hit h=city.sample({p,z});
        if (h.valid()) city.roads[h.road].driveways.push_back({h.s,h.offset>0 ? 1.f : -1.f,width});
    };
    for (const auto& pair:GarageGates) for (V2 gate:pair) open(placed(gate.x,3744),GateWidth);
    for (const Opening& o:Openings) open(o.p,o.width);
    for (V2 gate:speedway::Gates) open(gate,speedway::GateWidth);
    // The departures deck runs level into the terminal's forecourt.
    open({Terminal.center.x,Departures.y+Departures.halfWidth},2*Terminal.half.x,Upper);
}

void skyportRoads(City& city) {
    trunk(city);
    groundRoads(city);
    upperRoads(city);
}

} // namespace night
