#pragma once
#include "NSGame.h"
#include <bit>
#include <cstring>

// What the games of friends tell each other, byte by byte. Everything
// received is untrusted until the Reader or its caller has checked it.
namespace night {
enum class Kind : std::uint8_t {
    Cars=1, // Everyone, unreliable: where the cars this Mac drives are.
    World,  // Host, unreliable: time of day, weather, signals, planes and airships.
    Break,  // Everyone: street furniture that was knocked over.
    Ask,    // Guest to host: call an event.
    Start,  // Host: an event starts, or one more driver joins it. Guest to host: the race they began alone, for whoever joins it.
    Finish, // Everyone: a car this Mac drives is across the line.
    Tag,    // Hunter to host.
    Verdict,// Host: how a Chase ended.
    Quit,   // Everyone: left the event. Guest to host, without one: waits no longer for the friends they called.
    Traffic,// Unreliable: street cars from the host, and from a guest what they see and the cars they ran into.
    Call,   // Host: an event somebody wants to start, and who has joined.
    Join,   // Guest to host: in the event that was called, in the one that is running, or in what a friend began alone, with this vehicle and color. Host to that friend: who comes.
    Dents,  // Damage, which has to arrive. Of the cars a Mac drives to everyone, or as Traffic, for a street car.
    Name,   // To whoever is new, and to everyone when it changes: what the sender wants to be called.
    Offer   // The same: what the sender has begun, and whom they ask along.
};

constexpr float MapLimit=8000, SpeedLimit=160;

// Every Mac that can run the game is little endian.
static_assert(std::endian::native==std::endian::little);

// Every model accepted from a lineup must fit in both multiplayer handling masks.
static_assert(ModelCount<=std::numeric_limits<decltype(Handling::company)>::digits);
static_assert(ModelCount<=std::numeric_limits<decltype(Spec::company)>::digits);

struct Writer {
    std::vector<std::uint8_t> bytes;
    explicit Writer(Kind kind) {put(kind);}
    template<class T> void put(T value) {
        static_assert(std::is_trivially_copyable_v<T> && !std::is_class_v<T>);
        const auto at=bytes.size();
        bytes.resize(at+sizeof(T));
        std::memcpy(bytes.data()+at,&value,sizeof(T));
    }
    template<class T> void pack(float value,float scale) {
        using Limit=std::numeric_limits<T>;
        put(T(std::lround(clamp(value*scale,float(Limit::min()),float(Limit::max())))));
    }
    void put(V3 p) {put(p.x);put(p.y);put(p.z);}
    void put(const Spawn& s) {put(s.p);put(s.yaw);put(std::int16_t(s.road));}
};

// The ground far from every road takes a search of the whole city to find, on every step.
inline bool reachable(const City& city,V3 p) {
    if (std::max(std::abs(p.x),std::abs(p.y))>=MapLimit || p.z<=-60 || p.z>=300) return false;
    const int cx=cellCoord(p.x),cy=cellCoord(p.y);
    for (int y=cy-4;y<=cy+4;++y) for (int x=cx-4;x<=cx+4;++x) if (city.nearby.contains(cellKey(x,y))) return true;
    return false;
}

struct Reader {
    std::span<const std::uint8_t> bytes;
    bool good=true;
    template<class T> T get() {
        T value{};
        if (bytes.size()<sizeof(T)) {good=false;bytes={};return value;}
        std::memcpy(&value,bytes.data(),sizeof(T));
        bytes=bytes.subspan(sizeof(T));
        if constexpr (std::is_floating_point_v<T>) if (!std::isfinite(value)) {good=false;value=0;}
        return value;
    }
    template<class T> float unpack(float scale) {return float(get<T>())/scale;}
    int below(int count) {
        const int value=get<std::uint8_t>();
        if (value<count) return value;
        good=false;
        return 0;
    }
    V3 point(const City& city) {
        V3 p;
        p.x=get<float>();p.y=get<float>();p.z=get<float>();
        if (reachable(city,p)) return p;
        good=false;
        return {};
    }
    Spawn spawn(const City& city) {
        Spawn s;
        s.p=point(city);
        s.yaw=wrapAngle(get<float>());
        s.road=get<std::int16_t>();
        if (s.road<0 || s.road>=int(city.roads.size())) {good=false;s.road=0;}
        return s;
    }
    bool done() const {return good && bytes.empty();}
};

inline void post(Room& room,std::uint8_t to,bool reliable,Writer&& message) {
    room.outbox.push_back({to,reliable,std::move(message.bytes)});
}

constexpr float AngleScale=32767/Pi, SpinScale=1000, SpeedScale=100, HeaveScale=300,
                AccelScale=1.8f, SteerScale=10000, TravelScale=1000, ArmScale=40, BoutScale=2000;

// Street cars, in NSRoomTraffic.cpp.
void hearStreet(Game& game,int seat,Reader& in);
void hearDents(Game& game,int seat,Reader& in);
void sendStreet(Game& game);
} // namespace night
