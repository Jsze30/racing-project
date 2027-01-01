#include "Host/NSPhone.h"

namespace night::host {
extern "C" {
    PhoneLink* nightspan_phone_open();
    std::uint8_t nightspan_phone_poll(PhoneLink*, const std::uint8_t* display,
                                     std::uint8_t* input, std::uint32_t* ageMs);
    void nightspan_phone_show(PhoneLink*, const char* text, std::size_t length);
    std::uint8_t nightspan_phone_qr(PhoneLink*, std::uint8_t* pixels);
    void nightspan_phone_close(PhoneLink*);
}

// What there is to touch in the picture: the menu with its title, then a line for each button that has a name.
// Names of friends, of this Mac and of places have none.
static std::string describe(const Game& game, const Canvas& seen, bool noseControls) {
    constexpr std::size_t Most = 4000;
    std::string text = seen.screen==Screen::Drive ? "" : "menu";
    text.reserve(1024);
    // The phone already has Nose down / Nose up in place of Handbrake / Nitro on a plane.
    const Mode craft = seen.screen!=Screen::Drive ? Mode::Road : noseControls ? Mode::Plane : game.mode();
    const std::string_view title = craft==Mode::Plane ? "Plane" : craft==Mode::Boat ? "Boat" :
        seen.screen==Screen::Drive && everyday(game.player.model) ? "Everyday" : std::string_view(seen.title);
    ((text += '\t') += title) += '\t';
    text += seen.note;
    const Canvas::Button* main = nullptr;
    for (const auto& b : seen.buttons)
        if (b.main && !b.label.empty() && (!main || b.action==Action::JoinEvent)) main = &b;
    for (const auto& b : seen.buttons) {
        if (b.label.empty()) continue;
        if (text.size()+b.label.size()+b.value.size()+32>Most) break;
        const bool paint = b.action==Action::Paint;
        const bool friends = b.action>=Action::Pick1 && b.action<=Action::Pick9; // Side by side here, a list on the phone.
        const int chosen = paint ? game.previewFinish :
                           game.screen==Screen::Transmitter && game.transmitter.learning>=0 ? game.transmitter.learning :
                           game.craftMenu()!=Mode::Road ? game.craftIndex[int(game.craftMenu())] : game.selection;
        text += '\n';
        text += b.action==Action::Back ? 'b' : b.action==Action::Left ? 'l' : b.action==Action::Right ? 'r' : b.action==Action::Adjust ? 'a' : paint ? 'p' :
                game.codeEntry && b.index>=0 && b.index<CodeJoin ? 'k' : (b.index<0 && !friends) ? 'c' : 's';
        if (&b==main) text += '!';
        if (b.off) text += '-';
        if (b.index>=0 && b.index==chosen) text += '*';
        (((text += '\t') += std::to_string(int(b.action))) += '\t') += std::to_string(b.index);
        (((text += '\t') += b.label) += '\t') += b.value;
    }
    return text;
}

void PhoneController::close() {
    if (link) nightspan_phone_close(link);
    link = nullptr;
    acknowledged = lastButtons = noseButtons = 0;
    armed = started = away = false;
}

PhoneController::~PhoneController() { close(); }

void PhoneController::update(Game& game, const Canvas& seen, Controls& input, bool focused) {
    auto& phone = game.phone;
    const bool pairing = game.screen == Screen::Phone;
    // A phone that was cut off can come back to its link until a new code is wanted.
    if (away && phone.phase != Phone::Disconnected) close();
    if (!pairing && !away && phone.phase != Phone::Paired) {
        if (link) {
            close();
            phone = {};
        }
        return;
    }
    if (pairing && phone.phase == Phone::Starting && !link) {
        link = nightspan_phone_open();
        if (!link) phone.phase = Phone::Failed;
    }
    if (!link) return;

    const auto stop = [&](std::string_view reason) {
        game.player.accelDemand=game.filtered.throttle=game.directionHold=0;
        if (!game.paused()) {
            game.action(Action::Pause);
            game.notify(std::string(reason));
        }
        input = {};
        armed = false;
        lastButtons = noseButtons = 0;
    };
    // Send a small speed/gear readout, never positions or account data.
    using Byte = std::uint8_t;
    const Mode craft = game.mode();
    const auto speed = std::clamp(int(std::round(craft==Mode::Plane ? game.pilot.plane.speed*(3600.f/MetersPerMile) : game.player.mph())),0,9999);
    const bool resumable=(game.screen==Screen::Pause && game.eventSelection<0) ||
        (game.screen==Screen::Race && game.race.active && !game.race.finished() && !game.joining() && !game.awaiting());
    const Byte mode = !focused ? 3 : pairing ? 0 : !game.paused() ? 1 : resumable ? 2 : 4;
    // Keep the phone's nose buttons until release. Relabeling a held Nose up as Nitro
    // would make the phone send full gas at touchdown even with the gas pedal released.
    const bool flying = craft==Mode::Plane || game.jumping();
    const bool noseControls = flying || (craft==Mode::Road && noseButtons!=0);
    const float bottle = noseControls ? 1.f : craft==Mode::Boat ? game.skipper.boat.nitro : game.player.nitro;
    const Byte charge = bottle>.03f ? Byte(std::lround(clamp(bottle,0.f,1.f)*255.f)) : 0;
    const int gear = craft==Mode::Road ? game.player.gear : craft==Mode::Boat && game.skipper.boat.power<0 ? 0 : 1;
    // The picture is from before the keys of this frame.
    const bool current = seen.width>0 && seen.screen==game.screen;
    if (current && phone.phase==Phone::Paired) {
        const auto text = describe(game,seen,noseControls);
        nightspan_phone_show(link,text.data(),text.size());
    }
    const Byte display[]{mode, Byte(std::max(0,gear)), Byte(speed), Byte(speed>>8), acknowledged, charge};
    Byte sample[16]{};
    std::uint32_t ageMs = 0;
    const auto phase = static_cast<Phone::Phase>(nightspan_phone_poll(link,display,sample,&ageMs));
    if (phase != phone.phase) {
        phone.phase = phase;
        if (phase == Phone::Pairing) {
            phone.modules.resize(Phone::MaxSide*Phone::MaxSide);
            phone.side = nightspan_phone_qr(link,phone.modules.data());
        } else {
            if (phone.side) {
                std::fill(phone.modules.begin(),phone.modules.end(),0);
                phone.modules.clear();
                phone.side = 0;
            }
            away = phase==Phone::Disconnected;
            if (away) stop("Phone disconnected");
            else if (phase==Phone::Paired) acknowledged = 0;
            else {
                close();
                return;
            }
        }
    }
    if (phase != Phone::Paired) return;
    if (game.paused()) armed = false;
    const auto applySteer = [&](float weight) {
        if (input.steer) return;
        const auto steer = std::int16_t(sample[2] | (sample[3]<<8));
        const float turn = clamp(float(steer)/32767.f,-1.f,1.f)*weight;
        // A paired phone lying still shouldn't take the flight controls from a radio or keyboard.
        if (flying && !game.filtered.tilt && std::abs(turn)<.08f) return;
        input.steer = turn;
        input.analog = input.tilt = true;
    };
    if (ageMs >= 180) {
        // Coasting is safer than holding an old pedal. Keep the neutral
        // latch through packet jitter so the next fresh tilt still works.
        if (started && !game.paused()) {
            game.filtered.throttle = game.player.accelDemand = 0;
            if (ageMs >= 1100) stop("Phone signal lost");
            else if (focused) applySteer(clamp((900.f-float(ageMs))/450.f,0.f,1.f));
        }
        return;
    }
    // How far the fingers went on a pad, counted on without end, so that nothing gets lost with a packet.
    const auto word = [&](int i) {return sample[i] | sample[i+1]<<8;};
    const bool touching = (sample[15] & 0x80)!=0;
    if (touching || dragging) {
        const V2 travel{std::int16_t(word(10)-moved[0])/1000.f,std::int16_t(word(12)-moved[1])/1000.f};
        const float zoom = std::int8_t(sample[14]-spread)/64.f;
        if (focused && current && (len2(travel)>0 || zoom!=0)) drag(game,seen,travel,zoom);
    }
    dragging = touching;
    moved[0] = word(10);
    moved[1] = word(12);
    spread = sample[14];
    constexpr Byte Handbrake=0x80, Nitro=0x40;
    const Byte buttons=sample[6] & (Handbrake|Nitro);
    const bool handbrake=(buttons & Handbrake)!=0, nitro=(buttons & Nitro)!=0;
    sample[6]&=0x3f;
    const bool released = !sample[4] && !sample[5] && !handbrake && !nitro;
    if (sample[6] && sample[7] != acknowledged) {
        acknowledged = sample[7];
        if (sample[6] == 3) {
            stop("Phone disconnected");
            return;
        }
        if (sample[6] == 2) {
            stop("Paused from phone");
            return;
        }
        // Repair is a single press, even if the acknowledgement is lost.
        // It must not clear a held pedal or resume a paused game.
        if (sample[6] == 4 && focused && mode==1) game.action(Action::Repair);
        if (sample[6] == 16 && focused && current) {
            // Only what is on the screen now can be touched.
            const auto button = std::ranges::find_if(seen.buttons,[&](const Canvas::Button& b) {
                return !b.label.empty() && !b.off && int(b.action)==sample[8] && Byte(b.index)==sample[9];
            });
            if (button!=seen.buttons.end()) press(game,seen,*button,std::min(word(10)/1000.f,1.f));
            // A held pedal goes on behind another view.
            // It must not go on in another vehicle, nor in a plane.
            if (game.paused() || game.mode()!=craft || (game.pilot.active && mode!=1)) {
                input = {};
                return;
            }
        }
        if (sample[6] == 1 && focused && released && (mode==0 || mode==2)) {
            if (pairing) game.action(Action::Back);
            if ((game.screen==Screen::Pause && game.eventSelection<0) ||
                (game.screen==Screen::Race && game.race.active && !game.race.finished()))
                game.action(Action::Pause);
            game.noticeTime = 0;
            started = true;
            input = {};
            return;
        }
    }
    if (!focused || game.paused()) return;
    const bool piloting = input.steer!=0 || input.pitch!=0 || input.rudder!=0 || input.throttle>0 || input.brake>0 || input.handbrake;
    applySteer(1.f);
    // After any menu, require a neutral packet before accepting a pedal.
    if (!armed) {
        armed = released;
        started = true;
        if (!armed) return;
    }
    input.lookBack |= (sample[15] & 0x40)!=0;
    input.reset |= (sample[15] & 0x20)!=0;
    // Only a press begun in a jump can pitch it. Keep that press off the brakes and nitro after landing.
    noseButtons &= buttons;
    if (craft==Mode::Road && noseControls) noseButtons |= buttons & ~lastButtons;
    lastButtons = buttons;
    if (flying) {
        input.tilt = !piloting && (input.tilt || !released);
        const Byte nose=game.pilot.active ? buttons : noseButtons;
        if (input.pitch==0) input.pitch = float((nose & Nitro)!=0)-float((nose & Handbrake)!=0);
    }
    if (game.pilot.active) {
        const bool rotor=skyport::rotorcraft(game.pilot.plane.craft);
        input.takeoff |= nitro && !rotor && game.pilot.taxiing();
        input.brake = std::max(input.brake, sample[5]/255.f);
        if (input.brake>0 || input.handbrake) input.throttle = 0;
        else if (!rotor || !nitro) input.throttle = std::max(input.throttle, sample[4]/255.f);
        return;
    }
    input.handbrake |= handbrake && !(noseButtons & Handbrake);
    const bool boost = nitro && !(noseButtons & Nitro);
    // A phone still showing the previous car sends full gas with a press of Nitro.
    const bool ignoreBoost = boost && craft==Mode::Road && everyday(game.player.model);
    input.nitro |= boost && !ignoreBoost;
    // The phone stops including gas with Nitro as soon as it shows the nose controls.
    const float gas = ignoreBoost ? 0.f : noseControls && boost ? 1.f : sample[4]/255.f;
    if (gas>0 || sample[5]) {
        // Keep both pedals so holding Gas and Brake together can start
        // a burnout near a standstill. At speed, braking takes priority.
        input.brake = std::max(input.brake, sample[5]/255.f);
        input.throttle = std::max(input.throttle, gas);
        input.directional = true;
    }
}

} // namespace night::host
