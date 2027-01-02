#include "NSBayCourse.h"
#include "NSGame.h"

namespace night {

Game::Listing Game::listing(Mode mode,int index) {
    if (mode==Mode::Boat) {
        const Hull& h=Hulls[std::size_t(index)];
        return {h.name,int(h.kind),h.original,h.bow+h.stern,2*h.halfBeam};
    }
    const auto& a=skyport::airframe(skyport::planeAt(index));
    return {a.name,int(a.kind),a.original,a.nose+a.tail,2*a.halfSpan};
}

int Game::craft(Mode mode) const {
    if (mode==Mode::Boat && skipper.active) return int(skipper.boat.vessel);
    if (mode==Mode::Plane && pilot.active) return skyport::planeIndex(pilot.plane.craft);
    return craftIndex[int(mode)];
}

Mode Game::offers() const {
    return screen==Screen::Garage && !choosing() ? craftAt(nearbyGarage()) : Mode::Road;
}

void Game::startCraft() {
    const Mode craft=craftMenu();
    if (craft==Mode::Road) return;
    if (mode()!=craft) {
        // The road vehicle waits on its own pad.
        const float charge=player.nitro;
        player=spawnVehicle(ownModel,GaragePads[homePad(craft)].parked());
        player.nitro=charge;
        breakTireMarks();
        ++room.cuts;
        nav={};
        lastView=View::Chase;
    }
    accumulator=0;
    noticeTime=0;
    const int index=craftIndex[int(craft)],livery=liveries[int(craft)][index];
    if (craft==Mode::Plane) parkPlane(planeChoice(),livery);
    else launchBoat(Vessel(index),livery);
}

void Game::parkCraft() {
    if (pilot.active) parkPlane(pilot.plane.craft,pilot.plane.livery);
    else if (skipper.active) launchBoat(skipper.boat.vessel,skipper.boat.livery);
}

void Game::leaveCraft() {
    const int pad=homePad(mode());
    if (pad<0) return;
    nav={};
    setVehicle(ownModel,GaragePads[pad].parked());
    lastView=view;
    noticeTime=0;
}

// Streaming, the clock and the map follow the craft without putting it in the tire solver.
void Game::locateCraft() {
    const auto follow=[&](const auto& body) {
        player.p=body.p;
        player.yaw=body.yaw;
        player.pitch=body.pitch;
        player.roll=body.roll;
        player.velocity=body.velocity;
    };
    if (pilot.active) {
        follow(pilot.plane);
        // The plane holds its launch trim, but the player is stationary until release.
        if (pilot.startPad>=0) player.velocity={};
    } else follow(skipper.boat);
}

void Game::cutToCraft() {
    pilot.last=pilot.plane;
    skipper.last=skipper.boat;
    locateCraft();
    previous=player;
    filtered={};
    rig={};
    if (pilot.active) rig.followPlane(pilot.plane,*city,{},Screen::Drive,lastView,0,aspect,&pilot);
    else rig.followBoat(skipper.boat,*city,sea,{},Screen::Drive,lastView,0);
    lastLens=rig.lens;
    traffic.populateNearby=true;
    traffic.decisionClock=0;
    resetTime=0;
}

namespace {
// At rest in open water, with the lens behind it.
void layAt(Game& game,V3 p,float yaw) {
    const Boat old=game.skipper.boat;
    Boat& boat=game.skipper.boat=Boat{.vessel=old.vessel,.livery=old.livery,.p={p.xy(),game.sea.at(p.xy()).z},.yaw=yaw,.nitro=old.nitro,.spent=old.spent,.damage=old.damage,.flooded=old.flooded};
    game.skipper.outside=0;
    game.skipper.slalom={};
    game.player.earning={.from=boat.p};
    game.cutToCraft();
}
} // namespace

void Game::launchBoat(Vessel vessel,int livery) {
    const CraftPad pad=craftPad(Mode::Boat);
    // Its bottle fills up on the way back to the dock, not by travelling there.
    const float charge=skipper.active ? skipper.boat.nitro : 1.f;
    pilot={};
    skipper={};
    skipper.active=true;
    skipper.boat.nitro=charge;
    skipper.boat.vessel=vessel;
    skipper.boat.livery=livery;
    skipper.clear.fill({pad.p,pad.yaw});
    departing=true;
    layAt(*this,pad.p,pad.yaw);
}

Vehicle Game::waitingCar() const {
    Vehicle car=spawnVehicle(ownModel,GaragePads[homePad(mode())].parked());
    integrateVehicle(car,{},*city,FixedDt,weather.wet);
    return car;
}

void Game::overlook(V3 from,float dt) {
    // Traffic sees a viewpoint above the street, without a car to collide against.
    player.overboard=true;
    if (room.together() && !(race.active && race.craft)) raceContacts(from,dt); // Its streets belong to everybody.
    else if (player.p.z<600 && len2(Skipper::landward(player.p.xy()))==0)
        traffic.tick(*city,player,seconds,dt,trafficTarget(*city,player,traffic.density,race.active),from);
    else traffic.cars.clear();
    player.overboard=false;
}

void Game::friendWakes() {
    for (const auto& r:race.rivals)
        if (r.out()==Mode::Boat && len2(r.skipper.boat.p-player.p)<900.f*900.f) sea.stir(r.skipper.boat,FixedDt);
}

void Game::craftIdle() {
    previous=player;
    pilot.last=pilot.plane;
    skipper.last=skipper.boat;
    lastLens=rig.lens;
    // The fixed-wing cockpit interpolates the pilot's look separately from the lens.
    if (pilot.active && lastView==View::Cockpit && rig.lens.hideCar && !skyport::rotorcraft(pilot.plane.craft))
        rig.lag={rig.orbit,rig.tilt,0};
    overlook(player.p,FixedDt);
    craftGuide();
}

void Game::craftGuide() {
    if (race.active && race.craft) return;
    followFriends();
    const Destination* goal=nav.goal();
    if (!goal || (goal->seat>=0 && !friendCar(goal->seat))) return;
    if (len2(player.p.xy()-goal->p.xy())>30.f*30.f || std::abs(player.p.z-goal->p.z)>60) return;
    if (hud) notify(std::string(goal->name)+" reached");
    nav={};
}

static std::string recordName(std::string_view what,const Boat& boat) {return std::string(what)+" "+std::string(hullOf(boat.vessel).name);}

// What there is to do on the bay: the speed trap, the slalom and jumps. The best of each boat is kept.
void Game::bayCourse(float dt) {
    Boat& boat=skipper.boat;
    const V2 from=skipper.last.p.xy(),to=boat.p.xy();
    const auto crossed=[&](float y) {return (from.y<y)!=(to.y<y);};
    const auto result=[&](std::string_view what,float value,bool least,const auto& text) {
        const std::string name=recordName(what,boat);
        const float best=records.score(name,0);
        records.scored(name,0,value,least);
        if (hud) notify(std::string(what)+"   "+text(value)+(best<=0 ? "" : (least ? value<best : value>best) ? "   New best" : "   Best "+text(best)));
    };

    if (const V2 mark=bay::SpeedTrap[0]; crossed(mark.y) && to.x>mark.x && to.x<bay::SpeedTrap[1].x)
        result("Speed trap",len(boat.velocity.xy())*(3600.f/MetersPerMile),false,[](float v) {return std::to_string(std::lround(v))+" mph";});

    constexpr int Last=int(bay::Slalom.size())-1;
    auto& run=skipper.slalom;
    const auto gate=[&](int i) {return bay::Slalom[std::size_t(run.south ? Last-i : i)];};
    const auto through=[&](const bay::Gate& g) {return crossed(g.p.y) && std::abs(to.x-g.p.x)<g.half;};
    if (run.passed>0) {
        run.time+=dt;
        const bay::Gate next=gate(run.passed);
        if (crossed(next.p.y)) {
            if (!through(next)) ++run.missed;
            if (run.passed++==Last) {
                const float time=run.time+Skipper::Penalty*float(run.missed);
                run={};
                result("Slalom",time,true,raceTime);
            }
        } else if (len2(to-next.p)>150.f*150.f) run={}; // Gone elsewhere.
    }
    // The first gate starts it, and starts it afresh.
    if (run.passed<=1) for (const bool south:{false,true})
        if (through(bay::Slalom[std::size_t(south ? Last : 0)]) && (to.y>from.y)==south) run={1,0,south,0};

    auto& leap=player.earning;
    if (boat.air>0) {
        leap.air=boat.air;
        leap.rise=std::max(leap.rise,boat.p.z-leap.from.z);
        return;
    }
    // Landed the right way up. A hop over a wave is not worth a word.
    if (const float distance=len((boat.p-leap.from).xy()); leap.air>.9f && !boat.capsized) {
        const float won=std::min(.4f,.2f*leap.air);
        player.flown={leap.air,leap.rise,distance};
        boat.nitro=std::min(1.f,boat.nitro+won);
        moment(Moment::Air,won);
        const std::string name=recordName("Jump",boat);
        const float best=records.score(name,0);
        records.scored(name,0,distance,false);
        if (hud && best>0 && distance>best) notify("Longest jump   "+distanceLabel(distance));
    }
    leap={.from=boat.p};
}

void Game::boatStep(Controls input,float dt) {
    Boat& boat=skipper.boat;
    if (!input.reset) {
        resetTime=0;
        needResetRelease=false;
    } else if (!needResetRelease && (resetTime+=dt)>=1.f-1.e-6f) {
        needResetRelease=true;
        if (race.active && race.craft) return recoverCraft();
        const Spawn back=skipper.clear[0];
        layAt(*this,back.p,back.yaw);
        return;
    }
    previous=player;
    skipper.last=boat;
    lastLens=rig.lens;
    // The stick that steers trims as well, so that only counts where nobody steers by it: in the air.
    if ((input.pad || input.stick) && boat.air<.15f) input.pitch=0;
    if (input.tilt) input.steer=tiltTravel(clamp(input.steer,-1.f,1.f)); // Half a turn of the phone, as on the road.
    if (input.pad) input.steer=thumb.steady(input.steer,input.pressed); // Pressing it looks back.
    if (input.pad || input.stick) input.steer=lerp(input.steer,input.steer*input.steer*input.steer,.3f); // Finer around the middle, as on the road.
    const bool change=rig.cut || input.lookBack!=filtered.lookBack;
    filtered=input;
    ferrySolids(boat.p,seconds,traffic.movers);
    helm(boat,*city,sea,input,traffic.movers,dt,handling.gain(Handling::CrashRow));
    const auto warn=[&](std::string_view what) {notify(std::string(what)+"    "+std::string(key(Action::Repair,Keys::Road))+"  Repair");};
    if (const Boat& before=skipper.last; before.flooded<.95f && boat.flooded>=.95f) warn("Swamped");
    else if (before.flooded==0 && boat.flooded>0) warn("Taking on water");
    else if (before.damage.powerLoss<.30f && boat.damage.powerLoss>=.30f) warn("Power loss");
    sea.stir(boat,dt);
    friendWakes();
    if (!race.active) bayCourse(dt);
    if (skipper.beyond()) {
        skipper.outside+=dt;
        if (skipper.outside>=Skipper::Grace) {
            if (race.active && race.craft) return recoverCraft();
            const V2 home=Skipper::landward(boat.p.xy());
            layAt(*this,boat.p+V3{home,0},heading(home));
            notify("Back in the bay");
            return;
        }
    } else skipper.outside=0;
    if (!boat.aground && !boat.capsized && boat.impact==0 && boat.air==0 && len2(boat.p.xy()-skipper.clear[1].p.xy())>20.f*20.f)
        skipper.clear={skipper.clear[1],Spawn{boat.p,boat.yaw}};
    locateCraft();
    overlook(previous.p,dt);
    rig.cut=change;
    rig.followBoat(boat,*city,sea,input,Screen::Drive,lastView,dt);
    if (change) lastLens=rig.lens;
}
} // namespace night
