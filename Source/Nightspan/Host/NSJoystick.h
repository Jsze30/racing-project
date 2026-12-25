#pragma once
#include "Drive/NSGame.h"

namespace night::host {
struct HidJoystick;
// Reads the plain joysticks that the engine leaves out, by cable and by Bluetooth alike.
class TransmitterReader {
    std::unique_ptr<HidJoystick> joystick;
    Transmitter::Layout saved{};
public:
    TransmitterReader();
    ~TransmitterReader();
    void update(Game& game,Controls& input,bool focused,float dt);
};
} // namespace night::host
