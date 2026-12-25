#include "Host/NSPhone.h"

namespace night::host {
extern "C" {
    PhoneLink* nightspan_phone_open();
    std::uint8_t nightspan_phone_poll(PhoneLink*, const std::uint8_t* display,
                                     std::uint8_t* input, std::uint32_t* ageMs);
    std::uint8_t nightspan_phone_qr(PhoneLink*, std::uint8_t* pixels);
    void nightspan_phone_close(PhoneLink*);
}

void PhoneController::close() {
    if (link) nightspan_phone_close(link);
    link = nullptr;
    acknowledged = 0;
    armed = started = away = pulled = false;
}

PhoneController::~PhoneController() { close(); }

void PhoneController::update(Game& game, Controls& input, bool focused) {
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
    };
    // Send a small speed/gear readout, never positions or account data.
    using Byte = std::uint8_t;
    const auto speed = std::clamp(int(std::round(game.player.mph())),0,999);
    const bool resumable=(game.screen==Screen::Pause && game.eventSelection<0) ||
        (game.screen==Screen::Race && game.race.active && !game.race.finished());
    const Race& race = game.race;
    const bool over = race.finished() && race.over>Race::Leave;
    const Byte mode = !focused ? 3 : pairing ? 0 : over ? 4 : !game.paused() ? 1 : resumable ? 2 : 4;
    // What there is to choose after a race, whether for everyone in the room, and the next level by its number.
    Byte more = game.player.nitro>.03f ? 0x10 : 0;
    if (over) {
        more |= race.event && game.room.together() ? 5 : 1;
        for (const Action row : race.resultRows()) more |= row==Action::NextRace ? 2 : row==Action::NextLevel ? (race.skill+1)<<5 : 0;
    } else if (race.active && !race.repair) more |= 2; // No button for it.
    // A friend's race or Chase, from any screen of the game.
    const auto call = game.invitation();
    const bool joinable = focused && !pairing && call && !call->joined;
    if (joinable) more |= 8;
    const Byte display[]{mode, Byte(std::max(0,game.player.gear)), Byte(speed), Byte(speed>>8), acknowledged, more};
    Byte sample[8]{};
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
        input.steer = clamp(float(steer)/32767.f,-1.f,1.f)*weight;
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
    const bool handbrake=(sample[6] & 0x80)!=0, nitro=(sample[6] & 0x40)!=0;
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
        if (sample[6] == 15 && joinable) game.action(Action::JoinEvent);
        // The keys of a menu, then the buttons of the results.
        constexpr Action keys[]{Action::Prev,Action::Next,Action::Left,Action::Right,Action::Confirm,Action::Back,
                                Action::RestartRace,Action::NextLevel,Action::NextRace,Action::ExitRace};
        const int key = sample[6]-5;
        if (focused && key>=0 && key<int(std::size(keys)) && (key<6 ? mode==2 || mode==4 : over)) {
            const bool sideways = keys[key]==Action::Left || keys[key]==Action::Right;
            if (key>3 || !(sideways ? game.inMap() : game.movingPin())) game.action(keys[key]);
            input = {};
            return;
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
    applySteer(1.f);
    // After any menu, require a neutral packet before accepting a pedal.
    if (!armed) {
        armed = released;
        started = true;
        if (!armed) return;
    }
    // It is Space here as well: past the opening shot, or into the race whose grid the car stands on.
    if (handbrake && !pulled && (race.intro() || race.finished() || game.nearbyRace()>=0))
        game.action(race.active ? Action::Confirm : Action::EnterRace);
    pulled = handbrake;
    if (game.paused()) return;
    input.handbrake |= handbrake;
    input.nitro |= nitro;
    if (sample[4] || sample[5]) {
        // Preserve both directions. The same brake-priority logic as W+S
        // stops the car and inhibits a shift until the opposite pedal lifts.
        input.brake = std::max(input.brake, sample[5]/255.f);
        input.throttle = std::max(input.throttle, sample[4]/255.f);
        input.directional = true;
    }
}

} // namespace night::host
