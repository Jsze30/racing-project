#include "NSPark.h"
#include "NSSpeedway.h"
#include "NSVehicle.h"
#include "NSMesh.h"
#include "NSWestside.h"

namespace night {

static float cornerMass(const Spec& s, int i) {
    return s.mass * (i < 2 ? s.frontWeight : 1.f - s.frontWeight) * (s.bike ? 1.f : .5f);
}

Vehicle spawnVehicle(Model model, const Spawn& where) {
    const Spec& s = spec(model);
    Vehicle v;
    v.model = s.model;
    v.p = where.p;
    v.road = where.road;
    v.yaw = where.yaw;
    v.rpm = s.idle;
    v.braking = true;
    v.brakeDemand = 1.f;
    for (int i = 0; i < 4; ++i) {
        Wheel& w = v.wheels[i];
        w.contact = !s.bike || i % 2 == 0;
        if (w.contact) w.load = cornerMass(s, i) * Gravity;
    }
    return v;
}

bool Damage::record(const Dent& hit) {
    // Keep the deepest deformation and worst abrasion independently. A
    // glancing pass over a crushed panel must not move or widen the crush.
    const auto weight = [](const Damage::Dent& dent) { return dent.depth + .025f * dent.scrape; };
    Damage::Dent* weakest = &dents.front();
    Damage::Dent* match = nullptr;
    float nearest = 1.f;
    for (auto& dent : dents) {
        if (weight(dent) < weight(*weakest)) weakest = &dent;
        if (dent.depth == 0.f || dot(dent.inward, hit.inward) < .65f) continue;
        const float reach = .36f * (dent.radius + hit.radius);
        const float distance = len2(dent.center - hit.center) / (reach * reach);
        if (distance < nearest) {
            nearest = distance;
            match = &dent;
        }
    }
    if (!match) {
        if (weight(hit) <= weight(*weakest) + .002f) return false;
        *weakest = hit;
        return true;
    }
    const bool deeper = hit.depth > match->depth + .002f;
    const bool wider = hit.depth >= match->depth && hit.radius > match->radius + .06f;
    if (!deeper && !wider && hit.scrape <= match->scrape + .04f) return false;
    const float scrape = std::max(hit.scrape, match->scrape);
    if (deeper || wider) *match = hit;
    match->scrape = scrape;
    return true;
}

void Vehicle::strike(V2 arm, V2 inward, float closing, float deltaV, float slide, float span) {
    damage.strike(spec(model),body(),velocity,arm,inward,closing,deltaV,slide,span,harm(closing));
}

float Vehicle::harm(float closing) const {
    if (wreck.shielded()) return 0;
    return stuntParkAt(p) ? crashScale*lerp(.2f,1.f,smooth(9.f,24.f,closing)) : crashScale;
}

// How much light both head lamps and both tail lamps still give.
static V2 lampLight(const Damage& d, const Spec& s) {
    const auto pair = [&](V3 lamp) { return d.transmission(lamp.xy())+d.transmission({lamp.x,-lamp.y}); };
    return {pair(s.head),pair(s.stop)};
}

static Damage::Burst& oldestBurst(Damage& d) {
    auto* slot = &d.bursts.front();
    for (auto& b : d.bursts)
        if (!b.explosion && (slot->explosion || b.age > slot->age)) slot = &b;
    return *slot;
}

// One crash strikes many times. Its hardest blow says how much flies.
static void throwShards(Damage& d, const Spec& s, const Frame& body, V2 center, V2 inward, V3 velocity,
                        float force, float depth, V2 lampsBefore) {
    auto* burst = &oldestBurst(d);
    for (auto& same : d.bursts) if (!same.explosion && same.age < .25f) burst = &same;
    if (burst->age >= .25f) *burst = {.ground=body.origin.z,.age=0,.seed=mixBits(d.revision+1)};
    if (force > burst->force) {
        burst->at = body.point({center.x,center.y,.5f*s.head.z+.25f});
        burst->velocity = velocity;
        burst->out = inward;
        burst->force = force;
    }
    const V2 lamps = lampLight(d,s);
    burst->head |= lamps.x < lampsBefore.x-.3f;
    burst->stop |= lamps.y < lampsBefore.y-.3f;
    burst->window |= !s.bike && depth > Damage::WindowDepth && center.x < .3f*s.length;
    burst->radiator |= !s.bike && force > Damage::Lasting && center.x > .3f*s.length && dot(inward,body.x.xy()) < -.4f;
}

void Damage::strike(const Spec& s,const Frame& body,V3 velocity,V2 arm,V2 inward,
                    float closing,float deltaV,float slide,float span,float crashScale) {
    if (crashScale <= 0.f || closing < .35f || deltaV < .15f) return;
    // What it does follows from the speed it takes from the car, however fast the two closed in.
    const float load = std::min(closing, deltaV);
    const float severity = load * std::sqrt(crashScale);
    // As deep as in crash tests: about a third of a meter at 56 km/h. A bumper takes a slow touch without a mark.
    const float compression = sat((severity-1.4f)/27.f);
    const float crush = lerp(compression,smooth(0.f,1.f,compression),.5f);
    // A light brush can strip paint at speed, even below the crush threshold.
    const float rub = smooth(.5f, 22.f, std::abs(slide) * std::min(load, 2.f) * std::sqrt(crashScale));
    const float scrape = std::max(rub, .85f * smooth(1.4f, 17.f, severity));
    if (crush < .01f && scrape < .06f) return;

    Damage& damage = *this;
    if (quiet>=.16f) priorLoss=powerLoss;
    quiet=0;
    const V2 lamps = lampLight(*this,s);
    const V2 forward = unit(body.x.xy());
    const V2 center{clamp(dot(forward, arm), -.5f * s.length, .5f * s.length),
                    clamp(cross(forward, arm), -.5f * s.width, .5f * s.width)};
    const V2 normal{dot(forward, inward), cross(forward, inward)};
    const float travel = s.bike ? .11f : lerp(.28f, .60f, normal.x * normal.x);
    const float depth = std::max(.003f, travel * crush);
    const float radius = std::min(s.bike ? .65f : 1.55f,
        (s.bike ? .25f : .40f) + .45f * span + .50f * crush + .16f * rub);
    bool changed = record({center, normal, depth, radius, scrape});

    if (severity > 2.8f) throwShards(damage,s,body,center,inward,velocity+V3{inward*deltaV,0},severity,depth,lamps);

    // Use peak loads, never the number of solver iterations spent pressed
    // against the obstacle. Measure each hub from the actual contact segment.
    // Below 50 km/h the car drives on as before. By 80 it hardly gets home.
    const float shock = .98f*smooth(Lasting,24.f,severity)+.10f*smooth(24.f,28.f,severity);
    if (shock > 0.f) {
        const V2 tangent = right(normal);
        for (int i = 0; i < 4; i += s.bike ? 2 : 1) {
            const V2 hub{(i < 2 ? .5f : -.5f) * s.wheelbase, (i % 2 ? .5f : -.5f) * s.track};
            const V2 offset = hub - center;
            const V2 gap = offset - tangent * clamp(dot(offset, tangent), -.5f * span, .5f * span);
            const float reach = s.bike ? .85f : 1.55f;
            // A pinched sidewall at the struck corner can fail outright.
            // The entire axle loads up in a square, full-width frontal hit.
            // The crush reaches back toward the wheel.
            const float clearance = std::max(0.f, len(gap)-depth);
            const float sidewall = smooth(reach, s.bike ? .25f : .64f, clearance);
            const float axle = smooth(.65f,.95f,span/s.width)*smooth(18.f,30.f,severity);
            // Only the corner that takes the whole blow loses its wheel. Across the full width both bend.
            const float most = !s.bike && span<.7f*s.width && sidewall==1.f ? 1.f : .99f;
            const float impairment = clamp(shock*lerp(sidewall,1.f,axle*smooth(2.f,1.f,clearance)),0.f,most);
            if (impairment > damage.wheel[i] + .01f) {
                damage.wheel[i] = impairment;
                changed = true;
            }
        }
        const float end = smooth(.18f, .47f, std::abs(center.x) / s.length);
        // Separate collisions can make a previous failure worse. A contact
        // resolved over multiple ticks contributes only its largest impulse.
        const float hit = .9f*smooth(Lasting,28.f,severity)*lerp(.28f,1.f,end);
        const float loss = std::min(.9f,std::max(priorLoss,hit)+
                                   .35f*std::min(priorLoss,hit)*smooth(Lasting,22.f,severity));
        if (loss > damage.powerLoss + .01f) {
            damage.powerLoss = loss;
            if (loss > .30f) {
                damage.heatEnd = center.x >= 0 ? 1.f : -1.f;
                damage.heat = std::max(.04f,damage.heat);
            }
            changed = true;
        }
    }
    // The latch lets go and the panel inherits some of the car's
    // momentum. Redirect the launch away from the contact plane.
    const V2 across = right(inward);
    const auto release = [&](int part, float swing, V2 push, float loft) {
        Damage::Loose& piece = damage.loose[part];
        piece = {.age=0,.yaw=heading(forward),.pitch=std::asin(clamp(body.x.z,-1.f,1.f)),
                 .roll=std::atan2(-body.y.z,body.z.z),.spin=clamp(swing-slide*.08f,-4.5f,4.5f),
                 .center=body.point(Damage::pivot(s,part)),.velocity={push,loft}};
        changed = true;
    };
    const float offCenter = std::abs(center.y)/s.width;
    if (!s.bike && !damage.detached() && normal.x<-.46f && center.x>.32f*s.length) {
        if (severity>lerp(24.f,20.f,offCenter)) {
            const float lift = smooth(9.f,36.f,closing);
            const float side = dot(across,velocity.xy())*.72f - center.y*2.1f;
            // Short throws need to shed the lid past a fender. Give a tall
            // cab enough clearance for the trailing edge as it pitches up.
            const float kick = (1.f-lift)*1.6f*s.width;
            release(Damage::Hood,-center.y*3.f,across*std::copysign(std::max(std::abs(side),kick),side)+inward*lerp(2.3f,5.2f,lift),
                    lerp(5.6f,8.f,lift)+1.5f*std::max(0.f,s.height-1.2f));
        } else if (damage.loose[Damage::Hood].hang==0 && severity>lerp(12.f,9.f,offCenter)) {
            damage.loose[Damage::Hood].hang=.5f; // The lock is gone and the lid stands up on its hinges.
            changed = true;
        }
    }
    const int near = center.x>0 ? Damage::Nose : Damage::Tail;
    Damage::Loose& bumper = damage.loose[near];
    // A square hit presses the clips on, one at the corner or along the side tears them out.
    if (!s.bike && !damage.detached(near) && std::abs(center.x)>.30f*s.length) {
        const float luck = 1+.15f*std::sin(37.f*center.y+91.f*center.x);
        if (severity*luck>(bumper.hang!=0 ? 10.f : lerp(15.5f,13.f,2*offCenter)))
            release(near,center.y*2.f,velocity.xy()+inward*(1.1f*deltaV)+across*(1.6f*std::sin(53.f*center.y+3.f)),1.3f+.07f*severity);
        else if (bumper.hang==0 && severity*luck>lerp(6.4f,4.f,2*offCenter)) {
            bumper.hang=std::copysign(.2f,center.y);
            changed = true;
        }
    }
    if (changed) ++damage.revision;
}

float rollingRadius(const Spec& s, const Damage& d, int i) {
    const float nominal = i < 2 ? s.frontRadius : s.rearRadius;
    if (d.lost(i)) return everyday(s.model) ? s.brakeDiscRadius(i<2) : .55f * nominal;
    return d.failed(i) ? failedRadius(s, i < 2) : nominal;
}

void Damage::ignite(float end) {
    if (onFire() || exploded()) return;
    heatEnd = end;
    heat = powerLoss = .9f;
    fireTicks = 0;
    ++revision;
}

static void explosionBurst(Damage& d, const Spec& s, const Frame& body, V3 velocity) {
    const auto seed = mixBits(siteSeed(body.origin.xy()) ^ d.revision);
    oldestBurst(d) = {.at=body.point({0,0,.5f*s.height}),.velocity=velocity,.out=unit(body.x.xy(),{1,0}),
                      .ground=body.origin.z,.force=24.f,.age=0,.seed=seed,.explosion=true,.fresh=true};
}

void Damage::explode(const Spec& s, const Frame& body, V3 velocity) {
    if (!onFire() || fireTicks != FireTicks) return;
    powerLoss = 1.f;
    heat = 0;
    ++revision;
    explosionBurst(*this,s,body,velocity);
}

void Damage::follow(Damage told, const Spec& s, const Frame& body, V3 velocity) {
    if (!told.revision) return repair();
    // A dent that is news here throws its shards now, unless it is an old one.
    const Dent* news = nullptr;
    float most = .03f;
    for (const auto& dent : told.dents) {
        float known = 0;
        for (const auto& old : dents) if (old.radius > 0 && len2(old.center-dent.center) < .36f) known = std::max(known,old.depth);
        if (dent.radius <= 0 || dent.depth-known <= most) continue;
        most = dent.depth-known;
        news = &dent;
    }
    const V2 lamps = lampLight(*this,s);
    told.bursts = bursts;
    std::copy(loose.begin()+Corner,loose.end(),told.loose.begin()+Corner); // Its wheels come off here by themselves.
    told.revision = revision+1;
    // A spent report can show the end of a fire we saw.
    if (told.exploded() || exploded()) {
        if (onFire() && fireTicks) explosionBurst(told,s,body,velocity);
        told.powerLoss = 1.f;
        told.heat = 0;
        told.fireTicks = FireTicks;
    } else told.fireTicks = onFire() && told.onFire() ? fireTicks : 0;
    if (news && told.quiet < 1)
        throwShards(told,s,body,news->center,{dot(news->inward,V2{body.x.x,body.y.x}),dot(news->inward,V2{body.x.y,body.y.y})},velocity,
                    2+45*news->depth,news->depth,lamps);
    *this = told;
}

float engineTorque(const Spec& s, float rpm) {
    const float index = sat(rpm / s.redline) * (s.torque.size() - 1);
    const int lo = std::min(int(index), int(s.torque.size()) - 2);
    return lerp(s.torque[lo], s.torque[lo + 1], index - lo);
}

// Engine or rotor inertia, felt at the wheels through the square of the gearing.
static float rotorInertia(const Spec& s) {
    return *std::max_element(s.torque.begin(), s.torque.end()) * (s.electric ? 5e-5f : s.bike ? 1.3e-4f : 2.4e-4f);
}

// The clutch slips until the wheels catch up, holding the engine where it pulls.
static float clutchSpeed(const Spec& s, float throttle) {
    return s.electric ? 0.f : lerp(s.idle, .46f * s.redline, throttle);
}

// The variator can hold the engine near peak power as road speed builds.
// At a light pedal it relaxes to cruise speed instead of shifting in steps.
static float pulleyRatio(const Spec& s, float output, float rpm) {
    float tallest = s.ratios[0];
    for (float ratio : s.ratios) {
        if (ratio==0) break;
        tallest = ratio;
    }
    return clamp(rpm / std::max(1.f, output), tallest, s.ratios[0]);
}

// Net power after the transaxle and accessories. The everyday automatics
// and variators lose more than the racing gearboxes, especially with AWD.
static float drivelineEfficiency(const Spec& s) {
    // Gold Wing DCT and shaft drive: about 98 hp at the wheel from 125 at the crank.
    if (s.model == Model::GoldWing) return .78f;
    if (!everyday(s.model)) return .93f;
    if (s.electric) return .82f;
    return s.driveFront == 1.f ? .81f : .80f;
}

// Apply the same road-speed governor to the driven wheels and the race
// planner. On lower-powered cars an early taper costs several mph to drag.
static float speedGovernor(const Spec& s, float speed) {
    if (s.maxSpeed <= 0.f) return 1.f;
    const float fade = everyday(s.model) ? .22f : 1.15f;
    return 1.f - smooth(s.maxSpeed - fade, s.maxSpeed, speed);
}

// What the engine gives in its best gear at this speed, in m/s².
static float thrustLimit(const Spec& s, float speed) {
    float thrust = 0.f;
    const float rate = s.finalDrive * lerp(1.f / s.rearRadius, 1.f / s.frontRadius, s.driveFront);
    for (float ratio : s.ratios) {
        if (ratio == 0.f) break;
        if (s.cvt()) ratio=pulleyRatio(s,speed*rate*60.f/Tau,.93f*s.redline);
        const float rpm = speed * rate * ratio * 60.f / Tau;
        if (rpm >= s.redline) continue;
        const float shaft = std::max(clutchSpeed(s, 1.f), rpm);
        const float force = drivelineEfficiency(s) * engineTorque(s, shaft) * (1.f - smooth(.967f * s.redline, s.redline, shaft)) * ratio * rate;
        thrust = std::max(thrust, force / (s.mass + rotorInertia(s) * ratio * ratio * rate * rate));
        if (s.cvt()) break;
    }
    return thrust * speedGovernor(s, speed);
}

static float axleTorque(Vehicle& v, const Spec& s, float speed, float dt, float* engaged=nullptr) {
    const auto axleSpeed = [&](int i) {
        return s.bike ? v.wheels[i].omega : .5f * (v.wheels[i].omega + v.wheels[i + 1].omega);
    };
    const float output = std::abs(lerp(axleSpeed(2), axleSpeed(0), s.driveFront)) * s.finalDrive * 60.f / Tau;
    const bool reverse = v.gear < 0;
    const int gear = reverse ? 0 : v.gear - 1;
    float ratio = s.gearRatio(v.gear);
    const float rpm = std::max(s.idle, output * ratio);
    v.shiftTime = std::max(0.f, v.shiftTime - dt);
    bool hold = v.shiftTime > 0.f || reverse || s.electric;
    for (int i = 0; i < 4; i += s.bike ? 2 : 1) {
        const Wheel& w = v.wheels[i];
        // A spinning tire can reach redline before the car moves. Keep first until it hooks up.
        if (!w.contact || ((v.gear == 1 || speed > 2.f) && v.pushing <= 0.f && std::abs(w.slip) > s.slipRatio))
            hold = true;
    }

    // The timer includes the post-engagement hold, so a shift cannot hunt between ratios.
    if (s.cvt() && !reverse) {
        const float target = lerp(s.idle + 380.f, .93f*s.redline, v.accelDemand);
        // At a cruise the belt takes time to get back to its shortest
        // ratio. The Vale's electric motor fills in while the engine rises.
        const float kickdown = s.model==Model::Vale ? .31f : .28f;
        const float shaft = approach(v.rpm, target, dt*s.redline*(v.rpm<target ? kickdown : .85f));
        v.gear = 1;
        ratio = pulleyRatio(s,output,shaft);
    } else if (!hold) {
        // Cruise in a taller gear on a light pedal. A hard stop keeps a
        // lower gear engaged so drive is available immediately on exit.
        const float load = s.bike ? 1.f : std::max(smooth(.15f,.88f,v.accelDemand),smooth(.1f,.55f,v.brakeDemand));
        const float upshift = lerp(everyday(s.model) ? .34f : .54f,.96f,load);
        if (rpm >= upshift * s.redline && gear + 1 < int(s.ratios.size()) && s.ratios[gear + 1] > 0.f) {
            ++v.gear;
        } else if (gear > 0) {
            const float lower = s.ratios[gear - 1];
            const float next = std::max(s.idle, output * lower);
            const bool kick = v.accelDemand > .7f &&
                engineTorque(s, next) * lower > 1.1f * engineTorque(s, rpm) * ratio;
            if (next < (upshift-.06f) * s.redline && (rpm < .5f*upshift*s.redline || kick))
                --v.gear;
        }
        if (v.gear != gear + 1) {
            ratio = s.ratios[v.gear - 1];
            v.shiftTime = Vehicle::ShiftHold + (s.bike ? .045f : everyday(s.model) ? .15f : .075f);
        }
    }
    if (engaged) *engaged=ratio;
    // Once the shortest CVT reduction can carry launch rpm, the clutch is
    // locked. Asking for passing power must move the belt through its range
    // instead of immediately slipping the shaft up to launch speed.
    const float launchRpm=clutchSpeed(s,v.accelDemand);
    const float minimum=s.cvt() && !reverse && output*s.ratios.front()>=.46f*s.redline ? s.idle : launchRpm;
    const float shaft = std::max(minimum, output * ratio);
    // Progressively close the throttle at the rev ceiling instead of
    // latching the drive off until wheel speed has fallen by three percent.
    const float limiter = 1.f-smooth(.967f*s.redline,s.redline,shaft);
    v.rpm = std::min(shaft,s.redline);
    if (v.damage.stalled()) {
        v.rpm = 0;
        return 0;
    }
    float torque = engineTorque(s, shaft) * ratio * s.finalDrive * drivelineEfficiency(s) * v.accelDemand;
    // Two clutches hand over without letting go. The SVJ and the sport bikes have one.
    const bool single = s.model == Model::SVJ || (s.bike && s.model != Model::GoldWing);
    if (v.shifting()) torque *= single ? 0.f : .7f;
    torque *= (1.f - v.damage.powerLoss) * (1.f-smooth(.55f,.82f,v.damage.heat));
    if (reverse) {
        const float limit=s.reverseLimit();
        const float force=s.mass*s.rearRadius*(s.bike ? 1.6f : 3.5f);
        torque = -std::min(torque,force)*sat((limit-speed)/std::min(.5f,.16f*limit));
    }
    // Fade drive at the rated road speed. Downhill momentum stays physical.
    if (!reverse) torque *= speedGovernor(s, speed);
    return limiter*torque;
}

// A car tire holds slightly more along its tread than across it.
static constexpr float TreadGrip = 1.08f;
// Sideways bite of the car tires, set so that every car holds as many g as the real one.
static constexpr float TireBite = 1.11f;

// Direct bar steering at walking speed, countersteering at riding speed.
static float ridingBlend(float speed) {
    return smooth(4.4f, 9.f, speed);
}

// Add bite in mid-speed bends. Scale grip and lean support together so
// the rider keeps the same posture.
static float keen(float speed) {
    const float bend = smooth(9.f, 16.f, speed) * (1.f - smooth(30.f, 46.f, speed));
    const float assist = 1.f - .08f * smooth(9.f, 18.f, speed)
        - .07f * smooth(18.f, 40.f, speed) - .09f * smooth(40.f, 67.f, speed);
    return lerp(2.8f, 3.4f, smooth(20.f, 80.f, speed)) * assist * (1.f + .28f * bend);
}

// Convert assisted lateral force to chassis lean. Let the rider hang inside
// on low bikes, up to the clearance of the pegs and the touring bodywork.
static float cling(const Spec& s, float speed) {
    const float support = s.model == Model::GoldWing ? .80f : lerp(.81f, 1.22f, sat((56.f - degrees(s.bikeLean)) / 16.f));
    return keen(speed) * lerp(1.f / 1.5f, support, ridingBlend(speed));
}

// How much harder downforce presses the vehicle on the road than its weight alone.
static float pressed(const Spec& s, float speed) {
    return 1.f + .61f * speed * speed * s.downforce / (s.mass * Gravity);
}

// Shared by the tires and the driver's estimate of corner speed.
static float fastBite(const Spec& s, float speed) {
    if (s.bike) {
        // Preserve the support for the rider's assisted lean.
        const float own = pressed(s, speed) - 1.f;
        const float wings = std::min(1400.f, 1000.f * speed * speed / (76.4f * 76.4f)) / 1480.f;
        return keen(speed) * ((1.f + std::hypot(own, wings)) / (1.f + own));
    }
    // Keep parking lock, then approach a nearly constant lateral force.
    // Each car supplies its own downforce. Reduce assistance as it takes
    // over so a high-downforce car still has to brake for a fast corner.
    const float road = lerp(2.54f, 2.43f, smooth(14.f, 36.f, speed));
    return lerp(.90f, road, smooth(2.5f, 12.f, speed)) / std::sqrt(pressed(s, speed));
}
// Extra traction on launch, before any tire warming.
static constexpr float DriveGrip = 1.11f, RiderDrive = 1.12f;

static float treadGrip(const Spec& s) {
    if (s.bike) return 1.f;
    if (!everyday(s.model)) return TreadGrip;
    // Road tires on the everyday cars are rated separately under braking
    // and on a skidpad. The heavier three-row SUV takes longer to stop.
    if (s.model==Model::Headland) return 1.06f;
    if (s.model==Model::RAV4) return 1.23f;
    if (s.model==Model::Model3) return 1.17f;
    return 1.15f;
}

// Temporary contact data is rebuilt from the resident road surface every step.
// Positions and forces below use the vehicle's horizontal forward/right basis.
struct TirePatch {
    V3 arm{}, normal{};
    float surface = 0.f, camber = 0.f, grip = 0.f, radius = 0.f;
    float drag = 0.f; // Share of the load that soft ground holds the tire back with.
    float bumps = 0.f; // How much of it stands on a raised walk, where a wheel hops.
    float frame = 0.f; // Load that the chassis itself passes to the road once the springs are at their end.
    float grade() const {return std::atan2(-normal.x, normal.z);}
};

static float pavement(const City& city, const Hit& h, float& height, float wet, float speed) {
    const Road& road = city.roads[h.road];
    const float dry = 1.f - sat(wet * city.rainExposure(road, h.s));
    const float edge = std::min(h.s, road.length() - h.s);
    const bool bridge = road.deck == Deck::HighBridge || road.deck == Deck::LowBridge;
    if (bridge && edge < 1.2f) {
        // Feather the expansion plate back to the approach elevation at the seam.
        height += .004f * smooth(.60f, 0.f, std::abs(edge - .60f));
        if (edge < .10f) return lerp(.54f, .78f, dry);
    }
    // Adjacent roads have different ripple phases. Fade to the common
    // junction surface before either arm can take ownership of a tire.
    const int node = h.s < road.length() * .5f ? road.a : road.b;
    const float start = junctionSetback(city, road, node);
    const float ripple = .0017f * std::sin(1.43f * h.s + .5f * h.offset)
                       + .0009f * std::sin(3.61f * h.s - h.offset);
    // A bike's single contact patch cannot follow every millimeter of fine
    // grain at speed. Filter out the ripple without smoothing plates or curbs.
    height += smooth(start, start + 6.f, edge) * ripple / (1.f + speed*speed/440.f);
    return city.onStripe(h) ? lerp(.63f, .90f, dry) : lerp(WetGrip, 1.f, dry);
}

// Grass is slippery, more so in the rain, and the bumps cost more the faster a car crosses them. Wheels sink into gravel.
static void softGround(TirePatch& patch, float grip, float wet, float speed) {
    const bool turf = grip == speedway::TurfGrip;
    patch.surface = grip * lerp(1.f, turf ? .68f : .9f, wet);
    patch.drag = (turf ? .06f + .0024f * std::abs(speed) : .30f) * smooth(.5f, 4.f, std::abs(speed));
}

// On a walk the wheels hop. That costs more the faster the car is, so a line over the walk is never the faster one.
static void bumpyGround(TirePatch& patch, float share, float speed) {
    patch.bumps = share;
    patch.drag = std::max(patch.drag, .026f * share * std::min(speed, 60.f) * smooth(.5f, 4.f, speed));
}

static TirePatch suspension(Vehicle& v, const Spec& s, const City& city, int i, V2 forward, float dt, float wet) {
    Wheel& w = v.wheels[i];
    const bool front = i < 2;
    const float x = (front ? .5f : -.5f) * s.wheelbase;
    const float section = s.bike ? s.bikeSection(front) : 0.f;
    const float y = (i % 2 ? .5f : -.5f) * s.track + section * std::sin(v.roll);
    // The axle spacing is measured along the car, not its horizontal shadow.
    // On steep park faces a flat projection puts the wheels beyond the lip.
    const StuntPark* park=stuntParkAt(v.p);
    const V2 reach=park ? v.body().vector({x,y,0}).xy() : forward*x+right(forward)*y;
    const V3 contact = v.p + V3{reach, 0};
    const Hit h = city.sample(contact, v.road);
    V2 slope;
    city.driveHeight(contact, h, &slope);
    TirePatch patch;
    const float nominal = front ? s.frontRadius : s.rearRadius;
    patch.radius = rollingRadius(s, v.damage, i);
    patch.normal = unit(V3{-dot(slope, forward), -dot(slope, right(forward)), 1});
    const float bank = std::atan2(patch.normal.y, patch.normal.z);
    patch.camber = v.roll - bank;
    const bool daily = everyday(s.model);
    const float droop = s.droop(front);
    const float previous = w.travel;
    w.contact = false;
    w.load = 0.f;
    w.travel = -droop;
    if (patch.normal.z < .5f) return patch;
    float height = city.tireHeight(contact, h, patch.radius);
    if (std::abs(height - v.p.z) > (park ? .5f*s.wheelbase+.3f : 1.f)) return patch;
    const bool pavementContact = h.valid() && std::abs(h.groundZ - v.p.z) < 1.f && h.distance <= h.halfWidth;
    const V2 spot = contact.xy();
    const Zone zone = contact.y > CityEdge ? zoneAt(spot) : Zone::Crown;
    float deck;
    w.rough = false;
    if (park) patch.surface=lerp(1.f,.86f,wet);
    else if (pavementContact) patch.surface = pavement(city, h, height, wet, s.bike ? std::abs(v.speed()) : 0.f);
    else if (city.garageCover(contact) > 0.f) patch.surface = 1.f;
    else if (zone == Zone::Speedway) {
        float grip = speedway::grip(spot, &w.rough);
        if (grip == speedway::TurfGrip && yardPaved(city, spot)) grip = 1.f;
        w.rough |= grip < 1.f;
        if (grip < 1.f) softGround(patch, grip, wet, v.speed());
        else patch.surface = lerp(1.f, .84f, wet);
    } else {
        patch.surface = city.garageHeight(contact, deck) ? lerp(1.f, .86f, wet) : lerp(.82f, .68f, wet);
        // Quays, runways and all decks are paved.
        const bool ground = std::abs(height - city.landHeight(spot)) < .3f;
        const bool walk = h.valid() && std::abs(h.groundZ - v.p.z) < 1.f && h.distance <= city.roads[h.road].edgeRadius();
        const bool lawn = ground && !walk && (zone == Zone::Skyport ? airfieldGrass(city, spot) : westside::lawn(spot));
        // Runways and taxiways have no road graph. Give their paving the
        // same tire response as a street, keeping the grass and curbs distinct.
        if (!s.bike && zone == Zone::Skyport && ground && !lawn && !walk)
            patch.surface = lerp(1.f, WetGrip, wet);
        // Where the curb is lowered, the way over the walk is paved for cars. The strip between the walk and the first wall
        // counts as well, or a car would just drive there.
        const Road* street = h.valid() && std::abs(h.groundZ - v.p.z) < 1.f ? &city.roads[h.road] : nullptr;
        float raised = 0.f;
        if (!lawn && street && street->edgeRadius() > h.halfWidth && h.distance <= street->edgeRadius() + 1.85f) {
            raised = smooth(.04f, .10f, height - h.groundZ);
            // Whoever turns into a driveway crosses the walk for free. Along the walk it is no relief.
            const float across = std::abs(cross(unit(h.tangent.xy()), unit(v.velocity.xy(), forward)));
            if (raised > 0.f && across > .35f) for (const Road::Driveway& way : street->driveways)
                if (way.side * h.offset > 0.f && std::abs(h.s - way.s) < .5f * way.width + 1.2f) raised *= 1.f - smooth(.35f, .6f, across);
        }
        w.rough = lawn || (ground && walk) || raised > .5f;
        if (lawn) softGround(patch, speedway::TurfGrip, wet, v.speed());
        if (raised > 0.f) bumpyGround(patch, raised, len(v.velocity.xy()));
    }
    const float relative = height - v.p.z - v.heave - (nominal-patch.radius);
    const float compression = relative - x * std::sin(v.pitch)
        + (s.bike ? section * (1.f - std::cos(patch.camber)) : y * std::sin(v.roll));
    if (compression < -droop) return patch;

    w.contact = true;
    const float bump = s.compression(front);
    w.travel = std::min(bump, compression);
    const float mass = cornerMass(s, i);
    const float frequency = Tau * (front ? s.frontRide : s.rearRide);
    const float stiffness = mass * frequency * frequency;
    float rate = clamp((w.travel - previous) / dt, -2.f, 2.f);
    // Dampers give on the way up and hold the body back on the way down, so
    // the springs use their travel and the car settles in one long breath.
    const float compressionDamping = daily ? .46f : .43f;
    const float reboundDamping = daily ? .78f : .72f;
    const float damping = 2.f * (s.bike ? .68f : rate > 0.f ? compressionDamping : reboundDamping) * mass * frequency;
    // The compression valve opens on sharp hits so the tire can climb a
    // step without the damper launching the sprung mass off the far side.
    if (s.bike && rate > .35f) rate = .35f + .15f * (rate - .35f);
    // The bump rubber keeps stiffening after the wheel has run out of arch.
    const float stop = clamp(compression - (s.bike ? bump - .020f : daily ? .090f : .065f), 0.f, s.bike ? .02f : .034f);
    // A top-out spring takes up the remaining preload as the fork or swingarm
    // reaches full extension. Avoid a step in wheel load at lift-off.
    const float preload = std::max(0.f, mass * Gravity - stiffness * droop);
    const float rebound = preload * smooth(-.5f * droop, -droop, w.travel);
    w.load = std::max(0.f, mass * Gravity + stiffness * (w.travel + 200.f * stop * stop)
                          + damping * rate - rebound);
    // Banking and jump faces can lift a fast car harder than its springs push. The frame takes the rest of the blow and
    // gives nothing back, or the car would sink into the road and fly out again.
    const float travelLimit = s.bike ? bump : daily ? .144f : .119f;
    if (compression > travelLimit && ((contact.y > CityEdge && zoneAt(contact.xy()) == Zone::Speedway) || stuntParkAt(V3{spot,v.p.z}))) {
        const float climbing = dot(slope, v.velocity.xy() + right(contact.xy() - v.p.xy()) * v.yawRate);
        const float rising = v.velocity.z + v.heaveRate + x * std::cos(v.pitch) * v.pitchRate
                           - (s.bike ? 0.f : y * std::cos(v.roll) * v.rollRate);
        patch.frame = .8f * mass * std::max(0.f, climbing - rising + 12.f * (compression - travelLimit)) * patch.normal.z / dt;
    }

    const float cgX = (s.frontWeight - .5f) * s.wheelbase;
    // The mass of a car stands square to the road, so a banked turn presses it down instead of tipping it out.
    // The city keeps its feel, where a crown is too slight to matter.
    const float lean = s.bike ? v.roll : v.p.y > CityEdge ? bank : 0.f;
    patch.arm = {x - cgX, y - s.cg * std::sin(lean),
                 relative - cgX * std::sin(v.pitch) - s.cg * std::cos(lean)};
    return patch;
}

static void antiRoll(Wheel& left, Wheel& rightWheel, float rate) {
    if (!left.contact || !rightWheel.contact) return;
    const float force = clamp(rate * (left.travel - rightWheel.travel), -left.load, rightWheel.load);
    left.load += force;
    rightWheel.load -= force;
}

static float camberThrust(const TirePatch& patch, float speed) {
    return .65f * std::sin(patch.camber) * smooth(1.f, 4.f, speed);
}

// Aim relative to the moving contact patch. Under hard braking the light
// rear tire cannot keep the nose aligned by itself. Estimate the front slip
// needed to balance the road bank (and rider lean) from the tire curve.
static float steeringTrim(const Vehicle& v, const Spec& s, V2 velocity,
                          const std::array<TirePatch, 4>& patches) {
    float demand = 0.f, stiffness = 0.f;
    for (int i = 0; i < (s.bike ? 1 : 2); ++i) {
        const Wheel& w = v.wheels[i];
        const TirePatch& patch = patches[i];
        if (patch.grip <= 0.f) continue;
        const float gain = patch.grip * (2.f - sat(std::abs(w.slip) / s.slipRatio));
        const float slope = s.bike ? std::tan(patch.camber) : -patch.normal.y / patch.normal.z;
        const float camber = s.bike ? camberThrust(patch, std::abs(velocity.x)) : 0.f;
        const float share = clamp(w.load * slope / patch.grip, -1.f, 1.f);
        // A leaning bike uses most of the tire, where it takes more slip for the last part.
        demand += s.bike ? gain * (std::copysign(1.f - std::sqrt(std::max(.03f, 1.f - std::abs(share))), share) - camber) : share * patch.grip;
        stiffness += gain;
    }
    if (stiffness <= 0.f) return 0.f;
    const float arm = (1.f - s.frontWeight) * s.wheelbase;
    const float course = std::atan2(velocity.y + arm * v.yawRate, std::max(2.f, velocity.x));
    return course + s.frontSlip * demand / stiffness;
}

// Slope of a banked road under the front axle, positive where it falls to the right.
// City streets and slight tilts do not count, so the car keeps its feel there.
static float crossFall(const Vehicle& v, const Spec& s, const std::array<TirePatch, 4>& patches) {
    if (v.p.y <= CityEdge) return 0.f;
    const auto fall = [&](int i) {return patches[i].normal.y / patches[i].normal.z;};
    const float slope = s.bike ? fall(0) : .5f * (fall(0) + fall(1));
    return slope * smooth(.04f, .10f, std::abs(slope));
}

// Turn that a full key or tilt asks for on a bank, given what holds on the level and there. Tires pressed into
// a steep bank would take several times as much, which nobody could steer with. Flat out it takes more to stay on it.
float bankedLock(float level, float banked, float slope, float speed) {
    return std::min(banked, level * (1.f + lerp(1.35f, 4.f, smooth(85.f, 115.f, speed)) * std::max(0.f, slope)));
}

// Both tires have to carry the turn. Fade out as either wheel lifts.
static float bikeCornerSupport(const Vehicle& v, const Spec& s, float forwardSpeed) {
    const float load = std::min(v.wheels[0].load, v.wheels[2].load);
    return v.gear > 0 ? smooth(8.f, 17.f, forwardSpeed) * smooth(0.f, .14f * s.mass * Gravity, load) : 0.f;
}

static float bikeYawRadius(const Spec& s) {
    return .33f * s.wheelbase;
}

// The same limit for steering and route planning, in g. At town speeds
// leave a little more of the rear contact for pulling out of the bend.
static float bikeCorner(const Spec& s, float speed, float grip, float slope) {
    const float level = std::min(cling(s, speed) * std::tan(s.bikeLean), .90f * grip)
                      * lerp(.92f, 1.f, smooth(27.f, 45.f, speed));
    if (slope == 0.f) return level;
    return bankedLock(level * Gravity, bankedCorner(level, slope), slope, speed) / Gravity;
}

// Friction that the driver may count on when turning in, of what the weakest tire has.
static constexpr float SteadyGrip = .94f;

// How far past the grip full lock asks for. On a fast road the whole stick is one honest line: all of it is the tightest,
// and what spoils it is too much speed, not a thumb that went too far.
static float overreach(float speed, bool bike) {
    if (bike) return lerp(1.18f, 1.06f, smooth(14.f, 42.f, speed));
    return lerp(lerp(1.18f, 1.5f, smooth(14.f, 42.f, speed)), 1.02f, smooth(27.f, 45.f, speed));
}

static float wheelLock(float speed) {
    return radians(lerp(42.f, 34.f, smooth(8.f, 22.f, speed)));
}

float rackShare(const Spec& s, const Handling& handling, float speed, float wet, float share, float slope) {
    if (s.bike) return share / overreach(speed, true);
    const float corner = bankedLock(cornerLimit(s, handling, speed, wet), cornerLimit(s, handling, speed, wet, slope), slope, speed) / std::max(1.f, speed * speed);
    const float full = std::min(std::tan(wheelLock(speed)) / s.wheelbase, overreach(speed, false) * corner);
    return std::min(1.f, share * corner / full);
}

static float steerWheels(Vehicle& v, const Spec& s, const Controls& c, V2 velocity,
                         const std::array<TirePatch, 4>& patches, float mu, float steering,
                         float slide, float hook, float poweredTurn, float lift, float& overlean, float& turning, float dt) {
    const float speed = std::abs(velocity.x);
    const float speed2 = speed * speed;
    // Even at minimum sensitivity the wheel has to move fast enough to catch the tail.
    const float angle = std::atan2(-velocity.y, std::max(2.f, speed));
    // Holding the wheel into a powered bend keeps the fronts scrubbing.
    // Let caster catch a slide on release, without countersteering against the driver.
    const float held = poweredTurn * smooth(0.f, .08f, c.steer * std::copysign(1.f, angle));
    const float drift = std::max(slide, (1.f - held) * smooth(.055f, .19f, std::abs(angle))) * (1.f - hook);
    const float authority = lerp(steering, std::max(1.f, steering), drift);
    const float rate = authority * radians(lerp(310.f, 106.f, sat((speed - 10.f) / 30.f)));
    const float trim = steeringTrim(v, s, velocity, patches);
    // Settle the nose at speed, or a full key swings it well past the bend.
    const float yawDamping = lerp(.16f, .34f, smooth(10.f, 30.f, speed));
    const float fall = crossFall(v, s, patches);
    if (!s.bike) {
        const float pace = len(velocity);
        // At low speed the rack reaches its stop before the tires run out of grip.
        const float tight = lift * smooth(16.f, 6.f, pace);
        const float lock = wheelLock(pace) + radians(9.f) * tight;
        const float inward = std::copysign(fall, c.steer * fall);
        const float grip = SteadyGrip * bankedLock(mu * Gravity, bankedGrip(mu, inward), inward, pace);
        const float most = grip / std::max(1.f, pace * pace);
        // Under hard braking the fronts have less left to turn with, so the same stick asks for less.
        const float asked = c.steer * std::min(std::tan(lock) / s.wheelbase, overreach(pace, false) * most)
                          * lerp(1.f, .7f, v.brakeDemand * v.brakeDemand * smooth(27.f, 45.f, pace));
        turning = std::min(1.f, std::abs(asked) / most);
        // Feed the turn in at speed, so the nose settles into a bend instead
        // of darting past it. A higher setting asks for all of it at once.
        // Heavy cars take longest, light ones with their engine amidships least.
        const float agility = std::pow(1500.f / s.mass, .7f) * (1.f + 3.f * (.47f - s.frontWeight));
        const float lead = lerp(1.2f, .036f * agility, smooth(6.f, 24.f, speed))
                         + 1.2f * drift + 4.f * sat((steering - 1.f) / .6f);
        const float bend = velocity.x * clamp(asked, -most, most);
        const float taken = v.ay / std::max(1.f, velocity.x);
        const float yaw = bend > 0.f ? clamp(taken + lead, 0.f, bend) : clamp(taken - lead, bend, 0.f);
        const float pressed = std::max(.3f * Gravity, Gravity + yaw * speed * fall);
        const float utilization = sat(std::abs(yaw) * speed / (mu * pressed));
        // However much is asked, the front wheels wind in no further than where they hold best. Past that they only scrub, or throw the tail out.
        const float inside = std::copysign(1.f, yaw), slip = s.frontSlip * (1.f - std::sqrt(1.f - utilization));
        const float follow = trim + inside * std::min(slip + yawDamping * inside * (yaw - v.yawRate), s.frontSlip);
        // Releasing a key unwinds the front wheels to center. Only reverse
        // the rack when the driver countersteers or the rear is sliding out.
        const float onCenter = c.steer > 0 ? std::max(0.f, follow) : std::min(0.f, follow);
        const float directed = onCenter * smooth(0.f, .02f, std::abs(c.steer));
        // Hands off, the wheels turn into a small slide by themselves. A big one at speed is the driver's to catch.
        const float caster = 1.f - smooth(.22f, .45f, std::abs(angle)) * smooth(20.f, 40.f, pace)
                                 * smooth(.5f, 0.f, -c.steer * std::copysign(1.f, angle)) * (1.f - std::max(slide, hook));
        float target = lerp(directed, follow, drift * caster);
        // In a drift the front wheels point down the road and pull into the bend, more with the key and less against it.
        const float turned = lerp(lock, radians(52.f), slide);
        if (slide > 0.f) {
            const float pull = clamp(.25f * std::sin(angle) + .6f * c.steer, -1.f, 1.f);
            target = lerp(target, trim + std::copysign(s.frontSlip * (1.f - std::sqrt(1.f - std::abs(pull))), pull), slide);
        }
        // Share the extra parking lock in proportion to the requested curvature.
        const float parking = lerp(c.steer * lock, std::atan(c.steer * std::tan(lock)), tight);
        // In reverse the steering axle trails. Use the same curvature without the forward caster feedback.
        const float steer = v.gear < 0
            ? lerp(c.steer * lock, std::atan(s.wheelbase * asked), smooth(3.f, 7.f, speed))
            : lerp(parking, clamp(target, -turned, turned), smooth(3.f, 7.f, velocity.x));
        v.steerAngle = approach(v.steerAngle, steer, rate * dt);
        const float tangent = std::tan(v.steerAngle);
        // Both fronts point the same way in a drift, or the inner one would push the car out of the bend.
        const float offset = (1.f - slide) * .5f * s.track * tangent / s.wheelbase;
        v.wheels[0].steer = std::atan(tangent / (1.f + offset));
        v.wheels[1].steer = std::atan(tangent / (1.f - offset));
        // A bent front link toes out, a rear link toes in. Equal damage on
        // both sides cancels the pull. Leave the rider's balance loop alone.
        const auto& alignment = v.damage.wheel;
        const float toe = radians(1.85f) * smooth(.5f, 4.f, speed);
        v.wheels[0].steer -= toe * alignment[0];
        v.wheels[1].steer += toe * alignment[1];
        v.wheels[2].steer = .4f * toe * alignment[2];
        v.wheels[3].steer = -.4f * toe * alignment[3];
        return 0.f;
    }

    const float riding = ridingBlend(std::max(0.f,velocity.x));
    const float lock = radians(lerp(41.f,36.f,smooth(3.5f,7.f,speed)));
    const float firm = cling(s, speed);
    const float grip = std::min(.86f * firm, mu * .78f) * Gravity;
    const float curvature = std::min(std::tan(lock) / s.wheelbase, grip / std::max(1.f,speed2));
    const float directYaw = c.steer * velocity.x * curvature;
    // At a walk the rider counterbalances while the fork turns directly.
    // Blend to lean steering only as corner speed builds.
    const float balance = smooth(3.1f,7.5f,speed);
    const float directLean = .62f * balance * std::atan(directYaw * velocity.x / (firm * Gravity));
    // Build steering support once the bike has tipped into the requested
    // turn. Leave the initial countersteer and small corrections alone.
    const float entry = smooth(0.f, radians(9.f), c.steer * v.roll);
    const float share = c.steer * overreach(speed, true);
    // A steady full-lock arc is safe. Only build strain if the rider keeps
    // pushing into a turn after the rear has started to slide.
    const float excess = smooth(.85f, 1.f, std::abs(c.steer)) * smooth(1.f, 1.8f, std::abs(v.wheels[2].slide) / s.rearSlip)
                       * smooth(radians(18.f), radians(34.f), c.steer * v.roll)
                       * (1.f - std::max(slide, hook)) * smooth(31.f, 50.f, speed);
    v.strain = sat(v.strain + (excess > 0.f ? excess / lerp(2.f, 1.f, smooth(45.f, 90.f, speed)) : -2.f) * dt);
    overlean = excess * smooth(.35f, 1.f, v.strain);
    const float inward = std::copysign(fall, c.steer * fall);
    const float hold = bikeCorner(s, speed, mu, inward) / firm;
    float lean = lerp(directLean, std::atan(clamp(share, -1.f, 1.f) * hold), riding);
    if (slide > 0.f) {
        // Lean into the bend that the sliding bike really takes. Once the tail has come far round there is no holding it.
        const float bank = std::atan(clamp((velocity.x * v.ay - velocity.y * v.ax) / (firm * Gravity * std::max(3.f, len(velocity))), -.85f, .85f));
        lean = lerp(lean, lerp(bank, std::copysign(1.4f, -velocity.y), smooth(1.f, 1.15f, std::abs(angle))), slide);
    }
    const float target = approach(v.roll, lean, radians(s.model == Model::Kite ? 9.f : 7.f));
    const float lead = .82f * entry * (target - v.roll);
    const float lateral = std::tan(v.roll + lead);
    const float limit = .91f * mu;
    const float targetYawRate = clamp(firm * Gravity * lateral, -bankedGrip(limit, -fall), bankedGrip(limit, fall)) / std::max(2.f, speed);
    // A bank presses the front tire into more bite. Ease the correction by as
    // much, or the bars tremble all the way round and a fast bike falls.
    const float press = fall == 0.f ? 1.f : std::max(1.f, v.wheels[0].load / (cornerMass(s, 0) * Gravity));
    const float damping = yawDamping / press;
    // As the bars center, let the rider stand up without flicking the
    // fork into the opposite turn.
    const float unwind = lerp(.012f, .035f, smooth(0.f, .2f, std::abs(c.steer)));
    const float counter = trim - .14f * (target - v.roll) + unwind * v.rollRate
        + damping * (targetYawRate - v.yawRate);
    // The rider steers into the turn at parking speeds. Hold a helpful
    // amount of bar through the change to leaning without washing out.
    const float direct = std::atan(c.steer * s.wheelbase * curvature)
                       + .13f * (directYaw - v.yawRate) * smooth(1.f,4.f,velocity.x);
    const float bars = radians(12.f) + std::min(std::abs(angle), radians(24.f)); // Room to follow a sliding rear.
    float steer = lerp(clamp(direct,-lock,lock), clamp(counter,-bars,bars), riding);
    if (slide > 0.f) steer = lerp(steer, clamp(trim, -radians(52.f), radians(52.f)), slide);
    // A heavily loaded front tire can return more yaw correction than
    // requested in one tick. Limit the feedback without changing full lock.
    const float radius = bikeYawRadius(s);
    const float feedback = 2.f * patches[0].grip * patches[0].arm.x * damping * dt
                         / (s.frontSlip * s.mass * radius * radius);
    const float command = feedback > 1.25f ? lerp(v.steerAngle, steer, 1.25f / feedback) : steer;
    v.steerAngle = approach(v.steerAngle, command, rate * dt);
    v.wheels[0].steer = v.steerAngle;
    return lean;
}

// Unit friction circle. The slope is continuous at peak grip and the sliding
// branch still leaves steering authority when the two demands compete.
static V2 shear(V2 demand) {
    const float q = len(demand);
    if (q <= 1.f) return demand * (2.f - q);
    const float beyond = q - 1.f;
    return demand * ((.88f + .12f * std::exp(-beyond * beyond)) / q);
}

// A stiffer rear axle develops cornering force before the tail swings out,
// most of all at speed.
static float rearPeak(const Spec& s, float speed) {
    return s.rearSlip * (s.bike ? 1.f : lerp(.62f, .33f, smooth(10.f, 30.f, speed)));
}

static V2 wheelForce(Wheel& w, const Spec& s, const TirePatch& patch, int i,
                     V2 velocity, float torque, float brake, bool rearBrake,
                     float aspect, float reserveY, float slide, float rotor, float play, bool pushing, float spinLimit, float dt) {
    const float radius = patch.radius;
    float peak = i < 2 ? s.frontSlip : rearPeak(s, std::abs(velocity.x));
    if (rearBrake) peak = s.slipRatio / aspect; // A locked tire drags straight back along its slide.
    else if (i >= 2 && slide > 0.f) {
        // A spinning rear tire needs more slip angle to take up the side
        // load. Leave it room for drive, especially in a tight RWD turn.
        const float balance = 1.80f - 1.15f * s.driveFront + .70f * smooth(16.f, 7.f, std::abs(velocity.x));
        peak = lerp(peak, s.slipRatio * balance, slide);
    }
    const float gripX = patch.grip * aspect;
    const float inertia = (s.bike ? .60f : 1.5f) + rotor;
    const float speed = std::abs(velocity.x);
    const float d = std::max(speed, 1.f);
    const float camber = s.bike ? camberThrust(patch, speed) : 0.f;
    // Bound the slope near zero slip, where both bike tires can reverse
    // yaw in a single tick. Keep peak grip and allow more bite at lock.
    if (s.bike) {
        const float bite = .10f + .07f * smooth(.08f, .5f, std::abs(w.steer)) + .06f * ridingBlend(speed);
        peak = std::max(peak, dt * patch.grip / (bite * s.mass * d));
    }
    const float previousY = shear({w.slip / s.slipRatio, camber - w.slide / peak}).y;
    const float reserve = s.bike ? 1.f - .08f * smooth(0.f, .4f, std::abs(patch.camber)) : 1.f;
    const float lateralUse = std::max(std::abs(previousY), reserveY);
    const float room = gripX * std::sqrt(std::max(0.f, 1.f - lateralUse * lateralUse)) * reserve;
    const float excess = std::abs(w.slip) / s.slipRatio - 1.f;
    const float release = speed > 2.f && excess > 0.f ? sat(.88f - .6f * excess) : 1.f;
    // Traction control lets the tires slip past their peak before it steps in.
    // After a short chirp off the line it holds them right at the peak, with
    // enough torque left over to keep the engine itself speeding up.
    const float launch = smooth(.3f, 1.f, speed) * smooth(14.f, 9.f, speed);
    const float gather = inertia * Gravity / (std::max(w.load, 1.f) * radius * radius);
    float traction = room * radius * lerp(1.f + .6f * play, 1.f + gather, launch);
    if (pushing || spinLimit > 0.f) {
        // Limit engine torque to what can reach the allowed tread speed this step.
        // Against another car the tire may only reach peak grip.
        const float behind = velocity.x - radius * w.omega;
        const float limit = std::max(s.slipRatio * d, spinLimit);
        const float bite = spinLimit > 0.f ? shear({limit / (s.slipRatio * d), 0.f}).x : 1.f;
        traction = std::max(0.f, room * radius * bite + inertia * (limit + (torque < 0.f ? -behind : behind)) / (radius * dt));
    }
    torque = clamp(torque, -traction, traction);
    if (!pushing && spinLimit == 0.f && w.slip * torque > 0.f) torque *= lerp(release, 1.f, .5f * play);
    // A disc can slow a spinning wheel even while the road is taking all its grip.
    if (!rearBrake && (spinLimit == 0.f || w.slip <= s.slipRatio)) {
        brake = std::min(brake, room);
        if (w.slip * velocity.x < 0.f) brake *= release;
    }
    const float brakeStep = brake * radius * dt / inertia;
    const float freeSpin = w.omega + torque * dt / inertia;
    const auto spinFor = [&](float force) {
        return approach(freeSpin - radius * force * dt / inertia, 0.f, brakeStep);
    };
    if (patch.grip <= 0.f) {
        w.omega = spinFor(0.f);
        w.slip = w.slide = 0.f;
        return {};
    }

    // The carcass has to roll some way before it takes up a new slip angle.
    const float target = std::atan2(velocity.y, d);
    w.slide = s.bike ? target : lerp(target, w.slide, std::exp(-std::max(speed, 6.f) * dt / .35f));
    float lateral = camber - w.slide / peak;
    // At walking speed cap the corner's impulse before it can reverse the
    // lateral velocity. Leave headroom for the yaw response at the same patch.
    const float massRate = cornerMass(s, i) / dt;
    const float supported = std::min(s.mass, w.load / Gravity) / dt;
    const float lateralStop = -.38f * supported * velocity.y;
    const float bound = .5f * std::abs(lateralStop) / patch.grip;
    lateral = lerp(clamp(lateral, -bound, bound), lateral, smooth(1.f, 5.f, speed));

    // Bracket the implicit solution between rolling and free spin. The signed
    // brake impulse can stop a wheel but can never spin it up in reverse.
    const float roll = velocity.x / radius;
    float a = roll, b = spinFor(0.f);
    const float slipScale = d * s.slipRatio;
    const auto tire = [&](float omega) {
        const V2 fraction = shear({(radius * omega - velocity.x) / slipScale, lateral});
        return V2{fraction.x * gripX, fraction.y * patch.grip};
    };
    // At low speed one torque step can pass both the gripping and sliding
    // roots. Prefer the rolling branch while it can still carry the demand.
    const float peakSpin = roll + std::copysign(slipScale / radius, b - roll);
    if (std::abs(b - roll) > std::abs(peakSpin - roll) &&
        (spinFor(tire(peakSpin).x) - peakSpin) * (b - roll) <= 0.f)
        b = peakSpin;
    for (int j = 0; j < 16; ++j) {
        const float mid = .5f * (a + b);
        const float remaining = spinFor(tire(mid).x) - mid;
        if (remaining * (b - a) > 0.f) a = mid;
        else b = mid;
    }
    w.omega = .5f * (a + b);
    V2 force = tire(w.omega);
    if (speed < 1.f && spinLimit == 0.f) {
        // Replace the slip law at rest with the impulse needed to roll, or
        // stop under braking. Both constraints spend the same friction budget.
        const float rolling = (freeSpin - roll) * inertia / (dt * radius);
        const float request = approach(rolling, -massRate * velocity.x, brake);
        const float fy = clamp(lateralStop, -patch.grip, patch.grip);
        const float fx = aspect * std::sqrt(std::max(0.f, patch.grip * patch.grip - fy * fy));
        const V2 constrained{clamp(request, -fx, fx), fy};
        force = lerp(constrained, force, smooth(0.f, 1.f, speed));
        w.omega = spinFor(force.x);
    }
    w.slip = (radius * w.omega - velocity.x) / d;
    return force;
}

static float aeroLoads(Vehicle& v, const Spec& s, float speed, float dt, V3& force, V3& moment) {
    float drag = s.drag;
    float rear = .58f * s.downforce;
    if (s.model == Model::Vesper) {
        if (speed > 25.f && v.brakeDemand > .35f)
            v.aero = approach(v.aero, 1.f, dt / .25f);
        else if (speed < 20.f || v.brakeDemand < .20f)
            v.aero = approach(v.aero, 0.f, dt / .4f);
        drag += .48f * v.aero;
        rear += .32f * v.aero;
    } else if (s.model == Model::P1) {
        // First extend the wing, then tip the blade forward under braking.
        const float extension = .72f * smooth(22.f, 44.f, speed);
        const float brake = smooth(17.f, 30.f, speed) * smooth(.23f, .77f, v.brakeDemand);
        const float target = lerp(extension, 1.f, brake);
        v.aero = approach(v.aero, target, dt / (target > v.aero ? .37f : .78f));
        drag += .085f * v.aero + .34f * smooth(.72f, 1.f, v.aero);
        rear += .34f * v.aero;
    } else if (s.model == Model::Halcyon) {
        v.aero = smooth(32.f, 48.f, speed);
        drag += .08f * v.aero;
        rear += .46f * v.aero;
    }
    const float pressure = .61f * speed * speed;
    const float front = .42f * s.downforce;
    force.z -= pressure * (front + rear);
    moment.y += pressure * s.wheelbase * ((1.f - s.frontWeight) * front - s.frontWeight * rear);
    return pressure * drag;
}

static float riderAcceleration(const Vehicle& v, const Spec& s, float target, float torque, float inertia, float steering) {
    const float load = v.wheels[0].load + v.wheels[2].load;
    if (load <= 0.f) return torque / inertia;

    // A single loaded tire still supports the rider. Fade the contact pivot
    // and rider authority together as the last tire unloads.
    const float support = smooth(0.f, .5f * s.mass * Gravity, load);
    const float groundedInertia = inertia + support * s.mass * s.cg * s.cg;
    const float reaction = torque / groundedInertia;

    // A planted boot braces the bike against the cornering torque. Limit
    // the rider's additional weight shift, so a tight turn cannot exhaust
    // the available balance correction before the rider starts to lean.
    const float reach = s.cg * (.65f + std::abs(std::sin(v.roll)));
    const float cap = load * reach / groundedInertia;
    const float balance = -reaction + clamp(100.f * (target - v.roll), -cap, cap) - 16.f * v.rollRate;
    const float speed = std::abs(v.speed());
    // Start a small correction immediately. The wheels resist a full
    // change of direction more at speed, especially on a heavy tourer.
    const float quick = std::sqrt(steering / Handling::ranges[Handling::SteeringRow].normal);
    const float maxRate = s.bikeRollRate * quick * lerp(1.f, .82f, smooth(20.f, 65.f, speed));
    const float desired = clamp(12.f * quick * (target - v.roll), -maxRate, maxRate);
    const float response = lerp(35.f, 24.f, smooth(270.f, 470.f, s.mass));
    const float riding = ridingBlend(speed);
    return reaction + support * lerp(balance, response * (desired - v.rollRate), riding);
}

static float liftControl(const Vehicle& v, const Spec& s, const TirePatch& patch, bool front) {
    // Ease front brake or rear drive when pitching onto one wheel. Include
    // pitch velocity to catch the onset of lift after a sharp bump.
    const int other = front ? 2 : 0;
    const float threshold = .26f * cornerMass(s, other) * Gravity;
    const float lift = smooth(threshold, 0.f, v.wheels[other].load);
    if (lift == 0.f) return 1.f;
    const float slope = patch.grade();
    const float pitch = (front ? -1.f : 1.f) * (v.pitch - slope + .08f * v.pitchRate);
    return 1.f - lift * smooth(radians(2), radians(8), pitch);
}

// The springs cap their travel, so give each axle a rigid bump stop when
// ramp curvature demands more support than the compressed springs provide.
static void supportLaunch(Vehicle& v, const Spec& s, float dt) {
    if (v.velocity.z <= 0.f) return;
    for (const Jump& jump : Jumps) {
        if (!jump.over(v.p.xy())) continue;
        const float along = dot(v.p.xy() - jump.toe.xy(), jump.direction);
        if (std::abs(v.p.z - jump.at(along).z) > .01f) continue;
        const V2 axle = dir(v.yaw) * (.5f * s.wheelbase);
        const float pitch = std::sin(v.pitch);
        const auto lift = [&](float end) {
            const V2 hub = v.p.xy() + axle * end;
            if (!jump.over(hub)) return 0.f;
            const float height = jump.at(dot(hub - jump.toe.xy(), jump.direction)).z;
            return std::max(0.f, height - v.p.z - v.heave - end * .5f * s.wheelbase * pitch - s.compression(end > 0.f));
        };
        const float front = lift(1.f), rear = lift(-1.f);
        if (front + rear <= 0.f) return;
        const float correction = std::asin(clamp(pitch + (front - rear) / s.wheelbase, -1.f, 1.f)) - v.pitch;
        v.pitch += correction;
        v.pitchRate += correction / dt;
        v.heave += .5f * (front + rear);
        const float up = lerp(rear, front, s.frontWeight) / dt;
        v.heaveRate += up;
        v.velocity -= V3{jump.direction * (up * jump.grade * sat(along / jump.lead)), 0};
        return;
    }
}

// How fast the tail of a drifting car swings out, in rad/s, by how far the nose already points off the path. It steps out
// at once and then flares steadily. Past about 75 degrees nothing holds it any more, and the car spins right round.
static float flare(float angle, bool bike) {
    if (bike) return lerp(1.15f, .70f, smooth(.2f, .6f, angle));
    return lerp(lerp(1.6f, .95f, smooth(.2f, .9f, angle)), 3.4f, smooth(1.2f, 1.7f, angle));
}

// The key into the turn swings the tail out, the opposite one brings it back and none leaves it where it is.
static float swingRate(const Controls& c, float tail, float yawRate, bool bike) {
    const float hang = std::abs(tail), key = std::abs(c.steer);
    float rate = c.steer * (c.steer * tail < 0.f ? 2.5f : flare(hang, bike));
    if (c.analog) {
        // A stick or a phone sets the angle itself. Only close to full does it let go.
        const float held = clamp(4.f * ((bike ? .8f : 1.05f) * c.steer - tail), -2.4f, 2.4f);
        rate = lerp(held, rate, smooth(.85f, .97f, key));
    }
    return lerp(rate, std::copysign(flare(hang, bike), yawRate), smooth(1.2f, 1.4f, hang));
}

static void advanceBody(Vehicle& v, const Spec& s, const City& city, V2 forward, V2 localSpeed,
                        V3 force, V3 moment, float lean, bool hold, const Controls& controls,
                        float steering, float stability, float slide, float hook, float turning, float nitroPull, float dt) {
    const float rx = s.bike ? .31f : .38f * s.width;
    const float ry = s.bike ? .35f * s.wheelbase : .26f * s.length;
    // Below highway speed a lighter nose answers the wheel sooner.
    const float rz = s.bike ? bikeYawRadius(s) : lerp(.21f, .28f, smooth(8.f, 30.f, std::abs(localSpeed.x))) * s.length;
    const V3 inertia = V3{rx * rx, ry * ry, rz * rz} * s.mass;
    const V3 omega{-v.rollRate, -v.pitchRate, v.yawRate};
    moment -= cross(omega, {omega.x * inertia.x, omega.y * inertia.y, omega.z * inertia.z});
    const float rollAccel = s.bike ? riderAcceleration(v, s, lean, -moment.x, inertia.x, steering)
                                  : -moment.x / inertia.x;
    v.rollRate += dt * rollAccel;
    // Move the rider's upper body around the hips. The weight acts through
    // the suspension, so leaning forward loads the fork without adding grip.
    if (s.bike && (v.wheels[0].contact || v.wheels[2].contact))
        moment.y+=41.f*Gravity*.42f*std::sin(v.rider.sway.x);
    if (v.wheels[0].contact && v.wheels[2].contact)
        moment.y += 9.f * v.pitchRate * inertia.y;
    v.pitchRate -= dt * moment.y / inertia.y;
    const float previousYawRate = v.yawRate;
    v.yawRate += dt * moment.z / inertia.z;

    // Catch excessive sideslip progressively without steering the car on a normal arc.
    // The middle of a car always points a little out of a tight corner. Only
    // what the rear axle does beyond that is a slide.
    const float swing = s.bike ? 0.f : s.frontWeight * s.wheelbase * v.yawRate;
    const float slip = std::atan2(localSpeed.y - swing, std::max(2.f, std::abs(localSpeed.x)));
    const float catchSlide = smooth(.06f, .30f, std::abs(slip)) * (1.f - std::max(slide, hook));
    // When still steering into a slide, let the tires take up the turn
    // on release instead of winding the nose back out of the bend.
    const float recovering = s.bike || v.brakeDemand > 0.f ? 0.f :
        smooth(.10f, .20f, -controls.steer * slip) * smooth(6.f, 11.f, localSpeed.x);
    const float alignment = lerp(2.5f * slip, .92f * slip, recovering);
    const bool planted = v.wheels[0].contact && v.wheels[2].contact;
    if (planted && localSpeed.x > 2.f)
        v.yawRate = damp(v.yawRate, alignment, 7.f * catchSlide * stability, dt);
    // With the steering axle trailing, catch the slide the other way and help the car straighten on release.
    if (planted && !s.bike && v.gear < 0 && localSpeed.x < -2.f) {
        const float center = 1.f - smooth(0.f, .08f, std::abs(controls.steer));
        v.yawRate = damp(v.yawRate, -alignment, 7.f * std::max(catchSlide, center) * stability, dt);
    }
    if (planted && slide + hook > 0.f) {
        // The weight of the car shows in how long its tail takes to start and to stop swinging.
        const float quick = s.bike ? 9.f : 15.f * std::pow(1500.f / s.mass, .4f);
        const float drifting = previousYawRate + clamp(14.f * (turning - previousYawRate), -quick, quick) * dt;
        v.yawRate = lerp(lerp(v.yawRate, drifting, slide), damp(previousYawRate, turning, 9.f, dt), hook);
    }

    // A grounded rider can unwind a turn without crossing through center.
    // Under braking, allow the tires to turn only as far as the rider asks.
    if (s.bike && v.gear >= 0 && (v.brakeDemand > 0.f || (slide == 0.f && std::abs(controls.steer) < .08f))) {
        const float support = smooth(0.f, .5f * s.mass * Gravity, v.wheels[0].load + v.wheels[2].load);
        const float brake = smooth(0.f, .45f, v.brakeDemand);
        const float center = 1.f - smooth(0.f, .08f, std::abs(controls.steer));
        const float coast = damp(previousYawRate, 0.f, 4.f, dt);
        const float released = clamp(v.yawRate, std::min(0.f, coast), std::max(0.f, coast));
        float supported = lerp(v.yawRate, released, center);
        if (brake > 0.f) {
            const float rate = std::min(std::tan(radians(41.f)) * std::max(0.f, localSpeed.x) / s.wheelbase,
                                        1.85f * Gravity / std::max(1.f, localSpeed.x));
            // A light squeeze still follows the requested lean. Tighten
            // the yaw guard progressively for a full emergency stop.
            const float trail = ridingBlend(localSpeed.x) * (1.f - smooth(.20f, .90f, v.brakeDemand));
            const float bend = cling(s, localSpeed.x) * Gravity * std::tan(lean) / std::max(2.f, localSpeed.x);
            const float target = lerp(controls.steer * rate, bend, trail);
            const float low = damp(previousYawRate, std::min(target, 0.f), 15.f, dt);
            const float high = damp(previousYawRate, std::max(target, 0.f), 15.f, dt);
            supported = lerp(supported, clamp(v.yawRate, low, high), brake);
        }
        v.yawRate = lerp(v.yawRate, supported, support);
    }

    const float offset = (s.frontWeight - .5f) * s.wheelbase;
    const float oldPitch = v.pitch;
    v.pitch += v.pitchRate * dt;
    v.roll += v.rollRate * dt;
    v.ax = force.x / s.mass;
    v.ay = force.y / s.mass;
    V2 velocity = v.velocity.xy() + (forward * v.ax + right(forward) * v.ay) * dt;
    if (hold) {
        velocity = {};
        v.yawRate = v.ax = v.ay = 0.f;
    }
    v.yaw = wrapAngle(v.yaw + dt * v.yawRate);
    // Pull the path after yaw is settled, or the drift controller turns the nose along with it.
    // Rotate at constant speed, leaving a little slide and letting a spin go.
    if (!s.bike && nitroPull > 0.f && localSpeed.x > 0.f) {
        const float power = smooth(.1f, .6f, controls.throttle) * smooth(6.f, 11.f, localSpeed.x);
        const float drift = std::max(slide, hook) + catchSlide * power;
        const float tail = wrapAngle(v.yaw - heading(velocity));
        const float excess = tail - clamp(tail, -.12f, .12f);
        const float rate = .4f * nitroPull * drift * smooth(1.4f, 1.2f, std::abs(tail));
        velocity = rotate(velocity, damp(0.f, clamp(excess, -.4f, .4f), rate, dt));
    }
    // Conserve mass-center velocity while exposing the ground midpoint as pose.
    const V2 move = velocity * dt + (forward - dir(v.yaw)) * offset;
    v.p.x += move.x;
    v.p.y += move.y;
    const Hit road = city.sample(v.p, v.road);
    const float oldZ = v.p.z;
    const float ground = city.driveHeight(v.p, road);
    if (std::abs(ground - oldZ) < 1.f) {
        if (road.valid() && std::abs(road.groundZ - oldZ) < 1.f) v.road = road.road;
        v.p.z = ground;
    }
    // Keep the ground velocity consistent with collision correction. Integrate
    // the sprung mass in world space even when the pavement height changes.
    const float vertical = v.velocity.z + v.heaveRate + force.z * dt / s.mass;
    v.velocity = {velocity, (v.p.z - oldZ) / dt};
    v.heaveRate = vertical - v.velocity.z;
    v.heave += vertical * dt + (oldZ - v.p.z) + offset * (std::sin(oldPitch) - std::sin(v.pitch));
    supportLaunch(v, s, dt);
}

// Project the loose panel about the same pivot used by the visible skin.
// The nose drops below the pivot and a folded ridge can stand above it.
static V3 looseExtent(const Spec& s, int part, bool top) {
    if (part>=Damage::Corner) {
        const float radius = Damage::pivot(s,part).z;
        return {radius,radius,.12f};
    }
    if (part!=Damage::Hood) return {.25f,.5f*s.width,.5f*Damage::bumperEdge(s,part).y-.05f};
    if (s.panelHalf.x>0) return s.panelHalf;
    // Measured shell limits in meters, with room for the crease. The
    // shallow Alba and SVJ lips sit well above a typical coupe's nose.
    switch (s.model) {
    case Model::Kestrel:  return {.58f,.63f,top ? .19f : .17f};
    case Model::Alba:     return {.70f,.69f,top ? .24f : .08f};
    case Model::Vesper:   return {.77f,.55f,top ? .23f : .21f};
    case Model::Halcyon:  return {.74f,.65f,top ? .27f : .16f};
    case Model::P1:       return {.67f,.49f,top ? .18f : .16f};
    case Model::MissionS: return {.62f,.71f,top ? .19f : .20f};
    case Model::SVJ:      return {.56f,.75f,top ? .22f : .09f};
    default: return {.17f*s.length,.37f*s.width,(top ? .225f : .16f)*s.height};
    }
}

static float looseReach(const Frame& panel, const Spec& s, int part, V3 axis) {
    const float face = dot(panel.z,axis);
    const V3 half = looseExtent(s,part,face>0);
    if (part>=Damage::Corner) return half.x*std::sqrt(std::max(0.f,1-face*face)) + half.z*std::abs(face);
    return half.x*std::abs(dot(panel.x,axis)) + half.y*std::abs(dot(panel.y,axis)) + half.z*std::abs(face);
}

static void deflectLoose(Damage::Loose& piece, int part, const Spec& s, const Frame& panel,
                         const Frame& car, V3 motion, float yawRate) {
    const V3 offset = piece.center-car.origin;
    const float x = dot(offset,car.x), y = dot(offset,car.y), z = dot(offset,car.z);
    const V3 end = x<0 ? -car.x : car.x;
    const V3 side = y<0 ? -car.y : car.y;
    const float along = .5f*s.length + looseReach(panel,s,part,-end) - std::abs(x);
    const float across = .5f*s.width + looseReach(panel,s,part,-side) - std::abs(y);
    // Blend out the open bay as the panel lifts free. Only the part of
    // the panel over the cabin needs to clear the full roof height.
    const float deck = lerp(.68f,1.f,smooth(.045f,.28f,along/s.length));
    const float release = smooth(0.f,.34f,piece.age);
    const float above = part!=Damage::Hood ? 9.f : lerp(Damage::pivot(s,part).z,deck*s.height+looseReach(panel,s,part,-car.z),release)-z;
    if (along<=0 || across<=0 || above<=0 || z+looseReach(panel,s,part,car.z)<=0) return;

    // A falling panel can skip off the roof. A panel already on the road
    // gets pushed by the approaching bumper, even if the driver reverses.
    const bool roof = above<std::min(along,across);
    const V3 normal = roof ? car.z : along<across ? end : side;
    // Bumpers and wheels start inside the outline and slip out, only the lid goes over the roof.
    piece.center += normal*std::min(part!=Damage::Hood ? .035f : 9.f,std::min({along,across,above}));
    const V3 relative = piece.velocity-motion-V3{right(offset.xy())*yawRate, 0};
    const float closing = dot(relative,normal);
    if (closing<0.f) piece.velocity -= normal*(1.2f*closing);
    if (roof) {
        const V3 exit = x<0 && along<across ? end : side;
        piece.velocity += exit*std::max(0.f,2.5f-dot(relative,exit));
    }
}

static void flyLoose(Damage& damage, int part, const Spec& s, const Frame& body, V3 motion, const City& city,
                     float dt, int road, float yawRate) {
    Damage::Loose& piece = damage.loose[part];
    piece.age += dt;
    V3& center = piece.center;
    V3& velocity = piece.velocity;
    const bool sliding = velocity.z==0.f && piece.spin==0.f;
    // A wheel rolls on by itself until it is slow enough to fall over.
    const bool wheel = part>=Damage::Corner, rolls = wheel && len2(velocity.xy())>4.f;
    velocity.z -= Gravity*dt;
    velocity *= std::max(0.f,1.f-dt*(.24f+.044f*len(velocity)));
    center += velocity*dt;
    if (wheel) piece.pitch = wrapAngle(piece.pitch - dt*len(velocity.xy())/Damage::pivot(s,part).z);
    else if (!sliding) {
        // Air drag slows a long fall without freezing the panel mid-flip.
        const float age = piece.age;
        const float tumble = dt/(1.f+.42f*age*age*age);
        piece.pitch = wrapAngle(piece.pitch + tumble*(part==Damage::Hood ? 4.8f+.3f*std::abs(piece.spin) : 1.3f));
        piece.roll = wrapAngle(piece.roll + tumble*piece.spin);
        piece.yaw = wrapAngle(piece.yaw + tumble*piece.spin*.34f);
    }
    Frame panel = piece.frame();
    deflectLoose(piece,part,s,panel,body,motion,yawRate);

    // Keep the selected deck under the panel while it is high above a
    // bridge or tunnel floor. The same contact query picks up curb lips.
    const auto floorAt = [&](V3 point, V2* slope=nullptr) {
        const Hit h = city.sample(point,road);
        if (h.valid()) point.z = std::min(point.z,h.groundZ);
        if (slope) city.driveHeight(point,h,slope);
        return city.tireHeight(point,h,0.f);
    };
    V2 slope;
    const float ground = floorAt(center,&slope);
    if (center.z < -1.f && ground < -5.f && waterAt(center.xy())) {
        piece.age=Damage::Loose::Life;
        return;
    }
    const V3 down{slope,-1.f};
    const float rest = ground + looseReach(panel,s,part,down);
    if (center.z>rest+.25f) return;

    // Fold onto the nearer face, including upside-down landings. Resolve
    // the new corners in this same step so a settling edge cannot tunnel.
    if (sliding) {
        const V2 f = dir(piece.yaw);
        const float pitch = std::atan(dot(slope,f));
        const auto settle = [&](float angle,float target) {
            return wrapAngle(angle-clamp(std::remainder(angle-target,Pi),-5.f*dt,5.f*dt));
        };
        if (!rolls) piece.pitch = settle(piece.pitch,pitch);
        const float roll = std::atan(-cross(f,slope)*std::cos(piece.pitch));
        piece.roll = settle(piece.roll,rolls ? .5f*Pi : roll);
        panel = piece.frame();
    }
    float support = ground + looseReach(panel,s,part,down);
    const bool top = dot(panel.z,down)>0.f;
    const V3 half = looseExtent(s,part,top);
    const V3 face = panel.z*(top ? half.z : -half.z);
    if (!wheel) for (float x : {-half.x,half.x}) for (float y : {-half.y,half.y}) {
        const V3 r = panel.x*x + panel.y*y + face;
        support = std::max(support,floorAt(center+r)-r.z);
    }
    // Keep an edge planted as the sheet tips flat, but let go over a drop.
    if (center.z>support && (!sliding || center.z>rest+.02f)) return;
    center.z = support;
    if (velocity.z>0.f) return;
    if (velocity.z < -2.f) {
        velocity.z *= wheel ? -.45f : -.24f;
        velocity.x *= wheel ? .92f : .61f;
        velocity.y *= wheel ? .92f : .61f;
        piece.spin *= .46f;
        return;
    }
    velocity = {unit(velocity.xy())*std::max(0.f,len(velocity.xy())-(rolls ? 1.3f : 5.8f)*dt),0};
    piece.spin = 0;
}

// A hot but serviceable powertrain vents. A ruptured one progresses to
// sustained fire. This runs on the same clock as wheel contact and traffic.
void Damage::advance(const Spec& s,const Frame& body,V3 motion,const City& city,
                     float dt,int road,float yawRate) {
    if (dt <= 0) return;
    Damage& damage = *this;
    quiet=std::min(1.f,quiet+dt);
    for (auto& burst : bursts) {
        if (burst.age >= Burst::Life) continue;
        if (burst.age == 0) burst.ground = city.driveHeight({burst.at.xy(),burst.ground},city.sample({burst.at.xy(),burst.ground},road),&burst.slope);
        burst.age += dt;
    }
    const bool burning = onFire();
    if (damage.heat>0) {
        const float severity = smooth(.30f,.90f,damage.powerLoss);
        const float limit = .12f+.88f*smooth(.4f,.9f,damage.powerLoss);
        damage.heat = approach(damage.heat,limit,dt*lerp(.04f,.078f,severity));
    }
    // Count only whole steps on fire, starting after the smoke first catches.
    if (!exploded()) {
        if (!burning || !onFire()) fireTicks = 0;
        else if (fireTicks < FireTicks) ++fireTicks;
    }
    for (int part=0; part<Damage::Parts; ++part) {
        Loose& piece = loose[part];
        // A bumper on its last clips drags along until the road tears it off.
        if (piece.hang!=0 && part!=Hood && !detached(part)) {
            piece.hang += std::copysign(dt*.0015f*len(motion),piece.hang);
            if (std::abs(piece.hang)>=1.f) {
                piece = {.age=0,.yaw=heading(body.x.xy()),.pitch=std::asin(clamp(body.x.z,-1.f,1.f)),
                         .roll=std::atan2(-body.y.z,body.z.z),.spin=std::copysign(1.4f,piece.hang),
                         .center=body.point(pivot(s,part)),.velocity=motion*.8f+Up*.6f};
                ++revision;
            }
        }
        const int i = part-Corner;
        if (i>=0 && lost(i) && !detached(part)) {
            piece = {.age=0,.yaw=heading(body.x.xy()),.roll=.5f*Pi,.center=body.point(pivot(s,part)),
                     .velocity=motion*.9f+body.y*(i%2 ? 1.8f : -1.8f)+Up*1.6f};
            ++revision;
        }
        if (lying(part)) flyLoose(*this,part,s,body,motion,city,dt,road,yawRate);
    }
}

static float brakingGain(const Spec& s, float pedal, float speed) {
    if (s.bike) return pedal * (1.f + .21f * ridingBlend(speed));
    // Centered braking includes road-speed assistance. Higher settings add
    // progressively more stopping force on the highway.
    return pedal + sat(pedal - 1.f) * smooth(1.f, 12.f, speed) *
        (.62f + .92f * smooth(18.f, 62.f, speed));
}

// Friction that the whole vehicle can count on, in m/s², with downforce.
static float roadGrip(const Spec& s, const Handling& handling, float speed, float wet) {
    return s.mu * handling.gain(Handling::GripRow) * lerp(1.f, WetGrip, wet) *
        (Gravity + .61f * speed * speed * s.downforce / s.mass);
}

// Fraction of the weight shifted rearward. Carry the full contact moment
// through 0.7 g, then feed the assisted part through the mass center so the
// light end keeps at least 14% of its static load on a steady, level run.
static float bikeTransfer(const Spec& s, float acceleration) {
    const float lever = s.cg / s.wheelbase;
    const float shift = std::abs(acceleration) * lever / Gravity;
    const float linear = .7f * lever;
    if (shift <= linear) return acceleration * lever / Gravity;
    const float room = .86f * (acceleration > 0.f ? s.frontWeight : 1.f - s.frontWeight) - linear;
    return std::copysign(linear + room * std::tanh((shift - linear) / room), acceleration);
}

// The driven tires' share of that.
static float traction(const Spec& s, const Handling& handling, float speed, float wet) {
    if (s.bike) {
        const float grip = .92f * RiderDrive * roadGrip(s, handling, speed, wet);
        const float gain = handling.gain(Handling::AccelerationRow, s);
        // Rear grip and weight transfer build together on launch.
        float push = .8f * Gravity;
        for (int i = 0; i < 3; ++i)
            push = grip * (1.f - s.frontWeight + bikeTransfer(s, gain * push));
        return push;
    }
    if (everyday(s.model)) {
        const float mu = treadGrip(s)*roadGrip(s, handling, speed, wet);
        const float transfer = mu * s.cg / (Gravity * s.wheelbase);
        const float front = s.frontWeight / std::max(.01f, s.driveFront + transfer);
        const float rear = (1.f-s.frontWeight) / std::max(.01f, 1.f-s.driveFront-transfer);
        return .95f * mu * std::min({1.f,front,rear});
    }
    // Weight moves onto the rear axle as the car pulls away.
    const float driven = std::min(1.f, 1.f - s.frontWeight + s.driveFront + .8f * s.cg / s.wheelbase);
    return .95f * TreadGrip * DriveGrip * driven * roadGrip(s, handling, speed, wet);
}

// What engine and tires push with, in m/s².
static float push(const Spec& s, const Handling& handling, float speed, float wet) {
    return std::min(thrustLimit(s, speed), traction(s, handling, speed, wet));
}

float cornerLimit(const Spec& s, const Handling& handling, float speed, float wet, float slope) {
    if (s.bike) {
        const float grip = s.mu * std::min(1.f, handling.gain(Handling::GripRow) * lerp(1.f, WetGrip, wet));
        return Gravity * bikeCorner(s, speed, grip * fastBite(s, speed), slope);
    }
    float grip = .89f * roadGrip(s, handling, speed, wet) * fastBite(s, speed);
    // Measured in steady turns. Tires pressed down harder give a smaller share of it, and in the wet the outer ones carry less.
    grip *= std::pow(pressed(s, speed), LoadFade) * lerp(.96f, 1.f, smooth(9.f, 17.f, speed)) * lerp(1.f, .94f, smooth(16.f, 36.f, speed)) * lerp(1.f, 1.035f, wet);
    if (slope == 0.f) return grip;
    // Downforce presses the tires on, but unlike weight it does not pull the car down the bank.
    const float bite = grip / (Gravity + .61f * speed * speed * s.downforce / s.mass);
    return bankedCorner(bite, slope, grip - bite * Gravity);
}

float brakeLimit(const Spec& s, const Handling& handling, float speed, float wet) {
    const float gain = brakingGain(s, handling.gain(Handling::BrakingRow,s), speed);
    const float pedal = (s.bike ? 1.23f : 1.47f) * Gravity;
    return gain * std::min(pedal, (s.bike ? .88f : .90f * treadGrip(s)) * roadGrip(s, handling, speed, wet)) + .61f * speed * speed * s.drag / s.mass;
}

float driveLimit(const Spec& s, const Handling& handling, float speed, float wet) {
    return handling.gain(Handling::AccelerationRow,s) * push(s, handling, speed, wet)
        - .61f * speed * speed * s.drag / s.mass;
}

// How far the phone is turned, 1 at 45 degrees. Its page sends travel*(.6+.4*travel).
float tiltTravel(float turned) {
    return std::copysign((std::sqrt(.36f + 1.6f * std::abs(turned)) - .6f) / .8f, turned);
}

// A transmitter's stick has a short way and a precise one. All of it is a little more than the car can take, finer around the middle.
// The same bend at every speed is what a thumb learns fastest. A bike leans in more than it is asked to, so it gets more of it.
float stickSteer(const Spec& s, float pushed) {
    const float way = std::abs(pushed);
    return std::copysign(lerp(way, way * way * way, s.bike ? .4f : .3f), pushed);
}

// A controller's stick is shorter still and a thumb puts it down coarsely, so its first half is finer.
// With the handbrake every angle up to 50 degrees has room on it, and its very end throws the tail right round.
float padSteer(float pushed, bool drifting) {
    const float way = std::abs(pushed);
    if (drifting) return pushed * lerp(.9f, 1.f, smooth(.88f, 1.f, way));
    return std::copysign(std::pow(way, 1.4f), pushed);
}

// The same tilt swings the nose round at about the same rate at any speed. A
// share of the grip instead would twitch in town and go numb on the highway.
float tiltSteer(const Spec& s, const Handling& handling, float speed, float wet, float turned, float slope) {
    const float travel = std::abs(tiltTravel(turned));
    const float v = std::max(4.5f, speed);
    const float pace = lerp(.8f, 1.f, smooth(7.f, 16.f, v)) * std::pow(std::min(1.f, 30.f / v), .1f);
    const float yaw = 1.45f * pace * std::pow(travel, 1.25f);
    const float corner = bankedLock(cornerLimit(s, handling, v, wet), cornerLimit(s, handling, v, wet, slope), slope, v);
    const float rack = rackShare(s, handling, v, wet, std::min(1.f, yaw * v / corner), slope);
    const float parking = std::atan(yaw / v * s.wheelbase) / radians(42.f);
    // Past 30 degrees it also winds on toward full lock, for corners and U-turns.
    return std::copysign(lerp(lerp(std::min(1.f, parking), rack, smooth(3.f, 7.f, speed)), 1.f, smooth(.65f, 1.f, travel)), turned);
}

bool catchCurb(const City& city, const Spec& s, V3 p, float yaw, int road, V2 velocity, float yawRate, int i, float dt,
               Knock& knock, float& tip) {
    constexpr float easy = 4.f; // Slower than this, in m/s, the tire just climbs.
    const V2 forward = dir(yaw), side = right(forward);
    const float half = .5f * s.track;
    const V2 hub = forward * ((i < 2 ? .5f : -.5f) * s.wheelbase) + side * (i % 2 ? half : -half);
    const V2 arm = hub - forward * ((s.frontWeight - .5f) * s.wheelbase), speed = velocity + right(arm) * yawRate;
    if (s.bike || std::abs(dot(speed, side)) < easy) return false;
    const V3 here = p + V3{hub, 0};
    const auto height = [&](V2 move, float radius) {
        const V3 at = here + V3{move, 0};
        return city.tireHeight(at, city.sample(at, road), radius);
    };
    const float rise = height(speed * dt, 0) - height({}, 0);
    if (rise < .07f || rise > .4f) return false;
    // The round tire feels the curb early, which tells where it faces.
    const float foot = height({}, s.frontRadius);
    const V2 n = unit(V2{height({.02f, 0}, s.frontRadius) - foot, height({0, .02f}, s.frontRadius) - foot}, unit(speed));
    const float across = dot(side, n), into = dot(speed, n) * std::abs(across);
    if (into < easy) return false;
    const float held = .75f * (into - easy) * cornerMass(s, i) / s.mass;
    knock = {n * -held, hub, -n, -cross(arm, n) * held / (.0784f * s.length * s.length), into, dot(speed, right(n))};
    tip = .9f * held * across * (s.cg - .5f * rise) / (.1444f * s.width * s.width + half * half);
    return true;
}

void Damage::bend(int i, float into, float crashScale) {
    const float bent = .98f * smooth(Lasting, 26.f, into * std::sqrt(crashScale));
    if (bent <= wheel[i] + .01f) return;
    wheel[i] = bent;
    ++revision;
}

void burstTires(Vehicle& v) {
    Damage& d = v.damage;
    if (d.worn < 1.f) return;
    const Spec s = spec(v.model);
    const auto scrub = [&](int i) {
        const Wheel& w = v.wheels[i];
        return d.failed(i) ? 0.f : std::hypot(w.slip / s.slipRatio, w.slide / (i < 2 ? s.frontSlip : s.rearSlip));
    };
    // The axle that slides the most goes. The other one has more left.
    const int axle = std::max(scrub(0), scrub(1)) > std::max(scrub(2), scrub(3)) ? 0 : 2;
    for (int i = axle; i < axle + (s.bike ? 1 : 2); ++i) d.wheel[i] = std::max(d.wheel[i], .9f);
    d.worn = .5f;
    ++d.revision;
}

static void catchCurbs(Vehicle& v, const Spec& s, const City& city, float dt) {
    if (stuntParkAt(v.p)) return; // Its banks rise as fast as a curb under a car that slides up them.
    for (int i = 0; i < 4; ++i) {
        Knock knock;
        float tip = 0.f;
        if (!v.wheels[i].contact || !catchCurb(city, s, v.p, v.yaw, v.road, v.velocity.xy(), v.yawRate, i, dt, knock, tip)) continue;
        const float leaning = v.pushing, lean = v.rollRate;
        takeKnock(v, knock);
        v.pushing = leaning;
        // It tips over the held wheels, which lifts the body.
        v.rollRate = lean + tip;
        v.heaveRate += .5f * s.track * std::abs(tip);
        v.damage.bend(i, knock.closing, v.harm(knock.closing));
        v.wreck.curb(knock.closing);
    }
}

// A track over the floor has two heights at one map point, and so do the walls and the roof of a park. Resolve tire load
// and motion in the tangent plane of the surface. On a flat ceiling only the vehicle's downforce can carry its weight.
static void rideTrack(Vehicle& v,const StuntPark& park,const ParkTrack* track,const Spec& s,const Handling& handling,
                      const Controls& controls,float wet,float dt) {
    const V3 floor{park.center,Shelf};
    const Frame before=track ? track->at(v.trackAt,v.trackSide) : park.shell(v.p-floor,v.body().x);
    const Frame body=v.body();
    // Nose and speed along the surface.
    V3 nose=unit(body.x-before.z*dot(body.x,before.z),before.x);
    V3 side=cross(before.z,nose);
    const float along=dot(v.velocity,nose),across=dot(v.velocity,side),speed=std::hypot(along,across);
    const V3 travel=nose*along+side*across;
    // How far the surface turns up toward the way ahead.
    const float ahead=std::max(.4f,speed*dt);
    const V2 way{dot(travel,before.x),dot(travel,before.y)};
    const V2 step=speed>.01f ? way*(ahead/speed) : V2{};
    const Frame next=track ? track->at(clamp(v.trackAt+step.x,0,track->length()),v.trackSide+step.y)
                           : park.shell(before.origin+before.x*step.x+before.y*step.y,before.x);
    float bend=speed>.01f ? -dot(next.z-before.z,travel)/(speed*ahead) : 0.f;
    // Where a pipe or the Wave opens out, the radial frame misses the slope along the track.
    // Sample the actual riding line on both sides of the axle midpoint for its tangent and curvature.
    const bool flare=track && track->curlAt(v.trackAt)!=track->curlAt(v.trackAt+step.x);
    V3 tangent=travel;
    if (flare) {
        const V2 halfStep=step*(.5f*s.wheelbase/ahead);
        const Frame prior=track->at(v.trackAt-halfStep.x,v.trackSide-halfStep.y);
        const Frame forward=track->at(v.trackAt+halfStep.x,v.trackSide+halfStep.y);
        const V3 rising=forward.origin-before.origin,falling=before.origin-prior.origin;
        tangent=unit(rising+falling,unit(travel));
        bend=2*dot(unit(rising)-unit(falling),before.z)/std::max(.01f,len(rising)+len(falling));
    }
    if (!track) bend=std::max(bend,0.f); // Where the wall climbs over a deck nobody is thrown off.
    // At the top of a loop the curve contributes v²/r. A flat roof contributes nothing.
    // Use the same wings as the road, including air brakes. Sliding down glass cannot load them.
    v.brakeDemand=controls.handbrake ? 1.f : controls.brake;
    V3 aero{},moment{};
    const float drag=aeroLoads(v,s,std::abs(along),dt,aero,moment)/s.mass;
    const float downforce=-aero.z/s.mass;
    const float normal=Gravity*before.z.z+speed*speed*bend+downforce;
    const auto leave=[&](bool falling) {
        v.track=-1;
        v.road=v.road<0 ? park.road : v.road;
        v.yawRate=v.pitchRate=v.rollRate=0;
        if (!falling) return;
        const V3 origin=v.p;
        if (flare) v.velocity=tangent*len(v.velocity);
        v.p.z=Shelf+park.rise(origin.xy()-park.center,nullptr,origin.z-Shelf);
        v.heave=origin.z-v.p.z;
        if (!track) v.velocity+=before.z*1.2f; // Clear of the wall.
        v.heaveRate=v.velocity.z;
        v.velocity.z=0;
        v.freeTime=v.restTime=0;
        v.barrel=0;
        v.aimedJump=v.netted=v.turned=false;
        for (Wheel& w:v.wheels) {
            w.contact=false;
            w.slip=w.slide=w.load=0;
        }
    };
    const float settling=std::exp(-9.f*dt);
    // Over a crest it stays on for as long as a car in the air would fall faster than the surface drops away.
    if (normal+std::max(0.f,before.z.z)*(JumpGravity-Gravity)<=0) {
        if (!flare) return leave(true);
        // The average bend across both axles can turn before the tires actually clear the next section.
        // After one axle lands, the midpoint is still descending toward the riding surface.
        // Only a drop faster than that descent can separate the tires from the track.
        const V3 air=before.origin+tangent*(speed*dt)-Up*(.5f*JumpGravity*dt*dt);
        float station=v.trackAt,lateral=v.trackSide;
        if (!track->find(air,station,lateral)) return leave(true);
        const Frame surface=track->at(station,lateral);
        if (dot(air-surface.origin,surface.z)>v.trackGap*(1-settling)) return leave(true);
    }
    const float load=std::max(0.f,normal);

    const float gain=track && track->walls && !s.bike && !everyday(s.model) ? handling.gain(Handling::AccelerationRow)
                                                               : handling.gain(Handling::AccelerationRow,s);
    v.accelDemand=approach(v.accelDemand,controls.throttle,gain*dt/s.rise);
    v.braking=v.brakeDemand>.05f;
    const float torque=axleTorque(v,s,std::abs(along),dt);
    const float drive=gain*torque/s.mass*lerp(1.f/s.rearRadius,1.f/s.frontRadius,s.driveFront);
    const bool onWave=track && track->foot!=0;
    const float mu=s.mu*lerp(1.f,.86f,wet)*handling.gain(Handling::GripRow);
    const float grip=load*mu;
    // A bend can hold the wheels on, but must not multiply the launch grip every time speed rises.
    // Scale the driven tires' level-road traction by the load left under them, including the active wing.
    const float driven=std::min(mu,traction(s,handling,0,wet)/Gravity);
    const float driveGrip=onWave ? grip : driven*std::min(load,Gravity+downforce);
    const float thrust=clamp(drive,-driveGrip,driveGrip);
    const float brake=std::min(grip,brakeLimit(s,handling,speed,wet)-.61f*speed*speed*s.drag/s.mass);
    const float nitro=burnNitro(v,s,controls.nitro && v.gear>0,dt);
    const float rolling=drag+std::min(grip,.012f*(onWave ? Gravity : load)+(1.f-v.accelDemand)*s.lift);
    // Climbing costs the same speed as a jump of the same height. The wave carries a car across its curl.
    const float pull=onWave ? Gravity : JumpGravity;
    const float push=std::min(grip,thrust+nitro)-pull*nose.z;
    const float forward=approach(along+push*dt,0.f,dt*(rolling+brake*v.brakeDemand));
    // The nose follows the wheel as fast as the tires hold a turn. They pull the path along behind it.
    const float hold=(controls.handbrake ? .45f : 1.35f)*grip;
    const float turn=controls.steer*std::min(1.9f,(controls.handbrake ? 3.f : 1.f)*hold/std::max(4.f,std::abs(along)))*smooth(.5f,6.f,std::abs(along))*(along<0 ? -1.f : 1.f);
    v.steerAngle=damp(v.steerAngle,controls.steer*.35f/(1+speed*.05f),14,dt);
    const float yaw=v.track>=0 ? turn*dt : 0.f;
    // Gravity drags it down a bank until the tires bite.
    const float slip=approach(across-pull*side.z*dt,0.f,dt*hold);
    V3 velocity=nose*forward+side*slip;
    nose=nose*std::cos(yaw)+side*std::sin(yaw);

    float at=v.trackAt+dot(velocity,before.x)*dt,sideways=v.trackSide+dot(velocity,before.y)*dt;
    const float room=track ? track->half-.5f*s.width : 0.f;
    if (track && track->walls && std::abs(sideways)>room) {
        // At a flush entrance the axle can already straddle the curb. Stop outward motion without snapping inward.
        const float limit=std::max(room,std::abs(v.trackSide));
        sideways=clamp(sideways,-limit,limit);
        const float out=dot(velocity,before.y);
        if (out*sideways>0) velocity-=before.y*out;
        nose=unit(nose-before.y*(dot(nose,before.y)*std::min(1.f,4*dt)),nose); // The wall turns it along, or a slow one would stand against it.
    }
    if (track) {
        const float closed=Tau/std::max(1.e-4f,track->curlAt(at));
        if (closed<2.02f*track->half) sideways=std::remainder(sideways,closed); // All the way round a pipe.
        v.trackAt=clamp(at,0.f,track->length());
        v.trackSide=sideways;
    } else at=v.trackAt;
    const Frame after=track ? track->at(v.trackAt,v.trackSide) : park.shell(before.origin+velocity*dt,velocity);
    // Turn everything along with the surface.
    const auto carry=[&](V3 x) {
        if (track && !onWave) return after.x*dot(x,before.x)+after.y*dot(x,before.y);
        // The wave bends away below a car that goes straight on, and so takes it up the wall.
        const V3 axis=cross(before.z,after.z),turned=cross(axis,x);
        return x+turned+cross(axis,turned)/(1+dot(before.z,after.z));
    };
    v.velocity=carry(velocity);
    nose=unit(carry(nose),after.x);
    const float axleLift=.125f*s.wheelbase*s.wheelbase*std::max(0.f,bend);
    const float lean=s.bike ? clamp(std::atan(turn*std::abs(forward)/std::max(4.f,load)),-s.bikeLean,s.bikeLean) : 0.f;
    Frame axes{after.origin+floor+after.z*(axleLift+v.trackGap)+after.x*(at-v.trackAt),nose,cross(after.z,nose),after.z};
    if (track) track->alignAxles(axes,after,v.trackAt,v.trackSide,s.wheelbase);
    if (s.bike) v.trackLean=damp(v.trackLean,lean,9,dt);
    Frame now=axes.compose(pose({},0,0,s.bike ? v.trackLean : 0.f));
    turnBody(now,v.trackTurn);
    v.trackTurn*=settling;
    v.trackGap*=settling;
    const V3 spin=rotationBetween(body,now)/dt;
    storeAxes(v,now,spin);
    v.p=axes.origin;
    v.heave=v.heaveRate=0;
    v.ax=(forward-along)/dt;
    v.ay=forward*turn;
    v.driftTime=0;
    v.skid=damp(v.skid,smooth(1.5f,6.f,std::abs(slip)),12,dt);
    for (int i=0;i<4;i+=s.bike ? 2 : 1) {
        Wheel& w=v.wheels[i];
        w.contact=true;
        w.rough=false;
        w.load=cornerMass(s,i)*load;
        w.slip=w.slide=w.travel=0;
        w.omega=forward/rollingRadius(s,v.damage,i);
        w.spin=wrapAngle(w.spin+w.omega*dt);
        w.steer=i<2 ? v.steerAngle : 0.f;
    }
    if (!track) {
        if (park.gate(after.origin)) leave(true);
        else if (after.z.z>.975f || !park.bends(after.origin)) { // Down on the floor again.
            v.p.z=Shelf+park.rise(after.origin.xy(),nullptr,after.origin.z);
            leave(false);
        }
    } else if (at!=v.trackAt) leave(after.origin.z>1); // A spiral ends in the air.
    else if (std::abs(sideways)>track->half) leave(true);
}

// The loop and corkscrew were laid out with short run-ups. Their grippy
// approach strips follow the mouths in both directions, so a car crossing
// below the loop or entering the pipe still drives like it does on the road.
static float runUp(const StuntPark& park,V2 position,V2 forward) {
    float best=0;
    for (const auto& track:parkLayout(park).tracks) if (track.walls) {
        const auto approach=[&](const Frame& mouth,V2 way) {
            const V2 gap=mouth.origin.xy()-(position-park.center);
            const float along=dot(gap,way);
            if (along< -3.f || along>90.f) return;
            const float side=std::abs(cross(gap,way));
            best=std::max(best,smooth(.75f,.93f,dot(forward,way))*smooth(90.f,70.f,along)*
                               smooth(track.half+5.f,track.half+1.f,side));
        };
        approach(track.line.front(),track.line.front().x.xy());
        approach(track.line.back(),-track.line.back().x.xy());
    }
    return best;
}

void integrateVehicle(Vehicle& v, const Controls& controls, const City& city, float dt,
                      float wet, const Handling& handling) {
    if (dt <= 0.f) return;
    Spec s = spec(v.model);
    const StuntPark* park = stuntParkAt(v.p);
    const bool daily=everyday(s.model);
    // A stunt park forgives: a missed landing costs a dent there and not the engine.
    v.crashScale = handling.gain(Handling::CrashRow);
    if (v.damage.live())
        v.damage.advance(spec(v.model),v.body(),v.velocity+Up*v.heaveRate,city,dt,v.road,v.yawRate);
    if (v.onLoop()) {
        if (park) {
            // A loop's high-grip surface carries performance cars through
            // the climb. Keep the open floor and ramps at normal grip.
            const auto* track=v.track==Vehicle::Cage ? nullptr : &parkLayout(*park).tracks[std::size_t(v.track)];
            if (track && track->walls && !s.bike && !daily) s.mu *= 1.22f;
            rideTrack(v,*park,track,s,handling,controls,wet,dt);
            return;
        }
        v.track=-1;
    }
    catchCurbs(v, s, city, dt);
    const V2 forward = dir(v.yaw);
    const V2 velocity{dot(forward, v.velocity.xy()), cross(forward, v.velocity.xy())};
    const float speed = std::abs(velocity.x);
    if (v.parking && v.pitch == 0.f && v.roll == 0.f && v.heave == 0.f) {
        const Hit start = city.sample(v.p, v.road);
        if (start.valid()) {
            V2 slope;
            city.driveHeight(v.p, start, &slope);
            v.pitch = std::atan(dot(forward, slope));
            if (!s.bike) v.roll = -std::atan(cross(forward, slope));
        }
    }
    if (controls.throttle > 0.f) v.parking = false;
    // Preserve the reverse gearing of the performance cars.
    const float launch=daily || s.bike ? 0.f : v.gear<0 ? 1.f : park ? runUp(*park,v.p.xy(),forward) : 0.f;
    const bool parking = s.gentleReverse(v.gear);
    const float acceleration=lerp(handling.gain(Handling::AccelerationRow,s,v.gear),handling.gain(Handling::AccelerationRow),launch);
    const float pedal = handling.gain(Handling::BrakingRow,s,v.gear);
    const float braking = parking || (s.bike && v.gear < 0) ? pedal : brakingGain(s, pedal, speed);
    const float rackGain = handling.gain(Handling::SteeringRow);
    // Unwind residual torque over the first 5% of brake travel, keeping
    // the requested throttle and its rise time when both pedals are held.
    const float step = dt * acceleration / s.rise;
    const float release = lerp(step, 1.f, smooth(0.f, .05f, controls.brake));
    const float priorLoad = v.accelDemand;
    const int priorGear = v.gear;
    const float throttle = parking ? controls.throttle * lerp(.54f,1.f,controls.throttle) : controls.throttle;
    v.accelDemand += clamp(throttle - v.accelDemand, -release, step);
    // Count sideways travel in both stages of reverse speed control.
    const float driveSpeed = v.gear < 0 ? (velocity.x < 0.f ? len(velocity) : 0.f) : speed;
    const float governor = v.gear < 0 ? sat((driveSpeed - s.reverseLimit()) * 2.f) : 0.f;
    // More bite at the start of the pedal without changing full brake force.
    const float squeeze = s.bike ? controls.brake : controls.brake * lerp(parking ? .55f : .80f,1.f,controls.brake);
    v.brakeDemand = v.parking ? 1.f : squeeze;
    const int stride = s.bike ? 2 : 1;
    std::array<TirePatch, 4> patches{};
    for (int i = 0; i < 4; i += stride)
        patches[i] = suspension(v, s, city, i, forward, dt, wet);
    if (!s.bike) {
        antiRoll(v.wheels[0], v.wheels[1], s.frontBar);
        antiRoll(v.wheels[2], v.wheels[3], s.rearBar);
    }

    // Stretch the friction circle independently along each axis, blending
    // back to normal longitudinal grip as the pedals return to neutral.
    const float tread = treadGrip(s);
    // Drag racers gain one to two tenths over the first 60 feet with a burnout, which takes about a fifth more push.
    const float driveBoost = daily ? 1.f : (s.bike ? RiderDrive : DriveGrip) * (1.f + .2f * v.warmth);
    const float driveGain = lerp(1.f, driveBoost * acceleration, smooth(0.f, .15f, v.accelDemand));
    const float longitudinal = v.parking ? 1.f : lerp(driveGain, braking, smooth(0.f, .15f, v.brakeDemand));

    // Anti-dive and anti-squat geometry carries some of the load transfer
    // directly through the links instead of pitching the body on its springs.
    const float pitchGain = s.bike ? 1.f : 1.f / std::max(1.f, longitudinal);
    // The Gold Wing's wishbones resist dive more than a telescopic fork.
    const float antiDive = s.model == Model::GoldWing ? .60f : s.model == Model::SuperAdventure ? .23f : .06f;
    const float links = s.bike ? (v.ax < 0.f ? antiDive : .30f) : daily ? .26f :
                        lerp(.055f,.20f,smooth(1.95f,2.5f,s.frontRide));
    const float transfer = s.bike ? links * s.mass * Gravity * bikeTransfer(s, v.ax)
                                 : links * s.mass * v.ax * s.cg * pitchGain / s.wheelbase;
    for (int i = 0; i < 2; i += stride) {
        Wheel& front = v.wheels[i];
        Wheel& rear = v.wheels[i + 2];
        if (!front.contact || !rear.contact) continue;
        const float shift = clamp(transfer * (.5f * stride), -.75f * rear.load, .75f * front.load);
        front.load -= shift;
        rear.load += shift;
    }

    v.pushing = std::max(0.f, v.pushing - dt);
    // The handbrake lets the tail go. Once it hangs out, the engine spins the locked rear tires up again.
    const float slidingSpeed = len(velocity);
    const float tail = v.tail();
    float slide = 0.f, power = 0.f, hook = 0.f;
    const bool moving = v.gear > 0 && slidingSpeed > 3.f;
    if (controls.handbrake && moving) {
        slide = s.bike ? smooth(4.4f, 11.f, slidingSpeed) : smooth(3.f, 6.f, slidingSpeed);
        v.driftTime = clamp(v.driftTime + (std::abs(tail) > .1f ? 4.f : -1.f) * dt, 0.f, .6f);
        power = slide * sat(v.driftTime / .3f) * smooth(.1f, .6f, v.accelDemand) * smooth(0.f, .25f, std::cos(tail));
    } else {
        // On release the tires bite, and for a moment the path swings round to where the nose points.
        // A car that still slides backwards after a spin gets that moment later.
        const float fading = moving && std::abs(tail) > .1f ? .5f * std::min(1.f, 1.f + std::cos(tail)) : 1.f;
        v.driftTime = std::max(0.f, v.driftTime - fading * dt);
        if (moving) hook = smooth(0.f, .15f, v.driftTime);
    }

    // The aspect ratio keeps the longitudinal limit independent of the sideways bite.
    // Turning broadside at speed must not bring back the low-speed help.
    // With the handbrake and in reverse the tires hold on in town, or turning round there would need more room.
    // Off the gas a car tightens its line. Both axles hold more then, so it turns in and does not slide. Hard on the brakes they are busy.
    // Pedals change at once, but the weight takes a moment to move, or a lift in the middle of a bend would jerk the car round.
    const float gripping = 1.f - std::max(slide, hook), off = (1.f - smooth(0.f, .5f, v.accelDemand)) * (1.f - smooth(.5f, 1.f, v.brakeDemand));
    v.eased = approach(v.eased, off, dt / (off > v.eased ? .3f : .2f));
    const float lift = v.gear < 0 ? 0.f : gripping * smooth(0.f, 1.f, v.eased);
    const float lifted = 1.f + lift * (.28f - .046f * smooth(.02f, .25f, v.brakeDemand));
    const float steering = s.bike ? fastBite(s, speed) : parking ? TireBite :
        TireBite * std::max(lifted * fastBite(s, slidingSpeed), 2.4f * (v.gear < 0 ? 1.f : slide));
    const float aspect = tread * longitudinal / steering;
    const float rollGain = s.bike ? 1.f / cling(s, speed) : handling.gain(Handling::RollRow) / std::max(1.f, steering);
    // Power takes weight off the front wheels. In a bend they grip as if it had stayed, or a car on the gas runs wide in town.
    float nose = 1.f;
    if (!s.bike && v.gear > 0) {
        const float front = v.wheels[0].load + v.wheels[1].load, all = front + v.wheels[2].load + v.wheels[3].load;
        nose = std::pow(lerp(1.f, clamp(s.frontWeight * all / std::max(1.f, front), 1.f, 1.4f),
                             gripping * smooth(0.f, .15f, v.accelDemand) * smooth(0.f, .1f, std::abs(controls.steer))), 1.f + LoadFade);
    }
    float totalLoad = 0.f, mu = s.mu;
    for (int i = 0; i < 4; i += stride) {
        const float load = v.wheels[i].load;
        if (load <= 0.f) continue;
        const float sensitivity = clamp(std::pow(load / (cornerMass(s, i) * Gravity), LoadFade), .75f, 1.25f);
        patches[i].grip = s.mu * patches[i].surface * sensitivity * load * handling.gain(Handling::GripRow);
        patches[i].grip *= v.damage.lost(i) ? .24f : v.damage.failed(i) ? (s.bike ? .61f : .36f) :
                            1.f - (s.bike ? .12f : .31f) * v.damage.wheel[i];
        mu = std::min(mu, patches[i].grip / load);
        patches[i].grip *= i < 2 ? steering * nose : steering;
        totalLoad += load;
    }
    // When the weight comes forward, keep the rear tires below peak slip.
    // Cancel this extra grip along the wheels so the brakes still have the same limit.
    // Taller road cars unload the rear more as they brake into a bend.
    const float rearSupport = daily ? .15f * smooth(.19f, .24f, s.cg / s.wheelbase)
        * smooth(0.f, .25f, v.brakeDemand) * smooth(8.f, 22.f, speed) : 0.f;
    const float rearHold = s.bike ? 1.f : 1.f + .14f * lift * smooth(15.f, 33.f, speed) + rearSupport * lift;
    patches[2].grip *= rearHold;
    patches[3].grip *= rearHold;
    // On the brakes the front tires hold a little more along the road at speed, until the tail swings out.
    const float braced = s.bike || parking ? 1.f : 1.f + .12f * smooth(27.f, 45.f, speed) * gripping * smooth(0.f, .15f, v.brakeDemand) * smooth(.10f, .03f, std::abs(tail));
    // At the limit a little rear cornering reserve keeps the car stable.
    // Use the loaded axles so weight transfer and different front/rear tires
    // change how hard the front can pull without swinging the tail out.
    const float frontGrip = patches[0].grip + patches[1].grip;
    const float rearGrip = patches[2].grip + patches[3].grip;
    const float support = s.bike ? 0.f : smooth(19.f, 42.f, speed) * (1.f - std::max(slide, hook));
    const float poweredTurn = support * smooth(0.f, .15f, v.accelDemand) * (1.f - smooth(0.f, .15f, v.brakeDemand));
    // The nose can rotate faster than the path bends. Look a little ahead so
    // the rear tires have time to shed drive torque before passing peak slip.
    const float rotation = v.yawRate - v.ay / std::max(1.f, speed);
    const float rearSlip = -.5f * (v.wheels[2].slide + v.wheels[3].slide);
    const float oversteer = poweredTurn * smooth(.5f, 1.f, std::abs(rearSlip + .08f * rotation) / rearPeak(s, speed));
    const float balance = lerp(.975f, .76f, oversteer) * s.frontWeight * rearGrip / std::max(1.f, (1.f - s.frontWeight) * frontGrip);
    const float reserveRear = clamp(1.f - balance, 0.f, .28f) * support;
    // Downforce lets the driver ask for more as speed builds.
    if (!s.bike) {
        mu *= pressed(s, speed);
        const float fast = daily ? 0.f : smooth(27.f, 45.f, speed) * gripping;
        // Its weight follows the steering late. Thrown out of a hard bend straight into the other way, it swings the tail out,
        // for the driver to catch, and steering into the slide is no throw. Near 180 mph no road is wide enough for that.
        const float thrown = smooth(1.3f, 1.55f, std::abs(controls.steer - v.strain)) * smooth(.12f, .04f, -tail * std::copysign(1.f, controls.steer));
        v.strain = damp(v.strain, controls.steer, v.strain * controls.steer < 0.f ? .7f : 2.f, dt);
        for (int i = 2; i < 4; ++i) patches[i].grip *= 1.f - .7f * thrown * fast * smooth(80.f, 65.f, speed);
    }
    float overlean = 0.f, asked = 0.f; // How much of the grip the wheel asks for.
    float lean = steerWheels(v, s, controls, velocity, patches, mu * steering, rackGain, slide, hook, poweredTurn, lift, overlean, asked, dt);
    // A rider who keeps pulling into the bend with the rear already gone goes down with the bike.
    const bool down = s.bike && moving && overlean > .5f && std::abs(tail) > .7f && slidingSpeed > 22.f;
    if (down) {
        lean = std::copysign(1.4f, v.roll);
        v.driftTime = std::max(v.driftTime, .05f);
    }
    if (overlean > 0.f) {
        const float lost = overlean * lerp(.25f, .35f, smooth(40.f, 80.f, slidingSpeed)) * clamp(2.f - handling.gain(Handling::StabilityRow), 0.f, 1.5f);
        patches[2].grip *= 1.f - sat(lost);
    }
    const float unload = smooth(4.f, 10.f, v.crashSpeed) * (1.f-smooth(.17f,.47f,v.crashAge));
    float burnout = 0.f, chirp = 0.f;
    bool flat = false;
    const bool spinFront = s.driveFront > .5f;
    // Lifting the gas reapplies the driven axle's brakes. Let them absorb the
    // remaining wheel speed before returning to the ordinary parking hold.
    const bool spinDown = v.braking && controls.throttle == 0.f && v.brakeDemand > .2f &&
        slidingSpeed < .5f && v.wheels[spinFront ? 0 : 2].slip > .5f;
    if (!daily && (controls.burnout || controls.launch > 0.f || spinDown) && v.gear > 0 && !controls.handbrake &&
        !controls.nitro && v.pushing == 0.f && unload == 0.f) {
        bool grounded = true;
        for (int i = 0; i < 4; i += stride) {
            flat |= v.damage.failed(i);
            if (flat || v.wheels[i].load < .1f * cornerMass(s, i) * Gravity) grounded = false;
        }
        if (grounded && (controls.burnout || spinDown)) {
            burnout = smooth(.2f, .65f, v.brakeDemand) * smooth(4.f, 2.f, slidingSpeed);
            if (!spinDown) burnout *= smooth(.15f, .45f, v.accelDemand);
            // Open the coupling to the braked axle. Shaft speed, torque and reflected inertia use the same split.
            s.driveFront = lerp(s.driveFront, spinFront ? 1.f : 0.f, burnout);
            if (burnout > 0.f) v.gear = 1;
        } else if (grounded && controls.launch > 0.f && v.brakeDemand == 0.f && v.gear == 1) {
            // Judge the stock launch on dry pavement, independent of weather, opponents and assist settings.
            chirp = controls.launch * smooth(22.f, 26.f, driveLimit(spec(v.model), {}, 0.f, 0.f)) * smooth(12.f, 7.f, slidingSpeed);
        }
    }
    v.warmth = sat(v.warmth + (burnout > .5f && !spinDown ? .7f : -.4f) * dt);
    // With a flat tire the brakes hold the car instead of letting it spin its wheels.
    // Tires that are busy turning leave little for the engine, or the car runs wide as it gains speed.
    // When the front tires start to push wide, falling yaw alone would feed in more torque.
    const float cornerDemand = s.bike || v.gear < 0 ? 0.f : asked * smooth(8.f, 18.f, speed);
    const float busy = (1.f - slide) * smooth(.55f, .95f, std::max(cornerDemand, std::abs(velocity.x * v.yawRate) / (mu * steering * Gravity)));
    float ratio;
    float torque = (1.f - .8f * busy) * (1.f - oversteer)
                 * (flat && controls.burnout ? 0.f : (1.f-unload) * acceleration) * axleTorque(v, s, driveSpeed, dt, &ratio);
    // Hopping wheels pass on only so much of the engine, the less the faster. All wheels share the loss, so it never pulls to one side.
    float bumps = 0.f;
    for (int i = 0; i < 4; i += stride) bumps += patches[i].bumps * .25f * float(stride);
    torque = lerp(torque, std::min(torque, lerp(1.9f, .2f, smooth(4.f, 40.f, slidingSpeed)) * s.mass * Gravity * s.rearRadius), bumps);
    const bool firing = !s.electric && !daily && v.gear > 0 && !v.damage.exploded() && v.damage.heat < .5f && v.crashAge > .4f;
    // Only the competition exhausts sustain a plume at high engine load.
    // Ordinary exhausts show brief overrun or hard-shift flashes.
    const float rev = sat(v.rpm/s.redline);
    const bool racePipe=v.model==Model::Vesper || v.model==Model::Caldera || v.model==Model::Brontide;
    const float demand=smooth(.90f,.998f,v.accelDemand)*smooth(18.f,35.f,velocity.x);
    const float jet=firing && racePipe ? demand*.72f*smooth(.55f,.81f,rev) : 0.f;
    const float decay=!firing ? .08f : racePipe ? .43f : .18f;
    v.exhaustPulse = approach(v.exhaustPulse,jet,dt/(jet>v.exhaustPulse ? .16f : decay));
    if (firing) {
        const bool punch = priorLoad<.78f && v.accelDemand>=.78f && controls.throttle>.86f;
        const bool liftOff = priorLoad>.5f && v.accelDemand<=.5f && controls.throttle<.32f;
        if (v.gear>priorGear && v.accelDemand>.91f && priorLoad>.90f) v.exhaustPulse = racePipe ? 1.f : .62f;
        else if (racePipe && punch && rev>.65f) v.exhaustPulse = std::max(v.exhaustPulse,.54f+.29f*rev);
        else if (liftOff && rev>.74f) v.exhaustPulse = std::max(v.exhaustPulse,.23f+.35f*rev);
    }
    // Reserve enough hydraulic force to use the available tire load at speed.
    const float pressure = v.parking ? 1.f : std::max(v.brakeDemand * braking, governor);
    const float service = (s.bike ? 1.23f : 1.47f) * s.mass * Gravity * pressure;
    // Engine braking follows the gearing and the power setting. The rating is for third.
    const bool regenerative = s.electric || s.model==Model::Vesper || s.model==Model::P1 || s.model==Model::Vale;
    const float gearing = s.electric || s.model==Model::Vale ? 1.f : clamp(ratio / s.ratios[2], .55f, 1.6f);
    // Build lift-off braking with weight transfer, then blend it into
    // service braking. A rolling car in a tall gear keeps its momentum.
    const float overrun = s.bike ? lerp(.24f, 1.f, smooth(0.f, .65f, v.eased))
                                 : lerp(regenerative ? .08f : .26f, 1.f, smooth(0.f,.8f,v.eased));
    const float coast = (s.bike ? 1.f : acceleration) * s.mass * s.lift * gearing * sat(speed / 2.f) * sat(1.f - v.accelDemand / .15f) * overrun;
    // A car that rolls round a town corner loses a tenth or two of a g. The engine alone takes twice that, so in a bend it holds back less.
    // Only while the rear tires hold and it rolls forward. A spin has to use up its speed.
    const float rolls = s.bike || v.gear < 0 || velocity.x < 0.f ? 0.f : gripping * smooth(.1f, .6f, std::abs(controls.steer)) * smooth(36.f, 27.f, slidingSpeed)
                      * smooth(.4f, .2f, std::abs(rearSlip)) * sat(1.f - v.accelDemand / .15f) * (1.f - smooth(0.f, .15f, v.brakeDemand));
    // Fade the engine out as the pedal goes down, so its first touch still adds.
    const float extra = coast * (1.f - sat(pressure)) * (1.f - .4f * rolls);
    const float yawError = velocity.x * std::tan(v.steerAngle) / s.wheelbase - v.yawRate;
    const float vectoring = s.model == Model::Halcyon ? .15f * clamp(yawError / .3f, -1.f, 1.f) : 0.f;

    // Keep the rear tires tracking the turn under power, lift and braking.
    const float play = 1.f - .5f * handling.gain(Handling::StabilityRow);
    const float corner = std::min(.96f, std::abs(velocity.x * v.yawRate) /
        (bankedGrip(mu * steering, std::copysign(1.f, v.yawRate) * crossFall(v, s, patches)))) * (1.f - .3f * play);
    const float reduction = v.shifting() ? 0.f : ratio * s.finalDrive;
    const float rotor = rotorInertia(s) * reduction * reduction;
    V3 force{0, 0, -s.mass * Gravity}, moment{};
    const float drag = aeroLoads(v, s, speed, dt, force, moment);
    const V2 course = unit(velocity);
    force -= V3{course * (drag * (1.f - power)), 0}; // In a slide the engine only just makes up for the air.
    float skid = 0.f, regen = 0.f, brakeReserve = 0.f, wear = 0.f, scrubbed = 0.f;
    float bikePitch = 0.f;
    for (int i = 0; i < 4; i += stride) {
        Wheel& w = v.wheels[i];
        TirePatch& patch = patches[i];
        const bool front = i < 2;
        const bool rearBrake = controls.handbrake && !front;
        const float share = (front ? s.driveFront : 1.f - s.driveFront) *
            (s.bike ? 1.f : .5f + (front ? 0.f : (i == 2 ? vectoring : -vectoring)));
        float drive = rearBrake || v.damage.lost(i) ? 0.f : torque * share;
        float brake = service * w.load / std::max(1.f, totalLoad) + extra * share;
        if (v.damage.failed(i)) brake += w.load * (v.damage.lost(i) ? .45f : s.bike ? .07f : .16f);
        if (slide > 0.f) {
            // Keep the fronts available for steering.
            if (front) drive *= 1.f - .92f * slide;
            else if (s.bike && !rearBrake) patch.grip *= lerp(1.f, .75f, slide);
        }
        float stretch = front ? aspect : aspect / rearHold;
        const float lineLock = front == spinFront ? burnout : 0.f;
        const float spinLimit = share > 0.f ? (spinDown ? s.slipRatio : 22.f * v.accelDemand) * lineLock + 7.f * chirp : 0.f;
        if (spinLimit > 0.f) {
            // Lose the launch grip assistance as the tread breaks loose. A snap of
            // the trigger only eases it briefly and leaves both brakes alone.
            if (!spinDown) brake *= 1.f - lineLock;
            stretch = lerp(aspect, std::min(aspect, tread / steering), lineLock + .4f * chirp);
        }
        if (front) stretch *= braced / nose; // The nose is for the turn alone.
        if (rearBrake) {
            // The lever keeps the rear locked for as long as it is held. Broadside and backwards the tires scrub off much more.
            stretch = lerp(.5f, 1.2f, smooth(1.3f, 1.7f, std::abs(tail))) * pedal / steering;
            brake = std::max({brake, 1.4f * cornerMass(s, i) * Gravity, 1.5f * patch.grip * stretch});
        }
        if (s.bike && velocity.x > 0.f && w.load > 0.f) {
            const float gain = liftControl(v, s, patch, front);
            if (front) brake *= gain;
            else drive *= gain;
        }
        const V2 axis = dir(w.steer);
        const V2 atPatch = velocity + right(patch.arm.xy()) * v.yawRate;
        const V2 rolling{dot(atPatch, axis), cross(axis, atPatch)};
        float reserve = front || s.bike || rearBrake ? 0.f : corner;
        // In town the brakes leave the front tires room for the turn, or the car turns twice as hard once it is slow.
        if (front && !s.bike && brake > 0.f) reserve = .85f * asked * (1.f - slide) * smooth(44.7f, 31.f, slidingSpeed);
        if (s.bike && !rearBrake && (drive > 0.f || brake > 0.f)) {
            // Reserve the force needed at the current bank angle before
            // feeding in drive, rear regeneration or the linked brakes.
            const float leaned = std::abs(std::tan(clamp(patch.camber, -s.bikeLean, s.bikeLean)));
            const float used = std::min(.94f, leaned / std::max(.1f, rollGain * mu * steering));
            const float slipping = smooth(.22f * s.rearSlip, .85f * s.rearSlip, std::abs(w.slide));
            reserve = bikeCornerSupport(v, s, velocity.x) * (1.f - hook) * lerp(used, .98f, front ? 0.f : slipping);
            // In a tight turn the bars point into the bend before the bike
            // leans. Leave weight on the front tire until the bars unwind.
            if (drive > 0.f && v.gear > 0) {
                const float bars = smooth(radians(6.f), radians(19.f), std::abs(v.steerAngle));
                const float tight = smooth(0.f, 2.f, velocity.x) * (1.f - smooth(8.f, 13.f, velocity.x));
                reserve = std::max(reserve, .82f * bars * tight * (1.f - slide));
            }
        }
        const float spun = w.omega;
        V2 tire = wheelForce(w, s, patch, i, rolling, drive, brake, rearBrake,
                             stretch, reserve, slide, rearBrake ? 0.f : rotor * share, play, v.pushing > 0.f, spinLimit, dt);
        if (front && reserveRear > 0.f)
            tire.y *= 1.f - reserveRear * smooth(.60f, 1.f, std::abs(w.slide) / s.frontSlip);
        if (burnout > 0.f && front != spinFront)
            brakeReserve += std::max(0.f, std::min(brake, patch.grip * stretch) - len(tire));
        if (rearBrake && power > 0.f) {
            // Spinning faster than the road, a tire no longer drags the car back along its slide. It pushes across the path
            // toward the inside of the bend, and the harder the further the tail hangs out.
            const float pushed = power * slidingSpeed / std::max(.6f, std::cos(tail));
            const float across = std::min(1.f, 1.5f * std::sin(tail) * std::sin(tail));
            const float along = std::min(.08f * std::max(0.f, torque) * share / patch.radius, patch.grip) * (1.f - across);
            tire = lerp(tire, unit(V2{pushed, 0.f} - rolling) * (across * patch.grip) + course * along, power);
            w.omega = approach(spun, pushed / patch.radius, 700.f * dt);
            w.slip = (patch.radius * w.omega - rolling.x) / std::max(1.f, std::abs(rolling.x));
        }
        w.spin = wrapAngle(w.spin + w.omega * dt);
        const V3 along = unit(V3{axis, -dot(patch.normal.xy(), axis) / patch.normal.z});
        const V3 traction = along * tire.x + cross(patch.normal, along) * tire.y;
        const V3 reaction = patch.normal * (w.load + patch.frame) + traction;
        scrubbed -= dot(cross(patch.normal, along).xy(), course) * tire.y;
        // The knock of climbing a curb loads the wheel, but must not brake it.
        const float held = patch.bumps > 0.f ? std::min(w.load, 1.3f * cornerMass(s, i) * Gravity) : w.load;
        force += reaction - V3{course * (patch.drag * held), 0};
        moment += cross(patch.arm, reaction);
        // Route the extra braking assistance through the mass center along
        // the course. The offset of a leaned tire must not amplify its yaw,
        // nor may a ripple under one wheel of a fast car.
        if ((s.bike || !rearBrake) && v.brakeDemand > 0.f && velocity.x > 0.f && longitudinal > 1.f) {
            const float trail = lift * smooth(0.f, .35f, std::abs(controls.steer));
            const float assistShare = (s.bike ? smooth(0.f, 1.f, velocity.x) : std::max(trail, smooth(27.f, 38.f, velocity.x))) * smooth(0.f, .15f, v.brakeDemand)
                                    * (1.f - 1.f / longitudinal);
            const V3 brakingForce = along * std::min(0.f, tire.x);
            force.y += (course.y * brakingForce.x - brakingForce.y) * assistShare;
            moment.z -= cross(patch.arm, brakingForce).z * assistShare;
        }
        // Apply extra assist at CG height so it cannot tip the chassis.
        if (s.bike) bikePitch -= patch.arm.z * traction.x;
        else moment.y -= patch.arm.z * traction.x * (1.f - pitchGain);
        // On a bank that height counts square to the road, or the help would leave with the load on the upper wheels.
        const float across = v.p.y > CityEdge ? patch.arm.y * traction.z : 0.f;
        moment.x += (patch.arm.z * traction.y - across) * (1.f - rollGain);
        if (regenerative && !rearBrake && tire.x * rolling.x < 0.f)
            regen += std::min({brake, std::abs(tire.x), s.mass * s.lift * share});
        const float scrub = std::hypot(w.slip / s.slipRatio, w.slide / (front ? s.frontSlip : s.rearSlip));
        const float slipSpeed = spinLimit > 0.f ? patch.radius * w.omega - rolling.x : 0.f;
        // Only rubber that slides over paving comes off, never that of a tire that still grips.
        if (!w.rough && !v.damage.failed(i)) wear += smooth(1.1f, 1.9f, scrub) * std::min(20.f, std::hypot(patch.radius * w.omega - rolling.x, rolling.y)) * w.load / std::max(1.f, totalLoad);
        skid = std::max(skid, smooth(.75f, 1.6f, scrub) * smooth(1.f, 5.f, std::max(len(atPatch), slipSpeed)));
        // At speed the front tires sing before the limit, so ear and thumb know what is left.
        if (!s.bike && front) skid = std::max(skid, .4f * smooth(.45f, .8f, std::abs(w.slide) / s.frontSlip) * smooth(27.f, 45.f, speed));
    }
    // What the tires scrub off beyond that is given back.
    force += V3{course * (rolls * std::max(0.f, scrubbed - .08f * s.mass * Gravity)), 0};
    constexpr float TreadLife = 450.f; // Meters that all tires together can slide.
    // Spinning on the spot also burns them.
    if (handling.gain(Handling::CrashRow) > 0.f)
        v.damage.worn = std::min(1.f, v.damage.worn + wear * lerp(1.4f, 1.f, smooth(3.f, 8.f, slidingSpeed)) * dt / TreadLife);
    v.skid = damp(v.skid, skid, skid > v.skid ? 35.f : 11.f, dt);
    v.regeneration = sat(regen / (s.mass * s.lift));
    v.braking = v.brakeDemand > 0.f || controls.handbrake;
    if (s.bike) {
        // Replace only the tire pitch moment. Normal loads, including the
        // part carried by the links, already act through the two axles.
        moment.y += bikePitch - s.mass * Gravity * s.wheelbase * bikeTransfer(s, bikePitch / (s.mass * s.cg));
    }
    const float staticBrake = controls.handbrake ? (1.f - s.frontWeight) * s.mass * Gravity : service;
    bool hold = len2(velocity) < .01f && controls.throttle == 0.f &&
        std::min(staticBrake, mu * totalLoad) > len(force.xy());
    if (brakeReserve > 0.f) {
        // At rest the non-driven axle has no rolling slip of its own. It can
        // oppose the drive and the grade only up to its remaining static grip.
        const V2 stopForce = force.xy() + velocity * (s.mass / dt);
        const float needed = len(stopForce);
        const V2 reaction = stopForce * std::min(1.f, brakeReserve / std::max(1.f, needed));
        force -= V3{reaction, 0.f};
        moment.y += s.cg * reaction.x * pitchGain;
        hold = needed <= brakeReserve;
    } else if (hold) {
        for (Wheel& w : v.wheels) w.omega = w.slip = w.slide = 0.f;
    }
    // The induction strips add thrust along the chassis only while a
    // loaded vehicle is driving into the launch. They never cap its speed.
    if (!daily && totalLoad>.3f*s.mass*Gravity && !v.braking && controls.throttle>0 && velocity.x>=0 && !v.damage.exploded()) {
        for (const Jump& jump:Jumps) {
            const float push=jump.stripAcceleration(city,v.p,forward,velocity.x);
            if (push<=0) continue;
            force.x+=s.mass*push*controls.throttle;
            break;
        }
    }
    // Nitro pushes the chassis, not the tires, so it also helps where grip or gearing runs out. Most of it is lost on a walk.
    const bool lit = controls.nitro && controls.brake < .1f && v.gear > 0;
    const float nitro = burnNitro(v, s, lit, dt, totalLoad > .3f * s.mass * Gravity) * lerp(1.f, .2f, bumps);
    force.x += s.mass * nitro;
    // Thrust winds down on release, but only a live button press can change the path.
    const float nitroPull = lit && !v.spent && v.brakeDemand == 0.f ? nitro : 0.f;
    // A drifting car turns along with its path and swings its tail on top of that, quicker in the wet.
    const float bend = cross(velocity, force.xy()) / (s.mass * std::max(9.f, len2(velocity)));
    float turning = bend + swingRate(controls, tail, v.yawRate, s.bike) * lerp(1.f, 1.15f, wet);
    if (hook > 0.f) {
        const float most = lerp(52.f, 1.2f * mu * steering * Gravity, smooth(20.f, 40.f, slidingSpeed));
        const float turn = std::min(2.4f * slidingSpeed, most) * sat(std::abs(tail) / .2f) * smooth(-.5f, .2f, std::cos(tail));
        const float across = std::copysign(1.f, tail);
        const float lunge = std::max(0.f, turn - across * bend * slidingSpeed) * hook * smooth(.1f, .6f, v.accelDemand)
                          * sat(totalLoad / (s.mass * Gravity));
        force += V3{right(course) * (across * lunge * s.mass), 0};
        turning = (s.bike ? cling(s, speed) * std::tan(v.roll) : controls.steer * .9f * mu * steering) * Gravity / std::max(8.f, slidingSpeed);
    }
    // The pull of a flight takes over while the wheels unload, so the arc has no kink where they let go.
    if (park) force.z -= (JumpGravity-Gravity) * s.mass * smooth(.8f, .1f, totalLoad / (s.mass * Gravity));
    // Fade the assist in a fast slide and when the rider keeps leaning into it.
    const float assist = handling.gain(Handling::StabilityRow);
    const float gone = lerp(1.f, 1.f - .8f * smooth(.25f, .6f, std::abs(tail)), smooth(20.f, 45.f, slidingSpeed));
    const float help = assist * lerp(1.f, .45f, smooth(20.f, 50.f, slidingSpeed) * smooth(.08f, .2f, std::abs(tail))) * gone * (1.f - overlean * sat(1.9f - assist));
    const float roll = v.roll, pitch = v.pitch;
    advanceBody(v, s, city, forward, velocity, force, moment, lean, hold, controls, rackGain,
                help, slide, hook, turning, nitroPull, dt);
    const auto check = [](float& angle, float& rate, float before, float middle, float most) {
        const float held = clamp(angle, std::min(before, middle - most), std::max(before, middle + most));
        if (rate * (angle - held) > 0.f) rate = 0.f;
        angle = held;
    };
    // In a park a car with one side over an edge goes up on two wheels and drops back, instead of rolling over.
    if (park && !s.bike && totalLoad > 0.f) {
        V2 slope;
        city.driveHeight(v.p, city.sample(v.p, v.road), &slope);
        check(v.roll, v.rollRate, roll, -std::atan(dot(slope, right(dir(v.yaw)))), radians(35.f));
    }
    // Only a hard hit lays a motorcycle down, or a tail that has come far round in a drift. Short of that
    // the rider catches it, however far it leans, dives or slides.
    if (s.bike && !down && (slide == 0.f || std::abs(tail) < 1.f)) {
        check(v.roll, v.rollRate, roll, v.p.y > CityEdge ? roll - patches[2].camber : 0.f, radians(68.f));
        check(v.pitch, v.pitchRate, pitch, park ? .5f * (patches[0].grade() + patches[2].grade()) : 0.f, radians(48.f));
        if (moving && std::abs(tail) < 2.f) {
            float round = v.tail();
            const float was = round;
            check(round, v.yawRate, tail, 0.f, 1.2f);
            if (round != was) v.yaw = wrapAngle(v.yaw + round - was);
        }
    }
}

} // namespace night
