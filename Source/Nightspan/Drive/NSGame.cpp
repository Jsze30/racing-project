#include "NSGame.h"

namespace night {
namespace {

float interpolateAngle(float a, float b, float t) {
    return a + wrapAngle(b - a) * t;
}

bool validPose(const Vehicle& v) {
    // Wheel-only suspension cannot support an inverted chassis. Do not
    // pass a diverging pose into traffic queries or camera interpolation.
    return std::isfinite(len2(v.p)) && std::isfinite(len2(v.velocity)) &&
           std::isfinite(v.yaw) && std::abs(v.pitch) < Pi && std::abs(v.roll) < Pi &&
           std::isfinite(v.heave) && v.heave >= -2.f;
}

void sampleControls(Controls& input, const Controls& raw, float speed) {
    float steer = clamp(raw.steer, -1, 1);
    const float gas = sat(raw.throttle), brake = sat(raw.brake);
    if (raw.analog) {
        input.steer = lerp(steer, steer * steer * steer, .4f * sat(speed / 30));
        input.throttle = gas;
        input.brake = brake;
    } else {
        if (input.steer * steer < 0) steer = 0;
        input.steer = approach(input.steer, steer, FixedDt / (steer == 0 ? .12f : .25f));
        input.throttle = approach(input.throttle, gas, FixedDt / (gas > input.throttle ? .15f : .1f));
        input.brake = approach(input.brake, brake, FixedDt / (brake > input.brake ? .075f : .1f));
    }
    input.handbrake = raw.handbrake;
    input.analog = raw.analog;
    input.lookX = raw.lookX;
    input.lookY = raw.lookY;
    input.lookBack = raw.lookBack;
    input.reset = raw.reset;
}

bool safeGap(const Spawn& spawn, const Traffic& traffic, const Spec& candidate) {
    const float radius = .5f * candidate.length + 3.4f;
    for (const TrafficCar& car : traffic.cars) {
        const V3 separation = car.p - spawn.p;
        if (std::abs(separation.z) > 4 || len2(separation) > 160.f * 160.f) continue;
        const float closing = -dot(separation, car.velocity) / std::max(1.f, len2(car.velocity));
        if (len2(separation + car.velocity * clamp(closing, 0, 3)) < radius * radius) return false;
    }
    return true;
}

Spawn safeSpawn(const Game& game, Model model) {
    const City& city = *game.city;
    const Vehicle& v = game.player;
    const Hit here = city.sample(v.p, v.road);
    if (!here.valid() || here.road == city.garage.road) return city.garage;
    const Road& road = city.roads[here.road];
    const bool forward = road.oneWay || dot(dir(v.yaw), here.tangent.xy()) >= 0;
    const Spec& candidate = spec(model);
    const auto safe = [&](const Spawn& spawn) {
        if (!safeGap(spawn, game.traffic, candidate)) return false;
        const Hit sample = city.sample(spawn.p, spawn.road);
        return sample.road == spawn.road && std::abs(sample.groundZ - spawn.p.z) < .35f;
    };
    constexpr float range = 200.f;
    const float clearance = 17.f + .5f * candidate.length;
    const float margin = std::min(road.length() * .5f, clearance);
    for (float d = 0; d <= range; d += 10.f) {
        for (float s : {here.s + d, here.s - d}) {
            const Spawn spawn = laneSpawn(city, here.road, clamp(s, margin, road.length() - margin), forward);
            if (safe(spawn)) return spawn;
        }
        if (here.s - d <= margin && here.s + d >= road.length() - margin) break;
    }

    // Continue the lane through either end, measuring distance along the road.
    Spawn best = city.garage;
    float nearest = range;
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
                if (!safe(spawn)) continue;
                best = spawn;
                nearest = total;
                break;
            }
        }
    }
    return best;
}

void show(Game& game, Screen next, int focus = 0) {
    if (game.screen == Screen::Photo) {
        game.noticeTime = 0;
        game.requestPhoto = false;
    }
    if (next == Screen::Drive || next == Screen::Pause) game.pauseSelection = -1;
    else if (game.screen == Screen::Pause) game.pauseSelection = game.selection;
    game.screen = next;
    game.selection = focus;
    if (next == Screen::Garage) game.previewFinish = game.finishes[focus];
    game.resetTime = 0;
    game.needResetRelease = game.filtered.reset;
    // The frozen lens still faces backward if Q was held when pausing.
    const bool rearView = game.filtered.lookBack;
    game.filtered = {};
    game.filtered.lookBack = rearView;
    // Preserve the fraction of the last physics step that was on screen.
    // Menu time never enters the simulation accumulator.
    if (game.previewing()) {
        game.previewRig = {};
        game.previewRig.update(game.visible(), *game.city, {}, next, game.view, 0);
    }
    if (next == Screen::Photo) {
        game.notify(game.gamepad ? "Right stick  Orbit    Triggers  Distance    LB / RB  Lens    Y  Time    A  Save    B  Back"
                                 : "Mouse  Orbit    W / S  Distance    A / D  Lens    T  Time    Return  Save    Esc  Back");
        game.noticeTime = 5.f;
    }
}

bool againstTraffic(const City& city, const Vehicle& v) {
    if (v.road < 0 || v.gear < 0 || v.speed() < 3.f) return false;
    const Road& road = city.roads[v.road];
    if (!road.oneWay && road.kind != Street::Express) return false;
    if (std::none_of(v.wheels.begin(), v.wheels.end(), [](const Wheel& w) { return w.contact; })) return false;
    const Hit hit = city.sample(v.p, v.road);
    if (hit.road != v.road || hit.distance > road.halfWidth || std::abs(v.p.z - hit.groundZ) > 1.f) return false;

    const V2 travel = unit(v.velocity.xy());
    const auto opposingLane = [&](const Road& through, V2 axis, float offset) {
        if (through.kind != Street::Express || through.lanes < 2) return false;
        // Clear the median stripe with the whole width of the vehicle.
        const float innerEdge = 2.f * through.laneOffset() - through.laneDivider();
        if (std::abs(offset) < innerEdge + .5f * spec(v.model).width) return false;
        return dot(travel, axis) * (offset > 0 ? 1.f : -1.f) < -.8f;
    };
    if (!road.oneWay) return opposingLane(road, hit.tangent.xy(), hit.offset);
    if (dot(travel, hit.tangent.xy()) >= -.8f) return false;

    // A ramp can be the nearest centerline in either through lane.
    // Keep the through road's direction while its pavement is shared.
    const int node = hit.s < road.length() * .5f ? road.a : road.b;
    if (node < 0) return true;
    const float distance = std::min(hit.s, road.length() - hit.s);
    if (distance < junctionSetback(city, road, node)) return false;
    const V2 delta = v.p.xy() - city.nodes[node].p.xy();
    for (int id : city.nodes[node].roads) {
        const Road& through = city.roads[id];
        if (city.branch(through)) continue;
        const V2 axis = through.outwardAxis(node);
        if (dot(axis, road.outwardAxis(node)) < .9f) continue;
        const float offset = cross(axis, delta);
        if (std::abs(offset) <= through.halfWidth)
            return opposingLane(through, axis, offset);
    }
    return true;
}

void confirmArrival(Game& game, int destination) {
    if (!game.hud || game.nav.destination >= 0 || destination < 0 ||
        destination >= int(destinations().size())) return;
    game.notify("Arrived at " + std::string(destinations()[destination].name));
}

int trafficTarget(const City& city, const Vehicle& player) {
    if (player.road >= 0 && city.roads[player.road].kind == Street::Express) return 18;
    if (zoneAt(player.p.xy()) == Zone::Highbank) return 12;
    return 24;
}

} // namespace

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
    player = spawnVehicle(model, spawn);
    accumulator = 0;
    traffic.clearAt(spawn.p, 7);
    filtered = {};
    resetTime = 0;
    wrongWayTime = 0;
    rig = {};
    // Derive road pitch and wheel support before placing the camera.
    integrateVehicle(player, {}, *city, FixedDt, weather.wet);
    previous = player;
    rig.update(player, *city, {}, Screen::Drive, view, 0);
    lastLens = rig.lens;
    if (nav.destination >= 0) nav.choose(nav.destination, *city, player);
}

void Game::recover() {
    setVehicle(player.model, safeSpawn(*this, player.model));
    needResetRelease = true;
    notify(player.road == city->garage.road ? "West Quay Garage" : "Back on the road");
}

void Game::frame(float delta, Controls raw) {
    if (!std::isfinite(delta) || delta <= 0) return;
    delta = std::min(.125f, delta);
    uiTime += delta;
    noticeTime = std::max(0.f, noticeTime - delta);
    if (paused()) {
        if (previewing()) previewRig.update(visible(), *city, raw, screen, view, delta);
        return;
    }
    accumulator += delta;
    while (accumulator >= FixedDt) {
        accumulator -= FixedDt;
        seconds += FixedDt;
        weather.tick(FixedDt);
        if (!timeFixed) {
            localSeconds += 24.0 * FixedDt;
            if (localSeconds >= 86400) localSeconds -= 86400;
        }
        if (!raw.reset) {
            resetTime = 0;
            needResetRelease = false;
        } else if (!needResetRelease) {
            resetTime += FixedDt;
            if (resetTime >= 1.f - 1.e-6f) recover();
        }
        const bool cut = rig.cut || raw.lookBack != filtered.lookBack;
        sampleControls(filtered, raw, std::abs(player.speed()));
        previous = player;
        lastLens = rig.lens;
        integrateVehicle(player, filtered, *city, FixedDt, weather.wet);
        if (validPose(player)) {
            traffic.tick(*city, player, seconds, FixedDt, trafficTarget(*city, player));
            constrainVehicle(player, *city, previous.p, FixedDt);
        }
        if (!validPose(player)) {
            ++emergencyResets;
            setVehicle(previous.model, city->garage);
            notify("West Quay Garage");
        }
        wrongWayTime = againstTraffic(*city, player) ? wrongWayTime + FixedDt : 0.f;
        const int destination = nav.destination;
        nav.update(*city, player, FixedDt);
        confirmArrival(*this, destination);
        rig.update(player, *city, filtered, screen, view, FixedDt);
        if (cut) lastLens = rig.lens;
    }
}

void Game::action(Action command,const Controls* pedals) {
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
        if (screen == Screen::Drive || screen == Screen::Pause || screen == Screen::Photo) {
            timeInPhoto = screen == Screen::Photo;
            weatherMenu = false;
            show(*this, Screen::Time);
        }
        return;
    }
    const int pick = int(command) - int(Action::Pick1);
    if (pick >= 0 && pick < ModelCount && (screen == Screen::Drive || screen == Screen::Garage)) {
        if (screen != Screen::Garage) show(*this, Screen::Garage, pick);
        else if (selection != pick) {
            selection = pick;
            previewFinish = finishes[pick];
        }
        return;
    }
    if (command == Action::Left || command == Action::Right) {
        if (screen == Screen::Garage) {
            const int step = command == Action::Right ? 1 : -1;
            previewFinish = (previewFinish + step + FinishCount) % FinishCount;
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
    if (command == Action::QualitySwitch) {
        quality = quality == Quality::High ? Quality::Core : Quality::High;
        notify(quality == Quality::High ? "High graphics" : "Core graphics");
        return;
    }
    if (command == Action::Garage) {
        if (screen == Screen::Garage) action(Action::Back);
        else show(*this, Screen::Garage, int(player.model));
        return;
    }
    if (command == Action::Routes || command == Action::Atlas) {
        const auto next = command == Action::Routes ? Screen::Routes : Screen::Atlas;
        const int district = nav.destination >= 0 ? nav.destination : int(zoneAt(player.p.xy()));
        if (screen == next) action(Action::Back);
        else show(*this, next, district);
        return;
    }
    if (command == Action::Photo) {
        if (screen == Screen::Photo) action(Action::Back);
        else show(*this, Screen::Photo);
        return;
    }
    if (!paused()) {
        if (command == Action::Camera) {
            view = View((int(view) + 1) % 3);
            rig.cut = true;
        } else if (command == Action::Reverse) {
            // The pedal dead zones have already been applied. At a stop the
            // driver can press the brake and change direction in one frame.
            const Controls& demand = pedals ? *pedals : filtered;
            if (len(player.velocity.xy()) < .3f && (player.parking || demand.brake > 0) &&
                demand.throttle == 0) {
                // Never carry a keyboard release ramp across a gear reversal.
                filtered.throttle = 0;
                player.accelDemand = 0;
                player.gear = player.gear < 0 ? 1 : -1;
                player.shiftTime = 0;
                notify(player.gear < 0 ? "Reverse" : "Drive");
            } else if (demand.throttle > 0 && demand.brake > 0) {
                notify("Release the throttle and keep braking to shift");
            } else {
                notify("Stop and hold the brake to shift");
            }
        }
        return;
    }
    if (screen == Screen::Photo) {
        if (command == Action::Confirm) requestPhoto = true;
        return;
    }
    if (command == Action::Prev || command == Action::Next) {
        const int count = screen == Screen::Garage ? ModelCount :
                          screen == Screen::Pause ? 7 : int(destinations().size()) + 1;
        const int step = command == Action::Next ? 1 : -1;
        selection = screen == Screen::Pause ? std::clamp(selection + step, 0, count - 1)
                                            : (selection + count + step) % count;
        if (screen == Screen::Garage) previewFinish = finishes[selection];
        return;
    }
    if (command != Action::Confirm) return;
    if (screen == Screen::Pause) {
        switch (selection) {
            case 0: show(*this, Screen::Drive); break;
            case 1: action(Action::Garage); break;
            case 2: action(Action::Atlas); break;
            case 3: action(Action::QualitySwitch); break;
            case 4: action(Action::Hud); break;
            case 5: action(Action::Time); break;
            case 6: requestQuit = true; break;
        }
    } else if (screen == Screen::Garage) {
        const Model model = Model(selection);
        finishes[selection] = previewFinish;
        if (model != player.model) setVehicle(model, safeSpawn(*this, model));
        show(*this, Screen::Drive);
    } else {
        nav.choose(selection, *city, player);
        confirmArrival(*this, selection);
        if (!hud && nav.destination >= 0)
            notify(gamepad ? "Route set    Pause to show instruments" : "Route set    H to show directions");
        show(*this, Screen::Drive);
    }
}

Vehicle Game::visible() const {
    if (screen == Screen::Garage && selection != int(player.model)) {
        Vehicle preview = spawnVehicle(Model(selection), {player.p, player.yaw, player.road});
        integrateVehicle(preview, {}, *city, FixedDt, weather.wet);
        return preview;
    }
    const float f = sat(float(accumulator / FixedDt));
    Vehicle v = player;
    v.p = lerp(previous.p, player.p, f);
    v.yaw = interpolateAngle(previous.yaw, player.yaw, f);
    v.pitch = lerp(previous.pitch, player.pitch, f);
    v.roll = lerp(previous.roll, player.roll, f);
    v.heave = lerp(previous.heave, player.heave, f);
    v.steerAngle = lerp(previous.steerAngle, player.steerAngle, f);
    for (int i = 0; i < 4; ++i) {
        const Wheel& a = previous.wheels[i];
        Wheel& b = v.wheels[i];
        b.travel = lerp(a.travel, b.travel, f);
        b.spin = interpolateAngle(a.spin, b.spin, f);
        b.steer = lerp(a.steer, b.steer, f);
    }
    return v;
}

Lens Game::camera() const {
    if (photoView() || screen == Screen::Garage) return previewRig.lens;
    Lens lens = rig.lens;
    const float f = sat(float(accumulator / FixedDt));
    lens.p = lerp(lastLens.p, lens.p, f);
    lens.yaw = interpolateAngle(lastLens.yaw, lens.yaw, f);
    lens.pitch = lerp(lastLens.pitch, lens.pitch, f);
    lens.roll = lerp(lastLens.roll, lens.roll, f);
    lens.fov = lerp(lastLens.fov, lens.fov, f);
    return lens;
}

} // namespace night
