#include "NSGame.h"
#include "NSPark.h"

#include <iomanip>
#include <iostream>
#include <limits>
#include <optional>
#include <stdexcept>

using namespace night;
using Map = std::shared_ptr<const City>;

static void require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

static int roadId(const City& city, std::string_view name, Deck deck) {
    for (int i = 0; i < int(city.roads.size()); ++i) {
        const Road& road = city.roads[i];
        if (road.name == name && road.deck == deck) return i;
    }
    throw std::runtime_error("Missing road " + std::string(name));
}

static Game start(const Map& city, Model model, int id, float station) {
    require(station > 0 && station < city->roads.at(id).length(), "Invalid lane station");
    const Spawn spawn = laneSpawn(*city, id, station);
    const Hit hit = city->sample(spawn.p, id);
    require(hit.road == id && hit.distance < hit.halfWidth &&
            std::abs(hit.groundZ - spawn.p.z) < .05f, "Invalid lane spawn");
    Game game(city);
    game.setVehicle(model, spawn);
    // Defer traffic recruitment past the end of each isolated maneuver.
    game.traffic.cars.clear();
    game.traffic.decisionClock = 60;
    return game;
}

static void drive(Game& g, Controls input, int ticks = 1, bool allowImpact = false) try {
    const double before = g.seconds;
    g.frame(ticks * FixedDt, input);
    const Vehicle& v = g.player;
    require(!g.paused() && std::abs(g.seconds - before - ticks * FixedDt) < 1e-6,
            "Unexpected simulation clock step");
    require(std::isfinite(len2(v.p)) && std::isfinite(len2(v.velocity)) &&
            std::isfinite(v.yaw + v.pitch + v.roll + v.yawRate + v.heave + v.rpm + v.impact) &&
            std::isfinite(len2(g.camera().p)), "Nonfinite vehicle or camera");
    require(v.road >= 0 && v.road < int(g.city->roads.size()), "Missing road");
    bool grounded = false;
    for (const Wheel& w : v.wheels) {
        require(std::isfinite(w.load + w.omega + w.travel + w.slip + w.slide), "Nonfinite wheel");
        grounded |= w.contact && w.load > 0;
    }
    require(grounded || v.rider.off(), "Lost wheel support");
    require(allowImpact || v.impact == 0, "Unexpected collision");
} catch (const std::runtime_error&) {
    const Vehicle& v = g.player;
    std::cerr << "  t=" << g.seconds << " s   road=" << v.road << "   xyz=("
              << v.p.x << ", " << v.p.y << ", " << v.p.z << ") m   " << v.kmh()
              << " km/h   roll=" << degrees(v.roll) << " deg   pitch=" << degrees(v.pitch)
              << " deg   brake=" << v.brakeDemand << '\n';
    throw;
}

static void launch(Game& g, bool analog, float kmh) {
    const double startTime = g.seconds;
    while (g.player.kmh() < kmh) {
        require(g.seconds - startTime < 20, "Acceleration timed out");
        drive(g, {.throttle = 1, .analog = analog});
    }
    require(g.player.speed() > 0 && g.traffic.cars.empty(), "Invalid acceleration run");
}

// Capture the first stopped sample only after half a second of sustained rest.
static auto brake(Game& g, bool analog, int ticks = 1) {
    const double begin = g.seconds;
    double meters = 0;
    int held = 0;
    std::pair<double, double> stop{};
    while (held < 60) {
        require(g.seconds - begin < 12, "Braking timed out");
        const V3 previous = g.player.p;
        drive(g, {.brake = 1, .analog = analog}, ticks);
        meters += len(g.player.p - previous);
        if (g.player.kmh() < .5f) {
            if (!held) stop = {g.seconds - begin, meters};
            held += ticks;
        } else {
            held = 0;
        }
    }
    require(stop.second > 0 && g.player.braking, "Invalid braking run");
    return stop;
}

static void straight(Game g, bool analog) {
    const V3 origin = g.player.p;
    launch(g, analog, 100);
    const float speed = g.player.kmh();
    const double time = g.seconds;
    const float distance = len(g.player.p - origin);
    std::cout << "  0-100 km/h " << time << " s / " << distance << " m\n";
    // Test the direction change separately so braking still starts at the recorded speed.
    Game reverse = g;
    for (int i = 0; i < 30; ++i)
        drive(reverse, {.brake = 1, .analog = analog, .directional = true, .pad = analog});
    require(reverse.player.gear > 0, "Reverse engaged at speed");
    const auto [seconds, meters] = brake(g, analog);
    std::cout << "  stop from " << speed << " km/h " << seconds << " s / " << meters << " m\n";
}

static void reverseDrive(const Game& initial, bool analog) {
    const Spec& s = spec(initial.player.model);
    // Independent road references (km/h at speed, meters after 3 s).
    // Geared cars use rounded game measurements. Bikes reverse at 10 mph, or 15 mph for electrics.
    const auto [kmh, meters] = [&]() -> std::pair<float, float> {
        switch (s.model) {
            // The everyday automatics have lower parking governors and
            // build speed progressively, including on a held reverse key.
            case Model::Civic: return {32.4f, 13.5f};
            case Model::RAV4: return {30.6f, 13.5f};
            case Model::Model3: return {25.2f, 13.5f};
            case Model::Vale: return {27, 13};
            case Model::Alder: return {28.8f, 12.5f};
            case Model::Headland: return {27, 13};
            case Model::Alba: return {32, 20};
            case Model::Stingray: return {50, 24};
            case Model::GTR:
            case Model::LFA: return {75, 25};
            case Model::GT3RS: return {85, 25};
            case Model::FordGT: return {90, 25};
            case Model::AMGOne: return {99, 24};
            case Model::F40: return {105, 25};
            case Model::SVJ: return {119, 26};
            case Model::P1: return {120, 25};
            default:
                if (s.bike) return s.electric ? std::pair{24.f, 12.f} : std::pair{16.f, 9.f};
                return s.electric ? std::pair{40.f, 23.f} : std::pair{37.f, 21.f};
        }
    }();
    for (bool wet : {false, true}) {
        Game g = initial;
        g.weather.fixed = true;
        g.weather.wet = wet ? 1.f : 0.f;
        const Controls reverse{.brake = 1, .analog = analog, .directional = true, .pad = analog};
        for (int i = 0; i < 30 && g.player.gear > 0; ++i) drive(g, reverse);
        require(g.player.gear == -1, "Reverse unavailable at rest with brakes held");
        const V3 stopped = g.player.p;
        const V2 forward = dir(g.player.yaw);
        // Keep the launch sample even when the car needs longer to reach redline.
        const int ticks = kmh > 50 ? 960 : everyday(s.model) ? 600 : 360;
        float peak = 0, backwards = 0, error = 0;
        for (int i = 1; i <= ticks; ++i) {
            drive(g, reverse);
            require(g.player.gear == -1, "Left reverse under throttle");
            peak = std::max(peak, g.player.groundSpeed());
            if (i == 360) backwards = dot((stopped - g.player.p).xy(), forward);
            if (i > ticks - 30)
                error = std::max(error, std::abs(-dot(g.player.velocity.xy(), forward) * 3.6f - kmh));
        }
        std::cout << (wet ? "  wet" : "  dry") << " reverse " << peak << " m/s peak / "
                  << backwards << " m in 3 s\n";
        require(peak <= s.reverseLimit() + .25f && peak * 3.6f <= 1.03f * kmh, "Exceeded reverse limit");
        require(error <= .03f * kmh, "Did not sustain expected reverse speed");
        require(std::abs(backwards - meters) <= .15f * meters, "Reverse distance outside limits");
        brake(g, analog);
        for (int i = 0; i < 30 && g.player.gear < 0; ++i)
            drive(g, {.throttle = 1, .analog = analog, .directional = true, .pad = analog});
        require(g.player.gear > 0, "Could not return to drive");
    }
}

static void turn(Game g, bool analog, bool rearBrake) {
    launch(g, analog, 55);
    const Vehicle entry = g.player;
    float roll = 0, slip = 0, yawRate = 0;
    for (int i = 0; i < 96; ++i) {
        drive(g, {.steer = analog ? -.8f : -1.f, .throttle = analog ? .65f : 1.f,
                  .handbrake = rearBrake, .analog = analog});
        const Vehicle& v = g.player;
        roll = std::max(roll, std::abs(v.roll - entry.roll));
        slip = std::max(slip, std::abs(wrapAngle(heading(v.velocity.xy()) - v.yaw)));
        yawRate = std::max(yawRate, std::abs(v.yawRate));
    }
    const float lateral = cross(dir(entry.yaw), (g.player.p - entry.p).xy());
    std::cout << (rearBrake ? "  rear brake" : "  throttle  ")
              << "   peak yaw " << degrees(yawRate) << " deg/s   roll change " << degrees(roll)
              << " deg   sideslip " << degrees(slip) << " deg   lateral " << lateral << " m\n";
    require(yawRate > .01f && roll > .0001f && lateral < 0, "No left turn or body response");
    require(!rearBrake || g.player.braking, "Rear brake ignored");
}

static double reversal(const Game& initial, bool analog, int ticks) {
    std::array<double, 3> stops{};
    for (double& meters : stops) {
        Game g = initial;
        // Begin both runs on the same physics tick, even if the speed threshold falls inside a frame.
        launch(g, analog, 80);
        // Split the frame at each 18-tick input edge, including at 30 Hz.
        for (float steer : {-1.f, 1.f})
            for (int i = 0; i < 18; i += ticks)
                drive(g, {.steer = steer, .analog = analog}, std::min(ticks, 18 - i));
        meters = brake(g, analog, ticks).second;
    }
    std::sort(stops.begin(), stops.end());
    return stops[1];
}

static void crossing(const Map& city, Model model, bool analog, Deck deck) {
    const bool bridge = deck == Deck::HighBridge;
    const int id = roadId(*city, bridge ? "High Bridge" : "Bay Tunnel", deck);
    const float length = city->roads[id].length();
    Game g = start(city, model, id, bridge ? length - 35 : length / 2);
    const V3 origin = g.player.p;
    while (len(g.player.p - origin) < 60) {
        require(g.seconds < 12, "Deck crossing timed out");
        drive(g, {.throttle = 1, .analog = analog});
        const Hit hit = city->sample(g.player.p, g.player.road);
        if (!hit.valid() || city->roads[hit.road].deck != deck) {
            std::cerr << "  t=" << g.seconds << " s   elevation " << origin.z << " to "
                      << g.player.p.z << " m   " << g.notice << '\n';
            throw std::runtime_error("Left the supported deck");
        }
        require(std::abs(hit.groundZ - g.player.p.z) < .1f && hit.distance <= hit.halfWidth,
                "Lost pavement contact");
    }
    if (bridge) require(g.player.road != id && g.player.p.z > 30, "Missed bridge joint");
    else require(g.player.p.z < -20, "Wrong tunnel depth");
    std::cout << "  elevation " << g.player.p.z << " m after 60 m\n";
}

static void collision(const Map& city, Model model, bool analog) {
    const int low = roadId(*city, "Northline Tunnel", Deck::Tunnel);
    Game under = start(city, model, low, city->roads[low].length() / 2);
    launch(under, analog, 60);
    const float wall = city->roads[low].halfWidth;
    for (int i = 0; i < 480; ++i) {
        const float before = under.player.kmh();
        drive(under, {.steer = 1, .throttle = 1, .analog = analog}, 1, true);
        const Hit hit = city->sample(under.player.p, low);
        require(hit.road == low && hit.distance < wall, "Escaped the tunnel wall");
        if (under.player.impact > 0) {
            std::cout << "  wall " << before << " to " << under.player.kmh() << " km/h"
                      << "   impact " << under.player.impact << '\n';
            require(under.player.kmh() < before, "Wall collision did not reduce speed");
            return;
        }
    }
    throw std::runtime_error("No tunnel wall impact");
}

static void frozen(Game& g, Screen expected) {
    require(g.screen == expected, "Wrong menu");
    const double time = g.seconds;
    const double local = g.localSeconds;
    const V3 p = g.player.p;
    const auto traffic = g.traffic.cars;
    for (int i = 0; i < 60; ++i) g.frame(2 * FixedDt, {.steer = 1, .throttle = 1});
    require(g.seconds == time && len2(g.player.p - p) == 0, "Clock or player moved in menu");
    require(g.localSeconds == local, "Time of day advanced in menu");
    require(traffic.size() == g.traffic.cars.size(), "Traffic count changed in menu");
    for (std::size_t i = 0; i < traffic.size(); ++i) {
        const auto& car = g.traffic.cars[i];
        require(car.id == traffic[i].id && len2(car.p - traffic[i].p) == 0 &&
                car.speed == traffic[i].speed, "Traffic advanced in menu");
    }
}

static void trafficAndGarage(const Map& city) {
    Game g(city);
    require(g.player.model == Model::Kestrel && g.player.parking && g.nav.destination < 0 &&
            g.view == View::Chase && g.player.road == city->garage.road, "Invalid opening state");
    for (int i = 0; i < 60; ++i) drive(g, {}, 2);
    require(!g.traffic.cars.empty(), "No traffic near West Quay");
    const auto traffic = g.traffic.cars;
    g.action(Action::Pause);
    frozen(g, Screen::Pause);
    g.action(Action::Confirm);
    for (int i = 0; i < 60; ++i) drive(g, {}, 2);
    int moving = 0;
    for (const auto& car : g.traffic.cars)
        for (const auto& old : traffic)
            if (car.id == old.id && len(car.p - old.p) > 1) ++moving;
    require(moving > 0 && g.player.kmh() < .5f, "Traffic or player did not resume correctly");
    std::cout << "  " << moving << " traffic vehicles moved after resume\n";

    g.action(Action::Garage);
    g.action(Action::Next);
    g.action(Action::Back);
    require(!g.paused() && g.player.model == Model::Kestrel, "Garage cancel changed vehicle");
    constexpr Action picks[]{Action::Pick1, Action::Pick2, Action::Pick3,
                             Action::Pick4, Action::Pick5, Action::Pick6,
                             Action::Pick7, Action::Pick8, Action::Pick9};
    static_assert(std::size(picks) == GarageShortcuts);
    for (int i = 1; i <= ModelCount; ++i) {
        const int index = i % ModelCount;
        const V3 p = g.player.p;
        if (index < GarageShortcuts) g.action(picks[index]);
        else {
            // The rest of the fleet is reached by browsing from the last car.
            g.action(Action::Garage);
            g.action(Action::Next);
        }
        frozen(g, Screen::Garage);
        require(g.selection == index, "Wrong garage shortcut");
        g.action(Action::Confirm);
        drive(g, {});
        require(g.player.model == Model(index) && g.player.kmh() < .5f &&
                std::abs(g.player.p.z - p.z) < 1 && g.player.gear > 0,
                "Garage swap failed or changed decks");
    }
}

static void choose(Game& g, int index) {
    g.action(Action::Routes);
    require(g.screen == Screen::Routes, "Routes did not open");
    for (int i = 0; g.selection != index && i < int(destinations().size()); ++i)
        g.action(g.selection < index ? Action::Next : Action::Prev);
    require(g.selection == index, "Cannot focus route");
    g.action(Action::Confirm);
    require(!g.paused(), "Route confirmation did not resume driving");
}

static void timeOfDay(const Map& city) {
    Game g(city);
    require(!g.timeFixed && g.localSeconds == 2400 && g.minuteOfDay() == 40,
            "Expected a running clock at 00:40");
    choose(g, 0);
    for (int i = 0; i < 60; ++i) drive(g, {.throttle = .7f}, 2);
    require(std::abs(g.localSeconds - 2424) < 1e-5, "Clock did not advance at 24x");

    const double time = g.seconds;
    const Vehicle player = g.player;
    const Navigation nav = g.nav;
    g.action(Action::Time);
    frozen(g, Screen::Time);
    g.action(Action::Left);
    require(g.minuteOfDay() == 23 * 60 + 40, "Hour back did not wrap to 23:40");
    g.action(Action::Right);
    require(g.minuteOfDay() == 40, "Hour forward did not wrap to 00:40");
    g.action(Action::Prev);
    require(g.minuteOfDay() == 45, "Up did not add five minutes");
    g.action(Action::Next);
    require(g.minuteOfDay() == 40, "Down did not subtract five minutes");
    g.action(Action::Right);
    g.action(Action::Confirm);
    require(g.screen == Screen::Time && g.timeFixed, "Could not freeze time of day");
    const double fixed = g.localSeconds;
    g.action(Action::Back);
    require(!g.paused() && g.seconds == time && len2(g.player.p - player.p) == 0 &&
            len2(g.player.velocity - player.velocity) == 0 && g.player.yaw == player.yaw,
            "Changing time affected the drive or signal clock");
    require(nav.destination >= 0 && g.nav.destination == nav.destination &&
            g.nav.remaining == nav.remaining && g.nav.route.roads == nav.route.roads,
            "Changing time affected navigation");
    for (int i = 0; i < 60; ++i) drive(g, {}, 2);
    require(g.localSeconds == fixed && g.minuteOfDay() == 100, "Fixed time changed while driving");

    g.action(Action::Pause);
    for (int i = 0; i < 5; ++i) g.action(Action::Next);
    g.action(Action::Confirm);
    require(g.screen == Screen::Time && !g.requestQuit, "Pause did not open time of day");
    g.action(Action::Confirm);
    require(!g.timeFixed, "Could not resume time of day");
    g.setMinuteOfDay(23 * 60 + 59);
    g.action(Action::Back);
    require(g.screen == Screen::Pause && g.selection == 5, "Lost pause menu selection");
    frozen(g, Screen::Pause);
    g.action(Action::Back);
    for (int i = 0; i < 180; ++i) drive(g, {}, 2);
    require(g.minuteOfDay() == 0 && std::abs(g.localSeconds - 12) < 1e-5,
            "Running clock did not wrap at midnight");
    require(std::abs(g.seconds - 5) < 1e-6, "Time controls interrupted the signal clock");
}

static void directions(const Map& city, int index) {
    Game g(city);
    choose(g, index);
    const Navigation& nav = g.nav;
    const Route& route = nav.route;
    const Hit goal = city->sample(destinations()[index].p);
    require(nav.destination == index && goal.valid() && !route.roads.empty() &&
            route.line.size() >= 2 && route.roads.back() == goal.road &&
            len(route.line.back() - goal.p) < 1 && len(route.line.front() - g.player.p) < 5,
            "Route endpoints do not match");
    require(nav.remaining > 0 && std::isfinite(nav.remaining) && !nav.nextStreet.empty() &&
            std::isfinite(nav.turnAngle) && nav.turnDistance >= 0 &&
            nav.turnDistance <= nav.remaining + 1, "Missing or invalid directions");
    const float remaining = nav.remaining;
    std::cout << "  " << remaining << " m   " << nav.nextStreet << " in " << nav.turnDistance << " m\n";
    for (int i = 0; i < 90; ++i) drive(g, {.throttle = 1}, 2);
    require(nav.destination == index && nav.remaining < remaining - 1, "Guidance made no progress");
    g.action(Action::Routes);
    require(g.screen == Screen::Routes, "Routes did not reopen");
    g.action(Action::ClearRoute);
    g.action(Action::Back);
    require(!g.paused() && nav.destination < 0 && route.roads.empty(), "Clear route failed");
}

static void controls(Game g, bool analog) {
    for (View view : {View::Cockpit, View::Nose, View::Chase}) {
        g.action(Action::Camera);
        drive(g, {}, 2);
        require(g.view == view, "Camera cycle failed");
    }
    const Lens forward = g.camera();
    for (int i = 0; i < 30; ++i)
        drive(g, {.analog = analog, .lookX = .6f, .lookY = .4f}, 2);
    require(std::abs(wrapAngle(g.camera().yaw - forward.yaw)) > .1f &&
            std::abs(g.camera().pitch - forward.pitch) > .05f, "Look controls ignored");
    for (int i = 0; i < 5; ++i) drive(g, {.analog = analog, .lookBack = true}, 2);
    require(std::cos(g.camera().yaw - g.player.yaw) < -.9f, "Rear view failed");
    g.action(Action::Photo);
    frozen(g, Screen::Photo);
    const Lens shot = g.camera();
    g.action(Action::Time);
    frozen(g, Screen::Time);
    g.action(Action::Right);
    g.action(Action::Back);
    const Lens restored = g.camera();
    require(g.screen == Screen::Photo && len2(restored.p - shot.p) == 0 &&
            restored.yaw == shot.yaw && restored.pitch == shot.pitch && restored.fov == shot.fov,
            "Changing time lost the photo framing");
    g.action(Action::Back);
    g.action(Action::Atlas);
    frozen(g, Screen::Atlas);
    g.action(Action::Back);
    const bool hud = g.hud;
    g.action(Action::Hud);
    require(g.hud != hud, "HUD toggle failed");
    g.action(Action::Hud);
    const Quality quality = g.quality;
    g.action(Action::QualitySwitch);
    require(g.quality != quality, "Quality toggle failed");

    launch(g, analog, 40);
    for (int i = 0; i < 60; ++i) drive(g, {.analog = analog, .reset = true});
    require(g.player.kmh() > 1, "Short reset hold triggered recovery");
    drive(g, {.analog = analog});
    for (int i = 0; i < 126; ++i) drive(g, {.analog = analog, .reset = true});
    require(g.player.parking && g.player.kmh() < .5f, "Held reset did not recover vehicle");
}

static Game parkStart(const Map& city, const StuntPark& park, Model model, V2 at, float yaw) {
    Game g(city);
    g.screen = Screen::Drive;
    g.traffic.density = Traffic::Density::Off;
    g.weather.choose(0);
    g.weather.fixed = true;
    g.setVehicle(model, {{park.center + at, Shelf + park.rise(at)}, yaw, park.road});
    return g;
}

static Frame parkStep(Game& g, const StuntPark& park) {
    const V3 last = g.player.body().origin;
    g.frame(FixedDt, {.throttle = 1, .directional = true});
    Frame body = g.player.body();
    require(len(body.origin - last) < 2, "Vehicle jumped between park samples");
    body.origin -= V3{park.center, Shelf};
    return body;
}

static void rampSide(const Map& city, const StuntPark& park, V2 start, float angle) {
    Game g = parkStart(city, park, Model::Caldera, start, radians(angle));
    const Spec& s = spec(g.player.model);
    const V3 center{(s.frontWeight - .5f) * s.wheelbase, 0, s.cg};
    const auto& pieces = parkLayout(park).pieces;
    auto height = [&](V2 p) {
        float top = 0;
        for (const ParkPiece& piece : pieces) {
            float z;
            if (piece.height(p, z)) top = std::max(top, z);
        }
        return top;
    };
    float clearance = std::numeric_limits<float>::infinity(), highest = 0;
    float bumper = clearance, hood = clearance;
    for (int i = 0; i < 260; ++i) {
        const Frame body = parkStep(g, park);
        const V3 cg = body.point(center);
        const float top = height(cg.xy());
        clearance = std::min(clearance, cg.z - top);
        highest = std::max(highest, top);
        auto gap = [&](V3 local) {
            const V3 p = body.point(local);
            constexpr float meshLift = .056f; // parkPieces places the visible ramp this far above Shelf.
            return p.z - height(p.xy()) - meshLift;
        };
        // Sample inside the Caldera's splitter, rear diffuser and hood, clear of the tires.
        for (float y : {-.2f, 0.f, .2f}) {
            bumper = std::min({bumper, gap({2.3f, y, .12f}), gap({-2.3f, y, .12f})});
            hood = std::min(hood, gap({1.5f, y, .42f}));
        }
    }
    std::cout << "  minimum clearance " << clearance << " m   ramp reached " << highest
              << " m   bumper " << bumper << " m   hood " << hood << " m\n";
    require(highest > 1, "Missed the steep ramp");
    require(clearance >= 0, "Center of mass went inside the ramp");
    constexpr float bodyTolerance = .02f; // Allow for the straight chords of the rendered curve.
    require(hood >= -bodyTolerance, "Ramp passed through the hood");
    require(bumper >= -bodyTolerance, "Ramp passed through a bumper");
}

static std::optional<float> trackClearance(const ParkTrack& track, const Frame& body, const Spec& s, float& station) {
    const V3 middle = body.origin + body.z * (.5f * s.height);
    float side;
    if (!track.find(middle, station, side)) return std::nullopt;
    const Frame on = track.at(station, side);
    return dot(middle - on.origin, on.z);
}

static void trackEntry(const Map& city, const StuntPark& park, const ParkTrack& track,
                       Model model, int angle, float offset, float minClimb = 1) {
    const Spec& s = spec(model);
    const Frame entry = track.at(0, offset);
    const V2 way = rotate(unit(entry.x.xy()), radians(angle));
    Game g = parkStart(city, park, model, entry.origin.xy() - way * 8, heading(way));
    float station = 0;
    float clearance = std::numeric_limits<float>::infinity(), highest = 0;
    for (int i = 0; i < 300; ++i) {
        const Frame body = parkStep(g, park);
        const auto gap = trackClearance(track, body, s, station);
        if (!gap) continue;
        clearance = std::min(clearance, *gap);
        highest = std::max(highest, body.origin.z);
    }
    std::cout << "  minimum clearance " << clearance << " m   climbed to " << highest << " m\n";
    require(clearance >= 0, "Vehicle passed through the track");
    require(highest > minClimb, "Did not climb the track");
}

static void behindCorkscrew(const Map& city) {
    const auto& park = StuntParks[1];
    const auto& track = parkLayout(park).tracks.at(1);
    // Carry a running bike's gear, wheel speeds and throttle into the short approach.
    Game g = start(city, Model::H2R, roadId(*city, "Kiln Coast Road", Deck::Ground), 1000);
    launch(g, false, 180);
    Vehicle& v = g.player;
    const V2 at{-47, 32};
    v.p = {park.center + at, Shelf + park.rise(at)};
    v.yaw = -Pi;
    v.road = park.road;
    v.velocity = {dir(v.yaw) * v.groundSpeed(), 0};
    g.previous = v;
    g.heldGas = true;
    const Spec& bike = spec(v.model);
    // Project the outer rim of the near curb onto the yard. The bike must remain outside it.
    const auto edge = [&](const Frame& f) { return f.point({0, -track.half, .34f}).xy(); };
    float clearance = std::numeric_limits<float>::infinity();
    bool hit = false;
    for (int i = 0; i < 40; ++i) {
        const Frame body = parkStep(g, park);
        const V2 center = body.origin.xy();
        for (std::size_t j = 1; j < track.line.size(); ++j) {
            const V2 a = edge(track.line[j-1]), b = edge(track.line[j]);
            const V2 along = unit(b - a);
            if (dot(center - a, along) < 0 || dot(center - b, along) > 0) continue;
            const V2 outside = -right(along);
            const float gap = dot(center - a, outside);
            const float alongBike = std::abs(dot(body.x.xy(), outside));
            const float acrossBike = std::abs(dot(body.y.xy(), outside));
            const float tires = (.5f * bike.wheelbase + bike.rearRadius) * alongBike + .5f * bike.tireWidths.y * acrossBike;
            const float bumper = .46f * bike.length * alongBike + .2f * bike.width * acrossBike;
            clearance = std::min(clearance, gap - std::max(tires, bumper));
            const float reach = .5f * (bike.length * alongBike + bike.width * acrossBike);
            if (v.impact > 0 && std::abs(gap - reach) < .1f && v.velocity.y < -5) hit = true;
        }
    }
    std::cout << "  minimum curb clearance " << clearance << " m\n";
    require(clearance >= 0, "Bike crossed the raised curb");
    require(hit && v.velocity.x < -30, "Bike did not glance off the corkscrew");
}

static void pipeLanding(const Map& city) {
    const auto& park = StuntParks[1];
    const auto& pipe = parkLayout(park).tracks.at(3);
    const Frame entry = pipe.at(0, -.5f * pipe.half);
    const V2 way = rotate(unit(entry.x.xy()), radians(3));
    Game g = parkStart(city, park, Model::Kestrel, entry.origin.xy() - way * 38, heading(way));
    int supported = 0;
    float turn = 0;
    for (int i = 0; i < 450 && supported < 22; ++i) {
        const Vehicle& v = g.player;
        const bool flying = v.freeMotion();
        const Frame before = v.body();
        const Frame after = parkStep(g, park);
        if (!supported && flying && v.track == 3 && v.trackGap > 0) {
            supported = 1;
        } else if (supported) {
            require(v.track == 3, "Lost the pipe after landing");
            turn = std::max(turn, degrees(len(rotationBetween(before, after))));
            ++supported;
        }
    }
    std::cout << "  largest rotation after landing " << turn << " degrees per tick\n";
    require(supported == 22, "Missed the airborne pipe landing");
    require(turn < 6, "Car snapped into line with the pipe");
}

static void throughPipe(const Map& city, V2 start) {
    const auto& park = StuntParks[1];
    constexpr int pipeIndex = 3;
    const auto& pipe = parkLayout(park).tracks.at(pipeIndex);
    const bool east = start.x < 0;
    const Frame exit = pipe.middle(east ? pipe.length() : 0);
    Game g = parkStart(city, park, Model::Caldera, start, east ? 0 : Pi);
    bool passedMiddle = false;
    for (int i = 0; i < 900; ++i) {
        const Frame body = parkStep(g, park);
        const Vehicle& v = g.player;
        require(!v.tumbling && v.crashDelta == 0, "Car hit the pipe opening");
        // A pass over the mound must not count as a drive through the bore.
        if (v.track == pipeIndex && std::abs(v.trackAt - .5f * pipe.length()) < 1) passedMiddle = true;
        if (passedMiddle && !v.onLoop() && dot(body.origin - exit.origin, exit.x) * (east ? 1 : -1) > 3) return;
    }
    throw std::runtime_error(passedMiddle ? "Car stuck at the pipe exit" : "Car missed the pipe");
}

static void aroundLoop(const Map& city, const StuntPark& park, const ParkTrack& loop) {
    const Frame entry = loop.middle(0), exit = loop.middle(loop.length());
    const V3 crown = loop.middle(loop.length() / 2).origin;
    const V2 way = unit(entry.x.xy());
    Game g = parkStart(city, park, Model::Kestrel, entry.origin.xy() - way * 68, heading(way));
    bool inverted = false;
    for (int i = 0; i < 1000; ++i) {
        const Frame body = parkStep(g, park);
        inverted |= body.z.z < -.9f && len(body.origin - crown) < 2;
        if (inverted && body.z.z > .9f && !g.player.onLoop() && len(body.origin - exit.origin) < 2) return;
    }
    throw std::runtime_error(inverted ? "Missed the loop exit" : "Missed the loop crown");
}

static void underLoop(const Map& city, const StuntPark& park, const ParkTrack& loop) {
    const Frame crown = loop.middle(loop.length() / 2);
    const V2 way = right(unit(crown.x.xy()));
    const V2 start = crown.origin.xy() - way * (loop.half + 5);
    Game g = parkStart(city, park, Model::Kestrel, start, heading(way));
    for (int i = 0; i < 300; ++i) {
        const Frame body = parkStep(g, park);
        require(!g.player.onLoop() && g.player.impact == 0 && std::abs(body.origin.z) < .25f,
                "Loop caught a car passing underneath");
        if (dot(body.origin.xy() - crown.origin.xy(), way) > loop.half + 3) return;
    }
    throw std::runtime_error("Could not drive under the loop");
}

static void rampChecks(const Map& city, auto check) {
    check("Breakwater barrel ramp -2 degrees", [&] {
        rampSide(city, StuntParks[0], {-188.985992f, -92.277313f}, -2);
    });
    check("Kiln quarter pipe +3.5 degrees", [&] {
        rampSide(city, StuntParks[1], {-43.477657f, -328.966339f}, 93.5f);
    });
    auto trackChecks = [&](const StuntPark& park, std::size_t corkscrewIndex) {
        const auto& tracks = parkLayout(park).tracks;
        const auto& loop = tracks.at(0);
        const auto& corkscrew = tracks.at(corkscrewIndex);
        const std::string label(park.name);
        for (Model model : {Model::Kestrel, Model::H2R}) {
            const std::string vehicle = label + " " + std::string(spec(model).name);
            for (int angle : {17, -5}) {
                const std::string approach = vehicle + " " + std::to_string(angle) + " degrees ";
                auto enter = [&](const ParkTrack& track) {
                    // Aim just inside the mouth with part of the body still outside the curb.
                    const float edge = angle < 0 ? track.half - .2f : -track.half + (spec(model).bike ? .2f : .6f);
                    trackEntry(city, park, track, model, angle, edge);
                };
                check(approach + "loop", [&] { enter(loop); });
                check(approach + "corkscrew", [&] { enter(corkscrew); });
            }
        }
        check(label + " full loop", [&] { aroundLoop(city, park, loop); });
        check(label + " under loop", [&] { underLoop(city, park, loop); });
    };
    trackChecks(StuntParks[0], 2);
    trackChecks(StuntParks[1], 1);
    check("Kiln H2R approaching the corkscrew from behind at 180 km/h", [&] { behindCorkscrew(city); });

    // Climb the curling walls high enough to catch a fall through the surface at takeoff.
    check("Breakwater Wave 18 degrees", [&] {
        const auto& wave = parkLayout(StuntParks[0]).tracks.at(1);
        trackEntry(city, StuntParks[0], wave, Model::Kestrel, 18, .35f * wave.half, 8);
    });
    check("Kiln Kestrel landing on the pipe flare", [&] { pipeLanding(city); });
    check("Kiln pipe off center", [&] {
        const auto& pipe = parkLayout(StuntParks[1]).tracks.at(3);
        trackEntry(city, StuntParks[1], pipe, Model::Kestrel, 0, .7f * pipe.half, 8);
    });
    for (float side : {-1.f, 1.f}) {
        const std::string label = side < 0 ? "Kiln pipe eastbound" : "Kiln pipe westbound";
        check(label + " from bank", [&] { throughPipe(city, {side * 120, -238}); });
        // Four extra metres on flat ground change when the wheels land on the curved entrance.
        check(label + " 22 m approach", [&] { throughPipe(city, {side * 126, -226}); });
        check(label + " 26 m approach", [&] { throughPipe(city, {side * 130, -226}); });
    }
}

static void roadChecks(const Map& city, auto check) {
    check("West Quay traffic, pause and garage", [&] { trafficAndGarage(city); });
    check("Time of day, freeze and midnight", [&] { timeOfDay(city); });
    for (int i = 0; i < int(destinations().size()); ++i)
        check(destinations()[i].name, [&] { directions(city, i); });

    const int kiln = roadId(*city, "Kiln Coast Road", Deck::Ground);
    std::cout << "Kiln Coast Road, forward lane at 1000 m | 120 Hz physics\n";
    for (int i = 0; i < ModelCount; ++i) {
        const Model model = Model(i);
        for (bool analog : {false, true}) {
            const std::string label = std::string(spec(model).name) + (analog ? " analog " : " keyboard ");
            const Game initial = start(city, model, kiln, 1000);
            check(label + "straight", [&] { straight(initial, analog); });
            check(label + "reverse", [&] { reverseDrive(initial, analog); });
            for (bool rearBrake : {false, true})
                check(label + (rearBrake ? "rear brake turn" : "power turn"),
                      [&] { turn(initial, analog, rearBrake); });
            check(label + "80 km/h steering reversal", [&] {
                const double slow = reversal(initial, analog, 4);
                const double fast = reversal(initial, analog, 2);
                std::cout << "  median stop after reversal, 30 Hz " << slow << " m / 60 Hz " << fast << " m\n";
                require(std::abs(slow - fast) <= .05 * fast, "Stopping distances differ by over 5%");
            });
            check(label + "High Bridge", [&] { crossing(city, model, analog, Deck::HighBridge); });
            check(label + "Bay Tunnel", [&] { crossing(city, model, analog, Deck::Tunnel); });
            check(label + "Northline Tunnel wall", [&] { collision(city, model, analog); });
            if (i == 0) check(label + "camera, menus and recovery", [&] { controls(initial, analog); });
        }
    }
}

int main(int argc, char** argv) {
    const bool rampsOnly = argc == 2 && std::string_view(argv[1]) == "--ramps";
    if (argc > 1 && !rampsOnly) {
        std::cerr << "Usage: DriveLab [--ramps]\n";
        return 2;
    }
    std::cout << std::fixed << std::setprecision(2)
              << "Nightspan DriveLab | C++ simulation with scripted inputs\n"
              << "Mac input hardware, Unreal rendering, frame pacing and driving feel remain unverified.\n";
    const auto city = std::make_shared<const City>(makeCity());
    int failed = 0, total = 0;
    auto check = [&](std::string_view name, auto run) {
        ++total;
        std::cout << name << std::endl;
        try {
            run();
        } catch (const std::exception& error) {
            ++failed;
            std::cerr << "FAIL " << name << " - " << error.what() << '\n';
        }
    };
    rampChecks(city, check);
    if (!rampsOnly) roadChecks(city, check);
    std::cout << total - failed << "/" << total << " checks passed\n";
    return failed ? 1 : 0;
}
