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

bool Transmitter::guess(std::span<const int> usages) {
    layout = {};
    const auto at = [&](int usage) {
        const auto found = std::ranges::find(usages,usage);
        return found==usages.end() ? -1 : int(found-usages.begin());
    };
    // Channels one to four are roll, pitch, throttle and yaw. The cable has the last two on Z and Rx, an ExpressLRS module
    // on Rx and Ry, and from version 4 on Ry and Rz. Only version 3 writes its name out.
    const int third = name.starts_with("ExpressLRS") ? 0x33 : name.find("LRS")!=std::string::npos ? 0x34 : 0x32;
    const int roll=at(0x30), pitch=at(0x31), throttle=at(third), yaw=at(third+1);
    if (std::min({roll,pitch,throttle,yaw})<0) return false;
    // A throttle stick that springs back is both pedals. One that stays where it is put is the gas, and the other stick brakes.
    const bool springs = std::abs(now[throttle]-.5f)<.06f;
    layout[Steering] = {roll,.5f,1,0};
    layout[Gas] = {throttle,springs ? .5f : 0.f,1};
    layout[Brake] = {springs ? throttle : pitch,.5f,0};
    layout[Handbrake] = {yaw,.5f,0};
    layout[Nitro] = {yaw,.5f,1};
    if (axes+1<int(now.size())) {
        layout[Reset] = {axes,0,1};
        layout[Camera] = {axes+1,0,1};
    }
    return true;
}

float Transmitter::amount(int use) const {
    const Input& input = layout[use];
    if (input.index<0 || input.index>=int(now.size())) return 0;
    const float off = now[input.index]-input.rest;
    const bool across = off*(input.full-input.rest)<0;
    if (across && use!=Steering) return 0;
    // No stick comes back to the very same place, and none reaches its corner every time.
    const float dead = use==Steering ? .006f : .02f;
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
        learning = -1;
        everything = false;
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
    if (!std::exchange(active,false)) return;
    game.player.accelDemand = game.filtered.throttle = game.directionHold = 0;
    if (!game.paused()) game.action(Action::Pause);
    input = {};
}

void Transmitter::drive(Game& game, Controls& input, bool focused, float silence) {
    const bool camera = amount(Camera)>.5f, flipped = camera && !std::exchange(switched,camera);
    switched = camera;
    if (!focused || game.paused()) {
        live = {};
        active = told = false;
        return;
    }
    if (silence>=Quiet) {
        if (active) game.player.accelDemand = game.filtered.throttle = 0;
        if (active && silence>=Gone) {
            lost(game,input);
            game.notify("Transmitter signal lost");
        }
        return;
    }
    if (flipped) game.action(Action::Camera);
    std::array<float,2> pedals{amount(Gas),amount(Brake)};
    for (int i=0; i<2; ++i) {
        // A throttle stick stays where it was left, so it has to come back once before it drives.
        live[i] = live[i] || pedals[i]==0.f;
        if (!live[i]) pedals[i] = 0;
    }
    if (!live[0] && !told && game.noticeTime<=0) {
        told = true;
        game.notify("Bring the gas stick back to start");
    }
    const float steer = amount(Steering);
    input.handbrake |= amount(Handbrake)>.6f;
    input.nitro |= amount(Nitro)>.6f;
    input.reset |= amount(Reset)>.6f;
    // Whoever takes the keys drives with them until a stick moves again.
    if (input.steer!=0 || input.throttle>0 || input.brake>0) active = false;
    else if (std::abs(steer)>.03f || pedals[0]>0 || pedals[1]>0) active = true;
    if (!active) return;
    input.steer = steer;
    input.throttle = pedals[0];
    input.brake = pedals[1];
    input.analog = input.stick = true;
    // Holding the brake at a stop turns to reverse, as on the keyboard and the phone.
    input.directional = pedals[1]>0 || game.player.gear<0;
}
} // namespace night
