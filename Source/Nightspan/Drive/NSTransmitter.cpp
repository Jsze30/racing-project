#include "NSGame.h"

namespace night {
namespace {
constexpr float Moved = .25f; // Of the whole range. Less is a stick that was only brushed.
constexpr float Quiet = .2f, Gone = 1.f; // Seconds without a report.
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
    pocketButton = alternateSD = -1;
    const auto [roll,pitch,throttle,yaw,handbrake,nitro,back] = channels(name,usages);
    if (std::min({roll,pitch,throttle,yaw})<0) return false;
    layout[Steering] = {roll,.5f,1,0};
    layout[Gas] = {throttle,.5f,1};
    layout[Brake] = {throttle,.5f,0};
    // A channel without a switch stays in the middle, which is not enough to press anything.
    layout[Handbrake] = {handbrake,0,1};
    layout[Nitro] = {nitro,0,1};
    layout[LookBack] = {back,0,1};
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
        // BLE advertises two sliders. USB usually calls the second one a dial.
        for (int i=back+1; i<int(usages.size()); ++i)
            if (usages[i]==0x36 || usages[i]==0x37) { alternateSD = i; break; }
    }
    automatic = true;
    syncSwitches();
    return true;
}

void Transmitter::adopt(const Layout& saved, std::span<const int> usages) {
    const auto [roll,pitch,throttle,yaw,handbrake,nitro,back] = channels(name,usages);
    const auto was = [&](int use, const Input& input) { return saved[use]==input; };
    const bool pedals = was(Gas,{throttle,0,1}) && was(Brake,{pitch,.5f,0});
    const std::array untouched{false,pedals,pedals,was(Handbrake,{yaw,.5f,0}),was(Nitro,{yaw,.5f,1}),true,false,false};
    const Layout fresh = std::exchange(layout,saved);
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
    for (int i=0; i<Count; ++i)
        if (i!=learning && layout[i].index==best && (i==Steering || learning==Steering || (layout[i].full-layout[i].rest)*(shown.full-shown.rest)>0))
            layout[i] = {};
    layout[learning] = shown;
    skip();
}

// Nothing the transmitter asked for outlives its signal.
void Transmitter::lost(Game& game, Controls& input) {
    syncSwitches();
    if (!std::exchange(active,false)) return;
    game.player.accelDemand = game.filtered.throttle = game.directionHold = 0;
    if (!game.paused()) game.action(Action::Pause);
    input = {};
}

void Transmitter::syncSwitches() {
    for (int use=Handbrake; use<Count; ++use) down[use] = amount(use)>.6f;
    armBrake = !down[Handbrake];
    alternateHigh = alternateSD>=0 && now[alternateSD]>.6f;
    on = {};
    tapped = cameraTap = false;
    brakeSample = -1;
}

void Transmitter::receive(int index,float value) {
    if (now[index]==value) return;
    now[index]=value;
    if (learning>=0) {
        // Even a tap that begins and ends between frames can be learned.
        low[index]=std::min(low[index],value);
        high[index]=std::max(high[index],value);
    } else if (index==pocketButton || index==alternateSD || index==layout[Handbrake].index ||
               index==layout[Nitro].index || index==layout[LookBack].index || index==layout[Camera].index) {
        switches();
    }
}

void Transmitter::switches() {
    if (automatic && learning<0) {
        if (pocketButton>=0 && now[pocketButton]>.6f) {
            // On the stock Pocket CH5 is SA, and CH10 is a knob.
            layout[LookBack]=layout[Handbrake];
            down[LookBack]=amount(LookBack)>.6f;
            on[LookBack]=false;
            layout[Handbrake]={pocketButton,0,1};
            layout[Reset]=layout[Camera]={};
            armBrake=true;
            down[Handbrake]=false;
            pocketButton=-1;
        }
        if (alternateSD>=0) {
            // The first two-position switch operated selects the mix. A
            // three-position switch crossing the centre isn't an SD press.
            const float other=now[alternateSD];
            if (alternateHigh ? other<.15f : other>.85f) {
                layout[Nitro]={alternateSD,0,1};
                down[Nitro]=alternateHigh;
                alternateSD=-1;
            } else if (down[Nitro] ? amount(Nitro)<.4f : amount(Nitro)>.6f) alternateSD=-1;
        }
    }
    for (int use : {Handbrake,Nitro,LookBack,Camera}) {
        const float at=amount(use),rest=layout[use].rest;
        const bool pushed=down[use] ? at>.4f : at>.6f;
        const bool flipped=std::exchange(down[use],pushed)!=pushed;
        if (use==Handbrake) {
            if (!pushed) armBrake=true;
            tapped |= armBrake && flipped && pushed;
        } else if (use==Camera) cameraTap |= flipped && pushed;
        else if (rest>.2f && rest<.8f) on[use]=pushed;
        else if (flipped) on[use]=!on[use]; // SD and SA stay at their new endpoints.
    }
}

void Transmitter::drive(Game& game, Controls& input, bool focused, float silence) {
    switches();
    if (!focused || game.paused()) {
        live = {};
        syncSwitches();
        active = told = false;
        return;
    }
    // One press burns until the bottle is dry, and then takes another.
    if (game.player.spent) on[Nitro] = false;
    if (silence>=Quiet) {
        syncSwitches();
        if (active) game.player.accelDemand = game.filtered.throttle = 0;
        if (active && silence>=Gone) {
            lost(game,input);
            game.notify("Transmitter signal lost");
        }
        return;
    }
    if (std::exchange(cameraTap,false)) game.action(Action::Camera);
    std::array<float,2> pedals{amount(Gas),amount(Brake)};
    for (int i=0; i<2; ++i) {
        // A throttle stick stays where it was left, so it has to come back once before it drives.
        live[i] = live[i] || pedals[i]==0.f;
        if (!live[i]) pedals[i] = 0;
    }
    if (!live[0] && !told && game.noticeTime<=0) {
        told = true;
        const float rest = layout[Gas].rest;
        game.notify(rest>.2f && rest<.8f ? "Bring the gas stick back to the middle" : "Bring the gas stick back to start");
    }
    const float steer = amount(Steering);
    if (std::exchange(tapped,false) && !down[Handbrake]) brakeSample=game.seconds;
    input.handbrake |= (armBrake && down[Handbrake]) || brakeSample==game.seconds;
    input.nitro |= on[Nitro];
    input.lookBack |= on[LookBack];
    input.reset |= amount(Reset)>.6f;
    // Whoever takes the keys drives with them until a stick moves again.
    if (input.steer!=0 || input.throttle>0 || input.brake>0) active = false;
    else if (std::abs(steer)>.03f || pedals[0]>0 || pedals[1]>0) active = true;
    if (!active) return;
    input.steer = steer;
    input.throttle = pedals[0];
    input.brake = pedals[1];
    input.analog = input.stick = true;
    // Holding the brake at a stop turns to reverse, as on the keyboard and the phone. A stick just below its middle does not.
    input.directional = pedals[1]>.15f || game.player.gear<0;
}
} // namespace night
