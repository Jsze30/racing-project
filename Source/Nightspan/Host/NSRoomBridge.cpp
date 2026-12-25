#include "Host/NSRoomBridge.h"
#include "Async/Async.h"

namespace night::host {
// Matches RoomStatus in Source/Phone/src/room.rs.
struct RoomStatus {
    double clock;
    std::uint16_t ping[Room::Seats];
    std::uint8_t phase,self,members,direct;
    char code[Room::CodeLength];
};
static_assert(sizeof(RoomStatus)==40);

extern "C" {
    RoomLink* nightspan_room_open(const char* code, std::uint32_t version);
    void nightspan_room_poll(const RoomLink*, RoomStatus* status);
    bool nightspan_room_send(const RoomLink*, std::uint8_t to, const std::uint8_t* data, std::uint32_t size, bool reliable);
    std::uint32_t nightspan_room_receive(const RoomLink*, std::uint8_t* from, std::uint8_t* output, std::uint32_t capacity);
    void nightspan_room_close(RoomLink*);
}

// Saying goodbye takes up to half a second, too long for a frame.
void RoomBridge::close() {
    if (link) Async(EAsyncExecution::Thread,[old=link] { nightspan_room_close(old); });
    link = nullptr;
}

RoomBridge::~RoomBridge() {
    // The game is quitting, so wait until the friends have been told.
    if (link) nightspan_room_close(link);
}

void RoomBridge::receive(Game& game) {
    Room& room = game.room;
    if (session != room.session) {
        close();
        session = room.session;
        if (room.opening()) {
            link = nightspan_room_open(room.phase==Room::Joining ? room.code.data() : nullptr, Room::Version);
            if (!link) room.phase = Room::Failed;
        }
    }
    if (!link) return;

    // First the messages, then who is here: nobody's first words may come from a seat that is still empty.
    constexpr std::uint32_t largest = 16384;
    buffer.resize(largest);
    std::uint8_t from = 0;
    while (const auto size = nightspan_room_receive(link,&from,buffer.data(),largest))
        room.inbox.push_back({from,false,{buffer.begin(),buffer.begin()+size}});

    RoomStatus status{};
    nightspan_room_poll(link,&status);
    room.phase = Room::Phase(std::min<std::uint8_t>(status.phase,Room::Failed));
    room.clock = status.clock;
    room.self = std::min<int>(status.self,Room::Seats-1);
    room.members = status.members;
    room.direct = status.direct;
    std::copy(std::begin(status.ping),std::end(status.ping),room.ping.begin());
    std::copy(std::begin(status.code),std::end(status.code),room.code.begin());
    if (!room.together() && !room.opening()) close();
}

void RoomBridge::send(Game& game) {
    Room& room = game.room;
    if (!link) {
        room.outbox.clear();
        return;
    }
    // A full queue may lose a car's position, never an event or the order of events.
    bool full = false;
    std::vector<Room::Message> waiting;
    for (auto& message : room.outbox) {
        const bool sent = !(full && message.reliable) && nightspan_room_send(link,message.seat,message.bytes.data(),
                                                                             std::uint32_t(message.bytes.size()),message.reliable);
        if (sent || !message.reliable || (message.seat!=Room::Everyone && !room.member(message.seat))) continue;
        full = true;
        waiting.push_back(std::move(message));
    }
    room.outbox = std::move(waiting);
}

} // namespace night::host
