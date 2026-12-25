#pragma once
#include "Drive/NSGame.h"

namespace night::host {
struct PhoneLink;
class PhoneController {
    PhoneLink* link=nullptr;
    std::uint8_t acknowledged=0;
    bool armed=false,started=false,away=false,pulled=false;
    void close();
public:
    PhoneController() = default;
    PhoneController(const PhoneController&) = delete;
    PhoneController& operator=(const PhoneController&) = delete;
    ~PhoneController();
    void update(Game& game,Controls& input,bool focused);
};
} // namespace night::host
