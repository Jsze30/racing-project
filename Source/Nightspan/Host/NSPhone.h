#pragma once
#include "Drive/NSGame.h"

namespace night::host {
struct PhoneLink;
class PhoneController {
    PhoneLink* link=nullptr;
    std::uint8_t acknowledged=0;
    bool armed=false,started=false,away=false,dragging=false;
    std::uint8_t lastButtons=0,noseButtons=0; // Keep each thumb's role from press to release across a jump.
    int moved[2]{};
    std::uint8_t spread=0;
    void close();
public:
    PhoneController() = default;
    PhoneController(const PhoneController&) = delete;
    PhoneController& operator=(const PhoneController&) = delete;
    ~PhoneController();
    void update(Game& game,const Canvas& seen,Controls& input,bool focused);
};
} // namespace night::host
