#pragma once
#include "Drive/NSGame.h"

namespace night::host {
struct HidJoystick;
struct XboxPad;
// Devices that the engine leaves out, by cable and by Bluetooth alike.
class TransmitterReader {
    std::unique_ptr<HidJoystick> joystick;
    std::unique_ptr<XboxPad> wired, wireless;
    Transmitter::Layout saved{};
public:
    TransmitterReader();
    ~TransmitterReader();
    void updateGamepad(Game& game,bool focused,bool native,bool loading = false);
    bool gamepad() const;
    void update(Game& game,Controls& input,bool focused,float dt);
};
} // namespace night::host
