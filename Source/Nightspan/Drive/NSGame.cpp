#include "NSGame.h"
#include "NSSpeedway.h"
#include <bit>
#include <cctype>

namespace night {
float Game::Thumb::steady(float x, bool pressed) {
    if (pressed != down) {
        down = pressed;
        wait = int(past.size());
        past.fill(past.back());
    }
    if (wait > 0) {
        --wait;
        slip = clamp(x - past[0], -.25f, .25f); // More than that is steering.
    } else slip = damp(slip, 0.f, pressed ? .3f : 1.7f, FixedDt);
    std::shift_right(past.begin(), past.end(), 1);
    return past[0] = clamp(x - slip, -1.f, 1.f);
}

namespace {

float interpolateAngle(float a, float b, float t) {
    return a + wrapAngle(b - a) * t;
}

bool validPose(const Vehicle& v) {
    // Never pass a nonfinite pose into the spatial index or camera.
    return std::isfinite(len2(v.p)) && std::isfinite(len2(v.velocity)) &&
           std::isfinite(v.yaw) && std::isfinite(v.pitch) && std::isfinite(v.roll) &&
           std::isfinite(v.heave) && v.heave >= -2.f && v.heave < 100.f;
}

void changeDirection(Game& game) {
    // Never carry a throttle release ramp across a gear reversal.
    game.filtered.throttle = 0;
    game.filtered.gasTrigger = game.filtered.gasStick = game.filtered.burnout = false;
    game.filtered.launch = 0;
    game.player.accelDemand = 0;
    game.player.gear = game.player.gear < 0 ? 1 : -1;
    game.player.shiftTime = 0;
    game.directionHold = 0;
}

void samplePedals(Game& game, const Controls& raw) {
    Controls& input = game.filtered;
    const Vehicle& car = game.player;
    const bool driving = !everyday(car.model) && !game.paused() && car.gear>0 && !car.freeMotion() && !car.onLoop() && !car.rider.off() &&
                         !raw.reset && !raw.handbrake && !raw.nitro && car.burn==0;
    // Only a real overlap counts. The tires break loose over the last few meters of a stop.
    const float speed = car.groundSpeed();
    input.burnout = driving && raw.throttle>0 && raw.brake>0 && speed<=(input.burnout ? 4.f : 3.f);

    // An idle phone still reports tilt. Its pedals, like the keyboard's, always select direction.
    const bool phoneSteering = raw.tilt && raw.steer!=0;
    const bool analog = driving && !raw.directional && !phoneSteering && raw.brake==0 && (raw.gasTrigger || raw.gasStick);
    if (!analog || raw.throttle==0) {
        const bool arm = analog && speed<=.5f;
        input.gasTrigger = arm && raw.gasTrigger;
        input.gasStick = arm && raw.gasStick;
        input.launch = game.pedalTime = 0;
        return;
    }
    // Follow only the axis that actually traveled from rest. A held pedal cannot rearm on entry or reconnect.
    input.gasTrigger &= raw.gasTrigger;
    input.gasStick &= raw.gasStick;
    if (!input.gasTrigger && !input.gasStick) {
        input.launch = 0;
        return;
    }
    game.pedalTime += FixedDt;
    if (input.launch>0) {
        input.launch = raw.throttle>=.85f ? 1.f-smooth(.55f,.85f,game.pedalTime) : 0.f;
        if (input.launch>0) return;
    } else if (game.pedalTime<=.1f+1.e-6f) {
        if (raw.throttle>=.9f) {
            input.launch = 1;
            game.pedalTime = 0;
        }
        return;
    }
    input.gasTrigger = input.gasStick = false;
}

void sampleControls(Game& game, Controls raw, bool brakeTap) {
    raw.handbrake |= brakeTap;
    Controls& input = game.filtered;
    Vehicle& player = game.player;
    if (everyday(player.model)) raw.nitro = false;
    // The throttle and brake keys double as the elevator only after a fresh press.
    // Triggers and the transmitter's throttle never pitch the body.
    const bool aloft = game.jumping();
    game.heldGas = raw.throttle > .1f && (!aloft || game.heldGas);
    game.heldBrake = raw.brake > .1f && (!aloft || game.heldBrake);
    input.pitch = aloft || spec(player.model).bike ? clamp(raw.pitch, -1, 1) : 0.f;
    input.rudder = aloft ? clamp(raw.rudder, -1, 1) : 0.f;
    game.heldHandbrake = raw.handbrake && (aloft || game.heldHandbrake);
    if (game.heldHandbrake) raw.handbrake = false;
    const float speed = std::abs(player.speed());
    if (raw.directional) {
        const bool forward = raw.throttle > 0, backward = raw.brake > 0;
        const bool opposed = player.gear < 0 ? forward : backward;
        // Hold the service brake through a short stop, including on grades.
        // Sideways motion also blocks the shift. Both pedals together call for a burnout, which takes drive at once.
        const bool both = forward && backward;
        if (opposed && (!both || player.gear < 0) && !raw.handbrake && len(player.velocity.xy()) < .3f) {
            game.directionHold += FixedDt;
            if (both || game.directionHold >= .175f) changeDirection(game);
        } else {
            game.directionHold = 0;
        }
        if (player.gear < 0) std::swap(raw.throttle, raw.brake);
    }
    samplePedals(game, raw);
    const bool braking = raw.brake>0 && !input.burnout;
    if (braking) raw.throttle = 0;
    // The handbrake can engage on the same tick that the driver releases the throttle or brake.
    const bool releasingKey = input.directional && raw.throttle == 0 && raw.brake == 0;
    const bool drift=raw.handbrake && player.gear>0 && len(player.velocity.xy())>3.f &&
                     (std::abs(raw.steer)>.05f || std::abs(player.yawRate)>.25f ||
                      std::abs(cross(dir(player.yaw),player.velocity.xy()))>1.f);
    if ((raw.directional || releasingKey) && (braking || (raw.handbrake && !drift))) {
        raw.throttle = input.throttle = 0;
        player.accelDemand = 0;
    }
    float steer = clamp(raw.steer, -1, 1);
    // On a fast road the first half of the stick asks for less than its share of what a car's tires hold, so that small movements stay calm.
    const float middle = raw.handbrake || spec(player.model).bike ? 1.f : lerp(1.f, .45f, smooth(31.f, 87.f, speed));
    const auto eased = [&](float pushed) {return pushed * lerp(middle, 1.f, smooth(0.f, .5f, std::abs(pushed)));};
    if (aloft) {
        // The roll axis uses the same travel as a plane, independent of road speed and steering assists.
        input.steer = steer;
    } else if (raw.tilt) {
        float inward = 0;
        if (player.p.y > CityEdge) {
            const Hit road = game.city->sample(player.p, player.road);
            inward = std::tan(road.bank) * dot(dir(player.yaw), road.tangent.xy()) * std::copysign(1.f, steer);
        }
        // With the handbrake held, tilt sets how far the tail hangs out at any speed.
        input.steer = raw.handbrake ? tiltTravel(steer)
                                    : tiltSteer(spec(player.model), game.grounded(), speed, game.weather.wet, steer, inward);
    } else if (raw.stick) {
        input.steer = raw.handbrake ? steer : eased(stickSteer(spec(player.model), steer));
    } else if (raw.pad) {
        const float asked = eased(padSteer(game.thumb.steady(steer, raw.pressed), raw.handbrake));
        // A thumb lets go at once. At speed a car's wheels take a moment for the last bit, or its tail swings over to the other side.
        const float moment = raw.handbrake || spec(player.model).bike ? 0.f : .09f * smooth(25.f, 80.f, speed);
        input.steer = moment > 0 && std::abs(asked) < std::min(.15f, std::abs(input.steer)) ? damp(input.steer, asked, 1 / moment, FixedDt) : asked;
    } else if (raw.analog) {
        input.steer = lerp(steer, steer * steer * steer, .25f * sat(speed / 30));
    } else {
        // A tap nudges the car, a short hold reaches four fifths of the grip.
        // A longer hold asks for the tightest line. Countersteering answers at once.
        const Spec& car = spec(player.model);
        const float fast = smooth(14.f, 44.f, speed), tail = player.tail();
        const bool changing = input.steer * steer < 0, countering = std::abs(tail) > .08f && steer * tail < 0;
        // Discard outstanding demand in the old direction on an actual
        // reversal. The physical rack still has to travel through center.
        if (changing) input.steer = 0.f;
        const float full = rackShare(car, game.grounded(), speed, game.weather.wet, 1.f);
        const float easy = raw.handbrake || player.driftTime > 0 || countering ? 1.f : .8f * full;
        const float quick = steer == 0 ? lerp(.032f, .16f, fast) : lerp(.041f, .14f, fast);
        // Keep fine corrections below the limit and reach it sooner at highway speed.
        const float highway = smooth(22.f, 62.f, speed);
        const float build = lerp(lerp(.16f, .30f, smooth(30.f, 70.f, speed)), .18f, highway);
        const float creep = lerp(1.8f, .50f, highway);
        // Keep the first nudge precise, then let held keys and releases
        // keep up with the rider when the bike changes sides.
        const float pace = car.bike ? BikeLeanPace : 1.f;
        float remaining = FixedDt * game.tuning().gain(Handling::SteeringRow) * pace;
        if (steer != 0) {
            // Both thresholds move as the car slows. Spend the rest of this tick
            // in the next range so a held key cannot get stuck following one.
            const auto wind = [&](float limit, float travel) {
                const float gap = limit - std::abs(input.steer);
                if (gap <= 0 || remaining <= 0) return;
                const float used = std::min(remaining, gap * travel);
                input.steer = approach(input.steer, steer, used / travel);
                remaining -= used;
            };
            const float nudge = easy < 1.f ? .5f * middle * easy : easy;
            wind(nudge, quick * pace);
            if (easy > nudge) wind(easy, build / (easy - nudge));
            wind(1.1f * full, lerp(3.2f, .62f, highway));
        }
        input.steer = approach(input.steer, steer, remaining / (steer == 0 ? quick : creep));
    }
    const float gas = sat(raw.throttle), brake = sat(raw.brake);
    if (raw.analog && (!raw.directional || raw.stick || raw.pad)) {
        input.throttle = gas;
        input.brake = brake;
    } else {
        const Spec& car=spec(player.model);
        const bool parking=car.gentleReverse(player.gear);
        const float power=game.tuning().gain(Handling::AccelerationRow,car,player.gear);
        const float stop=game.tuning().gain(Handling::BrakingRow,car,player.gear);
        // At the default gain the road pedal reaches full in 110 ms.
        // Give the rider time to load the fork and keep reverse easy to trim.
        const float squeeze=car.bike ? .11f : parking ? .24f : .165f;
        const float pickup=parking ? .28f : .06f;
        input.throttle = approach(input.throttle, gas, FixedDt * power / (gas > input.throttle ? pickup : .04f));
        input.brake = approach(input.brake, brake, FixedDt * stop / (brake > input.brake ? squeeze : .05f));
    }
    input.handbrake = raw.handbrake;
    input.nitro = raw.nitro;
    input.analog = raw.analog;
    input.pad = raw.pad;
    input.tilt = raw.tilt;
    input.stick = raw.stick;
    input.lookX = raw.lookX;
    input.lookY = raw.lookY;
    input.lookBack = raw.lookBack;
    input.reset = raw.reset;
    input.directional = raw.directional;
}

constexpr float spawnClearRadius = 7.f;
constexpr float recoveryRange = 200.f;

// Whether a car stays clear of a place for the next three seconds.
bool passes(const Spawn& spawn, V3 p, V3 velocity, float radius) {
    const V3 separation = p - spawn.p;
    if (std::abs(separation.z) > 4 || len2(separation) > 160.f * 160.f) return true;
    const float closing = -dot(separation, velocity) / std::max(1.f, len2(velocity));
    return len2(separation + velocity * clamp(closing, 0, 3)) >= radius * radius;
}

bool safeGap(const Spawn& spawn, const Traffic& traffic, const Spec& candidate) {
    return std::all_of(traffic.cars.begin(), traffic.cars.end(), [&](const TrafficCar& car) {
        return passes(spawn, car.p, car.velocity, .5f * candidate.length + 3.4f);
    });
}

bool friendsClear(const Game& game, const Spawn& spawn, const Spec& candidate) {
    for (int i = 0; i < game.race.company; ++i) {
        const auto& other = game.race.rivals[i];
        const float reach = .5f * (candidate.length + spec(other.car.model).length) + 1.5f;
        if (other.here && !passes(spawn, other.car.p, other.car.velocity, reach)) return false;
    }
    return true;
}

bool supportedSpawn(const Game& game, const Spawn& spawn, const Spec& candidate) {
    const City& city = *game.city;
    if (!safeGap(spawn, game.traffic, candidate) || !friendsClear(game, spawn, candidate)) return false;
    const Hit sample = city.sample(spawn.p, spawn.road);
    return sample.road == spawn.road && std::abs(sample.groundZ - spawn.p.z) < .35f;
}

// The only road there is an aqueduct, far overhead.
bool byDock(V3 p) {return p.z < 12 && len2((p-GaragePads[DockPad].pad.p).xy()) < 500.f*500.f;}

Spawn safeSpawn(const Game& game, Model model) {
    const City& city = *game.city;
    const Vehicle& v = game.player;
    const Hit here = city.sample(v.p, v.road);
    if (!here.valid()) return game.waypoint(v.p.xy(), game.lastRoad.road);
    if (here.road == city.garage.road) return city.garage;
    if (here.groundZ-v.p.z > 4 && byDock(v.p)) return GaragePads[DockPad].parked();
    const Road& road = city.roads[here.road];
    const bool forward = road.oneWay || dot(dir(game.bearing), here.tangent.xy()) >= 0;
    const Spec& candidate = spec(model);
    const float clearance = 17.f + .5f * candidate.length;
    const float margin = std::min(road.length() * .5f, clearance);
    for (float d = 0; d <= recoveryRange; d += 10.f) {
        for (float s : {here.s + d, here.s - d}) {
            const Spawn spawn = laneSpawn(city, here.road, clamp(s, margin, road.length() - margin), forward);
            if (supportedSpawn(game, spawn, candidate)) return spawn;
        }
        if (here.s - d <= margin && here.s + d >= road.length() - margin) break;
    }

    // Continue the lane through either end, measuring distance along the road.
    Spawn best;
    float nearest = recoveryRange;
    const auto& route = game.nav.route.roads;
    for (int node : {road.a, road.b}) {
        const float distance = node == road.a ? here.s : road.length() - here.s;
        if (node < 0 || distance + clearance > nearest) continue;
        const bool ahead = node == (forward ? road.b : road.a);
        for (int id : city.nodes[node].roads) {
            const Road& next = city.roads[id];
            if (id == here.road || id == city.garage.road || next.deck != road.deck) continue;
            const bool nextForward = ahead ? next.a == node : next.b == node;
            if (next.oneWay && !nextForward) continue;
            if (dot(road.outwardAxis(node), next.outwardAxis(node)) >= 0) continue;
            const bool onRoute = std::find(route.begin(), route.end(), id) != route.end();
            for (float d = clearance; d <= next.length() - clearance; d += 10.f) {
                const float total = distance + d;
                if (total > nearest || (total == nearest && !onRoute)) break;
                const Spawn spawn = laneSpawn(city, id, next.a == node ? d : next.length() - d, nextForward);
                if (!supportedSpawn(game, spawn, candidate)) continue;
                best = spawn;
                nearest = total;
                break;
            }
        }
    }
    return best.road >= 0 ? best : game.waypoint(v.p.xy(), here.road);
}

void clearMenuInput(Game& game) {
    // The flight guide still needs to know which controller was in use.
    const bool pausedFlight = (game.mode()!=Mode::Road || game.jumping()) && game.paused();
    game.filtered = {.tilt=pausedFlight && game.filtered.tilt, .stick=pausedFlight && game.filtered.stick};
}

void show(Game& game, Screen next, int focus = 0) {
    if (game.screen == Screen::Photo) {
        game.noticeTime = 0;
        game.requestPhoto = false;
    }
    const bool inspecting = game.setup();
    if (next == Screen::Drive || next == Screen::Pause) game.pauseSelection = -1;
    else if (game.screen == Screen::Pause) game.pauseSelection = game.selection;
    game.screen = next;
    game.selection = focus;
    game.binding = false;
    if (next == Screen::Garage) {
        game.everydayPick = -1;
        game.tab = game.mode()==game.offers() ? game.mode() : Mode::Road;
        const int mode = int(game.tab);
        game.craftIndex[mode] = game.craft(game.tab);
        game.previewFinish = mode ? game.liveries[mode][game.craftIndex[mode]] : game.garagePaint(focus);
    }
    game.resetTime = 0;
    game.directionHold = 0;
    game.needResetRelease = game.needResetRelease || game.filtered.reset;
    // The frozen lens still faces backward if R was held when pausing.
    const bool rearView = game.filtered.lookBack;
    clearMenuInput(game);
    game.filtered.lookBack = rearView;
    // Preserve the fraction of the last physics step that was on screen.
    // Menu time never enters the simulation accumulator.
    if (game.previewing() && !(inspecting && game.setup())) {
        game.previewRig = {};
        game.turnPreview({}, 0);
    }
    if (next == Screen::Photo) {
        const auto key = [&](Action command) { return std::string(game.key(command)); };
        game.notify((game.gamepad ? "Right stick  Orbit    "+key(Action::ZoomOut)+" / "+key(Action::ZoomIn) : "Mouse  Orbit    "+key(Action::Prev)+" / "+key(Action::Next))+"  Distance    "+
                    key(Action::Left)+" / "+key(Action::Right)+"  Lens    "+key(Action::Time)+"  Time    "+key(Action::Confirm)+"  Save    "+key(Action::Back)+"  Back");
        game.noticeTime = 5.f;
    }
}

// The setup of a race or a chase, wherever the player is.
void setUp(Game& game, Race::Mode mode, int course, bool chosen) {
    Race& race = game.race;
    const Vehicle& player = game.player;
    if (game.mode()!=Mode::Road) {
        const auto courses=game.craftCourses();
        if (course>=int(courses.size())) return;
        if (course<0) {
            const auto match=std::ranges::find_if(courses,[&](const Course& c){return (c.pursuit>0)==(mode==Race::Mode::Chase);});
            if (match==courses.end()) return;
            course=int(match-courses.begin());
        }
        // Craft events use a private field. Keep the room and its invite
        // choices intact, without exposing road teams in the briefing.
        race.friends=0;
        race.craft=&courses[course];
        race.mode=race.craft->pursuit>0 ? Race::Mode::Chase : Race::Mode::Circuit;
        race.course=course;
        race.skill=std::max(race.lowest(),race.skill);
        game.beforeRace=game.screen;
        game.noticeTime=0;
        show(game,Screen::Race,chosen ? race.startRow() : 0);
        return;
    }
    game.park(); // With room for the lens on every side.
    // Keep the chosen deck, lane and facing even where several roads cross.
    const Hit here = game.city->sample(player.p, player.road);
    const bool grounded = here.valid() && !player.freeMotion() && !player.overboard;
    race.origin = grounded ? Spawn{player.p, player.yaw, here.road} : game.lastRoad;
    race.mode = mode;
    race.course = course;
    race.closed = course >= 0 && game.city->courses[course].closed();
    race.choice = player.model;
    race.paint = -1;
    race.skill = std::max(race.lowest(), race.skill);
    game.evenSides();
    game.lostInvite = false;
    game.beforeRace = game.screen;
    show(game, Screen::Race, chosen ? race.startRow() : 0);
}

// What to drive in the event of a friend. Whatever the player is in goes on until they are there.
void setUpJoining(Game& game, const Game::Invitation& call) {
    const Room::Plan& plan = *call.plan;
    // A guest can look at an invitation without discarding their own setup.
    const bool editing = game.setup();
    const int parent = game.eventSelection >= 0 ? game.eventParent : game.pauseSelection;
    game.eventSelection = game.eventParent = -1;
    if (!editing) {
        show(game, Screen::Drive);
        if (!game.race.active) game.park();
    }
    Race& next = game.theirs.emplace();
    next.joins = call.seat;
    next.event = call.running ? 0 : game.room.call.id;
    const bool lateHunter = call.running && !game.apart(call.seat);
    next.mode = !plan.mode ? Race::Mode::Circuit : !lateHunter && ((plan.runners >> game.room.self) & 1) ? Race::Mode::Escape : Race::Mode::Chase;
    next.course = plan.mode ? -1 : plan.course;
    next.closed = !plan.mode && game.city->courses[next.course].closed();
    next.duration = plan.duration;
    next.head = plan.head;
    next.skill = plan.skill;
    next.density() = Traffic::Density(plan.traffic);
    next.own = plan.own;
    next.barricades = plan.barricades;
    const Model choice = editing ? game.race.choice : game.player.model;
    next.choice = plan.own ? choice : Model(plan.model);
    if (next.choice == choice) next.paint = editing ? game.eventPaint(game.race) : game.paint();
    show(game, Screen::Race, next.startRow());
    if (editing) game.pauseSelection = parent;
}

bool waitingForFriend(const Game& game, const Destination* pin) {
    return pin && pin->seat >= 0 && !game.friendCar(pin->seat);
}

void confirmArrival(Game& game, int destination) {
    if (!game.hud || game.nav.destination >= 0 || destination < 0) return;
    if (destination == Navigation::Custom) game.notify(std::string(game.nav.pin.seat >= 0 ? game.nav.pin.name : "Waypoint") + " reached");
    else if (destination < int(destinations().size()))
        game.notify("Arrived at " + std::string(destinations()[destination].name));
}

} // namespace

int trafficTarget(const City& city, const Vehicle& player, Traffic::Density density, bool racing) {
    // Every lane has a number of its own there. This is only the most that anybody gets.
    if (!racing && density>Traffic::Density::Light) return density==Traffic::Density::Busy ? Traffic::Capacity : 160;
    // Keep the same mix of nearby traffic on slower roads and fast approaches.
    const bool express=player.road>=0 && city.roads[player.road].kind==Street::Express;
    const int base=express ? 18 : zoneAt(player.p.xy())==Zone::Highbank ? 12 : 24;
    switch (density) {
    case Traffic::Density::Off: return 0;
    case Traffic::Density::Light: return express ? 5 : base==12 ? 4 : 7;
    case Traffic::Density::Busy: return express ? 48 : base==12 ? 28 : 60;
    default: return base;
    }
}

void Game::raceContacts(V3 from,float dt) {
    // Landing has already absorbed the vertical impact. The difference
    // between the airborne body and the pavement is not a road slope.
    if (previous.freeMotion() && !player.freeMotion()) from.z=player.p.z-player.velocity.z*dt;
    if (room.together()) slipOut(dt);
    const bool empty=room.together() && (!Room::StreetCars || (!room.guest() && !fillStreet(myStreet)));
    // A room keeps running behind the menu, but friends cannot see a fire on this car.
    if (room.guest() && race.company && !empty) traffic.follow(*city,player,seconds,dt,from,&race,!paused());
    else traffic.tick(*city,player,seconds,dt,empty ? 0 : trafficTarget(*city,player,race.active ? race.density() : traffic.density,race.active),from,&race,!paused());
    if (room.together()) roomBreaks(Room::Everyone,false);
    if (!race.active) return; // On the open road roomStep advanced friends before the contacts.
    // What the others have broken is for the eye. A computer driver in a Chase has already moved its own on.
    for (std::size_t i=0;i<race.opponents();++i) {
        auto& rival=race.rivals[i];
        Damage& damage=rival.car.damage;
        if (!rival.here || !damage.live()) continue;
        if (rival.remote() || (!race.tag() && !rival.previous.freeMotion()))
            damage.advance(spec(rival.car.model),rival.car.body(),rival.car.velocity,*city,dt,rival.car.road,rival.car.yawRate);
        damage.restoreDrive();
    }
}

std::vector<V3> Game::cars() const {
    std::vector<V3> all{player.p};
    for (std::size_t i=0;i<race.opponents();++i) if (race.rivals[i].here) all.push_back(race.rivals[i].car.p);
    return all;
}

void Game::flyPlanes(float dt) {
    airfield.tick(cars(),dt,pilot.active && !pilot.grounded ? &pilot.plane : nullptr,city.get());
    airfield.solids(player.p,traffic.movers);
}

// A garage opens for whoever turns in or drives out and shuts behind them. During an event only those inside get out.
void Game::moveDoors(float dt) {
    for (std::size_t i=0;i<Garages.size();++i) {
        const Garage& garage=Garages[i];
        float pull=-1/1.3f; // How much of the door moves in a second.
        const auto ask=[&](const Vehicle& car) {
            if (len2(car.p-garage.pad.p)>50.f*50.f) return;
            const V2 at=garage.local(car.p.xy()),speed=rotate(car.velocity.xy(),-garage.pad.yaw),facing=dir(car.yaw-garage.pad.yaw);
            const Spec& s=spec(car.model);
            const float reach=.5f*(std::abs(facing.x)*s.length+std::abs(facing.y)*s.width),rush=std::max(0.f,speed.x);
            const float before=Garage::door-at.x-reach,behind=at.x-reach-Garage::door;
            bool wanted;
            // It also waits for the lens, or a car that stops right behind it is lost from sight.
            const bool seen=&car!=&player || garage.local(rig.lens.p.xy()).x>Garage::door+.5f;
            if (behind>.6f) wanted=garage.depth(car.p.xy())>0 && (speed.x<-.6f || !seen);
            else if (before<.4f) wanted=std::abs(at.y)<.5f*Garage::opening.x+1 && (!race.active || doors[i]>0);
            else wanted=!race.active && std::abs(at.y)<11+rush && std::abs(speed.y)<9+rush && before<9+1.5f*rush;
            // The faster they come the faster it goes, to be all the way up two metres before they are there.
            const float gap=std::max(.5f,std::max(before,behind)-2);
            if (wanted) pull=std::max({pull,1/.9f,(1-doors[i])*std::abs(speed.x)/(.6f*gap)});
        };
        ask(player);
        for (std::size_t k=0;k<race.opponents();++k) if (race.rivals[k].here) ask(race.rivals[k].car);
        doors[i]=clamp(doors[i]+dt*pull,0,1);
        if (race.active && doors[i]<.5f && len2(player.p-garage.pad.p)<40.f*40.f) traffic.movers.push_back({garage.shutter(),{}});
    }
}

void Game::setTraffic(Density preset) {
    if (preset==traffic.density) return;
    traffic.density=preset;
    traffic.decisionClock=0;
    // Let the next driving tick apply Off. Browsing past it in Pause is reversible.
}

bool Sight::sees(V3 center,float radius) const {
    for (const Window& w:{lens,mirror}) {
        const V3 ray=center-w.eye.origin;
        const float depth=dot(ray,w.eye.x);
        if (depth>=-radius && depth<=w.range+radius &&
            std::abs(dot(ray,w.eye.y))<depth*w.wide+radius*std::sqrt(1+w.wide*w.wide) &&
            std::abs(dot(ray,w.eye.z))<depth*w.tall+radius*std::sqrt(1+w.tall*w.tall)) return true;
    }
    return false;
}

Sight Game::sight() const {
    const Lens lens=camera();
    const float y=std::tan(.5f*radians(lens.fov));
    Sight shown{{pose(lens.p,lens.yaw,lens.pitch,lens.roll),y*aspect,y,1.e6f}};
    if (cockpitView() && !spec(player.model).bike) {
        // Keep traffic in both side mirrors using one conservative rear view
        // for local visibility and for the room host. Start ahead of the doors.
        const Vehicle car=visible();
        const Spec& s=spec(car.model);
        const Frame rear=car.body().compose(pose({s.eye.x+.5f*s.width+.4f,0,s.eye.z-.075f},Pi,-radians(4)));
        const float wide=std::tan(radians(SideMirrorAngle+.5f*SideMirrorFov+2.f));
        const float tall=std::tan(.5f*radians(SideMirrorFov))*9.f/16.f;
        shown.mirror={rear,wide,tall*1.4f,quality==Quality::High ? 226.f : 136.f};
    }
    return shown;
}

void Game::restoreScenery(float dt) {
    auto& cars=traffic.cars;
    const Sight shown=sight();
    // Everyone in this street, and how many cars too many are around them.
    struct Person { const Vehicle* car; const Sight* sight; int excess; };
    std::array<Person,Room::Seats> all{{{&player,&shown,int(cars.size())-trafficTarget(*city,player,race.active ? race.density() : traffic.density,race.active)}}};
    const auto viewers=std::span(all).first(1+traffic.guests.size());
    if (viewers.size()>1) {
        for (std::size_t i=1;i<viewers.size();++i) viewers[i]={traffic.guests[i-1].car,&traffic.guests[i-1].sight,-traffic.guests[i-1].limit};
        viewers[0].excess-=int(cars.size());
        for (Person& person:viewers) for (const TrafficCar& car:cars) person.excess+=Traffic::around(*person.car,car.p);
    }
    const auto within=[&](V3 p,float radius) {
        return std::any_of(viewers.begin(),viewers.end(),[&](const Person& person) {return len2(p-person.car->p)<=radius*radius;});
    };
    const auto spare=[&](const TrafficCar& car) {
        return std::none_of(viewers.begin(),viewers.end(),[&](const Person& person) {
            return person.excess<=0 && (viewers.size()==1 || Traffic::around(*person.car,car.p));
        });
    };
    const bool ours=!room.guest() || !race.company; // The host looks after everyone's street.
    if (traffic.broken.empty() &&
        !(ours && std::any_of(cars.begin(),cars.end(),[&](const auto& c){ return c.damage.live() || spare(c); }))) return;

    // A whole object has to clear every live view. Leave a small time
    // margin for the mirror's lower refresh rate and rapid camera pans.
    // Do the separation checks before compacting the traffic array, so
    // no damaged vehicle is tested against an already moved neighbour.
    if (ours) for (TrafficCar& car:cars) {
        // Looking away must not cancel the countdown or cut off the blast.
        const bool burning=car.damage.onFire() || (car.damage.exploded() &&
            std::ranges::any_of(car.damage.bursts,[](const Damage::Burst& b) {return b.explosion && b.age<3;}));
        if (burning || (!car.damage.revision && !spare(car)) || car.link.driver!=traffic.seat) {
            car.unseen=0;
            continue;
        }
        const bool seen=std::any_of(viewers.begin(),viewers.end(),[&](const Person& person) {
            for (int part=0; part<Damage::Parts; ++part)
                if (car.damage.lying(part) && person.sight->sees(car.damage.loose[part].center,1.2f)) return true;
            return person.sight->sees(car.p+Up*.85f,3.f) ||
                std::any_of(car.damage.bursts.begin(),car.damage.bursts.end(),[&](const auto& b) {
                    return b.age<Damage::Burst::Life && person.sight->sees(b.at,4.f);
                });
        });
        car.unseen=seen ? 0.f : std::min(1.f,car.unseen+dt);
        if (car.unseen<.14f || !car.damage.revision || car.damage.quiet<=.16f ||
            within(car.p,6.f)) continue;
        if (std::none_of(cars.begin(),cars.end(),[&](const TrafficCar& other){
                return other.id!=car.id && len2(other.p-car.p)<5.f*5.f;
            })) car.damage.repair();
    }
    if (ours) std::erase_if(cars,[&](const TrafficCar& car){
        if (car.unseen<.14f || !spare(car) || within(car.p,18.f)) return false;
        for (Person& person:viewers) person.excess-=viewers.size()==1 || Traffic::around(*person.car,car.p);
        return true;
    });
    std::erase_if(traffic.broken,[&](Breakage& hit){
        const V3 base=hit.source.base;
        const Footprint& prop=hit.source;
        const bool tossed=breakaway(prop.fixture).top>0;
        const bool sign=prop.fixture==Fixture::StopSign && prop.height>3.f;
        const bool pole=sign || prop.fixture==Fixture::Streetlamp;
        const float height=pole ? 8.2f : 2.8f;
        // A tossed prop and everything it spilled fit the wide sphere ahead.
        bool seen=shown.sees(base+Up*(height*.5f),height*.5f+.45f) ||
                  shown.sees(base+V3{hit.direction*(tossed ? 4.5f : pole ? 4.4f : 1.6f),.4f},
                            tossed ? 6.5f : pole ? 5.2f : 2.4f);
        if (sign && !seen) {
            // The wires and the light over the junction come back with the post.
            const auto& nodes=city->nodes;
            const V3 light=std::min_element(nodes.begin(),nodes.end(),[&](const Junction& a,const Junction& b) {
                return len2(a.p-base)<len2(b.p-base);
            })->p+Up*7.5f;
            seen=shown.sees(light,len((light-base).xy())+.5f);
        }
        hit.unseen=seen ? 0.f : hit.unseen+dt;
        if (hit.unseen<.14f || hit.age<.4f || len2(base-player.p)<4.f*4.f) return false;
        // It stays broken for as long as any friend may be looking at it.
        for (int i=0;i<race.company;++i)
            if (race.rivals[i].here && len2(base-race.rivals[i].car.p)<250.f*250.f) return false;
        return std::none_of(cars.begin(),cars.end(),[&](const TrafficCar& car){
            return len2(car.p-base)<3.f*3.f;
        });
    });
}

// A rain front moves inland on its own schedule. Pavement holds water long
// after the drops stop, then dries in the clearing wind off the channel.
namespace {
struct Front {
    double at;
    float cloud, rain, wet;
};
constexpr Front fronts[]{
    {0, .22f, 0, 1}, {45, .22f, 0, 1}, {160, .18f, 0, .54f}, {280, .09f, 0, 0},
    {500, .10f, 0, 0}, {670, .81f, 0, 0}, {760, .86f, .03f, .04f},
    {870, .86f, .38f, .61f}, {940, .96f, .75f, .94f}, {1030, 1, 1, 1},
    {1170, .96f, .65f, 1}, {1240, .78f, .18f, 1}, {1290, .63f, 0, 1},
    {1410, .22f, 0, 1}
};
constexpr int forecasts[]{3,5,7,9,0};
constexpr std::string_view conditions[]{"Clear","Cloudy","Drizzle","Rain","After rain"};
static_assert(std::size(forecasts) == Weather::Count && std::size(conditions) == Weather::Count);
} // namespace

void Weather::choose(int index) {
    seek(fronts[forecasts[(index % Count + Count) % Count]].at);
}

int Weather::preset() const {
    if (rain >= .6f) return 3;
    if (rain >= .03f) return 2;
    if (wet > .08f) return 4;
    return cloud >= .52f ? 1 : 0;
}

std::string_view Weather::name() const { return conditions[preset()]; }

void Weather::tick(float dt) {
    if (!fixed) seek(phase + dt);
}

void Weather::seek(double seconds) {
    constexpr double period = fronts[std::size(fronts)-1].at;
    phase = std::isfinite(seconds) && seconds > 0 ? std::fmod(seconds, period) : 0;
    auto b = std::upper_bound(std::begin(fronts),std::end(fronts),phase,
        [](double t,const Front& f){return t < f.at;});
    const Front& a = b[-1];
    const float t = smooth(0,1,float((phase - a.at)/(b->at - a.at)));
    cloud = lerp(a.cloud,b->cloud,t);
    rain = lerp(a.rain,b->rain,t);
    wet = lerp(a.wet,b->wet,t);
}

Game::Game(std::shared_ptr<const City> map, Quality preset)
    : city(std::move(map)), quality(preset) {
    setVehicle(Model::Kestrel, city->garage);
}

void Game::setMinuteOfDay(int minute) {
    constexpr int day = 24 * 60;
    localSeconds = ((minute % day + day) % day) * 60;
}

void Game::notify(std::string text) {
    notice = std::move(text);
    noticeTime = 2.4f;
}

void Game::setVehicle(Model model, Spawn spawn) {
    // The way back to a plane's or boat's pad ends with it.
    if (mode()!=Mode::Road && nav.pin.name==GaragePads[homePad(mode())].name) nav={};
    pilot={};
    skipper={};
    departing=false;
    breakTireMarks();
    if (len2(player.p-spawn.p)>150.f*150.f || std::abs(player.p.z-spawn.p.z)>18.f) {
        traffic.populateNearby=true;
        traffic.decisionClock=0;
    }
    const float charge = player.nitro;
    player = spawnVehicle(model, spawn);
    if (!everyday(model)) player.nitro = charge;
    if (spawn.road >= 0) lastRoad = spawn;
    bearing = spawn.yaw;
    accumulator = 0;
    reel = {};
    traffic.clearAt(spawn.p, spawnClearRadius);
    ++room.cuts;
    if (race.company) for (auto& rival:race.rivals) rival.solid=!rival.remote();
    filtered = {};
    directionHold = 0;
    resetTime = 0;
    rig = {};
    // Derive road pitch and wheel support before placing the camera.
    integrateVehicle(player, {}, *city, FixedDt, weather.wet);
    previous = player;
    rig.update(player, *city, {}, Screen::Drive, view, 0);
    lastLens = rig.lens;
    if (!race.active && nav.destination >= 0) {
        if (waitingForFriend(*this, nav.goal())) nav = {.pin=nav.pin, .destination=Navigation::Custom};
        else nav.choose(nav.destination, *city, player);
    }
}

int Game::nearbyGarage() const {
    constexpr float speedLimit=3.f;
    if (race.active) return -1;
    if (const Mode now=mode(); now!=Mode::Road) {
        const bool settled=now==Mode::Plane ? pilot.grounded && pilot.impact<=0 : !skipper.boat.capsized;
        const bool there=craftPad().holds(player.p,craftSize(now)) || (now==Mode::Plane && skyport::hangarDepth(player.p)>0);
        return settled && there && len2(player.velocity.xy())<=speedLimit*speedLimit ? homePad(now) : -1;
    }
    if (player.freeMotion() || player.overboard || len2(player.velocity.xy())>speedLimit*speedLimit) return -1;
    for (int i=0;i<int(GaragePads.size());++i) {
        const V2 at=GaragePads[i].local(player.p.xy());
        if (std::abs(player.p.z-GaragePads[i].pad.p.z)<2 && std::abs(at.x)<4.5f && std::abs(at.y)<2.5f) return i;
    }
    return -1;
}

int Game::mapGarage() const {
    if (movingPin() && mapFriend()<0) for (int i=0;i<int(GaragePads.size());++i)
        if (GaragePads[i].name==mapPin.name) return i;
    return -1;
}

void Game::park() {
    if (mode()!=Mode::Road) {
        if (nearbyGarage()>=0) parkCraft();
        return;
    }
    const auto around=std::ranges::find_if(GaragePads,[&](const Garage& g) {return g.inside(player.p);});
    if (around==GaragePads.end() || player.freeMotion()) return;
    const Damage damage=player.damage;
    setVehicle(player.model,around->parked());
    previous.damage=player.damage=damage;
}

static Spawn findSpawn(const Game& game, V2 target, int preferRoad, bool recovery, bool deckOnly = false,
                       const Vehicle* leader = nullptr) {
    const auto& city = game.city;
    const Vehicle& player = game.player;
    if (!std::isfinite(len2(target))) return city->garage;
    const Spec& vehicle = spec(player.model);
    constexpr float localRadius = 16.f;
    Spawn best;
    float nearest = localRadius;
    const auto safe = [&](const Spawn& spawn) {
        if (leader && dot((spawn.p - leader->p).xy(), dir(leader->yaw)) > 0) return false;
        if (!supportedSpawn(game, spawn, vehicle)) return false;
        // Don't let setVehicle clear passing traffic during a recovery.
        if (recovery) {
            for (const TrafficCar& car : game.traffic.cars)
                if (len2(car.p - spawn.p) <= spawnClearRadius * spawnClearRadius) return false;
        }
        // Run the same parked step as setVehicle, then reject any wall or rail correction.
        Vehicle probe = spawnVehicle(player.model, spawn);
        integrateVehicle(probe, {}, *city, FixedDt, game.weather.wet);
        if (!validPose(probe)) return false;
        for (int i = 0; i < 4; i += vehicle.bike ? 2 : 1)
            if (!probe.wheels[i].contact) return false;
        constrainVehicle(probe, *city, spawn.p, FixedDt);
        return probe.road == spawn.road && len2(probe.p.xy() - spawn.p.xy()) < 1.e-6f;
    };

    const auto project = [&](V2 a, V2 b) {
        const V2 d = b - a;
        return len2(d) > 0 ? sat(dot(target - a, d) / len2(d)) : 0.f;
    };
    const auto searchLane = [&](int id, float lo, float hi, float offset, float sign) {
        const Road& road = city->roads[id];
        const V2 a = road.surface(lo, offset).xy(), b = road.surface(hi, offset).xy();
        const float station = lerp(lo, hi, project(a, b));
        const auto consider = [&](float s) {
            const V3 p = road.surface(s, offset);
            const float distance = len(p.xy() - target);
            if (distance >= nearest) return true;
            const Spawn spawn{p, heading(road.tangent(s).xy() * sign), id};
            if (!safe(spawn)) return false;
            best = spawn;
            nearest = distance;
            return true;
        };
        if (consider(station)) return;
        // Traffic can block only part of a lane. Find the first clear point
        // on either side and refine the edge of the gap to within a centimeter.
        for (float end : {lo, hi}) {
            float blocked = station;
            while (blocked != end) {
                float clear = approach(blocked, end, .25f);
                if (!consider(clear)) {
                    blocked = clear;
                    continue;
                }
                for (int i = 0; i < 5; ++i) {
                    const float mid = (blocked + clear) * .5f;
                    if (consider(mid)) clear = mid;
                    else blocked = mid;
                }
                break;
            }
        }
    };

    const auto searchRoad = [&](int id, float direction = 0.f, float from = 0.f,
                                float to = std::numeric_limits<float>::infinity()) {
        const Road& road = city->roads[id];
        const bool apron = city->apron(road);
        const auto setback = [&](int node) {
            if (apron && node == road.a) return 0.f;
            float cut = junctionSetback(*city, road, node);
            if (cut == 0 && node >= 0) {
                const auto& arms = city->nodes[node].roads;
                // A straight deck seam needs no buffer. Give unmarked merges
                // enough room for the entire car to clear the shared pavement.
                if (arms.size() == 2 && dot(city->roads[arms[0]].outwardAxis(node),
                                            city->roads[arms[1]].outwardAxis(node)) < -.999f) return 0.f;
                for (int arm : arms) {
                    const Road& other = city->roads[arm];
                    // Traffic reserves the first 48 m while a ramp crosses the through lanes.
                    if (road.kind == Street::Ramp && other.kind == Street::Express)
                        cut = std::max(cut, std::min(48.f, road.length() * .35f));
                    cut = std::max(cut, other.halfWidth);
                }
            }
            return cut + .5f * vehicle.length + 1.f;
        };
        const float start = std::max(from, setback(road.a));
        const float finish = std::min(to, road.length() - setback(road.b));
        for (std::size_t i = 1; i < road.path.size(); ++i) {
            const float lo = std::max(start, road.arc[i - 1]), hi = std::min(finish, road.arc[i]);
            if (lo > hi) continue;
            const V2 a = road.path[i - 1].xy(), b = road.path[i].xy();
            const float reach = nearest + road.halfWidth;
            if (len2(lerp(a, b, project(a, b)) - target) > reach * reach) continue;
            if (apron) {
                // The garage has one unmarked driveway facing Ferry Street.
                searchLane(id, lo, hi, 0, 1);
                continue;
            }
            for (int lane = 0; lane < road.lanes; ++lane) {
                const float offset = road.laneOffset(lane);
                if (direction >= 0) searchLane(id, lo, hi, offset, 1);
                if (direction <= 0 && !road.oneWay) searchLane(id, lo, hi, -offset, -1);
            }
        }
    };

    const int count = int(city->roads.size());
    if (recovery) {
        if (preferRoad < 0 || preferRoad >= count) return city->garage;
        // A blocked lane can sit directly above a tunnel or under a bypass.
        const Road& road = city->roads[preferRoad];
        const Hit here = city->sample(game.lastRoad.p, preferRoad);
        const bool forward = road.oneWay || dot(dir(game.lastRoad.yaw), here.tangent.xy()) >= 0;
        nearest = recoveryRange;
        if (deckOnly) {
            // Viaducts can cross each other or double back overhead. Only
            // follow pavement reachable along this stretch in the same direction.
            searchRoad(preferRoad, forward ? 1.f : -1.f, here.s - recoveryRange, here.s + recoveryRange);
            const bool found = best.road >= 0;
            if (found && !road.oneWay) return best;
            for (int node : {road.a, road.b}) {
                const float reach = recoveryRange - (node == road.a ? here.s : road.length() - here.s);
                if (node < 0 || reach <= 0) continue;
                const bool ahead = node == (forward ? road.b : road.a);
                const V2 delta = target - city->nodes[node].p.xy();
                for (int id : city->nodes[node].roads) {
                    const Road& next = city->roads[id];
                    if (id == preferRoad || next.deck != road.deck || city->apron(next)) continue;
                    // An exit can own the nearest centerline even in a through lane.
                    const V2 axis = next.outwardAxis(node);
                    const float alignment = dot(road.outwardAxis(node), axis);
                    const float along = dot(delta, axis);
                    const bool shared = road.oneWay && !next.oneWay && alignment > .9f &&
                                        along >= 0 && along <= Road::forkReach &&
                                        std::abs(cross(axis, delta)) <= next.halfWidth;
                    if (!shared && (found || alignment >= 0)) continue;
                    const bool onward = shared ? dot(dir(game.lastRoad.yaw), axis) >= 0 : ahead;
                    const float start = next.a == node ? 0.f : next.length() - reach;
                    const bool nextForward = onward == (next.a == node);
                    if (!next.oneWay || nextForward)
                        searchRoad(id, nextForward ? 1.f : -1.f, start, start + reach);
                }
            }
            return best;
        }
        searchRoad(preferRoad, forward ? 1.f : -1.f);
        if (best.road >= 0) return best;
        if (!road.oneWay) searchRoad(preferRoad, forward ? -1.f : 1.f);
        if (best.road >= 0) return best;
        for (int id = 0; id < count; ++id)
            if (id != preferRoad && city->roads[id].deck == road.deck) searchRoad(id);
        return best.road >= 0 ? best : city->garage;
    }
    // Honor the authored deck inside the arrival radius. Otherwise compare
    // horizontal distance alone, with road order breaking ties at crossings.
    if (preferRoad >= 0 && preferRoad < count) {
        searchRoad(preferRoad);
        // Level selection only needs a safe lane on this deck. Fork setbacks
        // can put that lane just beyond a destination's arrival radius.
        if (deckOnly) return best;
        if (best.road == preferRoad && atStop(best.p, {target, best.p.z})) return best;
    }
    // Bound expensive tire and body checks even when a long road starts
    // kilometers from the click. The final pass also covers off-map targets.
    for (float radius : {localRadius, 64.f, 256.f, 1024.f, std::numeric_limits<float>::infinity()}) {
        nearest = radius;
        for (int id = 0; id < count; ++id) searchRoad(id);
        if (best.road >= 0) return best;
    }
    return city->garage;
}

// Every wheel down and no wall in the way.
static bool fits(const Game& game, Model model, const Spawn& spawn) {
    Vehicle probe=spawnVehicle(model,spawn);
    integrateVehicle(probe,{},*game.city,FixedDt,game.weather.wet);
    constrainVehicle(probe,*game.city,spawn.p,FixedDt);
    bool stable=len2(probe.p-spawn.p)<.0001f;
    for (int w=0;w<4;w+=spec(model).bike ? 2 : 1) stable&=probe.wheels[w].contact;
    return stable;
}

// Off the road there is no lane to look for, only the spot itself, with no traffic in the way.
static bool standsSafely(const Game& game, const Spawn& spawn) {
    bool stable=fits(game,game.player.model,spawn);
    for (const auto& car:game.traffic.cars) stable&=len2(spawn.p-car.p)>spawnClearRadius*spawnClearRadius;
    return stable;
}

// In a stunt park a car is put back where it was: the nearest level spot, facing a way that is free.
static Spawn parkSpawn(const Game& game) {
    const V3 p=game.player.body().origin;
    const StuntPark* park=stuntParkAt(p);
    if (!park) return {};
    const V2 local=p.xy()-park->center;
    for (float out=0;out<=80;out+=4) for (int side=0;side<(out>0 ? 12 : 1);++side) {
        const V2 q=local+dir(game.bearing+Tau*side/12)*out;
        if (park->edge(q)<6) continue;
        V2 slope;
        const float z=park->rise(q,&slope,std::max(1.f,p.z-Shelf));
        if (len(slope)>.1f) continue;
        for (int turn=0;turn<12;++turn) {
            const float yaw=wrapAngle(game.bearing+Tau/12*float(turn%2 ? -(turn+1)/2 : turn/2));
            bool clear=true;
            for (float ahead:{4.f,9.f,15.f,22.f,30.f}) {
                const V2 next=q+dir(yaw)*ahead;
                clear&=park->edge(next)>6 && std::abs(park->rise(next,nullptr,z+1)-z)<.3f;
            }
            const Spawn spawn{{park->center+q,Shelf+z},yaw,park->road};
            if (clear && standsSafely(game,spawn)) return spawn;
        }
    }
    return {};
}

void Game::swapVehicle(Model model) {
    const Hit here = city->sample(player.p, player.road);
    const Spawn place{{player.p.xy(), city->driveHeight(player.p, here)}, player.yaw, here.road};
    setVehicle(model, !player.freeMotion() && !player.overboard && fits(*this, model, place) ? place : safeSpawn(*this, model));
}

static void recoverUpright(Game& game) {
    const City& city = *game.city;
    const Damage damage = game.player.damage;
    // A tumble can end several lanes away from the last saved checkpoint.
    // Use the ground reference rather than the height of the rolling body.
    const Spawn saved = game.lastRoad;
    Spawn spawn = parkSpawn(game);
    if (spawn.road >= 0) {
        game.setVehicle(game.player.model, spawn);
        game.previous.damage = game.player.damage = damage;
        game.lastRoad = saved;
        game.notify("Wheels down");
        return;
    }
    for (const Spawn& origin : {Spawn{game.player.p, game.bearing, game.player.road},
                                Spawn{game.previous.p, game.bearing, game.previous.road}, saved}) {
        // Bound coordinates before the spatial index converts them to integers.
        if (!(len2(origin.p) < 1.e8f) || !std::isfinite(origin.yaw)) continue;
        const Hit here = city.sample(origin.p, origin.road);
        // Keep an overturned vehicle on its landing apron, even when a
        // viaduct directly overhead is the closest mapped road in plan.
        if (!here.valid() || here.distance>here.halfWidth || std::abs(here.groundZ-origin.p.z)>1.f) {
            const float floor=city.driveHeight(origin.p,here);
            if (std::abs(floor-origin.p.z)<.35f && here.valid()) {
                const Spawn local{{origin.p.xy(),floor},origin.yaw,here.road};
                if (standsSafely(game,local)) {spawn=local;break;}
            }
        }
        if (!here.valid() || here.distance > city.roads[here.road].edgeRadius() ||
            std::abs(here.groundZ - origin.p.z) > 1.f) continue;
        game.lastRoad = {origin.p, origin.yaw, here.road};
        spawn = findSpawn(game, origin.p.xy(), here.road, true, true);
        if (spawn.road >= 0) break;
    }
    if (spawn.road < 0) spawn = city.garage;
    game.setVehicle(game.player.model, spawn);
    game.previous.damage = game.player.damage = damage;
    if (std::abs(city.sample(spawn.p,spawn.road).groundZ-spawn.p.z)>1.f) {
        game.lastRoad=saved;
        game.notify("Wheels down");
    } else game.notify(spawn.road == city.garage.road ? "West Quay Garage" : "Back on " + city.roads[spawn.road].name);
}

Spawn Game::waypoint(V2 target, int preferRoad) const {
    return findSpawn(*this, target, preferRoad, false);
}

Spawn Game::backOnRoad() const {
    return findSpawn(*this, player.p.xy(), lastRoad.road, true);
}

const Vehicle* Game::friendCar(int seat) const {
    if (seat<0 || seat>=Room::Seats || seat==room.self || !race.company) return nullptr;
    const auto& other = race.rivals[room.slot(seat)];
    return other.person() ? &other.car : nullptr;
}

V3 Game::friendGoal(int seat) const {
    return mode()==Mode::Road ? friendCar(seat)->p : sightOf(room.slot(seat)).first;
}

std::string_view Game::travelBlock(int seat) const {
    if (!showQuickTP() || !room.member(seat) || seat==room.self) return "Unavailable";
    if (room.ping[seat]==Room::Silent) return "Reconnecting";
    if (friendRacing(seat)) return "In event";
    if (awaiting() || room.waiting || (room.call.id && ((room.call.joined>>seat)&1))) return "Busy";
    const auto* car=friendCar(seat);
    if (!car || room.entered!=room.session) return "Connecting";
    const auto& feed=race.rivals[room.slot(seat)].feed;
    if (feed.time<0 || room.time>feed.until) return "Reconnecting";
    if (feed.away) return len2(car->p-GaragePads[DockPad].pad.p)<100.f*100.f ? "On the water" : "Flying";
    if (!validPose(*car) || car->overboard || car->tumbling || car->freeMotion() || car->onLoop()) return "Unsafe";
    return {};
}

std::uint8_t Game::teleportTargets() const {
    std::uint8_t seats=0;
    for (int seat=0;seat<Room::Seats;++seat) if (travelBlock(seat).empty()) seats|=std::uint8_t(1u<<seat);
    return seats;
}

int Game::appIconIndex() const {
    const auto current=std::ranges::find(AppIconNumbers,appIcon);
    return current==AppIconNumbers.end() ? 0 : int(current-AppIconNumbers.begin());
}

std::vector<int> Game::pauseRows() const {
    std::vector<int> rows;
    rows.reserve(PauseRows+2);
    for (int i=0;i<PauseRows;++i) {
        if (settingsRow(i)) rows.push_back(i);
        if (i==0 && showQuickTP()) rows.push_back(QuickTPRow);
        if (i==PhoneRow) rows.push_back(AppIconRow);
    }
    return rows;
}

// Whoever is picked in the atlas or followed drives on, or leaves.
void Game::followFriends() {
    for (Destination* pin : {&mapPin, &nav.pin}) {
        if (pin->seat < 0) continue;
        if (friendCar(pin->seat)) {
            pin->p = friendGoal(pin->seat);
            pin->name = room.name(pin->seat);
            continue;
        }
        if (room.together() && room.member(pin->seat) && pin->seat!=room.self) {
            if (!race.company) continue; // Their cars are out of sight in a race of one's own.
            const auto& feed=race.rivals[room.slot(pin->seat)].feed;
            if (!race.active && feed.time>=0 && room.time<=feed.until) continue;
        }
        pin->seat = -1;
        if (pin == &mapPin && movingPin()) select(int(zoneAt(pin->p.xy())));
        if (pin==&mapPin && screen==Screen::QuickTP && beforeQuickTP.first!=Screen::Pause && beforeQuickTP.second==Navigation::Custom)
            beforeQuickTP.second=int(zoneAt(pin->p.xy()));
        if (pin == &nav.pin && nav.destination == Navigation::Custom) nav = {};
    }
}

static constexpr float FriendRange=60.f;

Spawn placeBehind(Game& game, const Vehicle& car) {
    const City& city = *game.city;
    const Spec& vehicle = spec(game.player.model);
    const float gap = .5f*(vehicle.length+spec(car.model).length)+5;
    const Hit here = city.sample(car.p, car.road);
    const V2 target = car.p.xy()-dir(car.yaw)*gap;
    if (!here.valid()) return game.waypoint(target);
    const bool flying = car.freeMotion();
    Spawn spot;
    if (!city.apron(city.roads[here.road]) && here.distance <= here.halfWidth &&
        std::abs(here.groundZ-car.p.z) < (flying ? 15.f : 1.f)) {
        game.lastRoad = {car.p, car.yaw, here.road};
        spot = findSpawn(game, target, here.road, true, true, &car);
        if (spot.road >= 0 && len2(spot.p.xy()-car.p.xy()) < FriendRange*FriendRange) return spot;
    }
    // Off the road or at its end: back away on the same floor, around whatever is in the way.
    for (float angle : {0.f, .5f, -.5f, 1.f, -1.f, 1.5f, -1.5f, 2.2f, -2.2f, Pi}) {
        const V2 way = dir(car.yaw+Pi+angle);
        Vehicle probe = car;
        probe.model = game.player.model;
        probe.p.z = city.driveHeight(car.p, here);
        for (float back = 1; back < gap+12; ++back) {
            const V3 before = probe.p, next = before+V3{way,0};
            const Hit hit = city.sample(next, probe.road);
            const Spawn place{{next.xy(), city.driveHeight(next, hit)}, car.yaw, hit.road};
            if (!hit.valid() || std::abs(place.p.z-before.z) > .3f) break;
            probe = spawnVehicle(probe.model, place);
            constrainVehicle(probe, city, before, FixedDt);
            if (len2(probe.p-place.p) > .0001f) break;
            if (back >= gap && friendsClear(game, place, vehicle) && standsSafely(game, place)) return place;
        }
    }
    return spot.road >= 0 ? spot : game.waypoint(target, here.road);
}

// A friend can leave or start a race between drawing the row and choosing it.
static void teleportToFriend(Game& game,int seat) {
    if (const auto why=game.travelBlock(seat); !why.empty()) return game.notify(std::string(why));
    const auto& car=*game.friendCar(seat);
    const Spawn saved=game.lastRoad;
    const Spawn target=placeBehind(game,car);
    if (target.road<0 || len2(target.p-car.p)>FriendRange*FriendRange ||
        !friendsClear(game,target,spec(game.player.model)) || !standsSafely(game,target)) {
        game.lastRoad=saved;
        return game.notify("No safe spot nearby");
    }
    if (game.nav.destination==Navigation::Custom && game.nav.pin.seat==seat) game.nav={};
    game.setVehicle(game.player.model,target);
    show(game,Screen::Drive);
    game.notify("Teleported to "+game.room.name(seat));
}

static bool quickTPButton(const Canvas::Button& button) {
    return button.index==QuickTPRow && (button.action==Action::Select || (button.action>=Action::Pick1 && button.action<=Action::Pick9));
}

static void quickTP(Game& game,const Canvas* seen=nullptr) {
    // A click is for the seat on the presented row, or for its list, even if a friend just left.
    if (seen) {
        const auto row=std::ranges::find_if(seen->buttons,quickTPButton);
        if (row==seen->buttons.end() || row->off) return;
        if (row->action!=Action::Select) return teleportToFriend(game,int(row->action)-int(Action::Pick1));
    }
    const auto targets=game.teleportTargets();
    if (!targets) return;
    const int first=std::countr_zero(targets);
    if (!seen && std::has_single_bit(targets)) return teleportToFriend(game,first);
    game.beforeQuickTP={game.screen,game.selection};
    show(game,Screen::QuickTP,first);
}

static void closeQuickTP(Game& game) {
    auto [screen,row]=game.beforeQuickTP;
    if (!game.showQuickTP() && row==QuickTPRow) row=screen==Screen::Pause ? 0 : int(zoneAt(game.player.p.xy()));
    show(game,screen,row);
}

void Game::recover() {
    if (race.active) {raceRecover();return;}
    const Spawn park = parkSpawn(*this);
    setVehicle(player.model, park.road >= 0 ? park : safeSpawn(*this, player.model));
    needResetRelease = true;
    notify("Recovered and repaired");
}

// Isolate the steering column and the driver's wrists from the rapid
// corrective inputs used by the tire solver. This state never feeds the rack.
static void animateColumn(Vehicle& v, float dt) {
    // Rate-limit a critically damped linkage. A short key tap still shows a
    // correction, while unwinding from full lock takes several hand strokes.
    // At speed the rack corrects faster than the driver's arms. Keep
    // deliberate low-speed hand-over-hand steering quick and direct.
    const bool bike=spec(v.model).bike;
    const float fast=smooth(10.f,33.f,std::abs(v.speed()));
    const float frequency=lerp(22.f,bike ? 13.f : 11.f,fast);
    const float maxRate=radians(bike ? lerp(65.f,20.f,fast) : lerp(39.f,22.f,fast));
    const float maxChange=radians(lerp(520.f,175.f,fast))*dt;
    const float delta = v.columnAngle-(bike ? v.wheels[0].steer : v.steerAngle);
    const float impulse = (v.columnRate+frequency*delta)*dt;
    const float decay = std::exp(-frequency*dt);
    const float move = (delta+impulse)*decay-delta;
    const float rate=(v.columnRate-frequency*impulse)*decay;
    const float next=approach(v.columnRate,clamp(rate,-maxRate,maxRate),maxChange);
    v.columnAngle+=next==rate ? move : .5f*(v.columnRate+next)*dt;
    v.columnRate=next;
}

bool adrift(const City& city,const Vehicle& v) {
    const V2 p=v.p.xy();
    if (v.overboard) return false;
    if (speedway::lakeDepth(p)>.42f*spec(v.model).height) return v.p.z+v.heave<speedway::Paving+.3f;
    if (v.p.z<0 || v.heave>=-.38f || !waterAt(p)) return false;
    const Hit here=city.sample(v.p,v.road);
    const bool onRoad=here.valid() && here.distance<=here.halfWidth && std::abs(here.groundZ-v.p.z)<1.f;
    return !onRoad && city.driveHeight(v.p,here)<-5.f;
}

// Once clear of the quay the road-relative suspension is no longer a
// useful reference. Carry the body's existing velocity through free fall,
// then shed momentum against the water and go under before recovery.
void enterWater(Vehicle& v) {
    v.freeTime=-1;
    v.tumbling=false;
    v.aimedJump=false;
    v.overboard=true;
    v.p.z+=v.heave;
    v.velocity.z+=v.heaveRate;
    v.heave=v.heaveRate=0;
    v.splashOrigin.z=waterLevel(v.p.xy());
    v.accelDemand=v.brakeDemand=v.exhaustPulse=v.skid=v.regeneration=v.burn=0;
    for (auto& burst:v.damage.bursts) if (burst.explosion) burst={};
    v.braking=false;
    for (auto& wheel:v.wheels) {
        wheel.contact=false;
        wheel.load=wheel.slip=wheel.slide=0;
    }
}

void advanceOverboard(Vehicle& v,float dt,float sinking) {
    const auto& s=spec(v.model);
    if (v.waterTime<0) {
        const float before=v.p.z;
        v.velocity.z-=9.81f*dt;
        v.p+=v.velocity*dt;
        // A car that was already rolling over goes in as it lies.
        const float nose=std::max(.46f,std::abs(v.pitch)),lean=std::max(.75f,std::abs(v.roll));
        v.pitch=clamp(v.pitch+clamp(v.pitchRate,-.45f,.45f)*dt,-nose,nose);
        v.roll=clamp(v.roll+clamp(v.rollRate,-.55f,.55f)*dt,-lean,lean);
        v.yaw=wrapAngle(v.yaw+v.yawRate*dt);
        if (v.p.z<=v.splashOrigin.z) {
            v.p.z=std::min(before,v.splashOrigin.z); // Off the shore of a lake it is already half under.
            v.splashOrigin={v.p.xy(),v.splashOrigin.z};
            v.entryVelocity=v.velocity;
            v.waterTime=0;
            if (v.damage.heat>0) {
                v.damage.heat=0;
                v.damage.fireTicks=0;
                ++v.damage.revision;
            }
        }
    } else {
        v.waterTime+=dt;
        const float t=v.waterTime;
        const float drag=3.6f+.055f*len(v.entryVelocity.xy());
        const float coast=std::exp(-drag*t);
        // It plunges, comes up again and floats until the cabin has filled, then the end that went in first pulls it down.
        const float wet=clamp((v.splashOrigin.z-v.p.z)/s.height,0.f,1.f);
        const float flooded=smooth(.15f,.8f,t/sinking);
        const float rate=v.velocity.z+9.81f*(wet*lerp(s.bike ? 1.1f : 2.3f,.35f,flooded)-1)*dt;
        v.velocity={v.entryVelocity.xy()*coast,rate/(1+(3+1.7f*std::abs(rate))*wet*dt)};
        v.p={v.splashOrigin.xy()+v.entryVelocity.xy()*((1-coast)/drag),v.p.z+v.velocity.z*dt};
        const float end=dot(dir(v.yaw),v.entryVelocity.xy())<-2 ? -1.f : 1.f;
        v.pitch=damp(v.pitch,-end*lerp(.10f,.52f,flooded),3.f,dt);
        v.roll=damp(v.roll,std::copysign(s.bike ? .78f : .11f,v.roll),3.f,dt);
        v.yawRate=damp(v.yawRate,0,5.f,dt);
        v.yaw=wrapAngle(v.yaw+v.yawRate*dt);
    }
    v.rpm=v.damage.stalled() ? 0.f : damp(v.rpm,v.waterTime<0 ? s.idle : 0.f,5.f,dt);
    for (auto& wheel:v.wheels) {
        wheel.spin=wrapAngle(wheel.spin+wheel.omega*dt);
        wheel.omega=damp(wheel.omega,0,v.waterTime<0 ? 1.f : 8.f,dt);
    }
}

// Out of gear the engine answers the gas pedal at once. The first step on the road sets its speed anew.
static void rev(Vehicle& v, float throttle) {
    const Spec& s = spec(v.model);
    if (!s.electric && !v.damage.stalled())
        v.rpm = damp(v.rpm, lerp(s.idle, .82f * s.redline, throttle), throttle > 0 ? 9.f : 5.f, FixedDt);
}

// The side of the player with more open pavement for a low camera, away from
// any rival beside them.
static float openSide(const Game& game) {
    const Vehicle& v = game.player;
    const V2 forward = dir(v.yaw);
    const Hit here = game.city->sample(v.p, v.road);
    float room = dot(here.tangent.xy(), forward) < 0 ? here.offset : -here.offset;
    for (std::size_t i = 0; i < game.race.opponents(); ++i) {
        const V3 gap = game.race.rivals[i].car.p - v.p;
        if (game.race.rivals[i].here && len2(gap) < 18.f * 18.f) room -= std::copysign(6.f, cross(forward, gap.xy()));
    }
    return room < 0 ? -1.f : 1.f;
}

// What the lens follows after a crash: not the motorcycle, but whoever it has thrown off.
static Vehicle thrown(const Vehicle& v, const City& city) {
    Vehicle out = v;
    const Rider& r = v.rider;
    const float middle = .5f * (spec(v.model).eye.z + .31f), share = smooth(0, .4f, r.time);
    const V3 hips = (r.at[0] + r.at[1]) * .5f;
    const Hit road = city.sample(hips, r.road);
    // Not right at the wall they hit, or the lens has no way out.
    const V2 away = unit(r.blow.xy()) * -.3f;
    const V3 center = lerp(v.body().point({0, 0, middle}), hips + V3{away, 0}, share);
    const V3 velocity = lerp(v.velocity + Up * v.heaveRate, (r.velocity[0] + r.velocity[1]) * .5f, share);
    // It starts from the wheels like before the fall. The middle of a leaning motorcycle lies far beside them.
    out.pitch *= 1 - share;
    out.roll *= 1 - share;
    const V3 foot = center - out.body().z * middle;
    float floor = city.driveHeight({foot.xy(), std::min(center.z, road.groundZ)}, road);
    if (waterAt(foot.xy())) floor = std::max(floor, waterLevel(foot.xy())); // The lens does not dive.
    out.p = {foot.xy(), std::max(floor, foot.z - 1)}; // On the way down from a deck the ground does not count yet.
    out.heave = foot.z - out.p.z;
    out.velocity = {velocity.xy(), 0};
    out.heaveRate = velocity.z;
    return out;
}

static V2 chartBounds(V2 position) {
    // Match the terrain and road index, including the outer Carriage climb.
    return {clamp(position.x,MapLow.x,MapHigh.x),clamp(position.y,MapLow.y,MapHigh.y)};
}

void Game::frame(float delta, Controls raw) {
    if (!std::isfinite(delta) || delta <= 0) return;
    const bool shared = roomBegin(delta);
    if (screen==Screen::QuickTP && !showQuickTP()) closeQuickTP(*this);
    if (screen==Screen::QuickTP && !room.member(selection)) selection=-1;
    if ((screen==Screen::Pause || inMap()) && selection==QuickTPRow && !showQuickTP())
        selection=inMap() ? int(zoneAt(player.p.xy())) : 0;
    // Everyone drives a shared event on the host's settings, without touching their own, to its end even if the room is gone.
    const Handling mine = handling;
    if (race.active && race.event) handling = race.rules;
    advance(delta, raw);
    handling = mine;
    // A burst of thrust followed by braking can leave it on the same pad.
    if (departing && (mode()==Mode::Plane ? !pilot.grounded : mode()==Mode::Road || !craftPad().holds(player.p,craftSize(mode())))) departing=false;
    // Only hands that drive with a controller feel the road.
    if (skipper.active) vibration.feel(skipper.boat);
    if (pilot.active) vibration.feel(pilot,gun);
    if (paused() || !raw.pad || raw.tilt || raw.stick || player.overboard || (race.active && race.elapsed < race.launch())) vibration.now = {};
    // What is chosen, typed or waited for on a page goes with it, also when a race begins underneath.
    if (theirs && !joining() && screen != Screen::Phone) theirs.reset();
    if (screen != Screen::Room && screen != Screen::Phone) nameEntry.reset();
    if (screen != Screen::Controls) binding = false;
    if (!shared) return;
    if (previewing()) turnPreview(raw, std::min(.125f, delta));
    roomEnd();
}

void Game::turnPreview(const Controls& input, float dt) {
    if (showPlane()) {
        // Match the host's minimum projection width and twelve-unit gutters beside the menu.
        const float width=720.f*aspect;
        const float previewAspect=std::max(.95f,(width-panelEdge(width)-24.f)/720.f);
        previewRig.followPlane(visiblePlane(),*city,input,photoView() ? Screen::Photo : screen,view,dt,previewAspect);
        return;
    }
    if (showBoat()) {
        const float width=720.f*aspect;
        previewRig.followBoat(visibleBoat(),*city,sea,input,photoView() ? Screen::Photo : screen,view,dt,
                              std::max(.95f,(width-panelEdge(width)-24.f)/720.f));
        return;
    }
    previewRig.headroom = setup() && !choosing() && !page().tag() ? .30f : .95f; // Below the course.
    previewRig.update(visible(), *city, input, setup() ? Screen::Garage : screen, view, dt);
}

void Game::advance(float delta, Controls raw) {
    delta = std::min(.125f, delta);
    uiTime += delta;
    music.update(*this, delta);
    noticeTime = std::max(0.f, noticeTime - delta);
    if (race.finished() && !frozen()) {
        raceLog();
        race.over += delta;
        if (!paused() && race.over >= Race::Results) show(*this, Screen::Race);
        // Hold the moment at the line, then let the world catch up. Friends share real time.
        if (!room.together() && !player.wreck.out()) delta *= triumph() ? lerp(.16f, 1.f, smooth(.8f, 2.1f, race.over))
                                                 : lerp(.3f, 1.f, smooth(.35f, 1.25f, race.over));
    }
    if (frozen()) {
        if (previewing()) turnPreview(raw, delta);
        return;
    }
    if (paused() && !results()) {
        // The city keeps going around a friend's menu. Roll to a gentle stop.
        raw = {};
        raw.analog = true;
        raw.brake = .3f;
    }
    if (!raw.directional) directionHold = 0;
    traffic.sight = sight();
    accumulator += delta;
    // The first pose after regrouping can reach the atlas between driving steps.
    if (accumulator < FixedDt && room.together() && !race.active) followFriends();
    while (accumulator >= FixedDt) {
        accumulator -= FixedDt;
        seconds += FixedDt;
        const bool brakeTap=transmitter.takeBrakeTap();
        weather.tick(FixedDt);
        if (race.elapsed<=0) race.weather=weather;
        sea.tick(seconds+room.ahead,weather.cloud,weather.rain,FixedDt);
        // Whoever fell in during the last step leaves rings and foam.
        const auto fell=[&](const Vehicle& car) {
            if (car.waterTime==0) sea.splash(car.splashOrigin,std::min(9.f,.35f*len(car.entryVelocity)+2),.32f*spec(car.model).length);
        };
        fell(player);
        for (const auto& rival:race.rivals) if (rival.here) fell(rival.car);
        flyPlanes(FixedDt);
        moveDoors(FixedDt);
        if (!timeFixed) {
            localSeconds += 24.0 * FixedDt;
            if (localSeconds >= 86400) localSeconds -= 86400;
        }
        gun.tick(FixedDt);
        if (room.together()) {
            for (auto& rival:race.rivals) rival.gun.tick(FixedDt);
            roomStep();
        }
        if (mode()!=Mode::Road && paused() && !results()) {
            craftIdle();
            continue;
        }
        if (race.active && race.craft && craftCountdown(FixedDt)) continue;
        if (pilot.active) {
            Controls demand=raw;
            demand.handbrake|=brakeTap;
            // The Pocket's spring-loaded brake is free on a rotorcraft.
            // Keep taps received between frames, including on Bluetooth.
            if (demand.stick && skyport::rotorcraft(pilot.plane.craft)) demand.fire|=demand.handbrake;
            const bool canReset=!needResetRelease, crashed=pilot.impact>0;
            flightStep(demand,FixedDt);
            if (demand.fire && !demand.lookBack && !crashed && !demand.reset && pilot.impact<=0 &&
                pilot.plane.damage<1 && gun.cooldown<1.e-5f) fireGun();
            if (!transmitter.name.empty() && ((canReset && needResetRelease) || (crashed && pilot.impact==0))) {
                // Recover and crash returns both need a fresh idle sample, just like a grounded pause.
                transmitter.drive(*this,demand,false,0);
                if (raw.stick) raw.throttle=0; // Remaining ticks share this frame's sample, including held Recover.
            }
            if (race.active && race.craft) craftProgress(FixedDt);
            else craftGuide();
            continue;
        }
        if (skipper.active) {
            Controls demand=raw;
            demand.handbrake|=brakeTap;
            boatStep(demand,FixedDt);
            if (race.active && race.craft) craftProgress(FixedDt);
            else craftGuide();
            continue;
        }
        if (race.active) {
            const bool intro=race.intro();
            if (gridView()) rig.side=openSide(*this);
            if (race.event && room.together()) race.elapsed=float(room.time-race.go);
            else {
                // Added up in floats alone, a long race runs a third of a percent fast.
                const double now=race.elapsed+race.elapsedRest+(loading && race.elapsed<0 ? 0. : FixedDt);
                race.elapsed=float(now);
                race.elapsedRest=now-race.elapsed;
            }
            watchStart(raw.throttle,FixedDt);
            if (race.finished()) raw=rollOut(player);
            else if (race.elapsed<race.launch()) {
                // Let street traffic approach the grid during the countdown,
                // and the rival leave first when the player hunts.
                previous=player;
                if (race.elapsed>=0) raceStep(FixedDt);
                else if (race.density()!=Density::Off || !traffic.cars.empty()) raceContacts(player.p,FixedDt);
                rideOn(FixedDt);
                Controls look;
                if (!intro) {look.lookX=raw.lookX; look.lookY=raw.lookY;}
                rig.reveal=1-smooth(Race::Intro-Race::Swing,Race::Intro,race.elapsed-race.ready()+Race::Intro);
                rig.cut=rig.cut || (intro && !race.intro() && view!=View::Chase);
                if (!intro) rev(player,raw.throttle);
                rig.brace=smooth(-3,0,(race.elapsed-race.launch())/race.beat());
                const bool cut=rig.cut;
                lastLens=rig.lens;
                lastView=shownView();
                rig.update(player,*city,look,Screen::Drive,lastView,FixedDt);
                if (cut) lastLens=rig.lens;
                continue;
            }
        }
        if (!race.active) player.wreck={}; // The event can end while it lies there, with the room or for everybody.
        if (player.wreck.out()) {
            resetTime = 0;
            needResetRelease |= raw.reset; // It is on its way back already.
        } else if (!raw.reset) {
            resetTime = 0;
            needResetRelease = false;
        } else if (!needResetRelease) {
            resetTime += FixedDt;
            if (resetTime >= 1.f - 1.e-6f) recover();
        }
        const bool cut = rig.cut || raw.lookBack != filtered.lookBack;
        previous = player;
        lastLens = rig.lens;
        if (player.overboard) {
            filtered={};
            advanceOverboard(player,FixedDt,race.active ? 1.f : Sinking);
        } else {
            if (player.wreck.out()) filtered={.brake=.5f,.analog=true}; // Nobody drives a wreck.
            else sampleControls(*this, raw, brakeTap);
            if (player.freeMotion()) advanceFlight(player,*city,filtered,FixedDt);
            else {
                integrateVehicle(player, filtered, *city, FixedDt, weather.wet, grounded());
                burstTires(player);
            }
            animateColumn(player,FixedDt);
        }
        if (validPose(player)) {
            // On the landing step the old park floor can still be metres below the car.
            const bool inAir=player.freeMotion() || (previous.freeMotion() && stuntParkAt(previous.p));
            const V3 from=inAir ? previous.body().origin : previous.p;
            const bool racing = race.active && !race.finished();
            if (!player.freeMotion() && !player.overboard && !player.onLoop()) player.velocity += V3{unit(player.velocity.xy())*(slipstream(*this,player)*FixedDt),0};
            if (race.active) {
                raceStep(FixedDt);
                // In an event a crash costs everyone only the time it takes. The rest is for the eye.
                player.damage.restoreDrive();
                // A wreck that the end of the time finds on the screen is shown to its own end.
                if (race.finished() && !player.wreck.out()) player.wreck={.count=player.wreck.count};
                else if (wreckStep(player,race.player.distance,player.wreck.shielded() && crowded(player),FixedDt)) {
                    raceRecover();
                    return;
                }
            } else if (room.together()) raceContacts(from,FixedDt);
            else traffic.tick(*city, player, seconds, FixedDt, trafficTarget(*city, player, traffic.density, false), from);
            if (racing && race.finished()) rig.side = openSide(*this);
            if (!previous.freeMotion()) beginFlight(player,previous,*city);
            rideOn(FixedDt);
            if (player.freeMotion()) {
                if (!previous.freeMotion()) breakTireMarks();
                Rider& rider=player.rider;
                rider.free|=rider.off() && raw.throttle<.1f;
                // A high park jump can stay airborne for more than seven seconds.
                // Let gravity finish the arc while still above the mapped ground.
                const bool expired=player.tumbling ? player.freeTime>5.5f :
                    player.freeTime>7.f && (player.heave<=0 || len2(chartBounds(player.p.xy())-player.p.xy())>0);
                // Whoever pulls the gas anew does not want to wait.
                if (!race.caughtOut() && !player.wreck.out() && (rider.off() ? rider.done(race.active) || (rider.time>.6f && (raw.reset || (rider.free && raw.throttle>.5f)))
                                : player.restTime>.65f || expired)) {
                    if (race.active) raceRecover(); else recoverUpright(*this);
                    needResetRelease |= raw.reset;
                    return;
                }
            } else if (player.onLoop() || previous.onLoop()) breakTireMarks();
            else if (!player.overboard) recordTireMarks();
            if (!race.finished()) earnNitro(*this,player,previous,FixedDt);
            const auto& now = player.damage;
            const auto& before = previous.damage;
            const auto warn = [&](std::string what) {
                const auto repair=key(Action::Repair,Keys::Road);
                notify(what+(race.active || repair.empty() ? "" : "    "+std::string(repair)+"  Repair"));
            };
            if (race.finished() || setup()) {
                // Leave the results and an event's page clear of repair prompts.
            } else if (!before.exploded() && now.exploded()) {
                warn("Vehicle exploded");
            } else if (!before.onFire() && now.onFire()) {
                warn("Vehicle fire");
            } else if (before.revision != now.revision) {
                int failed=0;
                bool lost=false;
                for (int i=0; i<4; ++i) {
                    failed += now.failed(i) && !before.failed(i);
                    lost |= now.lost(i) && !before.lost(i);
                }
                if (failed || lost) warn(lost ? "Wheel lost" : failed>1 ? "Blown tires" : "Blown tire");
                else if (before.powerLoss<.30f && now.powerLoss>=.30f)
                    warn("Power loss");
            } else if (before.worn<.5f && now.worn>=.5f) {
                warn("Worn tires");
            }
        }
        if (validPose(player)) {
            // Sliding, spinning and bouncing off a wall is not driving another way.
            if (player.gear>0 && player.crashAge>1.5f && !player.overboard && !player.freeMotion() && !player.rider.off() && len2(player.velocity.xy())>25)
                bearing = heading(player.velocity.xy());
            // Remember a lane, not the exact pose that sent us over the edge.
            // Both the bay tunnel and the bridge have valid pavement over water.
            const Hit here = city->sample(player.p, player.road);
            const bool onRoad = here.valid() && here.distance <= here.halfWidth &&
                                std::abs(here.groundZ - player.p.z) < 1.f;
            if (!player.overboard && !player.freeMotion() && onRoad && (here.road != lastRoad.road || len2(player.p - lastRoad.p) > 100.f || dot(dir(bearing), dir(lastRoad.yaw)) < 0)) {
                const Road& road = city->roads[here.road];
                const float margin = std::min(14.f, road.length() * .45f);
                const bool forward = road.oneWay || dot(dir(bearing), here.tangent.xy()) >= 0;
                lastRoad = laneSpawn(*city, here.road, clamp(here.s, margin, road.length()-margin), forward);
            }
            if (adrift(*city,player)) {
                enterWater(player);
                breakTireMarks();
                if (view!=View::Chase || filtered.lookBack) rig.cut=true;
                filtered={};
            }
            if (!player.wreck.out() && (player.waterTime>=(race.active || raw.reset ? 1.f : Sinking)-1.e-5f || player.heave < -1.55f)) {
                if (race.active) {raceRecover();return;}
                const bool dock = byDock(player.p);
                setVehicle(player.model, dock ? GaragePads[DockPad].parked() : findSpawn(*this, lastRoad.p.xy(), lastRoad.road, true));
                notify("Back on " + (dock ? "the quay" : city->roads[player.road].name));
                return;
            }
        }
        if (!validPose(player)) {
            ++emergencyResets;
            if (race.active) raceRecover(); else recoverUpright(*this);
            return;
        }
        if (player.wreck.out()) {
            film();
            watchWreck();
            lastView=View::Chase;
            vibration.feel(player,previous);
            continue;
        }
        if (player.overboard) {
            // A cockpit or bumper would disappear below the surface. Take
            // the shot from above the edge and follow through the splash.
            const bool switchView=!previous.overboard && (view!=View::Chase || rig.cut);
            rig.followFall(player,!previous.overboard,switchView,FixedDt);
            if (rig.cut) lastLens=rig.lens;
            continue;
        }
        vibration.feel(player, previous);
        followFriends();
        if (!race.active && !waitingForFriend(*this, nav.goal())) {
            const int destination = nav.destination;
            nav.update(*city, player, FixedDt);
            confirmArrival(*this, destination);
        }
        const View shown=shownView();
        const bool change=cut || shown!=lastView;
        lastView=shown;
        // After a win the lens sweeps around the car while the moment at the line still holds.
        const float sweep = smooth(triumph() ? .1f : Race::Leave, Race::Results, race.over);
        rig.meet = race.caughtOut() ? sweep : 0.f;
        rig.reveal = race.caughtOut() ? 0.f : sweep + std::max(0.f, race.over - Race::Results);
        rig.other = race.rivals[race.foe].car.p;
        rig.brace = 0;
        rig.cut = change;
        rig.fallen.clear(); // Known in the step it breaks off, or the lens flinches from it.
        for (const Breakage& hit:traffic.broken) rig.fallen.push_back(hit.source.base);
        rig.update(player.rider.off() ? thrown(player, *city) : player, *city, filtered, Screen::Drive, shown, FixedDt);
        if (change) lastLens = rig.lens;
    }
    for (int i=0;i<int(otherStreets.size());++i) if (i!=myStreet && (!otherStreets[i].cars.empty() || !otherStreets[i].broken.empty())) {
        swapStreet(i);
        restoreScenery(delta);
        swapStreet(i);
    }
    restoreScenery(delta);
}

const Destination* Game::mapGoal() const {
    if (selection == Navigation::Custom) return waitingForFriend(*this, &mapPin) ? nullptr : &mapPin;
    if (selection >= 0 && selection < int(destinations().size())) return &destinations()[selection];
    return nullptr;
}

void Game::panMap(V2 world) {
    if (!inMap()) return;
    mapMoved = true;
    mapCenter = chartBounds(world);
}

void Game::zoomMap(float factor,V2 anchor) {
    if (!inMap()) return;
    const float zoom = clamp(mapZoom * factor, 1.f, 64.f);
    if (zoom == 1.f) {
        mapMoved = false;
    } else if (zoom != mapZoom) {
        // The point under the cursor stays put even over a bridge or tunnel.
        panMap(anchor + (mapCenter-anchor) * (mapZoom/zoom));
    }
    mapZoom = zoom;
}

void Game::selectLevel(int level) {
    if (level<0 || level>=int(mapLevels.size())) return;
    mapLevel = level;
    const Spawn& spot = mapLevels[level];
    const Road& road = city->roads[spot.road];
    mapPin = {road.name.empty() ? "Waypoint" : road.name,spot.p};
    selection = Navigation::Custom;
    mapList = false;
    mapMoved = true;
}

const Jump* Game::mapJump() const {
    if (movingPin() && mapFriend()<0)
        for (const auto& jump:Jumps)
            if (mapPin.name==jump.name) return &jump;
    return nullptr;
}

static int parkIndex(const Destination& pin) {
    for (int i=0; i<int(StuntParks.size()); ++i)
        if (pin.name==StuntParks[i].name) return i;
    return -1;
}

int Game::mapPark() const {
    return movingPin() && mapFriend()<0 ? parkIndex(mapPin) : -1;
}

void Game::pinEvent(Action kind, int index) {
    if (!inMap()) return;
    if (kind==Action::MapFriend) {
        if (!friendCar(index)) return;
        mapLevels.clear();
        mapPin = {room.name(index),friendGoal(index),index};
        mapCursor = mapPin.p.xy();
        selection = Navigation::Custom;
        mapList = false;
        mapMoved = true;
        return;
    }
    if (kind==Action::MapGarage) {
        const Garage& garage = GaragePads[index];
        mapLevels.assign(1,garage.parked());
        selectLevel(0);
        // Road directions lead to the street. Planes and boats head for their own pad there.
        const bool home=index==homePad(mode());
        const V3 street=index==HangarPad ? skyport::placed(1450,4035,6) : index==DockPad ? V3{-900,1100,6} : garage.pad.p;
        mapPin = {std::string(garage.name),home ? craftPad().p : city->sample(street,garage.pad.road).p};
        mapCursor = (home ? mapPin.p : garage.pad.p).xy();
        return;
    }
    const auto pin = [&](Spawn spot, std::string_view name, V2 marker) {
        if (spot.road<0) return;
        mapLevels.assign(1,spot);
        selectLevel(0);
        mapPin.name = name;
        mapCursor = marker;
    };
    if (kind==Action::MapRace) {
        const auto courses=mapCourses();
        if (index<0 || index>=int(courses.size())) return;
        const auto& course=courses[index];
        if (mode()==Mode::Road) pin(course.pad,course.name,course.pad.p.xy());
        else {
            mapLevels.clear();
            mapPin={std::string(course.name),course.pad.p};
            mapCursor=course.pad.p.xy();
            selection=Navigation::Custom;
            mapList=false;
            mapMoved=true;
        }
    } else if (kind==Action::MapPark) {
        const auto& park = StuntParks[index];
        pin(waypoint(park.entrance,park.road),park.name,park.marker());
    } else if (kind==Action::MapJump) {
        if (index>=0 && index<int(Jumps.size())) {
            const auto& jump=Jumps[index];
            pin(waypoint(jump.entrance,jump.road),jump.name,jump.marker());
        }
    }
}

void Game::pinAt(V2 world, int preferRoad, bool nudge) {
    if (!inMap()) return;
    // Keep the driver's chosen level while nudging a pin across stacked decks.
    const bool sameLevel = nudge && movingPin() && !mapLevels.empty() && len2(world-mapCursor)<22.f*22.f;
    mapCursor = chartBounds(world);
    const Spawn nearest = waypoint(mapCursor,preferRoad);
    if (nearest.road<0) return;
    const Spawn previousPin = sameLevel ? mapLevels[mapLevel] : Spawn{};
    mapLevels.clear();
    mapLevels.push_back(nearest);
    const auto nearby = city->nearby.find(cellKey(cellCoord(mapCursor.x),cellCoord(mapCursor.y)));
    if (nearby!=city->nearby.end()) {
        for (Span span : nearby->second) {
            const Road& road = city->roads[span.road];
            const V3 a = road.path[span.segment], delta = road.path[span.segment+1]-a;
            const float u = sat(dot(mapCursor-a.xy(),delta.xy())/std::max(.0001f,len2(delta.xy())));
            const V3 foot = a+delta*u;
            const float reach = std::max(road.halfWidth+3.f,16.f);
            if (len2(foot.xy()-mapCursor)>reach*reach) continue;
            // At-grade arms, seams and merges share one button entry.
            if (std::any_of(mapLevels.begin(),mapLevels.end(),[&](const Spawn& s) {
                return s.road==span.road || std::abs(s.p.z-foot.z)<4.f;
            })) continue;
            const Spawn other = findSpawn(*this, mapCursor, span.road, false, true);
            if (other.road == span.road) mapLevels.push_back(other);
        }
    }
    std::sort(mapLevels.begin(),mapLevels.end(),[](const Spawn& a,const Spawn& b){return a.p.z>b.p.z;});
    int selected = 0;
    for (int i=0;i<int(mapLevels.size());++i) {
        if (mapLevels[i].road==nearest.road) selected = i;
        if (sameLevel && (mapLevels[i].road==previousPin.road || std::abs(mapLevels[i].p.z-previousPin.p.z)<4.f)) {
            selected = i;
            break;
        }
    }
    selectLevel(selected);
    // A nudged cursor travels freely, so small steps add up to the next lane.
    if (!nudge) mapCursor = mapPin.p.xy();
}

std::span<const std::string_view> Game::garageClasses() const {
    if (planeMenu()) {
        const auto first=int(skyport::family(planeChoice()))*skyport::ClassesPerFamily;
        return std::span{skyport::KindNames}.subspan(first,skyport::ClassesPerFamily);
    }
    if (craftMenu()==Mode::Boat) return CraftworkNames;
    if (spec(Model(selection)).bike) return RankedClasses;
    return GarageClasses;
}

bool Game::garageType(int row) const {
    if (planeMenu()) return skyport::family(skyport::planeAt(row))==skyport::family(planeChoice());
    return craftMenu()!=Mode::Road || spec(Model(row)).bike==spec(Model(selection)).bike;
}

bool Game::garageIncludes(int row) const {
    return garageType(row) && garageClass(row)==garageClass(garagePick());
}

void Game::filterGarage(Action command,int index) {
    if (screen!=Screen::Garage || (choosing() && page().given())) return;
    if (!skyport::RotorcraftEnabled && (command==Action::Drones || command==Action::Helicopters)) return;
    if (command==Action::NextType) {
        if (skyport::RotorcraftEnabled && planeMenu() && !skyport::helicopter(planeChoice()))
            command=skyport::drone(planeChoice()) ? Action::Helicopters : Action::Drones;
        else if (craftMenu()!=Mode::Road) command=Action::Cars;
        else if (spec(Model(selection)).bike) command=offers()!=Mode::Road ? Action::Craft : Action::Cars;
        else command=Action::Bikes;
    }
    const bool toCraft=command==Action::Craft || command==Action::Drones || command==Action::Helicopters;
    if ((command==Action::Bikes || toCraft) && tab==Mode::Road && !spec(Model(selection)).bike) {
        everydayPick=everyday(Model(selection)) ? selection : -1;
        everydayFinish=previewFinish;
    }
    if (toCraft) {
        const Mode offer=offers();
        if (offer==Mode::Road || (offer==Mode::Boat && command!=Action::Craft)) return;
        if (offer==Mode::Plane) {
            const auto family=command==Action::Drones ? skyport::Family::Drone :
                              command==Action::Helicopters ? skyport::Family::Helicopter : skyport::Family::Plane;
            if (skyport::family(planeChoice())!=family)
                craftIndex[int(offer)]=pilot.active && skyport::family(pilot.plane.craft)==family
                    ? skyport::planeIndex(pilot.plane.craft) : skyport::firstIndex(family);
            else if (tab==offer) return;
        } else if (tab==offer) return;
        tab=offer;
        previewFinish=liveries[int(tab)][craftIndex[int(tab)]];
        previewRig={};
        turnPreview({},0);
        return;
    }
    const bool type=command==Action::Bikes || command==Action::Cars;
    if (tab!=Mode::Road && (type || craftMenu()==Mode::Road)) {
        if (!type) return;
        tab=Mode::Road;
        previewFinish=selection==everydayPick ? everydayFinish : garagePaint(selection);
        previewRig={};
        turnPreview({},0);
    }
    const int rows=garageRows(),current=garagePick();
    if (command==Action::Prev || command==Action::Next) {
        const int step=command==Action::Next ? 1 : -1;
        int row=current;
        do row=(row+rows+step)%rows;
        while (row!=current && !garageIncludes(row));
        select(row);
        return;
    }
    // The highlighted vehicle is the source of both filters, including after a number key.
    const bool road=craftMenu()==Mode::Road;
    bool bike=road && spec(Model(current)).bike;
    int grade=garageClass(current);
    const int count=int(garageClasses().size());
    if (command==Action::SetClass) grade=index;
    else if (command==Action::PrevClass) grade=(grade+count-1)%count;
    else if (command==Action::NextClass) grade=(grade+1)%count;
    else if (type && bike!=(command==Action::Bikes)) {
        // Match letters across tabs. From D, visit the C bikes and return to the same car.
        if (bike && grade==0 && everydayPick>=0) {
            select(everydayPick);
            previewFinish=everydayFinish;
            return;
        }
        bike=command==Action::Bikes;
        grade=bike ? std::max(0,grade-1) : grade+1;
    }
    const auto fits=[&](int row) {return garageClass(row)==grade && (road ? spec(Model(row)).bike==bike : garageType(row));};
    if (fits(current)) return;
    // The one that is out comes first.
    if (const int own=road ? int(garageModel()) : craft(tab); fits(own)) return select(own);
    for (int i=0;i<rows;++i) if (fits(i)) {
        select(i);
        return;
    }
}

void Game::select(int index) {
    if (screen==Screen::QuickTP) {
        if (room.member(index) && index!=room.self) selection=index;
        return;
    }
    if (index==QuickTPRow && (screen==Screen::Pause || inMap()) && showQuickTP()) {
        selection=index;
        if (inMap()) mapList=true;
        return;
    }
    if (const int craft=int(craftMenu())) {
        if (index>=0 && index<craftCount(Mode(craft)) && craftIndex[craft]!=index) {
            craftIndex[craft]=index;
            previewFinish=liveries[craft][index];
        }
        return;
    }
    if (screen==Screen::Room && index>=0) {
        const int rows=codeEntry ? CodePaste+1 : int(roomRows().size());
        if (index>=rows && (codeEntry || (index!=nameRow() && !friendRow(index-rows)))) return;
        // A click anywhere else is done with the name.
        if (nameEntry) rename(*std::exchange(nameEntry,{}));
        selection=index;
        return;
    }
    if (screen==Screen::Race && index>=0 && index<=page().lastRow()) {
        selection=index;
        return;
    }
    if (screen == Screen::Garage && index >= 0 && index < ModelCount) {
        if (choosing() && page().given()) return;
        if (selection != index) previewFinish = garagePaint(index);
        selection = index;
    } else if (inMap() && index >= 0 && index <= int(destinations().size())) {
        selection = index;
        mapList = true;
        if (const Destination* stop=mapGoal()) {
            mapCursor=stop->p.xy();
            if (mapZoom>1) panMap(mapCursor);
        }
    } else if ((screen == Screen::Pause && settingsRow(index)) ||
               (screen == Screen::AppIcon && index >= 0 && index < int(AppIconNumbers.size())) ||
               (screen == Screen::Handling && index >= 0 && index < Handling::Count+2) ||
               (screen == Screen::Transmitter && index >= 0 && index < Transmitter::Count+2) ||
               (screen == Screen::Controls && controlsRow(index))) {
        if (transmitter.learning >= 0) transmitter.cancel();
        selection = index;
    }
}

void movePin(Game& game,const Canvas& seen,V2 travel) {
    if (!game.inMap() || seen.mapScale<=0) return;
    if (game.onList() || !game.movingPin()) game.action(Action::Left);
    const V2 cursor=game.mapCursor+travel*(std::min(seen.mapSize.x,seen.mapSize.y)/seen.mapScale);
    // The fitted map often has open water between the easternmost road
    // and the presets. Zoomed in, scroll across the city before handing off.
    const float east=seen.worldAt(seen.mapOrigin+seen.mapSize-V2{10,0}).x;
    if (travel.x>0 && (cursor.x>=MapHigh.x || (seen.mapZoom<=1 && cursor.x>=east))) {
        game.action(Action::Areas);
        return;
    }
    const auto* event=seen.buttonAt(seen.pixelAt(cursor));
    if (event && mapEvent(event->action)) {
        game.pinEvent(event->action,event->index);
        game.mapCursor=cursor;
    } else game.pinAt(cursor,-1,true);
    // Keep the cursor inside the frame. Snapping to the nearest safe
    // lane affects the destination only, never the next step.
    if (seen.mapZoom<=1 && seen.overMap(seen.pixelAt(game.mapCursor))) return;
    const V2 bounds=seen.mapSize*(.39f/seen.mapScale), off=game.mapCursor-game.mapCenter;
    game.panMap(game.mapCursor-V2{clamp(off.x,-bounds.x,bounds.x),clamp(off.y,-bounds.y,bounds.y)});
}

void drag(Game& game,const Canvas& seen,V2 travel,float zoom) {
    if (game.inMap() && seen.mapScale>0) {
        game.mapCenter=seen.mapCenter;
        game.mapZoom=seen.mapZoom;
        if (zoom!=0) game.zoomMap(std::exp2(zoom),game.movingPin() ? game.mapCursor : seen.mapCenter);
        if (len2(travel)>0) movePin(game,seen,travel);
    } else if (game.screen==Screen::Photo) {
        auto& rig=game.previewRig;
        rig.orbit=wrapAngle(rig.orbit+travel.x*radians(200));
        rig.tilt+=travel.y*radians(90);
        rig.zoom*=std::exp2(-zoom);
    }
}

// The flag closest to the cursor, if one is near.
static const Canvas::Button* nearestFlag(const Game& game,const Canvas& seen) {
    const V2 cursor=game.movingPin() ? seen.pixelAt(game.mapCursor) : seen.mapOrigin+seen.mapSize*.5f;
    const Canvas::Button* found=nullptr;
    float nearest=std::pow(.2f*std::min(seen.mapSize.x,seen.mapSize.y),2.f);
    for (const auto& b:seen.buttons)
        if (const float d=len2(b.p+b.size*.5f-cursor); mapEvent(b.action) && d<nearest) nearest=d,found=&b;
    return found;
}

void press(Game& game,const Canvas& seen,const Canvas::Button& button,float place) {
    const Action command=button.action;
    if (button.off || seen.screen!=game.screen) return;
    if (Music::slides(command)) return game.music.turn(command,place);
    // Mouse and phone can still have the previous frame's setup buttons.
    if (game.awaiting()) {
        game.action(command);
        return;
    }
    if (game.screen==Screen::QuickTP && (command==Action::Teleport || command==Action::Confirm)) {
        teleportToFriend(game,button.index);
    } else if ((game.screen==Screen::Pause || game.inMap()) &&
               (quickTPButton(button) || (game.selection==QuickTPRow && (command==Action::Confirm || command==Action::Teleport)))) {
        quickTP(game,&seen);
    } else if (command==Action::Adjust) {
        if (game.screen==Screen::Handling) {
            game.select(button.index);
            game.handling.at(button.index)=int(std::round(place*(Handling::Max/Handling::Step)))*Handling::Step;
        } else if (game.screen==Screen::Time) game.setMinuteOfDay(int(std::round(place*287))*5);
        else if (const auto* flag=game.inMap() ? nearestFlag(game,seen) : nullptr) press(game,seen,*flag);
    } else if (command==Action::SetClass) {
        game.filterGarage(command,button.index);
    } else if (command==Action::Paint) {
        if (game.screen!=Screen::Garage) return;
        if (button.index<0 || button.index>=(game.craftMenu()!=Mode::Road ? LiveryCount : FinishCount)) return;
        game.previewFinish=button.index;
    } else if (mapEvent(command)) {
        game.pinEvent(command,button.index);
        // Follow offscreen friends, but keep a visible icon still when its entrance is offscreen.
        if (!seen.overMap(seen.pixelAt(game.mapCursor))) game.panMap(game.mapCursor);
    } else {
        const bool choice=command==Action::Select;
        if (button.index>=0 && (choice || !game.inMap())) game.select(button.index);
        if (!choice) game.action(command);
        else if (game.screen==Screen::Pause || game.screen==Screen::Room || game.screen==Screen::Transmitter || game.screen==Screen::Controls ||
                 (game.screen==Screen::AppIcon && game.selection==button.index) ||
                 (game.screen==Screen::Handling && button.index>=Handling::Count)) game.action(Action::Confirm);
    }
}

// The buttons of the results. False for anything else.
static bool raceEnd(Game& game, Action command) {
    const Race& race=game.race;
    if (const auto rows=race.resultRows(); std::ranges::find(rows,command)==rows.end()) return false;
    game.raceLog(true);
    if (command==Action::RestartRace) game.restartRace();
    else if (command==Action::NextLevel) game.nextRace(race.course,race.skill+1);
    else if (command==Action::NextRace) game.nextRace(game.courseBeside(1),race.skill);
    else game.exitRace();
    return true;
}

bool Game::raceAction(Action command) {
    const bool back=command==Action::Back || command==Action::Pause;
    const bool confirm=command==Action::Confirm;
    if (eventSelection>=0) {
        if (choosing() ? back || confirm || command==Action::Garage : screen==Screen::Pause && (back || (confirm && selection==0))) {
            if (choosing() && confirm) {
                Race& next=joining() ? *theirs : race;
                if (next.choice!=Model(selection)) next.ghost.earlier=false;
                next.choice=Model(selection);
                next.paint=previewFinish;
            }
            show(*this,Screen::Race,eventSelection);
            pauseSelection=eventParent;
            eventSelection=eventParent=-1;
            return true;
        }
        // Settings can be changed without leaving the event or moving the car.
        return command==Action::EnterChase || command==Action::EnterRace || command==Action::Garage ||
               command==Action::Routes || command==Action::Atlas || command==Action::Photo ||
               command==Action::Repair ||
               (!choosing() && command>=Action::Pick1 && command<=Action::Pick9);
    }
    if (mode()!=Mode::Road && !race.active && (screen==Screen::Drive || screen==Screen::Pause) &&
        (command==Action::EnterRace || command==Action::EnterChase)) {
        const bool chase=command==Action::EnterChase;
        const int here=nearbyRace();
        const bool atStart=here>=0 && ((screen==Screen::Drive && !chase) || (craftCourses()[here].pursuit>0)==chase);
        setUp(*this,chase ? Race::Mode::Chase : Race::Mode::Circuit,atStart ? here : -1,atStart);
        return true;
    }
    if (!race.active && (screen==Screen::Drive || screen==Screen::Pause) && command==Action::EnterChase) {
        setUp(*this,Race::Mode::Escape,-1,true);
        return true;
    }
    if (!race.active && (screen==Screen::Drive || screen==Screen::Pause) && command==Action::EnterRace) {
        const int here=nearbyRace();
        // Away from every flag start with the nearest one.
        const auto& courses=city->courses;
        const auto nearest=std::ranges::min_element(courses,{},[&](const Course& c) {return len2(c.pad.p.xy()-player.p.xy());});
        setUp(*this,Race::Mode::Circuit,here>=0 ? here : int(nearest-courses.begin()),here>=0);
        return true;
    }
    if (screen==Screen::Drive && race.finished()) {
        // Go straight to the results, but not with a key pressed at the line. The next one counts there at once.
        // Confirm is nitro as well, which many still press for a moment.
        if (race.over<=(command==Action::Confirm ? 1.f : .3f)) return true;
        if (!raceEnd(*this,command) && (back || command==Action::Confirm)) {
            race.over=Race::Results+.4f;
            rig.cut=true;
        }
        return true;
    }
    if (screen==Screen::Drive && race.active) {
        // Friends all watch the same opening.
        if (race.intro() && command==Action::Confirm && !race.event) {
            race.elapsed=race.ready();
            rig.cut=true;
        } else if (command==Action::RestartRace) restartRace();
        else if (command==Action::ExitRace) exitRace();
        else if (back) show(*this,Screen::Race);
        else if ((command==Action::Repair && race.craft) || command==Action::Camera || command==Action::Hud || command==Action::FriendArrows ||
                 command==Action::QualitySwitch || (command==Action::PlayTogether && race.friends)) return false;
        return true;
    }
    if (screen!=Screen::Race) return false;
    // Settings and the garage open over the page, which stays as it is.
    const auto over=[&](Screen next,int focus) {
        eventSelection=selection;
        eventParent=pauseSelection;
        show(*this,next,focus);
    };
    const auto settings=page().setupRows();
    const int card=int(std::ranges::find(settings,Race::Setup::Vehicle)-settings.begin());
    const bool changeCar=setup() && page().needsLaunchCar(*city) &&
        ((confirm && selection==page().startRow()) || command==Action::StartRace ||
         command==Action::CallFriends || command==Action::JoinEvent);
    if (setup() && (command==Action::Garage || (confirm && selection==card) || changeCar)) {
        selection=card;
        over(Screen::Garage,int(page().choice));
        if (changeCar) action(Action::NextClass);
        return true;
    }
    if (joining()) {
        const int start=theirs->startRow();
        if (back) {
            theirs.reset();
            if (!race.active && (race.tag() || race.course>=0)) show(*this,Screen::Race,race.startRow());
            else show(*this,race.finished() ? Screen::Race : Screen::Drive);
        } else if (command==Action::Next || command==Action::Prev) selection=(selection+(command==Action::Next ? 1 : start))%(start+1);
        else if (confirm) joinEvent();
        return true;
    }
    const int bottom=race.lastRow();
    if (race.finished() && confirm && race.over<Race::Results+.4f) return true;
    if (!race.finished() && (command==Action::Settings || (confirm && selection==race.settingsRow()))) {
        over(Screen::Pause,3);
    } else if (race.active && !race.finished() && (command==Action::Next || command==Action::Prev)) {
        // Resume and Settings are one line.
        if (command==Action::Next) selection=selection==bottom ? 0 : std::max(selection,1)+1;
        else selection=selection<2 ? bottom : selection==2 ? 0 : selection-1;
    } else if (command==Action::Next || command==Action::Prev ||
               (race.finished() && (command==Action::Right || command==Action::Left))) {
        selection=(selection+(command==Action::Next || command==Action::Right ? 1 : bottom))%(bottom+1);
    } else if (!race.active) {
        if (back) {
            race.course=race.paint=-1;
            race.craft=nullptr;
            race.mode=Race::Mode::Circuit;
            show(*this,beforeRace,beforeRace==Screen::Pause ? pauseSelection : beforeRace==Screen::Drive ? 0 : Navigation::Custom);
        } else if (command==Action::StartRace || command==Action::CallFriends || (confirm && selection==race.startRow())) {
            if (race.craft) startCraftRace(true);
            else if (wanting()) roomRequest(false,true);
            else if (lostInvite) notify("Friend left. Go back to start alone.");
            else if (command!=Action::CallFriends) startRace(true);
        } else if (race.tag() && race.friends && (confirm || (command>=Action::Pick1 && command<=Action::Pick9)) &&
                   selection<race.startRow()-1 && selection>=race.startRow()-3) {
            changeSide(confirm ? moving(selection==race.startRow()-2) : int(command)-int(Action::Pick1));
        } else if (race.friends && confirm && selection==race.startRow()-1) {
            want(chosen());
        } else if (command>=Action::Pick1 && command<=Action::Pick9) {
            const int seat=int(command)-int(Action::Pick1);
            if (!std::ranges::count(invitees(),seat)) return true;
            selection=race.startRow()-1;
            want(seat);
        } else if (confirm) {
            selection=race.startRow();
        } else if (command==Action::Left || command==Action::Right) {
            const int d=command==Action::Right ? 1 : -1,start=race.startRow(),buttons=bottom-start+1;
            if (selection>=start) selection=start+(selection-start+d+buttons)%buttons;
            else switch (settings[selection]) {
            case Race::Setup::Role: race.mode=race.mode==Race::Mode::Chase ? Race::Mode::Escape : Race::Mode::Chase; break;
            case Race::Setup::Course: {
                const int next=courseBeside(d);
                if (race.craft) {
                    const auto courses=craftCourses();
                    if (race.course<0 || race.course>=int(courses.size()) || race.craft!=&courses[race.course]) break;
                    if (next<0 || next>=int(courses.size())) break;
                    race.craft=&courses[next];
                } else race.closed=city->courses[next].closed();
                race.course=next;
                race.ghost.earlier=false;
                break;
            }
            case Race::Setup::Vehicle: break;
            case Race::Setup::Skill:
                if (race.craft || !race.tag() || !wanting()) race.skill=std::clamp(race.skill+d,race.lowest(),int(Race::levels.size())-1);
                break;
            case Race::Setup::Ghost: {
                if (wanting()) break;
                auto& ghost=race.ghost;
                const bool archive=records.earlier(city->courses[race.course],race.choice,race.density())!=nullptr;
                const int count=archive ? 3 : 2;
                const int active=ghost.on ? (archive && ghost.earlier ? 2 : 1) : 0;
                const int next=(active+d+count)%count;
                ghost.on=next!=0;
                ghost.earlier=next==2;
                break;
            }
            case Race::Setup::Friends: race.own=!race.own; break;
            case Race::Setup::Hunters: case Race::Setup::Runners: {
                const bool fleeing=race.setupRows()[selection]==Race::Setup::Runners;
                const auto seats=team(fleeing);
                const int count=int(seats.size());
                if (count) mover=seats[(int(std::ranges::find(seats,moving(fleeing))-seats.begin())+d+count)%count];
                break;
            }
            case Race::Setup::Barricades: race.barricades=!race.barricades; break;
            case Race::Setup::Limit: {
                const int last=wanting() ? Race::Endless-1 : Race::Endless;
                race.duration=std::clamp(std::min(race.duration,last)+d,0,last);
                break;
            }
            case Race::Setup::Head: {
                // Start from the value on screen. Auto follows the time limit only when alone.
                const auto& heads=Race::Heads;
                const float head=wanting() && race.head<=0 ? Race::FriendHead : race.head;
                const auto pos=head>0 ? std::ranges::find(heads,head)-heads.begin()+1 : 0;
                const int next=std::clamp(int(pos)+d,wanting() ? 1 : 0,int(heads.size()));
                race.head=next ? heads[next-1] : 0;
                break;
            }
            case Race::Setup::Traffic: {
                const int count=int(densities.size());
                race.density()=Density((int(race.density())+d+count)%count);
                race.ghost.earlier=false;
                break;
            }
            case Race::Setup::Invite: {
                const auto seats=invitees();
                const int count=int(seats.size()),at=int(std::ranges::find(seats,chosen())-seats.begin());
                if (count==1) want(seats[0]);
                else invitee=seats[(at+d+count)%count];
            }
            }
        }
    } else if (race.finished()) {
        const auto rows=race.resultRows();
        raceEnd(*this,confirm ? rows[std::min(selection,int(rows.size())-1)] : back ? Action::ExitRace : command);
    } else if (command==Action::Left || command==Action::Right) {
        if (selection<2) selection=command==Action::Right;
    } else {
        const Action chosen=confirm ? race.pauseRows()[std::min(selection,bottom)] : command;
        if (chosen==Action::ExitRace) exitRace();
        else if (chosen==Action::RestartRace) restartRace();
        else if (back || chosen==Action::Back) show(*this,Screen::Drive);
        else if (race.friends && chosen==Action::PlayTogether) {
            show(*this,Screen::Drive);
            action(Action::PlayTogether);
        }
    }
    return true;
}

void Game::action(Action command) {
    if (Music::owns(command)) return music.action(command,screen);
    // Only the host can launch a pending event. Enter and repeated start presses do nothing.
    if (awaiting()) {
        if (command==Action::Back || command==Action::Pause) goOn();
        else if (command==Action::ExitRace && race.active) exitRace();
        return;
    }
    // Pairing is modal. Keep the orbit, map cursor and any open event intact.
    if (screen==Screen::Phone) {
        const bool confirm=command==Action::Confirm;
        if (confirm && phone.phase!=Phone::Paired) {
            if (phone.phase!=Phone::Pairing && phone.phase!=Phone::Starting) phone={};
        } else if (confirm || command==Action::PairPhone || command==Action::Back || command==Action::Pause) {
            if (confirm) phone={};
            screen=beforePhone;
            selection=phoneSelection;
            clearMenuInput(*this);
            resetTime=directionHold=0;
        }
        return;
    }
    if (screen==Screen::QuickTP) {
        if (command==Action::Back || command==Action::Pause) closeQuickTP(*this);
        else if (command==Action::Confirm || command==Action::Teleport) teleportToFriend(*this,selection);
        else if (command==Action::Prev || command==Action::Next) {
            const int step=command==Action::Next ? 1 : -1;
            const int start=selection<0 && step<0 ? 0 : selection;
            for (int i=1;i<=Room::Seats;++i) {
                const int seat=(start+i*step+Room::Seats)%Room::Seats;
                if (travelBlock(seat).empty()) return select(seat);
            }
        }
        return;
    }
    if (screen==Screen::AppIcon) {
        constexpr int count=int(AppIconNumbers.size());
        if (command==Action::Left || command==Action::Right) {
            selection=(selection+(command==Action::Right ? 1 : count-1))%count;
        } else if (command==Action::Prev || command==Action::Next) {
            selection=selection<AppIconColumns ? std::min(selection+AppIconColumns,count-1) : selection-AppIconColumns;
        } else if (command==Action::Confirm || command==Action::Back || command==Action::Pause) {
            if (command==Action::Confirm && selection>=0 && selection<count) appIcon=AppIconNumbers[selection];
            show(*this,Screen::Pause,AppIconRow);
        }
        return;
    }
    if (command==Action::PairPhone) {
        if (joining()) return; // The invitation can expire while pairing.
        if (phone.phase!=Phone::Paired) phone={};
        beforePhone=screen;
        phoneSelection=selection;
        screen=Screen::Phone;
        clearMenuInput(*this);
        resetTime=directionHold=0;
        return;
    }
    if (command==Action::JoinEvent) {
        if (race.craft) return;
        if (codeEntry || nameEntry) return;
        if (choosing() && joining()) raceAction(Action::Confirm); // In what is on show.
        if (joining()) joinEvent();
        else if (const auto call=invitation(); call && !call->joined) {
            if (mode()!=Mode::Road) leaveCraft();
            setUpJoining(*this,*call);
        }
        return;
    }
    if (screen==Screen::Room) {
        roomAction(command);
        return;
    }
    if (raceAction(command)) return;
    if (command==Action::PlayTogether) {
        if ((screen!=Screen::Drive && screen!=Screen::Pause) || eventSelection>=0) return;
        // A failure has been read by now.
        if (!room.together() && !room.opening()) leaveRoom();
        show(*this,Screen::Room);
        nameEntry.reset();
        if (!room.mine && !room.opening()) {
            nameEntry.emplace();
            selection=nameRow();
        }
        return;
    }
    if (screen==Screen::Pause && pilot.active && selection==7 &&
        (command==Action::Confirm || command==Action::Left || command==Action::Right)) {
        if (command==Action::Confirm && convergence==int(Gun::Range)) convergence=50;
        else convergence=std::clamp(convergence+(command==Action::Left ? -50 : 50),50,int(Gun::Range));
        return;
    }
    if (screen==Screen::Pause && selection==TrafficRow &&
        (command==Action::Confirm || command==Action::Left || command==Action::Right)) {
        const int count = int(densities.size());
        const Density level=Density((int(trafficSetting())+(command==Action::Left ? count-1 : 1))%count);
        if (eventSelection>=0) {
            if (race.active) traffic.decisionClock=0;
            race.density()=level;
        } else setTraffic(level);
        return;
    }
    if (screen == Screen::Handling) {
        if (command == Action::Prev || command == Action::Next) {
            select(std::clamp(selection + (command == Action::Next ? 1 : -1), 0, Handling::Count+1));
        } else if (command == Action::Left || command == Action::Right) {
            if (selection >= 0 && selection < Handling::Count) {
                int& setting = handling.at(selection);
                const int step = (command == Action::Right ? 1 : -1) * Handling::Step;
                setting = std::clamp(setting + step, Handling::Min, Handling::Max);
            }
        } else if (command == Action::Confirm && selection == Handling::Count) {
            handling = {};
        } else if (command == Action::Back || command == Action::Pause || command == Action::Confirm) {
            show(*this, Screen::Pause, 7);
        }
        return;
    }
    if (screen == Screen::Transmitter) {
        const bool back = command == Action::Back || command == Action::Pause, confirm = command == Action::Confirm;
        if (transmitter.learning >= 0) {
            if (back) transmitter.cancel();
            else if (confirm) transmitter.skip();
        } else if (command == Action::Prev || command == Action::Next) {
            select(std::clamp(selection + (command == Action::Next ? 1 : -1), 0, Transmitter::Count+1));
        } else if (confirm && selection <= Transmitter::Count) {
            transmitter.learn(selection % Transmitter::Count, selection == Transmitter::Count);
        } else if (back || confirm) {
            show(*this, Screen::Controls, transmitter.name.empty() ? 0 : Keys::TransmitterRow);
        }
        return;
    }
    if (screen == Screen::Controls) {
        const bool back = command == Action::Back || command == Action::Pause;
        if (binding) {
            binding = !back;
            if (back) noticeTime = 0;
            return;
        }
        if (!controlsRow(selection)) selection = 0; // The other device has fewer actions.
        if (selection == Keys::VibrationRow && (command == Action::Confirm || command == Action::Left || command == Action::Right)) {
            const int next = vibration.strength+(command == Action::Left ? -1 : 1)*Vibration::Step;
            vibration.strength = command == Action::Confirm && next > Vibration::Most ? 0 : std::clamp(next, 0, Vibration::Most);
            return;
        }
        const bool upright = command == Action::Prev || command == Action::Next;
        if (upright || command == Action::Left || command == Action::Right) {
            const float way = command == Action::Next || command == Action::Right ? 1 : -1;
            V2 from = *controlsRow(selection);
            float nearest = 1.e6f;
            const int start = selection;
            for (int round = 0; round < 1+upright && selection == start; ++round, from.y -= 99*way) { // Past the end it starts over.
                for (int row = 0; row < Keys::Rows; ++row) {
                    const auto at = controlsRow(row);
                    if (!at || row == start) continue;
                    const V2 step = *at-from;
                    const float ahead = way*(upright ? step.y : step.x), aside = std::abs(upright ? step.x : step.y);
                    // Up and down stay in the column. Only the buttons at the bottom belong to all of them.
                    if (ahead <= 0 || (upright && aside > 0 && row < Keys::ResetRow) || 100*aside+ahead >= nearest) continue;
                    nearest = 100*aside+ahead;
                    selection = row;
                }
            }
        } else if (command == Action::Confirm && selection < Keys::Count) {
            binding = true;
            noticeTime = 0;
        } else if (command == Action::Confirm && selection == Keys::TransmitterRow) {
            show(*this, Screen::Transmitter);
        } else if (command == Action::Confirm && selection == Keys::ResetRow) {
            keys.now[gamepad] = Keys().now[gamepad];
        } else if (back || command == Action::Confirm) {
            show(*this, Screen::Pause, ControlsRow);
        }
        return;
    }
    if (command == Action::Repair && (screen == Screen::Drive || screen == Screen::Pause)) {
        if (mode()==Mode::Boat) {
            const bool damaged = skipper.boat.damage.powerLoss>0 || skipper.boat.flooded>0 || std::ranges::any_of(skipper.boat.damage.dents,[](const auto& d) {return d.depth>0;});
            if (screen == Screen::Pause) show(*this,Screen::Drive);
            repair(skipper.boat);
            skipper.last.damage = skipper.boat.damage;
            skipper.last.flooded = 0;
            race.repairs += damaged;
            notify(damaged ? "Boat repaired" : "No damage");
            return;
        }
        if (mode()!=Mode::Road) return;
        const bool damaged = player.damage.revision != 0, worn = player.damage.worn > .01f;
        if (screen == Screen::Pause) show(*this,Screen::Drive);
        bool syncPose = false;
        if (damaged && !makeRepairRoom(player, previous, *city, traffic, syncPose, race.fenced(*city))) {
            notify("No room    Hold "+std::string(key(Action::Reset,Keys::Road))+" to reset");
            return;
        }
        player.damage.repair();
        previous.damage = player.damage;
        player.crashAge = previous.crashAge = 1;
        player.crashSpeed = previous.crashSpeed = 0;
        if (syncPose) {
            // Never interpolate a restored bumper through its old contact.
            previous = player;
            breakTireMarks();
            rig.update(player, *city, filtered, screen, view, 0);
            lastLens = rig.lens;
        }
        notify(damaged ? "Vehicle repaired" : worn ? "New tires" : "No damage");
        return;
    }
    if (inMap()) {
        if (selection==QuickTPRow) {
            if (command==Action::Teleport || command==Action::Confirm) return quickTP(*this);
            if (command==Action::SetRoute) return;
        }
        if (command==Action::Left && (onList() || !movingPin())) {
            const auto* stop = mapGoal();
            mapList=false;
            if (!movingPin()) pinAt(stop ? stop->p.xy() : player.p.xy(),-1,true);
            if (mapZoom>1) panMap(mapCursor);
            return;
        }
        if (command==Action::Areas && !onList()) {
            const auto* stop = mapGoal();
            if (showQuickTP() && !std::has_single_bit(room.members)) select(QuickTPRow);
            else if (mapGarage()>=0) mapList=true;
            else select(int(zoneAt(stop ? stop->p.xy() : player.p.xy())));
            return;
        }
        if (command == Action::ClearRoute) {
            if (nav.goal()) {
                if (!mapGoal()) select(int(zoneAt(player.p.xy())));
                nav = {};
                notify("Route cleared");
            }
            return;
        }
        if (command == Action::SetRoute) {
            if (!mapGoal() || mapRouteSelected()) {
                action(Action::ClearRoute);
                return;
            }
            if (mode()!=Mode::Road) {
                nav={};
                nav.destination=selection;
                if (movingPin()) nav.pin=mapPin;
                noticeTime=0;
                return;
            }
            if (movingPin()) nav.pin = mapPin;
            nav.choose(selection, *city, player);
            confirmArrival(*this, selection);
            if (nav.goal()) {
                noticeTime = 0;
                if (!hud) notify(gamepad ? "Route set    Pause to show instruments" : "Route set    "+std::string(key(Action::Hud))+" to show directions");
            }
            return;
        }
        if (command == Action::Fit) {
            mapZoom = 1;
            mapMoved = false;
            return;
        }
        if (command == Action::Level && movingPin() && mapLevels.size()>1) {
            selectLevel((mapLevel+1)%int(mapLevels.size()));
            return;
        }
        if (command == Action::Pin) {
            pinAt(mapCenter);
            return;
        }
        if (command == Action::ZoomIn || command == Action::ZoomOut) {
            zoomMap(command == Action::ZoomIn ? 1.6f : .625f, movingPin() ? mapCursor : mapCenter);
            return;
        }
        if (command == Action::Teleport) {
            if (mapFriend()>=0) return teleportToFriend(*this,mapFriend());
            // A flag is a travel destination. Only entering at the pad opens setup.
            if (const int course=mapRace(); course>=0 && !race.active && mode()!=Mode::Road) {
                if (mapRouteSelected()) nav={};
                positionCraft(course,0,true);
                noticeTime=accumulator=0;
                show(*this,Screen::Drive);
                return;
            }
            if (!mapGoal()) pinAt(mapCenter);
            const auto* stop = mapGoal();
            if (!stop) return;
            if (const int pad=mapGarage(); pad>=0 && pad==homePad(mode())) {
                if (nav.destination==Navigation::Custom && nav.pin.name==mapPin.name) nav={};
                parkCraft();
                show(*this,Screen::Drive);
                return;
            }
            const Jump* jump=mapJump();
            const int park=mapPark();
            if (jump || park>=0) {
                const Spawn fallback=mapLevels.front();
                if (nav.destination==Navigation::Custom && atStop(fallback.p,nav.pin.p)) nav={};
                if (jump) {
                    V3 start=jump->start();
                    Hit here=city->sample(start);
                    // Seat the tires on the approach without snapping a raised deck to the street below.
                    const float surface=city->driveHeight(start,here);
                    if (std::abs(surface-start.z)<1.f) start.z=surface;
                    // If the curb would bottom the rear springs, put the rear axle
                    // on the start line, provided the approach stays level ahead.
                    const Spec& car=spec(player.model);
                    if (!car.bike) {
                        const V3 axle{jump->direction*(.5f*car.wheelbase),0};
                        const V3 rear=start-axle,front=start+axle;
                        if (city->tireHeight(rear,city->sample(rear,here.road),car.rearRadius)>start.z+.085f) {
                            const Hit ahead=city->sample(front,here.road);
                            if (std::abs(city->driveHeight(front,ahead)-start.z)<.01f) {
                                start=front;
                                here=ahead;
                            }
                        }
                    }
                    setVehicle(player.model,{start,heading(jump->direction),here.road});
                } else setVehicle(player.model,StuntParks[park].start(*city));
                lastRoad=fallback;
                show(*this,Screen::Drive);
                if (!jump) notify(std::string(StuntParks[park].name));
                else {
                    const auto& destination=city->roads[jump->landing.road];
                    const auto hint=jump==&Jumps[1] ? "    Merge right" : jump==&Jumps[0] ? "    Brake before the turn" : "";
                    notify(std::string(jump->name)+" to "+destination.name+hint);
                }
                return;
            }
            const Spawn target = movingPin() && !mapLevels.empty() ? mapLevels[mapLevel] :
                                 waypoint(stop->p.xy(), city->sample(stop->p).road);
            if (target.road < 0) return;
            // All dropped pins share one selection index. A jump to another pin
            // should replan the current trip, including a jump to a deck below it.
            if (nav.destination == selection && (selection != Navigation::Custom || atStop(stop->p,nav.pin.p))) nav = {};
            setVehicle(player.model, target);
            show(*this,Screen::Drive);
            if (nearbyGarage()>=0 || nearbyRace()>=0) {
                noticeTime=0;
                return; // The pad says its name.
            }
            const auto& road = city->roads[target.road];
            notify(std::string(zoneName(zoneAt(target.p.xy()))) + (road.kind == Street::Ramp || road.name.empty()
                   ? "" : "   /   " + road.name));
            return;
        }
    }
    if (screen == Screen::Time) {
        if (command == Action::Weather) {
            weatherMenu = !weatherMenu;
            return;
        }
        if (weatherMenu) {
            if (command == Action::Left || command == Action::Right) {
                weather.choose(weather.preset() + (command == Action::Right ? 1 : -1));
                return;
            }
            if (command == Action::Confirm) {
                weather.fixed = !weather.fixed;
                return;
            }
            if (command == Action::Next || command == Action::Prev) return;
        }
        switch (command) {
            case Action::Left: setMinuteOfDay(minuteOfDay() - 60); break;
            case Action::Right: setMinuteOfDay(minuteOfDay() + 60); break;
            case Action::Prev: setMinuteOfDay((minuteOfDay() / 5 + 1) * 5); break;
            case Action::Next: setMinuteOfDay((minuteOfDay() + 4) / 5 * 5 - 5); break;
            case Action::Confirm: timeFixed = !timeFixed; break;
            case Action::Time:
            case Action::Back:
            case Action::Pause:
                // Keep the orbit, focal length and camera distance of the original shot.
                if (timeInPhoto) {
                    timeInPhoto = false;
                    screen = Screen::Photo;
                } else if (pauseSelection >= 0) show(*this, Screen::Pause, pauseSelection);
                else show(*this, Screen::Drive);
                break;
            default: break;
        }
        return;
    }
    if (command == Action::Time) {
        if (room.guest()) notify("The host sets the time and weather");
        else if (screen == Screen::Drive || screen == Screen::Pause || screen == Screen::Photo) {
            timeInPhoto = screen == Screen::Photo;
            weatherMenu = false;
            show(*this, Screen::Time);
        }
        return;
    }
    if (screen==Screen::Garage && (command==Action::Cars || command==Action::Bikes || command==Action::Craft ||
                                  command==Action::Drones || command==Action::Helicopters || command==Action::NextType || command==Action::PrevClass || command==Action::NextClass)) {
        filterGarage(command);
        return;
    }
    const int pick = int(command) - int(Action::Pick1);
    if (pick >= 0 && pick < GarageShortcuts && (screen == Screen::Drive || screen == Screen::Garage)) {
        if (screen != Screen::Garage && nearbyGarage() >= 0) action(Action::Garage);
        if (screen == Screen::Garage) select(pick+(planeMenu() ? skyport::firstIndex(skyport::family(planeChoice())) : 0));
        return;
    }
    if (command == Action::Left || command == Action::Right) {
        if (screen == Screen::Garage) {
            const int step = command == Action::Right ? 1 : -1;
            const int colors=craftMenu()!=Mode::Road ? LiveryCount : FinishCount;
            previewFinish = (previewFinish + step + colors) % colors;
            return;
        }
        if (screen == Screen::Pause) {
            if (selection != 3 && selection != 4 && selection != 5) return;
            command = Action::Confirm;
        } else command = command == Action::Right ? Action::Next : Action::Prev;
    }
    if (command == Action::Back || command == Action::Pause) {
        if (pauseSelection >= 0) show(*this, Screen::Pause, pauseSelection);
        else show(*this, paused() ? Screen::Drive : Screen::Pause);
        return;
    }
    if (command == Action::Hud) {
        hud = !hud;
        return;
    }
    if (command == Action::FriendArrows) {
        if (screen != Screen::Drive || !room.together()) return;
        friendArrows = !friendArrows;
        notify(friendArrows ? "Friend arrows on" : "Friend arrows off");
        return;
    }
    if (command == Action::QualitySwitch) {
        quality = quality == Quality::High ? Quality::Core : Quality::High;
        notify(quality == Quality::High ? "High graphics" : "Core graphics");
        return;
    }
    const bool nearestOnly = inMap() && command == Action::MapGarage;
    if (command == Action::Garage || nearestOnly) {
        if (screen == Screen::Garage) {
            action(Action::Back);
            return;
        }
        if (!inMap() && nearbyGarage() >= 0) {
            park();
            show(*this, Screen::Garage, int(player.model));
            return;
        }
        const int current=nearestOnly ? -1 : mapGarage();
        const bool findHome=!nearestOnly && mode()!=Mode::Road && current<0;
        if (!inMap()) action(Action::Atlas);
        // The map shortcut always starts from the player. Garage also cycles through the hangar and dock.
        const auto distance = [&](int i) {return len2(GaragePads[i].pad.p.xy()-player.p.xy());};
        const float beyond = current>=0 ? distance(current) : -1;
        int nearest = 0, next = -1;
        for (int i = 0; i < int(GaragePads.size()); ++i) {
            if (nearestOnly && craftAt(i)!=Mode::Road) continue;
            if (distance(i) < distance(nearest)) nearest = i;
            if (distance(i) > beyond && (next < 0 || distance(i) < distance(next))) next = i;
        }
        pinEvent(Action::MapGarage, findHome ? homePad(mode()) : next >= 0 ? next : nearest);
        if (nearestOnly || mapZoom > 1) panMap(mapCursor);
        else mapMoved = false;
        return;
    }
    if (command == Action::Routes || command == Action::Atlas) {
        const auto next = command == Action::Routes ? Screen::Routes : Screen::Atlas;
        const int first=nav.goal() ? nav.destination : Navigation::Custom;
        if (screen == next) action(Action::Pause);
        else {
            show(*this, next, first);
            mapZoom = 1;
            mapList=false;
            mapLevels.clear();
            mapCenter=mapCursor=player.p.xy();
            if (!nav.goal()) {
                if (const int here=nearbyRace(); here>=0) pinEvent(Action::MapRace,here);
                else if (const int garage=nearbyGarage(); garage>=0) pinEvent(Action::MapGarage,garage);
                else pinAt(mapCursor,mode()==Mode::Road ? player.road : -1,true);
            } else if (first == Navigation::Custom) {
                mapPin=nav.pin;
                if (waitingForFriend(*this, &nav.pin)) {
                    mapCursor=mapCenter;
                } else if (nav.pin.seat>=0) pinEvent(Action::MapFriend,nav.pin.seat);
                else if (const int course=mapRace(); course>=0) pinEvent(Action::MapRace,course);
                else if (const int park=parkIndex(nav.pin); park>=0) pinEvent(Action::MapPark,park);
                else if (const auto pad=std::ranges::find(GaragePads,nav.pin.name,&Garage::name); pad!=GaragePads.end())
                    pinEvent(Action::MapGarage,int(pad-GaragePads.begin()));
                else pinAt(nav.pin.p.xy(),city->sample(nav.pin.p).road);
            } else mapCursor=nav.goal()->p.xy();
            mapMoved=false;
        }
        return;
    }
    if (command == Action::Photo) {
        if (screen == Screen::Photo) action(Action::Back);
        else show(*this, Screen::Photo);
        return;
    }
    if (!paused()) {
        if (command == Action::Camera) {
            View& chosen=mode()!=Mode::Road ? lastView : view;
            chosen = View((int(chosen) + 1) % 3);
            rig.cut = true;
        }
        return;
    }
    if (screen == Screen::Photo) {
        if (command == Action::Confirm) requestPhoto = true;
        return;
    }
    if (command == Action::Prev || command == Action::Next) {
        if (craftMenu()!=Mode::Road) return filterGarage(command);
        const int step = command == Action::Next ? 1 : -1;
        if (screen==Screen::Pause) {
            const auto rows=pauseRows();
            const int next=int(std::ranges::find(rows,selection)-rows.begin())+step;
            if (next>=0 && next<int(rows.size())) select(rows[next]);
        } else if (inMap()) {
            // The room shortcut precedes the districts without taking a district's number. The garage and the row that clears the route follow them.
            const int first=showQuickTP() ? -1 : 0, garage=int(destinations().size()), end=garage+1+int(nav.goal()!=nullptr);
            const int start=mapGarage()>=0 ? garage : movingPin() ? (step>0 ? -1 : end) : selection==QuickTPRow ? -1 : selection+int(selection==garage);
            int next=start+step;
            if (next<first) next=end-1;
            if (next>=end) next=first;
            if (next==garage) {
                action(Action::Garage);
                mapList=true;
            }
            else select(next<0 ? QuickTPRow : std::min(next,garage));
        } else if (screen==Screen::Garage) select((selection+ModelCount+step)%ModelCount);
        return;
    }
    if (command != Action::Confirm) return;
    if (screen == Screen::Pause) {
        switch (selection) {
            case 0: show(*this, Screen::Drive); break;
            case QuickTPRow: quickTP(*this); break;
            case 1: action(Action::Garage); break;
            case 2: action(Action::Atlas); break;
            case 3: action(Action::QualitySwitch); break;
            case 4: action(Action::Hud); break;
            case 5: action(Action::Time); break;
            case 6:
                if (mode()!=Mode::Road) {
                    if (nearbyGarage()<0) return;
                    leaveCraft();
                    show(*this,Screen::Drive);
                } else action(Action::Repair);
                break;
            case 7: show(*this, Screen::Handling); break;
            case ControlsRow: show(*this, Screen::Controls); break;
            case PhoneRow: action(Action::PairPhone); break;
            case AppIconRow: show(*this, Screen::AppIcon, appIconIndex()); break;
            case RaceRow: action(Action::EnterRace); break;
            case ChaseRow: action(Action::EnterChase); break;
            case TogetherRow: action(Action::PlayTogether); break;
            case UpdateRow: requestUpdate = true; break;
            case PauseRows-1: requestQuit = true; break;
        }
    } else if (screen == Screen::Garage) {
        if (mode()!=Mode::Road && offers()==Mode::Road) return action(Action::Back);
        if (tab!=Mode::Road) {
            if (craftMenu()==Mode::Road) return show(*this,Screen::Garage,selection);
            const int index=craftIndex[int(tab)];
            if (index<0 || index>=craftCount(tab)) return select(0);
            liveries[int(tab)][index]=previewFinish;
            startCraft();
            show(*this,Screen::Drive);
            return;
        }
        const Model model = Model(selection);
        finishes[selection] = previewFinish;
        ownModel = model;
        if (mode()!=Mode::Road) leaveCraft();
        else if (model != player.model) {
            noticeTime = 0;
            swapVehicle(model);
        }
        show(*this, Screen::Drive);
    } else if (inMap()) {
        action(Action::SetRoute);
        show(*this, Screen::Drive);
    }
}

static V3 interpolateRotation(Frame from,const Frame& to,float f) {
    turnBody(from,rotationBetween(from,to)*f);
    return frameAngles(from);
}

Vehicle interpolateCar(const Vehicle& previous,const Vehicle& player,float f) {
    Vehicle v = player;
    v.p = lerp(previous.p, player.p, f);
    if (player.onLoop() || previous.onLoop() || player.freeMotion() || std::abs(wrapAngle(player.yaw-previous.yaw))>.5f) {
        const V3 angles=interpolateRotation(previous.body(),player.body(),f);
        v.yaw=angles.x;
        v.pitch=angles.y;
        v.roll=angles.z;
    } else {
        v.yaw = interpolateAngle(previous.yaw, player.yaw, f);
        v.pitch = interpolateAngle(previous.pitch, player.pitch, f);
        v.roll = interpolateAngle(previous.roll, player.roll, f);
    }
    v.heave = lerp(previous.heave, player.heave, f);
    v.rider.sway=lerp(previous.rider.sway,player.rider.sway,f);
    v.rider.foot=lerp(previous.rider.foot,player.rider.foot,f);
    if (previous.rider.off())
        for (int i = 0; i < Rider::Joints; ++i) v.rider.at[i] = lerp(previous.rider.at[i], player.rider.at[i], f);
    v.steerAngle = lerp(previous.steerAngle, player.steerAngle, f);
    v.columnAngle = lerp(previous.columnAngle, player.columnAngle, f);
    v.aero = lerp(previous.aero, player.aero, f);
    for (int i = 0; i < 4; ++i) {
        const Wheel& a = previous.wheels[i];
        Wheel& b = v.wheels[i];
        b.travel = lerp(a.travel, b.travel, f);
        b.spin = interpolateAngle(a.spin, b.spin, f);
        b.steer = lerp(a.steer, b.steer, f);
    }
    return v;
}

std::vector<Action> Game::roomRows() const {
    if (room.coded()) {
        const auto call=invitation();
        return {call && !call->joined ? Action::JoinEvent : std::popcount(invitable())>1 ? Action::InviteFriends : Action::CopyCode,
                Action::FriendArrows,Action::Back,Action::LeaveRoom};
    }
    if (room.opening()) return {Action::LeaveRoom};
    if (room.phase==Room::NotFound) return {Action::EnterCode,Action::HostRoom,Action::Back};
    return {Action::HostRoom,Action::EnterCode,Action::Back};
}

void Game::typeCode(std::string_view text) {
    if (!codeEntry) return;
    for (const char c:text) {
        const char letter=char(std::toupper(static_cast<unsigned char>(c)));
        if (codeEntry->size()<Room::CodeLength && Room::Alphabet.find(letter)!=std::string_view::npos) *codeEntry+=letter;
    }
    if (codeEntry->size()==Room::CodeLength) selection=CodeJoin;
}

void Game::typeName(std::string_view text) {
    if (!nameEntry) return;
    if (text!="\b") nameEntry=Room::legible(*nameEntry+std::string(text),true);
    else if (!nameEntry->empty()) {
        while ((nameEntry->back()&0xc0)==0x80) nameEntry->pop_back(); // The second half of a letter past ASCII.
        nameEntry->pop_back();
    }
}

void Game::paste(std::string_view text) {
    typeName(text);
    if (!codeEntry) return;
    std::string code;
    for (const char c:text.substr(0,64)) if (!std::isspace(static_cast<unsigned char>(c)) && c!='-') code+=c;
    const std::string before=std::exchange(*codeEntry,{});
    typeCode(code);
    if (code.size()==Room::CodeLength && codeEntry->size()==code.size()) return;
    codeEntry=before;
    notify("No code to paste");
}

void Game::roomAction(Action command) {
    const bool back=command==Action::Back || command==Action::Pause || command==Action::PlayTogether;
    if (codeEntry) {
        constexpr int columns=CodeColumns, bottom=int(Room::Alphabet.size())+1; // Erase ends the last line of characters.
        static_assert(bottom%columns==0 && CodeJoin==bottom && CodePaste==bottom+1);
        const bool full=codeEntry->size()==Room::CodeLength;
        const int step=command==Action::Right || command==Action::Next ? 1 : -1;
        if (command==Action::Confirm) {
            if (selection<bottom-1) typeCode(Room::Alphabet.substr(selection,1));
            else command=selection<bottom ? Action::EraseCode : selection==CodePaste ? Action::PasteCode : Action::JoinRoom;
        }
        if (back) {
            codeEntry.reset();
            selection=1;
        } else if (command==Action::Left || command==Action::Right) {
            if (selection>=bottom) selection=selection==CodePaste ? CodeJoin : CodePaste;
            else selection=selection/columns*columns+(selection%columns+columns+step)%columns;
        } else if (command==Action::Next) {
            selection=selection>=bottom ? selection : selection+columns<bottom ? selection+columns :
                      selection%columns<=columns/2 ? CodeJoin : CodePaste;
        } else if (command==Action::Prev) {
            selection=selection>=bottom ? bottom-columns+(selection==CodeJoin ? 2 : 6) : selection>=columns ? selection-columns : selection;
        } else if (command==Action::EraseCode) {
            if (!codeEntry->empty()) codeEntry->pop_back();
        } else if (command==Action::PasteCode) requestPaste=true;
        else if (command==Action::JoinRoom && full && joinRoom(*codeEntry)) {
            codeEntry.reset();
            selection=0;
        }
        return;
    }
    if (nameEntry) {
        if (command==Action::PasteCode) requestPaste=true;
        const bool leave=!gamepad && (command==Action::Next || command==Action::Prev);
        if (gamepad && !nameEntry->empty() && command==Action::Left) typeName("\b");
        // A controller spells like an arcade: up and down turn the last letter, right adds one and left takes it back.
        else if (gamepad && (command==Action::Right || command==Action::Prev || command==Action::Next)) {
            constexpr std::string_view letters="ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 ";
            std::size_t at=0;
            if (command!=Action::Right && !nameEntry->empty()) {
                at=letters.find(char(std::toupper(static_cast<unsigned char>(nameEntry->back()))));
                at=at==letters.npos ? 0 : (at+(command==Action::Prev ? 1 : letters.size()-1))%letters.size();
                typeName("\b");
            }
            const bool first=nameEntry->empty() || nameEntry->back()==' ';
            typeName(std::string(1,first ? letters[at] : char(std::tolower(static_cast<unsigned char>(letters[at])))));
        }
        if (!back && !leave && command!=Action::Confirm) return;
        // Esc keeps the name there was. Without one, nobody is asked twice.
        rename(back ? room.mine.value_or("") : *nameEntry);
        nameEntry.reset();
        if (!leave) {
            if (!room.together()) selection=0;
            return;
        }
    }
    const auto rows=roomRows();
    const int count=int(rows.size());
    // From top to bottom. The rows of the player and their friends follow the buttons in number. A friend's leads to them on the map,
    // or asks them into the race.
    std::vector<int> order;
    for (int seat=0;seat<Room::Seats;++seat) if (friendRow(seat) || (seat==room.self && !room.opening())) order.push_back(count+seat);
    for (int i=0;i<count;++i) order.push_back(i);
    const int places=int(order.size());
    int place=int(std::find(order.begin(),order.end(),selection)-order.begin());
    if (place==places) place=places-count;
    selection=order[place];
    const bool sideways=command==Action::Left || command==Action::Right;
    if (command==Action::Confirm && selection==nameRow()) {
        nameEntry=room.mine.value_or("");
        return;
    }
    if (command==Action::Confirm && selection>=count) {
        const int seat=selection-count;
        if (race.active) {
            invite(std::uint8_t(1u<<seat));
            return;
        }
        show(*this,Screen::Drive);
        action(Action::Atlas);
        pinEvent(Action::MapFriend,seat);
        mapMoved=false;
        return;
    }
    if (command==Action::Confirm || (sideways && selection<count && rows[selection]==Action::FriendArrows)) command=rows[selection];
    else if (command==Action::Next || command==Action::Prev || sideways) {
        selection=order[(place+(command==Action::Next || command==Action::Right ? 1 : places-1))%places];
        return;
    }
    else if ((command==Action::CopyCode || command==Action::FriendArrows) && !room.coded()) return;
    switch (command) {
    case Action::HostRoom:
        hostRoom();
        selection=0;
        break;
    case Action::EnterCode:
        // A code that wasn't found is probably one letter off.
        codeEntry=room.phase==Room::NotFound ? std::string(room.code.begin(),room.code.end()) : std::string();
        selection=0;
        break;
    case Action::JoinEvent: action(command); break;
    case Action::InviteFriends: invite(invitable()); break;
    case Action::CopyCode: requestCopy=true; break;
    case Action::FriendArrows: friendArrows=!friendArrows; break;
    case Action::LeaveRoom:
        leaveRoom();
        selection=0;
        break;
    case Action::Back:
    case Action::Pause:
    case Action::PlayTogether:
        // With friends around, the way out leads back to the road.
        if (pauseSelection>=0 && !room.together()) show(*this,Screen::Pause,pauseSelection);
        else show(*this,Screen::Drive);
        break;
    default: break;
    }
}

const Game::Reel::Step* Game::Reel::at(float since,float& part) const {
    if (steps.empty()) return nullptr;
    const float place=std::max(0.f,since/FixedDt);
    const auto next=std::min(std::size_t(place)+1,steps.size()-1);
    part=next ? std::min(1.f,place-float(next-1)) : 1.f;
    return &steps[next];
}

const Game::Reel::Step* Game::scene(float& part) const {
    if (!player.wreck.out() || !race.active) return nullptr;
    return reel.at(Wreck::Slow*(player.wreck.time-FixedDt+float(accumulator)),part);
}

void Game::film() {
    // The rest happens too late to be seen.
    if (reel.steps.size()>std::size_t(Wreck::Slow*Wreck::Scene/FixedDt)+3) return;
    if (reel.steps.empty()) {
        reel.middle=player.p;
        if (!race.tag()) reel.posts=gatePosts(*city,city->courses[std::size_t(race.course)],player.p,Reel::Near);
    }
    auto& step=reel.steps.emplace_back();
    step.player=player;
    for (std::size_t i=0;i<race.opponents();++i) step.rivals[i]=race.rivals[i].car;
    for (const TrafficCar& car:traffic.cars) if (len2(car.p-reel.middle)<Reel::Near*Reel::Near) step.cars.push_back(car);
}

void Game::watchWreck() {
    const bool begin=player.wreck.time<=0;
    const Vehicle shown=visible();
    // The screen is behind the recording, so most of what is still to come is known. Guess the rest from the speed.
    std::array<V3,5> ahead{};
    const float height=.45f*spec(player.model).height,now=Wreck::Slow*player.wreck.time;
    for (std::size_t i=0;i<ahead.size();++i) {
        const float at=std::min(Wreck::Slow*Wreck::Scene,now+.15f*float(i));
        const std::size_t step=std::min(std::size_t(at/FixedDt),reel.steps.size()-1);
        const Vehicle& then=reel.steps[step].player;
        const float more=std::max(0.f,at-float(step+1)*FixedDt);
        ahead[i]=then.body().point({0,0,height})+V3{then.velocity.xy()*(.8f*more),0};
        if (then.overboard) ahead[i].z=std::max(ahead[i].z,then.splashOrigin.z+.2f);
    }
    std::vector<Footprint> things=reel.posts;
    const auto add=[&](V3 p,V2 size,float yaw,float tall) {
        if (len2(p-shown.p)<30.f*30.f) things.push_back({p,size,yaw,tall});
    };
    for (std::size_t i=0;i<race.opponents();++i) if (race.rivals[i].here) {
        const Vehicle rival=visibleRival(int(i));
        const Spec& s=spec(rival.model);
        add(rival.p,{s.length,s.width},rival.yaw,s.height);
    }
    for (const TrafficCar& car:reel.steps.back().cars) add(car.p,{2*car.halfLength(),2*car.halfWidth()},car.yaw,1.5f);
    rig.followWreck(shown,*city,ahead,things,begin,FixedDt);
    if (begin) lastLens=rig.lens;
}

Vehicle Game::visibleRival(int index)const {
    const Race::Rival& r=race.rivals[index];
    float part=0;
    if (const auto* step=scene(part)) {
        const Vehicle& then=step->rivals[std::size_t(index)];
        if (then.model!=r.car.model) return r.car;
        return interpolateCar(step==&reel.steps.front() ? then : (step-1)->rivals[std::size_t(index)],then,part);
    }
    return interpolateCar(r.previous,r.car,sat(float(accumulator/FixedDt)));
}

std::pair<V3,V3> Game::sightOf(int index) const {
    const Race::Rival& r=race.rivals[index];
    const float f=sat(float(accumulator/FixedDt));
    if (r.out()==Mode::Plane) {
        const auto plane=r.pilot.shown(f);
        const auto& size=skyport::airframe(plane.craft);
        const V3 center=race.craft && race.tag() ? plane.frame().point(size.bodyCenter()) : plane.p;
        return {center,plane.p+Up*(size.height+.6f)};
    }
    if (r.out()==Mode::Boat) {
        const auto boat=r.skipper.shown(f);
        return {boat.p,boat.p+Up*(hullOf(boat.vessel).height+.6f)};
    }
    const Vehicle car=visibleRival(index);
    const Spec& shape=spec(car.model);
    return {car.p,car.body().point({0,0,(shape.bike ? shape.eye.z+.16f : shape.height)+.25f})};
}

Traffic Game::visibleTraffic() const {
    Traffic shown=traffic;
    float f=sat(float(accumulator/FixedDt)),part=0;
    if (const auto* step=scene(part)) {
        // Whoever has come here since then belongs to the race, not to the picture.
        std::erase_if(shown.cars,[&](const TrafficCar& car) {
            return len2(car.p-reel.middle)<Reel::Near*Reel::Near || std::ranges::any_of(step->cars,[&](const TrafficCar& old) {return old.id==car.id;});
        });
        shown.cars.insert(shown.cars.begin(),step->cars.begin(),step->cars.end());
        f=part;
    }
    for (TrafficCar& car:shown.cars) {
        const auto& before=car.previous;
        car.p=lerp(before.p,car.p,f);
        car.stance=lerp(before.stance,car.stance,f);
        car.yaw=interpolateAngle(before.yaw,car.yaw,f);
        car.pitch=lerp(before.pitch,car.pitch,f);
        car.steer=lerp(before.steer,car.steer,f);
        car.travelMeters=lerp(before.travelMeters,car.travelMeters,f);
    }
    return shown;
}

Airfield::Flight Airfield::Pilot::shown(float f) const {
    Flight now=plane;
    const V3 angles=interpolateRotation(last.frame(),now.frame(),f);
    now.yaw=angles.x;
    now.pitch=angles.y;
    now.roll=angles.z;
    now.p=lerp(last.p,now.p,f);
    now.stow=lerp(last.stow,now.stow,f);
    now.power=lerp(last.power,now.power,f);
    now.tilt=lerp(last.tilt,now.tilt,f);
    now.spin=last.spin+wrapAngle(now.spin-last.spin)*f;
    for (auto part : {&Surfaces::elevator,&Surfaces::aileron,&Surfaces::rudder,&Surfaces::flap,&Surfaces::brake})
        now.surfaces.*part=lerp(last.surfaces.*part,now.surfaces.*part,f);
    return now;
}

Boat Skipper::shown(float f) const {
    Boat now=boat;
    const V3 angles=interpolateRotation(last.frame(),now.frame(),f);
    now.yaw=angles.x;
    now.pitch=angles.y;
    now.roll=angles.z;
    now.p=lerp(last.p,now.p,f);
    now.power=lerp(last.power,now.power,f);
    now.rudder=lerp(last.rudder,now.rudder,f);
    now.rise=lerp(last.rise,now.rise,f);
    now.shaft=interpolateAngle(last.shaft,now.shaft,f);
    return now;
}

Airfield::Flight Game::visiblePlane() const {
    if (planeMenu()) {
        Airfield::Flight parked;
        parked.craft=planeChoice();
        parked.livery=previewFinish;
        parked.p=skyport::berth(parked.craft);
        parked.yaw=.5f*Pi;
        return parked;
    }
    return pilot.shown(sat(float(accumulator/FixedDt)));
}

Boat Game::visibleBoat() const {
    if (craftMenu()==Mode::Boat) {
        const CraftPad pad=craftPad(Mode::Boat);
        return {.vessel=Vessel(craftIndex[int(Mode::Boat)]),.livery=previewFinish,.p={pad.p.xy(),sea.at(pad.p.xy()).z},.yaw=pad.yaw};
    }
    return skipper.shown(sat(float(accumulator/FixedDt)));
}

Vehicle Game::visible() const {
    if (showBoat()) {
        const auto boat=visibleBoat();
        Vehicle focus{};
        focus.model=player.model;
        focus.p=boat.p;
        focus.velocity=boat.velocity;
        focus.yaw=boat.yaw;
        focus.pitch=boat.pitch;
        focus.roll=boat.roll;
        focus.road=player.road;
        return focus;
    }
    if (showPlane()) {
        const auto plane=visiblePlane();
        Vehicle focus{};
        focus.model=player.model;
        focus.p=plane.p;
        focus.velocity=plane.velocity;
        focus.yaw=plane.yaw;
        focus.pitch=plane.pitch;
        focus.roll=plane.roll;
        focus.road=player.road;
        return focus;
    }
    const Model shown = screen == Screen::Garage ? Model(selection) : setup() ? page().choice : player.model;
    if (mode()!=Mode::Road && screen==Screen::Garage) return spawnVehicle(shown,GaragePads[homePad(mode())].parked());
    // An event begins with a whole car.
    if (setup() || shown != player.model) {
        Vehicle preview = spawnVehicle(shown, {player.p, player.yaw, player.road});
        // It stands on what lies under each wheel, also across a curb.
        const Spec& s = spec(shown);
        const V2 ahead = dir(player.yaw);
        std::array<float, 4> under;
        for (int i = 0; i < 4; ++i) {
            const bool front = i < 2;
            const float side = s.bike ? 0.f : i % 2 ? .5f : -.5f;
            const V3 at = player.p + V3{ahead * ((front ? .5f : -.5f) * s.wheelbase) + right(ahead) * (side * s.track), 0};
            under[i] = clamp(city->tireHeight(at, city->sample(at, player.road), front ? s.frontRadius : s.rearRadius) - player.p.z, -.3f, .3f);
        }
        preview.heave = .25f * (under[0] + under[1] + under[2] + under[3]);
        preview.pitch = std::asin(.5f * (under[0] + under[1] - under[2] - under[3]) / s.wheelbase);
        if (!s.bike) preview.roll = std::asin(.5f * (under[0] - under[1] + under[2] - under[3]) / s.track);
        integrateVehicle(preview, {}, *city, FixedDt, weather.wet);
        return preview;
    }
    float part = 0;
    const auto* step = scene(part);
    Vehicle viewCar = step ? interpolateCar(step == &reel.steps.front() ? step->player : (step-1)->player, step->player, part)
                           : interpolateCar(previous, player, sat(float(accumulator / FixedDt)));
    // Fork, bars, front wheel and both wrists must share one pose. Never put
    // the visual damping in the tire solver or in the input path.
    if (spec(viewCar.model).bike && !viewCar.rider.off()) viewCar.wheels[0].steer = viewCar.columnAngle;
    return viewCar;
}

// Look back along the grid from just past the line, drifting in.
static Lens gridShot(const Game& game) {
    const Race& race = game.race;
    const V2 forward = dir(race.line.yaw);
    const float t = sat((race.elapsed + game.accumulator - race.ready() + Race::Intro) / (Race::Intro - Race::Swing));
    // Two cars share one side of the road.
    const float middle = race.tag() ? cross(forward, ((game.player.p + race.rivals[race.foe].car.p) * .5f - race.line.p).xy()) : 0;
    const auto over = [&](float ahead, float side, float height) {
        const V3 p = race.line.p + V3{forward * ahead + right(forward) * (middle + side), 0};
        const Hit ground = game.city->sample(p, race.line.road);
        const float z = ground.valid() && std::abs(ground.groundZ - p.z) < 2.f ? ground.groundZ : p.z;
        return V3{p.xy(), z + height};
    };
    // Rise until the whole field shows behind the front row.
    const V3 eye = over(lerp(8.4f, 6.6f, t), lerp(-2.7f, -1.5f, t), lerp(.62f, race.tag() ? .92f : 1.7f, t));
    const V3 view = over(-4.f, lerp(-.2f, .5f, t), .78f) - eye;
    return {eye, heading(view.xy()), std::atan2(view.z, len(view.xy())), 0, lerp(37.f, 34.f, t)};
}

float Game::panelEdge(float width) const {
    if (screen == Screen::Garage) return garageInset(width) + GarageWidth;
    if (setup()) return garageInset(width) + RaceWidth;
    return smooth(Race::Results - .5f, Race::Results + .5f, race.over) * (garageInset(width) + RaceWidth);
}

Lens Game::camera() const {
    if (tripod) return *tripod;
    if (photoView() || screen == Screen::Garage || setup()) return previewRig.lens;
    if (gridView()) return gridShot(*this);
    Lens lens = rig.lens;
    const float f = sat(float(accumulator / FixedDt));
    lens.fov = lerp(lastLens.fov, lens.fov, f);
    if (pilot.active && lastView==View::Cockpit && lens.hideCar && !skyport::rotorcraft(pilot.plane.craft)) {
        // The seat follows an arc with the rendered airframe. Interpolate only free look in that frame.
        const auto plane=visiblePlane();
        const V2 look=lerp(rig.lag.xy(),V2{rig.orbit,rig.tilt},f);
        const Frame eye=plane.frame().compose(pose(pilotEye(plane.craft),look.x,look.y));
        const V3 angles=frameAngles(eye);
        return {eye.origin,angles.x,angles.y,angles.z,lens.fov,true};
    }
    if (skipper.active && lastView==View::Cockpit && !filtered.lookBack) {
        // A camera cut can put both lens samples one step ahead of the rendered boat.
        const Boat boat=visibleBoat();
        lens.p=boat.frame().point(hullOf(boat.vessel).eye);
    } else lens.p = lerp(lastLens.p, lens.p, f);
    if (mode()!=Mode::Road || player.onLoop() || previous.onLoop()) {
        const V3 angles=interpolateRotation(pose({},lastLens.yaw,lastLens.pitch,lastLens.roll),
                                            pose({},lens.yaw,lens.pitch,lens.roll),f);
        lens.yaw=angles.x;
        lens.pitch=angles.y;
        lens.roll=angles.z;
    } else {
        lens.yaw = interpolateAngle(lastLens.yaw, lens.yaw, f);
        lens.pitch = lerp(lastLens.pitch, lens.pitch, f);
        lens.roll = lerp(lastLens.roll, lens.roll, f);
    }
    // Keep the wing mirrors in frame on a narrow window as well.
    if (cockpitView() && !spec(player.model).bike)
        lens.fov=std::max(lens.fov,degrees(2.f*std::atan(std::tan(radians(44.f))/std::max(1.25f,aspect))));
    lens.p += lerp(lastLens.shift, lens.shift, f);
    return lens;
}

} // namespace night
