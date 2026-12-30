#include "NSMessages.h"

// Street traffic with friends. The host drives it around everybody and tells
// each guest about the cars near them, which the guest carries on to the present.
// Whoever runs into a car drives it until it has come to rest, so a crash is felt
// at once where it happens and looks the same everywhere a moment later.
namespace night {
namespace {

using Share=Room::Street;
using Density=Traffic::Density;

constexpr double CarsInterval=1./15, HitInterval=1./60, ViewInterval=.1, WreckInterval=1./30, DentsInterval=.2;
constexpr double StreetAge=1.5;
constexpr float HitRange=25.f;
constexpr float Reach=620.f;      // Cars grow out of the distance at 540 m.
constexpr std::size_t Budget=760; // Bytes in one message, for 11 KB a second at most.
constexpr double Lap=655.36;      // As in NSTraffic.cpp.

enum Flag : std::uint8_t { Loose=1, Forward=2, Braking=4, Crossing=8, Left=16, Right=32 };

int lookOf(const TrafficCar& c) {
    const auto paint=std::find(c.paints.begin(),c.paints.end(),c.color);
    return c.style+4*int(std::min<std::ptrdiff_t>(paint-c.paints.begin(),c.paints.size()-1));
}

bool backing(const TrafficCar& c) {return c.hold<0 && (c.link.backing || c.arcLength>0);}

int flagsOf(const TrafficCar& c) {
    return (c.hold<0 ? Loose : 0)+(c.forward ? Forward : 0)+(c.braking ? Braking : 0)+(c.indicator<0 ? Left : c.indicator>0 ? Right : 0)+
           ((c.hold<0 ? backing(c) : c.progress>0) ? Crossing : 0);
}

void write(Writer& out,const TrafficCar& c,const City& city) {
    out.put(std::uint16_t(c.id));
    out.put(std::uint8_t(flagsOf(c)));
    out.put(std::uint8_t(lookOf(c)));
    out.put(std::uint8_t(c.link.driver+8*c.lane));
    out.put(std::int16_t(c.road));
    if (c.hold<0) {
        out.put(c.p.x);
        out.put(c.p.y);
        out.pack<std::int16_t>(c.p.z,100);
        out.pack<std::int16_t>(wrapAngle(c.yaw),AngleScale);
        out.pack<std::int16_t>(c.velocity.x,SpeedScale);
        out.pack<std::int16_t>(c.velocity.y,SpeedScale);
        out.pack<std::int16_t>(c.yawRate,SpinScale);
        out.pack<std::int8_t>(c.steer,100);
        out.pack<std::uint8_t>(-c.hold,25);
        return;
    }
    out.put(std::int16_t(c.next));
    out.pack<std::uint16_t>(c.progress>0 ? c.progress : c.s/city.roads[c.road].length(),65535);
    const double lap=std::fmod(c.travelMeters,Lap);
    out.put(std::uint16_t(std::lround((lap<0 ? lap+Lap : lap)*100)%65536));
    out.pack<std::uint16_t>(c.speed,SpeedScale);
    out.pack<std::int8_t>(c.pull,12);
}

TrafficCar read(Reader& in,const City& city) {
    TrafficCar c;
    c.id=in.get<std::uint16_t>();
    const int flags=in.get<std::uint8_t>(),look=in.get<std::uint8_t>(),place=in.get<std::uint8_t>();
    c.style=look&3;
    c.color=c.paints[std::min<std::size_t>(look/4,c.paints.size()-1)];
    c.link.driver=place&7;
    c.lane=place/8;
    c.forward=flags&Forward;
    c.braking=flags&Braking;
    c.indicator=flags&Left ? -1.f : flags&Right ? 1.f : 0.f;
    c.road=in.get<std::int16_t>();
    if (!c.id || c.road<0 || c.road>=int(city.roads.size())) in.good=false;
    if (flags&Loose) {
        c.p.x=in.get<float>();
        c.p.y=in.get<float>();
        c.p.z=in.unpack<std::int16_t>(100);
        if (!in.good || !reachable(city,c.p)) {
            in.good=false;
            return c;
        }
        c.lane=std::min(c.lane,city.roads[c.road].lanes-1);
        c.yaw=in.unpack<std::int16_t>(AngleScale);
        c.velocity.x=in.unpack<std::int16_t>(SpeedScale);
        c.velocity.y=in.unpack<std::int16_t>(SpeedScale);
        c.velocity*=std::min(1.f,.5f*SpeedLimit/std::max(1.f,len(c.velocity)));
        c.speed=len(c.velocity);
        c.yawRate=clamp(in.unpack<std::int16_t>(SpinScale),-8,8);
        c.steer=in.unpack<std::int8_t>(100);
        c.hold=-std::max(.04f,in.unpack<std::uint8_t>(25));
        c.link.backing=flags&Crossing;
        return c;
    }
    c.next=in.get<std::int16_t>();
    const float at=in.unpack<std::uint16_t>(65535);
    c.travelMeters=in.get<std::uint16_t>()/100.;
    c.speed=std::min(in.unpack<std::uint16_t>(SpeedScale),.5f*SpeedLimit);
    c.pull=in.unpack<std::int8_t>(12);
    if (!in.good) return c;
    const Road& road=city.roads[c.road];
    const int node=c.forward ? road.b : road.a;
    if (c.lane>=road.lanes || (road.oneWay && !c.forward) || c.next>=int(city.roads.size())) in.good=false;
    else if (c.next>=0) {
        const Road& out=city.roads[c.next];
        if (c.next==c.road || out.length()<2 || (out.a!=node && (out.b!=node || out.oneWay))) in.good=false;
    } else c.next=-1;
    if (flags&Crossing) {
        c.progress=clamp(at,1.e-5f,.999f);
        c.node=node;
        c.s=c.forward ? road.length() : 0.f;
        if (c.next<0) in.good=false;
    } else c.s=at*road.length();
    return c;
}

void write(Writer& out,const Damage& d) {
    int count=0;
    for (const auto& dent:d.dents) count+=dent.radius>0;
    out.put(std::uint8_t(d.revision ? count+16 : 0));
    if (!d.revision) return;
    for (const auto& dent:d.dents) if (dent.radius>0) {
        out.pack<std::int16_t>(dent.center.x,1000);
        out.pack<std::int16_t>(dent.center.y,1000);
        out.pack<std::int16_t>(heading(dent.inward),AngleScale);
        for (float v:{dent.depth,dent.radius,dent.scrape}) out.pack<std::uint16_t>(v,10000);
    }
    for (float v:d.wheel) out.pack<std::uint8_t>(v,255);
    for (float v:{d.powerLoss,d.heat,std::min(1.f,d.quiet)}) out.pack<std::uint8_t>(v,255);
    out.put(std::uint8_t(d.heatEnd<0 ? 1 : 0));
    for (const auto& piece:std::span(d.loose).first<Damage::Corner>()) {
        out.pack<std::int16_t>(piece.age<0 ? -1.f : std::min(piece.age,Damage::Loose::Life),1000);
        out.pack<std::int8_t>(piece.hang,100);
        if (piece.age<0 || piece.age>=Damage::Loose::Life) continue;
        for (float v:{piece.yaw,piece.pitch,piece.roll}) out.pack<std::int16_t>(wrapAngle(v),AngleScale);
        out.pack<std::int16_t>(piece.spin,SpinScale);
        out.put(piece.center);
        for (float v:{piece.velocity.x,piece.velocity.y,piece.velocity.z}) out.pack<std::int16_t>(v,SpeedScale);
    }
}

Damage readDamage(Reader& in,const City& city) {
    Damage d;
    const int code=in.get<std::uint8_t>();
    if (!code) return d;
    const int count=code-16;
    if (count<0 || count>int(d.dents.size())) {in.good=false;return d;}
    d.revision=1;
    for (int i=0;i<count;++i) {
        auto& dent=d.dents[i];
        dent.center.x=clamp(in.unpack<std::int16_t>(1000),-4,4);
        dent.center.y=clamp(in.unpack<std::int16_t>(1000),-4,4);
        dent.inward=dir(in.unpack<std::int16_t>(AngleScale));
        for (float* v:{&dent.depth,&dent.radius,&dent.scrape}) *v=std::min(3.f,in.unpack<std::uint16_t>(10000));
        dent.depth=std::min(.6f,dent.depth);
    }
    for (float& v:d.wheel) v=in.unpack<std::uint8_t>(255);
    for (float* v:{&d.powerLoss,&d.heat,&d.quiet}) *v=in.unpack<std::uint8_t>(255);
    d.priorLoss=d.powerLoss;
    d.heatEnd=in.get<std::uint8_t>()&1 ? -1.f : 1.f;
    for (auto& piece:std::span(d.loose).first<Damage::Corner>()) {
        piece.age=in.unpack<std::int16_t>(1000);
        piece.hang=clamp(in.unpack<std::int8_t>(100),-.99f,.99f);
        if (piece.age<0 || piece.age>=Damage::Loose::Life) continue;
        for (float* v:{&piece.yaw,&piece.pitch,&piece.roll}) *v=in.unpack<std::int16_t>(AngleScale);
        piece.spin=clamp(in.unpack<std::int16_t>(SpinScale),-6,6);
        piece.center=in.point(city);
        for (float* v:{&piece.velocity.x,&piece.velocity.y,&piece.velocity.z}) *v=clamp(in.unpack<std::int16_t>(SpeedScale),-60,60);
    }
    return d;
}

void write(Writer& out,const Sight::Window& w) {
    out.pack<std::uint16_t>(std::max(0.f,w.range),1);
    if (w.range<=0) return;
    out.put(w.eye.origin);
    out.pack<std::int16_t>(heading(w.eye.x.xy()),AngleScale);
    out.pack<std::int16_t>(std::asin(clamp(w.eye.x.z,-1,1)),AngleScale);
    out.pack<std::uint8_t>(w.wide,40);
    out.pack<std::uint8_t>(w.tall,40);
}

Sight::Window readWindow(Reader& in) {
    Sight::Window w;
    const float range=in.get<std::uint16_t>();
    if (range<=0) return w;
    V3 p;
    for (float* v:{&p.x,&p.y,&p.z}) *v=clamp(in.get<float>(),-MapLimit,MapLimit);
    const float yaw=in.unpack<std::int16_t>(AngleScale),pitch=in.unpack<std::int16_t>(AngleScale);
    w.eye=pose(p,yaw,pitch);
    // The lens turns on while this is on its way.
    w.wide=1.3f*in.unpack<std::uint8_t>(40);
    w.tall=1.3f*in.unpack<std::uint8_t>(40);
    w.range=range;
    return w;
}

TrafficCar* find(Traffic& traffic,int id) {
    const auto it=std::find_if(traffic.cars.begin(),traffic.cars.end(),[&](const TrafficCar& c) {return c.id==id;});
    return it==traffic.cars.end() ? nullptr : &*it;
}

// A new view can arrive before the reliable word that a driver left an event.
// Each end names the event it thinks the guest is in. Zero is free drive.
std::uint8_t streetEvent(const Game& game,int seat) {
    const Room& room=game.room;
    if (room.guest()) return game.race.active ? game.race.event : 0;
    return (room.event.racing>>seat)&1 ? room.event.id : 0;
}

// The setting that counts where this player is.
Density densityFor(const Game& game,int seat) {
    const Room& room=game.room;
    if (!streetEvent(game,seat)) return game.traffic.density;
    const bool track=!room.event.tag && game.city->courses[room.plan.course].closed();
    return track ? Density::Off : Density(room.plan.traffic);
}

// What this guest thinks a car is doing by now is told, and what it does is c. Is it time for another word?
float urgency(const Share::Told& told,const TrafficCar& c,float distance,double now) {
    const float age=float(now-told.time);
    const bool wreck=c.hold<0;
    float off=0;
    if (told.next!=(wreck ? -2 : c.next) || told.road!=c.road || told.look!=flagsOf(c)+64*c.link.driver) off=1.e3f;
    else if (!wreck) off=std::abs(float(std::remainder(c.travelMeters-told.travel,Lap)));
    else if (len2(c.velocity)>.01f || std::abs(c.yawRate)>.02f) off=len(c.p-told.p)+.3f*len(c.velocity-told.velocity)+.05f;
    const float fine=std::max(.04f,.0012f*distance);
    return off/fine+age/(distance<150 ? .5f : 1.f)+(told.again>0 ? 1.f : 0.f);
}

void sendCars(Game& game,int seat) {
    Room& room=game.room;
    Traffic& traffic=game.traffic;
    Share& to=room.street[seat];
    const float dt=float(room.time-to.sent);
    // A car that was hit can't wait, or it drives on over there and has to slide back.
    const bool hit=std::any_of(traffic.cars.begin(),traffic.cars.end(),[&](const TrafficCar& c) {
        return c.hold<0 && c.link.driver!=seat && std::any_of(to.told.begin(),to.told.end(),[&](const Share::Told& told) {
            return told.id==c.id && (told.next!=-2 || len2(c.velocity-told.velocity)>3.f*3.f);
        });
    });
    if (dt<(hit ? HitInterval : CarsInterval)-.004) return;
    to.sent=room.time;
    const V3 place=to.car.p;
    Writer out(Kind::Traffic);
    out.put(room.time);
    out.put(to.round);
    out.put(streetEvent(game,seat));
    const bool none=traffic.cars.empty();
    out.put(std::uint8_t(none));
    if (none) {
        to.told.clear();
        post(room,std::uint8_t(seat),false,std::move(out));
        return;
    }
    std::erase_if(to.told,[&](const Share::Told& told) {
        const TrafficCar* c=find(traffic,told.id);
        return !c || len2(c->p-place)>(Reach+60)*(Reach+60);
    });
    struct Due { float rank; const TrafficCar* car; std::size_t told; };
    std::array<Due,Traffic::Crowd> due;
    std::size_t count=0;
    for (const TrafficCar& c:traffic.cars) {
        const float distance=len(c.p-place);
        const auto known=std::find_if(to.told.begin(),to.told.end(),[&](const auto& told) {return told.id==c.id;});
        if (known==to.told.end()) {
            if (distance>Reach) continue;
            to.told.push_back({.id=c.id,.time=-1});
            due[count++]={1.e6f-distance,&c,to.told.size()-1};
            continue;
        }
        if (known->time<0) {
            due[count++]={1.e6f-distance,&c,std::size_t(known-to.told.begin())};
            continue;
        }
        // As NSTraffic.cpp carries it on over there.
        const float next=std::max(0.f,known->speed+known->pull*dt*(room.time-known->time<1 ? 1.f : 0.f));
        known->travel+=.5f*(known->speed+next)*dt;
        known->speed=next;
        known->p+=known->velocity*dt;
        const float rank=urgency(*known,c,distance,room.time);
        if (rank>=1) due[count++]={rank/(1+.01f*distance),&c,std::size_t(known-to.told.begin())};
    }
    std::sort(due.begin(),due.begin()+count,[](const Due& a,const Due& b) {return a.rank>b.rank;});
    for (std::size_t i=0;i<count && out.bytes.size()+27<=Budget;++i) {
        const TrafficCar& c=*due[i].car;
        write(out,c,*game.city);
        Share::Told& told=to.told[due[i].told];
        const bool repeat=told.time>=0 && told.again>0;
        told={c.id,c.road,c.hold<0 ? -2 : c.next,flagsOf(c)+64*c.link.driver,repeat ? told.again-1 : 1,told.dents,
              room.time,c.travelMeters,c.speed,c.pull,c.p,c.velocity};
    }
    post(room,std::uint8_t(seat),false,std::move(out));
}

// To everyone, the damage of the cars this Mac drives. It is for the eye, their own Mac feels it.
void sendWrecks(Game& game) {
    Room& room=game.room;
    const Race& race=game.race;
    const auto wreck=[&](int entrant) -> const Damage* {
        if (entrant==room.self) return &game.player.damage;
        const auto& r=race.rivals[room.slot(entrant)];
        return race.event && r.here && !r.remote() && room.event.lead==room.self ? &r.car.damage : nullptr;
    };
    const double since=room.time-room.wrecked;
    // A quick second crash must not hide the repair between two fires.
    const bool repaired=room.wrecks[room.self] && !game.player.damage.revision;
    if (since<DentsInterval && !repaired) return;
    // Now and then all of it goes out again, for whoever has just joined.
    const bool all=since>8;
    std::uint8_t count=0;
    Writer list(Kind::Dents);
    for (int entrant=0;entrant<Race::Field;++entrant) if (const Damage* d=wreck(entrant)) {
        auto& told=room.wrecks[entrant];
        if (!all && (told==d->revision || (d->revision && d->quiet<.05f && since<.5))) continue;
        told=d->revision;
        list.put(std::uint8_t(entrant));
        write(list,*d);
        ++count;
    }
    if (!count) return;
    room.wrecked=room.time;
    Writer out(Kind::Dents);
    out.put(count);
    out.bytes.insert(out.bytes.end(),list.bytes.begin()+1,list.bytes.end());
    post(room,Room::Everyone,true,std::move(out));
}

// Those of a friend, and from the lead of an event those of its computer drivers.
void hearWrecks(Game& game,int seat,Reader& in,int count) {
    Room& room=game.room;
    Race& race=game.race;
    for (;count>0;--count) {
        const int entrant=in.below(Race::Field);
        const Damage told=readDamage(in,*game.city);
        if (!in.good) return;
        if (entrant==room.self || (entrant!=seat && (!race.event || seat!=room.event.lead))) continue;
        auto& r=race.rivals[room.slot(entrant)];
        if (!r.remote() || (r.driver==Race::Rival::Driver::Friend)!=(entrant==seat)) continue;
        // A friend's reliable repair may arrive before their next visible pose.
        if (!r.here && (entrant!=seat || told.revision)) continue;
        r.car.damage.follow(told,spec(r.car.model),r.car.body(),r.car.velocity);
    }
}

// To the host from whoever ran into the car, and from the host to every guest near it.
void sendDents(Game& game,int seat) {
    Room& room=game.room;
    Share& to=room.street[seat];
    if (room.time-to.dented<DentsInterval) return;
    Writer out(Kind::Dents);
    out.put(std::uint8_t(0));
    out.put(room.time);
    out.put(room.guest() ? room.street[0].round : to.round);
    out.put(streetEvent(game,seat));
    const auto empty=out.bytes.size();
    for (const TrafficCar& c:game.traffic.cars) {
        if (room.guest() && c.link.driver!=room.self) continue;
        const auto told=std::find_if(to.told.begin(),to.told.end(),[&](const auto& t) {return t.id==c.id;});
        if (told==to.told.end() || told->dents==c.damage.revision || out.bytes.size()>8000 || c.link.driver==seat) continue;
        // Once the bumpers have parted, or while they grind on.
        if (c.damage.revision && c.damage.quiet<.08f && room.time-to.dented<4*DentsInterval) continue;
        told->dents=c.damage.revision;
        write(out,c,*game.city);
        write(out,c.damage);
    }
    if (out.bytes.size()==empty) return;
    to.dented=room.time;
    post(room,std::uint8_t(seat),true,std::move(out));
}

bool driving(const TrafficCar& c,const Traffic& traffic) {
    return c.link.driver==traffic.seat && c.id>0 && c.hold<0 &&
           (traffic.clock-c.link.struck<.5 || (traffic.clock-c.link.struck<12 && (len2(c.velocity)>.0025f || std::abs(c.yawRate)>.01f)));
}

// A guest's lens and the cars they ran into.
void sendView(Game& game) {
    Room& room=game.room;
    Traffic& traffic=game.traffic;
    Share& to=room.street[0];
    const bool wrecks=std::any_of(traffic.cars.begin(),traffic.cars.end(),[&](const TrafficCar& c) {return driving(c,traffic);});
    if (room.time-to.sent<(wrecks ? WreckInterval : ViewInterval)-.004) return;
    to.sent=room.time;
    Writer out(Kind::Traffic);
    out.put(room.time);
    out.put(to.round);
    out.put(streetEvent(game,0));
    write(out,traffic.sight.lens);
    write(out,traffic.sight.mirror);
    std::erase_if(to.told,[&](const Share::Told& told) {const TrafficCar* c=find(traffic,told.id); return !c || c->link.driver!=room.self;});
    for (const TrafficCar& c:traffic.cars) {
        if (!driving(c,traffic) || out.bytes.size()>1000) continue;
        write(out,c,*game.city);
        out.pack<std::uint8_t>(float(room.time-c.link.struck),100);
        if (std::none_of(to.told.begin(),to.told.end(),[&](const auto& told) {return told.id==c.id;})) to.told.push_back({.id=c.id});
    }
    post(room,0,false,std::move(out));
}

// May this guest have run into the car? Whoever hit it last drives it.
bool believable(Game& game,int seat,const TrafficCar& state,double struck) {
    const TrafficCar* c=find(game.traffic,state.id);
    if (!c || state.hold>=0 || len2(state.p-c->p)>HitRange*HitRange || len2(state.p-game.room.seen[seat].p)>Reach*Reach) return false;
    return c->link.driver==seat || struck>c->link.struck+.1;
}

} // namespace

void hearStreet(Game& game,int seat,Reader& in) {
    Room& room=game.room;
    Traffic& traffic=game.traffic;
    Share& from=room.street[seat];
    const double stamp=in.get<double>();
    const std::uint8_t round=in.get<std::uint8_t>();
    if (in.get<std::uint8_t>()!=streetEvent(game,seat)) return;
    if (!in.good || stamp>room.time+.5 || stamp<room.time-StreetAge) return;
    if (room.guest()) {
        if (round!=from.round) return; // From before this street was emptied.
        if (in.get<std::uint8_t>()) std::erase_if(traffic.cars,[&](const TrafficCar& c) {return c.id>0 && c.link.time<stamp;});
        while (in.good && !in.bytes.empty()) {
            const TrafficCar c=read(in,*game.city);
            if (in.good) traffic.hear(*game.city,c,stamp);
        }
        return;
    }
    if (stamp<=from.heard) return;
    from.heard=stamp;
    const bool emptied=round!=from.round;
    if (emptied) {
        from.round=round;
        from.told.clear();
    }
    const Sight::Window lens=readWindow(in),mirror=readWindow(in);
    if (!in.good) return;
    from.sight={lens,mirror};
    if (emptied) for (const Traffic::Guest& g:traffic.guests)
        if (g.car==&from.car && g.course) traffic.clearJam(*g.course,game.player,*g.car);
    while (in.good && !in.bytes.empty()) {
        TrafficCar c=read(in,*game.city);
        const double struck=stamp-in.unpack<std::uint8_t>(100);
        if (!in.good) return;
        if (!believable(game,seat,c,struck)) continue;
        c.link.driver=seat;
        c.link.struck=struck;
        traffic.hear(*game.city,c,stamp);
    }
}

void hearDents(Game& game,int seat,Reader& in) {
    Room& room=game.room;
    if (const int count=in.get<std::uint8_t>()) {
        hearWrecks(game,seat,in,count);
        return;
    }
    if (room.guest() && seat!=0) return;
    const double stamp=in.get<double>();
    const std::uint8_t round=in.get<std::uint8_t>();
    if (in.get<std::uint8_t>()!=streetEvent(game,seat)) return;
    if (!in.good || stamp>room.time+.5 || (room.guest() && round!=room.street[0].round)) return;
    while (in.good && !in.bytes.empty()) {
        TrafficCar state=read(in,*game.city);
        const Damage damage=readDamage(in,*game.city);
        if (!in.good) return;
        TrafficCar* c=find(game.traffic,state.id);
        if (!room.guest()) {
            // Only for a car they drive, or did a moment ago.
            if (!c || len2(state.p-c->p)>HitRange*HitRange || (c->link.driver!=seat && c->link.struck>stamp)) continue;
            if (damage.heat>0 || damage.exploded() || c->damage.heat>0 || c->damage.exploded()) {
                const auto& seen=room.seen[seat];
                if (state.link.driver!=seat || state.hold>=0 || round!=room.street[seat].round || game.apart(seat) ||
                    stamp<room.time-StreetAge || seen.time<0 || seen.time<room.time-StreetAge || room.ping[seat]==Room::Silent) continue;
                // Damage can arrive before the skid that hands this car to the guest.
                if (c->link.driver!=seat && (c->link.driver!=0 || damage.exploded() || len2(c->p-seen.p)>HitRange*HitRange)) continue;
            }
        } else if (c && c->link.driver==room.self) continue;
        if (!c) {
            game.traffic.hear(*game.city,state,stamp);
            if (!(c=find(game.traffic,state.id))) continue;
        }
        c->damage.follow(damage,c->chassis(),pose(c->p,c->yaw,c->pitch),c->velocity);
        if (!room.guest()) for (auto& told:room.street[seat].told) if (told.id==c->id) told.dents=c->damage.revision;
    }
}

void sendStreet(Game& game) {
    Room& room=game.room;
    sendWrecks(game);
    if (room.guest()) {
        if (!game.race.company) return; // Their own race has its own street cars.
        sendView(game);
        sendDents(game,0);
        return;
    }
    for (int seat=0;seat<Room::Seats;++seat) {
        if (seat==room.self || !room.member(seat) || room.street[seat].heard<0 || room.street[seat].car.road<0 || game.apart(seat)) continue;
        const int street=game.streetOf(seat);
        game.swapStreet(street);
        sendCars(game,seat);
        sendDents(game,seat);
        game.swapStreet(street);
    }
}

int Game::streetOf(int seat) const {
    if (!room.together() || room.guest()) return 0;
    if (seat==room.self && race.active && (!race.event || race.event!=room.event.id)) return 2;
    return streetEvent(*this,seat)!=0;
}

bool Game::fillStreet(int which) {
    traffic.guests.clear();
    bool used=which==myStreet;
    for (int seat=0;seat<Room::Seats;++seat) {
        if (seat==room.self || !room.member(seat)) continue;
        const Room::Seen& last=room.seen[seat];
        Room::Street& street=room.street[seat];
        const bool here=streetOf(seat)==which;
        if (last.time<0 || last.event!=streetEvent(*this,seat)) continue;
        if (which && here && street.heard<0 && room.time-room.started<1) {
            // Nothing may turn up before it is known where they look.
            traffic.guests.clear();
            return false;
        }
        // Whoever races is seen on the open road, but not the other way round.
        if (street.heard<0 || (!here && (which || street.car.road<0))) continue;
        // A race of their own has its own street cars. The ones here only look out for them.
        const bool away=!here || apart(seat);
        used|=!away;
        Vehicle& car=street.car;
        const V3 p=last.p+last.velocity*clamp(float(room.time-last.time),0,.5f);
        if (here) {
            const bool joined=car.road<0;
            if (away) street.sight={};
            // A late hunter can switch streets without moving or changing cars.
            const bool entered=!away && std::exchange(street.in,last.event)!=last.event;
            street.fresh|=away || entered;
            if (last.cuts!=street.cuts || joined || entered) {
                if (!away) traffic.clearAt(p,10.f);
                street.fresh|=len2(p-car.p)>150.f*150.f;
                street.cuts=last.cuts;
                if (!joined) street.sight={}; // They look at another place now.
            }
        }
        car.model=Model(last.model);
        car.p=p;
        car.velocity=last.velocity;
        car.yaw=last.yaw;
        car.road=city->sample(p,car.road).road;
        const Density density=away ? Density::Off : densityFor(*this,seat);
        const bool inEvent=streetEvent(*this,seat)!=0;
        traffic.guests.push_back({&car,away ? Sight{} : street.sight,density,trafficTarget(*city,car,density,inEvent),!away && std::exchange(street.fresh,false),
                                  here && inEvent && !room.event.tag ? &city->courses[room.plan.course] : nullptr,room.plan.barricades});
    }
    if (!used) {
        traffic.cars.clear();
        traffic.broken.clear();
    }
    return used;
}

void Game::swapStreet(int which) {
    if (which==myStreet) return;
    std::swap(traffic,otherStreets[which]);
    std::swap(traffic.nextId,otherStreets[which].nextId); // Every car keeps a number of its own.
    std::swap(traffic.density,otherStreets[which].density);
}

void Game::clearStreet(bool late) {
    if (const int to=streetOf(room.self); to!=myStreet) {
        otherStreets[myStreet].cars=std::move(traffic.cars);
        traffic.cars=std::exchange(otherStreets[to],{}).cars;
        myStreet=to;
    }
    traffic.populateNearby=true;
    traffic.decisionClock=0;
    if (room.guest()) ++room.street[0].round;
    std::erase_if(traffic.cars,[&](const TrafficCar& c) {
        // Friends who stay where they are keep theirs.
        if (room.together() && !room.guest()) for (int seat=0;seat<Room::Seats;++seat) {
            if (seat==room.self || !room.member(seat) || streetOf(seat)!=myStreet || (race.event && !late && ((room.event.racing>>seat)&1))) continue;
            const Vehicle& car=room.street[seat].car;
            if (car.road>=0 && len2(car.p-c.p)<Traffic::Horizon*Traffic::Horizon) return false;
        }
        return true;
    });
}

} // namespace night
