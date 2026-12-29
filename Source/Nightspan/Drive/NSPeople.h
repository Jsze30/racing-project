#pragma once
#include "NSVehicle.h"
#include <unordered_map>

// People on foot, and those of them that a vehicle has met.
namespace night {
// What somebody has in both hands. Push and Hold leave them empty, .35 m ahead and 1.11 m up, for what the caller draws there.
struct Duty {enum Task {Idle,Catch,Returns,Linen,Case,Gauge,Ticket,Nap,Push,Hold};};
// Somebody on the walks, as they stand or walk at this moment.
struct Passerby {
    static constexpr int Working=-1;
    V3 p{};
    float yaw=0,cycle=0,pace=0,idle=0,glance=0,size=1;
    float rise=0; // Of the ground, per metre ahead.
    int look=0; // Which outfit. Those who work wear what their job says instead.
    bool fenced=false; // Watches a race from behind its fence, which stands in front of them.
    bool seated=false;
    bool umbrella=false,hood=false;
    bool empty=false; // Has lost whatever was in their hands, and the seat.
    unsigned id=0;
    float distance=0;
    float scale=1; // How tall, next to the others.
    // Of those who work.
    unsigned seed=0;
    Zone zone{};
    Duty::Task task=Duty::Idle;
    float run=0,seat=0; // How far they walk to and fro, and how high they sit.
    // Which file they walk in, where in it they were when the clock began and how far beside its line.
    int file=-1;
    double start=0;
    float wobble=0;
    V2 beside{};
};
Rider::Pose stance(const Passerby& who); // The joints of somebody as the crowd shows them.

// Somebody whom a vehicle has knocked down, pushed or scared, until they are back on their own way or the player has left.
struct Astray {
    static constexpr float Stays=8.3f; // Whoever is hit faster does not get up again, in m/s.
    Passerby who{}; // On their feet p is where they are, with their step and heading.
    Rider body{};   // Falls or lies while it is off.
    Rider::Pose bones{};
    V3 home{};      // Where they should be by now.
    float homeYaw=0,sinceHome=0; // Seconds since somebody last knew.
    V2 velocity{};  // On foot.
    double late=0;  // How many seconds they are behind the clock.
    float wait=0,up=-1; // Seconds left to lie, and how far they have got up, from 0 to 1.
    Frame rises{};  // Where they will stand.
    V2 slope{};
    bool stays=false,asleep=false,back=false;
    float side=0;   // Which way round something in their way, and how far from home they met it.
    float met=0;
    float calm=0;   // Seconds since a car last scared them.
    std::vector<std::pair<Footprint,V3>> around; // Solid things close by, looked up now and then.
    float looked=0;
    Frame load{};   // What fell out of their hands: an umbrella, a crate, linen or a case.
    V3 loadVelocity{};
    float settled=-1; // How far it has come to lie, from 0 to 1. Less than 0 while they hold it.
    bool standing() const {return !body.off();}
    Rider::Pose pose(float ahead=0) const; // Falling, lying or getting up, so many seconds after the last step.
};
struct People {
    std::vector<Passerby> seen;  // Everybody on their feet in the last picture, whom a car can meet.
    std::vector<Passerby> homes; // Where those who are off their way should be by now.
    std::vector<Astray> strays;
    std::unordered_map<unsigned,double> gone; // Who stays away, and until when.
    struct Thump {double time=-1; V3 at{}; float speed=0;} thump{}; // The last blow, for the sound.
    const Astray* stray(unsigned id) const {
        for (const Astray& a:strays) if (a.who.id==id) return &a;
        return nullptr;
    }
    // Whether a place has to look elsewhere for whoever belongs there. It then says where they should be.
    bool away(const Passerby& who,std::vector<Passerby>& missed) const {
        if (!strays.empty() && stray(who.id)) {
            if (who.file<0) missed.push_back(who); // In a file they fall behind the clock.
            return true;
        }
        return !gone.empty() && gone.contains(who.id);
    }
};
} // namespace night
