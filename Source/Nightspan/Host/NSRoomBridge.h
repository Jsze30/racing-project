#pragma once
#include "Drive/NSGame.h"

namespace night::host {
struct RoomLink;
// Carries Game::room between this Mac and the friends in the same room.
class RoomBridge {
    RoomLink* link=nullptr;
    int session=0;
    std::vector<std::uint8_t> buffer;
    void close();
public:
    RoomBridge() = default;
    RoomBridge(const RoomBridge&) = delete;
    RoomBridge& operator=(const RoomBridge&) = delete;
    ~RoomBridge();
    void receive(Game& game); // Before the game's frame.
    void send(Game& game); // After it.
};
} // namespace night::host
