#include "NSGame.h"

namespace night {
namespace {
constexpr float Moved = .25f; // Of the whole range. Less is a stick that was only brushed.
constexpr float Quiet = .2f, Gone = 1.f; // Seconds without a report.

// CH3 commands thrust directly. Cut even residual engine power on the ground when the radio disarms.
void idleOnGround(Game& game) {
    if (game.pilot.active && game.pilot.grounded) game.pilot.throttle=game.pilot.plane.power=0;
}
}

bool Transmitter::Input::valid(bool both) const {
    return index>=0 && std::isfinite(rest) && std::isfinite(full) && std::isfinite(left) && std::abs(full-rest)>=.1f &&
           (!both || (left-rest)*(full-rest)<=-.01f);
}

float Transmitter::scaled(long value, long low, long high, int bits) {
    if (bits<32 && value>high && (1l<<bits)-value < value-high) value = low;
    return sat(float(value-low)/float(std::max(1l,high-low)));
}

// Where each of the channels 1 to 7 is. The cable has them in order from X on, an ExpressLRS module has 5 and 6 on Z and Rz
// and 3 and 4 on Rx and Ry, and from version 4 on 3 and 4 on Ry and Rz and 6 on Rx. Only version 3 writes its name out.
static std::array<int,7> channels(const std::string& name, std::span<const int> usages) {
    std::array<int,7> order{0x30,0x31,0x32,0x33,0x34,0x35,0x36};
    if (name.starts_with("ExpressLRS")) order = {0x30,0x31,0x33,0x34,0x32,0x35,0x36};
    else if (name.find("LRS")!=std::string::npos) order = {0x30,0x31,0x34,0x35,0x32,0x33,0x36};
    for (int& usage : order) {
        const auto found = std::ranges::find(usages,usage);
        usage = found==usages.end() ? -1 : int(found-usages.begin());
    }
    return order;
}

bool Transmitter::guess(std::span<const int> usages) {
    layout = {};
    automatic = false;
    pocketButton = alternateSD = pocketSA = -1;
    const auto [roll,pitch,throttle,yaw,handbrake,nitro,back] = channels(name,usages);
    flightAxes={roll,pitch,throttle,yaw};
    flightLever=-1;
    if (std::min({roll,pitch,throttle,yaw})<0) return false;
    layout[Steering] = {roll,.5f,1,0};
    layout[Gas] = {throttle,.5f,1};
    layout[Brake] = {throttle,.5f,0};
    // A channel without a switch stays in the middle, which is not enough to press anything.
    layout[Handbrake] = {handbrake,0,1};
    layout[Nitro] = {nitro,0,1};
    layout[LookBack] = {back,0,1};
    // CH8 is a dial on newer USB radios and a second slider on older USB and BLE.
    for (int i=0; i<int(usages.size()); ++i) {
        if (usages[i]==0x37 || (usages[i]==0x36 && i!=back)) {
            layout[Repair] = {i,0,1};
            break;
        }
    }
    if (axes+1<int(now.size())) {
        layout[Reset] = {axes,0,1};
        layout[Camera] = {axes+1,0,1};
    }
    // A Pocket's stock model puts SE on CH9, and SD on CH6 or CH8.
    // ExpressLRS names the module, not the radio. Listen for the switch
    // before choosing between those mixes and a dedicated driving model.
    if ((name.find("LRS")!=std::string::npos || name.find("Pocket")!=std::string::npos) &&
        axes>=8 && axes<int(now.size()) && back>=0 && int(usages.size())==axes) {
        pocketButton = axes;
        pocketSA = handbrake;
        // Reserve CH8 even if SD is pressed before SE identifies the stock model.
        alternateSD = layout[Repair].index;
        layout[Repair] = {};
    }
    automatic = true;
    syncSwitches();
    return true;
}

void Transmitter::adopt(const Layout& saved, std::span<const int> usages, bool beforeRearView) {
    std::array<bool,Count> untouched{};
    untouched[Repair] = true;
    if (beforeRearView) {
        const auto [roll,pitch,throttle,yaw,handbrake,nitro,back] = channels(name,usages);
        const auto was = [&](int use, const Input& input) { return saved[use]==input; };
        untouched[Gas] = untouched[Brake] = was(Gas,{throttle,0,1}) && was(Brake,{pitch,.5f,0});
        untouched[Handbrake] = was(Handbrake,{yaw,.5f,0});
        untouched[Nitro] = was(Nitro,{yaw,.5f,1});
        untouched[LookBack] = true;
    }
    Layout fresh = std::exchange(layout,saved);
    // A saved nitro assignment rules out automatic SD detection. CH8 can be used if still free.
    if (alternateSD>=0 && !untouched[Nitro]) fresh[Repair] = {alternateSD,0,1};
    for (int use=0; use<Count; ++use) {
        if (!untouched[use]) continue;
        // Never on something its driver uses for another job.
        bool taken = false;
        for (int other=0; other<Count; ++other) taken |= !untouched[other] && saved[other].index>=0 && saved[other].index==fresh[use].index;
        if (!taken) layout[use] = fresh[use];
    }
}

float Transmitter::amount(int use) const {
    const Input& input = layout[use];
    if (input.index<0 || input.index>=int(now.size())) return 0;
    const float off = now[input.index]-input.rest;
    const bool across = off*(input.full-input.rest)<0;
    if (across && use!=Steering) return 0;
    // No stick comes back to the very same place, and none reaches its corner every time. Gas and brake on one stick that
    // does not spring back need a middle that a thumb can find.
    const float dead = use==Steering ? .006f : layout[Gas].index==layout[Brake].index ? .05f : .02f;
    const float way = sat((off/((across ? input.left : input.full)-input.rest)-dead)/(.985f-dead));
    return across ? -way : way;
}

void Transmitter::learn(int use, bool all) {
    if (learning<0) before = layout;
    if (all && !everything) layout = {};
    everything = all;
    learning = use;
    from = low = high = now;
    settled = 0;
    moving = -1;
}

void Transmitter::skip() {
    if (everything && learning+1<Count) learn(learning+1,true);
    else {
        if (layout!=before) automatic=false;
        learning = -1;
        everything = false;
        syncSwitches();
    }
}

void Transmitter::cancel() {
    layout = before;
    learning = -1;
    everything = false;
}

void Transmitter::listen(float dt) {
    if (learning<0 || from.size()!=now.size()) return;
    const bool pedal = learning==Gas || learning==Brake;
    // Whatever moves the most is meant. The sticks that drive the car are no switches.
    int best = -1;
    float most = Moved;
    for (int i=0; i<int(now.size()); ++i) {
        if (learning!=Steering && (i==layout[Steering].index || (!pedal && (i==layout[Gas].index || i==layout[Brake].index)))) continue;
        // A switch shown just before may go back to its place without being taken for the next one.
        for (int use=Handbrake; everything && use<learning; ++use)
            if (layout[use].index==i && std::abs(now[i]-layout[use].rest)<.05f) from[i] = low[i] = high[i] = now[i];
        low[i] = std::min(low[i],now[i]);
        high[i] = std::max(high[i],now[i]);
        if (high[i]-low[i]>most) {
            most = high[i]-low[i];
            best = i;
        }
    }
    if (best<0) return;
    const float at = now[best], start = from[best];
    if (std::exchange(moving,best)!=best) side = at>start ? 1 : -1; // The steering begins on the right.
    settled = std::abs(at-anchor)<.02f ? settled+dt : 0;
    anchor = settled==0 ? at : lerp(anchor,at,sat(6*dt));
    Input shown{best,start,high[best]-start>start-low[best] ? high[best] : low[best]};
    if (learning==Steering) {
        shown = {best,at,side>0 ? high[best] : low[best],side>0 ? low[best] : high[best]};
        if (settled<.3f || std::min(high[best]-at,at-low[best])<Moved*.5f) return;
    } else if (pedal) {
        shown.rest = at;
        if (settled<.3f || std::abs(at-shown.full)<Moved) return;
        // The same way of the same stick cannot be both.
        const Input& other = layout[learning==Gas ? Brake : Gas];
        if (learning==Brake && everything && other.index==best && (other.full-other.rest)*(shown.full-shown.rest)>0) {
            learn(learning,true);
            return;
        }
    } else if (settled<.12f) return;
    for (int i=0; i<Count; ++i) {
        if (i==learning || layout[i].index!=best) continue;
        // A latching switch can fire on either edge. Never share it with Repair.
        if (i==Steering || learning==Steering || i==Repair || learning==Repair ||
            (layout[i].full-layout[i].rest)*(shown.full-shown.rest)>0) layout[i] = {};
    }
    layout[learning] = shown;
    skip();
}

void Transmitter::lost(Game& game, Controls& input) {
    syncSwitches();
    if (!std::exchange(active,false)) return;
    idleOnGround(game);
    flightLever=-1;
    game.player.accelDemand = game.filtered.throttle = game.directionHold = 0;
    if (!game.paused()) game.action(Action::Pause);
    input = {};
}

void Transmitter::syncSwitches() {
    for (int use=Handbrake; use<Count; ++use) down[use] = amount(use)>.6f;
    armBrake = !down[Handbrake];
    alternateHigh = alternateSD>=0 && now[alternateSD]>.6f;
    on = {};
    tapped = cameraTap = repairTap = false;
}

void Transmitter::receive(int index,float value) {
    if (now[index]==value) return;
    now[index]=value;
    if (learning>=0) {
        // Even a tap that begins and ends between frames can be learned.
        low[index]=std::min(low[index],value);
        high[index]=std::max(high[index],value);
    } else if (index==pocketButton || index==alternateSD || index==layout[Handbrake].index ||
               index==layout[Nitro].index || index==layout[LookBack].index || index==layout[Camera].index ||
               index==layout[Repair].index) {
        switches();
    }
}

void Transmitter::switches() {
    if (automatic && learning<0) {
        if (pocketButton>=0 && now[pocketButton]>.6f) {
            // On the stock Pocket CH5 is SA, and CH10 is a knob.
            layout[Repair]=layout[Handbrake];
            down[Repair]=amount(Repair)>.6f;
            layout[Handbrake]={pocketButton,0,1};
            layout[Reset]=layout[Camera]={};
            armBrake=true;
            down[Handbrake]=false;
            pocketButton=-1;
        }
        if (alternateSD>=0) {
            // CH6 can also be a three-position switch. Its first movement
            // must not permanently disable SD on CH8.
            const float other=now[alternateSD];
            if (alternateHigh ? other<.15f : other>.85f) {
                layout[Nitro]={alternateSD,0,1};
                down[Nitro]=alternateHigh;
                alternateSD=-1;
            }
        }
    }
    for (int use : {Handbrake,Nitro,LookBack,Camera,Repair}) {
        const float at=amount(use),rest=layout[use].rest;
        const bool pushed=down[use] ? at>.4f : at>.6f;
        const bool flipped=std::exchange(down[use],pushed)!=pushed;
        if (use==Handbrake) {
            if (!pushed) armBrake=true;
            tapped |= armBrake && flipped && pushed;
        } else if (use==Repair) {
            // SA stays at the new endpoint after each press. A momentary button must release silently.
            const bool latched = pocketSA>=0 && layout[Repair].index==pocketSA && layout[Handbrake].index==axes;
            repairTap |= flipped && (pushed || latched);
        } else if (use==Camera) cameraTap |= flipped && pushed;
        else if (rest>.2f && rest<.8f) on[use]=pushed;
        else if (flipped) on[use]=!on[use]; // SD and SA stay at their new endpoints.
    }
}

bool Transmitter::flightSwitch(Use use) const {
    const auto& source=layout[use];
    return source.valid(false) && source.index<int(now.size()) &&
           std::ranges::find(flightAxes,source.index)==flightAxes.end();
}

bool Transmitter::flightBrake() const {
    // On a stock Pocket, the first press of SE identifies its CH9 button.
    return flightSwitch(Handbrake) || (automatic && learning<0 && layout[Handbrake].index<0 &&
                                      pocketButton>=0 && pocketButton<int(now.size()));
}

void Transmitter::drive(Game& game, Controls& input, bool focused, float silence) {
    switches();
    if (!game.pilot.active || silence>=Gone) flightLever=-1;
    if (!focused || game.paused()) {
        live = {};
        syncSwitches();
        if (active) idleOnGround(game);
        if (game.pilot.grounded) flightLever=-1;
        // An armed radio flying straight can resume without moving CH3.
        active = active && flightLever>=0;
        told = false;
        return;
    }
    // One press burns until the bottle is dry, and then takes another.
    if (game.pilot.active ? game.pilot.spent : game.skipper.active ? game.skipper.boat.spent : game.player.spent) on[Nitro] = false;
    if (silence>=Quiet) {
        syncSwitches();
        if (active) game.player.accelDemand = game.filtered.throttle = 0;
        if (active && silence>=Gone) {
            lost(game,input);
            game.notify("Transmitter signal lost");
        }
        return;
    }
    // A saved road switch may be on the elevator or rudder. Reserve all
    // four stick channels in flight, including taps queued between frames.
    const bool complete=std::ranges::all_of(flightAxes,[&](int i){return i>=0 && i<int(now.size());});
    const bool jumping=game.jumping() && complete;
    const bool flying=game.pilot.active || jumping;
    const auto [roll,pitch,throttle,yaw]=flightAxes;
    const auto stick=[&](int axis,float dead=.035f) {
        const float v=2*now[axis]-1;
        return std::copysign(sat((std::abs(v)-dead)/(.975f-dead)),v);
    };
    // A pedal on CH2 or CH4 stays a pedal over the lip. Conversely, a stick used
    // for pitch or yaw must not brake, accelerate or trip a switch on touchdown.
    const bool crossing=std::exchange(inJump,jumping)!=jumping;
    if (!complete || game.mode()!=Mode::Road) heldAcrossJump=0;
    else if (jumping || crossing || heldAcrossJump) {
        for (int i=0;i<Count;++i) {
            const int axis=layout[i].index;
            if (axis!=roll && axis!=pitch && axis!=yaw) continue;
            if (i==Steering && axis==roll) continue;
            const unsigned bit=1u<<i;
            const bool held=heldAcrossJump&bit;
            // Returning to the original mode without ever centering restores the original role.
            if (stick(axis)==0) heldAcrossJump&=~bit;
            else if (crossing) heldAcrossJump^=bit;
            // switches() can queue a toggle on either edge, even between two polls.
            if (jumping || crossing || held) on[i]=false;
        }
    }
    const auto held=[&](Use use){return (heldAcrossJump&(1u<<use))!=0;};
    const auto available=[&](Use use) {return !held(use) && (!flying || flightSwitch(use));};
    if (std::exchange(cameraTap,false) && available(Camera)) game.action(Action::Camera);
    if (std::exchange(repairTap,false) && available(Repair)) game.action(Action::Repair);
    if (!held(Handbrake) && (!flying || flightBrake())) input.handbrake |= armBrake && down[Handbrake];
    else tapped=false;
    input.lookBack |= available(LookBack) && on[LookBack];
    input.nitro |= available(Nitro) && on[Nitro];
    input.reset |= available(Reset) && amount(Reset)>.6f;
    if (game.pilot.active && !complete) return;
    const auto flightStick=[&](int axis) {
        if (!flying) return 0.f;
        for (int i=0;heldAcrossJump && i<Count;++i)
            if ((heldAcrossJump&(1u<<i)) && layout[i].index==axis) return 0.f;
        return stick(axis);
    };
    const float bank=flightStick(roll), pull=-flightStick(pitch), rudder=flightStick(yaw);
    // Use the phone's initial tilt threshold only to decide who flies.
    const bool steering=flying && input.tilt ? std::abs(input.steer)>=.08f : input.steer!=0;
    const bool axesInUse=steering || (flying && (input.pitch!=0 || input.rudder!=0));
    if (game.pilot.active) {
        const bool rotor=skyport::rotorcraft(game.pilot.plane.craft);
        const float collective=rotor ? stick(throttle,.075f) : 0.f;
        const float lever=rotor ? .5f*(1+collective) : sat((now[throttle]-.035f)/.94f);
        if (flightLever<0) {
            // For rotors the neutral command is hover. A fully lowered lever
            // is also safe on the pad, but must not start a descent in flight.
            constexpr float Raised=-2;
            const bool idle=rotor ? collective==0 || (game.pilot.grounded && lever==0) : lever==0;
            if (!idle) {
                active=false;
                flightLever=Raised;
                if (!told && game.noticeTime<=0) {
                    game.notify(rotor ? "Center the left stick to hover" : "Lower the throttle to fly with the radio");
                    told=true;
                }
                return;
            }
            active=flightLever==Raised;
            flightLever=lever;
        }
        // Shift brakes over the current sticks. Only the phone's brake takes
        // flight control away from an active radio on its own.
        const bool keys=axesInUse || input.throttle>0 || (input.brake>0 && (!active || input.tilt));
        if (keys) active=false;
        else if (std::abs(lever-flightLever)>.012f || bank!=0 || pull!=0 || rudder!=0) active=true;
        if (keys || active) flightLever=lever;
        if (active) {
            input.tilt=false;
            input.analog=input.stick=true;
            if (rotor) {
                input.throttle=std::max(0.f,collective);
                input.brake=std::max(input.brake,-collective);
            } else input.throttle=lever;
            input.steer=bank;
            input.pitch=pull;
            input.rudder=rudder;
        }
        return;
    }
    // AETR elevator is the spring-loaded vertical axis of the right stick.
    // A custom binding on that channel takes priority, e.g. a separate brake.
    // It leans a bike and trims a boat that has left the water.
    if (!jumping && (game.skipper.active || spec(game.player.model).bike || game.jumping()) && input.pitch==0 && pitch>=0 && pitch<int(now.size()) &&
        std::ranges::none_of(layout,[&](const Input& source){return source.index==pitch;}))
        input.pitch=-stick(pitch);
    std::array<float,2> pedals{amount(Gas),amount(Brake)};
    for (int i=0; i<2; ++i) {
        // Keep CH3's driving range on a jump. A remapped pedal must not share a flight axis.
        const Use use=i==0 ? Gas : Brake;
        const int source=layout[use].index;
        if (jumping!=held(use) && (source==roll || source==pitch || source==yaw)) {
            pedals[i]=0;
            continue;
        }
        // A throttle stick stays where it was left, so it has to come back once before it drives.
        live[i] = live[i] || pedals[i]==0.f;
        if (!live[i]) pedals[i] = 0;
    }
    if (!live[0] && !told && game.noticeTime<=0) {
        told = true;
        const float rest = layout[Gas].rest;
        game.notify(rest>.2f && rest<.8f ? "Bring the gas stick back to the middle" : "Bring the gas stick back to start");
    }
    const float steer = jumping ? bank : held(Steering) ? 0.f : amount(Steering);
    // Whoever takes the keys drives with them until a stick moves again.
    if (axesInUse || input.throttle>0 || input.brake>0) {
        active = false;
        return;
    }
    // A real neutral sample can precede the first movement that gives the radio control.
    const Input& gas = layout[Gas];
    input.gasStick = live[0] && gas.valid(false) && gas.index<axes && gas.index<int(now.size());
    if (std::abs(steer)>.03f || bank!=0 || pull!=0 || rudder!=0 || pedals[0]>0 || pedals[1]>0) active = true;
    if (!active) return;
    if (pedals[0]>0) input.gasTrigger = false;
    input.steer = steer;
    if (jumping) {
        input.pitch=pull;
        input.rudder=rudder;
    }
    input.throttle = pedals[0];
    input.brake = pedals[1];
    input.tilt = false;
    input.analog = input.stick = true;
    // Holding the brake at a stop turns to reverse, as on the keyboard and the phone. A stick just below its middle does not.
    input.directional = pedals[1]>.15f || game.player.gear<0;
}
} // namespace night
