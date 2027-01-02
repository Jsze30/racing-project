#include "NSAircraft.h"
#include "NSOutboard.h"

namespace night {

// Until its builder is done a boat is a plain hull with a house, made to its row in the table.
void plainBoat(Watercraft& out,const Hull& h,Mat paint) {
    Geo g{out.body};
    const float half=h.halfBeam,rail=std::max(.35f,std::min(.35f*h.height,.11f*(h.bow+h.stern)));
    const std::array<Rib,4> ribs{{{-h.stern,.80f*half,.92f*half,rail},{0,.90f*half,half,rail},{.6f*h.bow,.55f*half,.78f*half,1.1f*rail},{h.bow,.04f,.06f,1.3f*rail}}};
    hull(g,ribs,-std::min(h.draft,.6f*half),paint,{0xb08a62,.62f},4);
    g.box({-.1f*h.stern,0,1.25f*rail},{.5f*h.stern,1.1f*half,.7f*rail},glass(0x20404f));
}

RGB boatColor(Vessel vessel,int livery) {
    // Each in the color it is known for, then in four that suit them all.
    constexpr std::array<RGB,BoatCount> own{
        0x2f9e4f,0xf05a28,0x3a3f45,0x16508c,0xdfe6ea, 0xc9252d,0xf2b21c,0xd32027,0x19c3c7,
        0x6e2f16,0x2a3a35,0xeceeec, 0xc8102e,0xf1f0ea, 0x4d5a34,0x1c4f8f,0x1f6f78,0x923a2d,
        0xd9592a,0x1b3f7a,0x5a636b,0xe06a1f,0x23282d, 0xff5a1f,0x14181d,0xdfe7ee};
    constexpr std::array<RGB,LiveryCount-1> shared{0xe9ebe8,0x1b2430,0xb3261f,0x145c86};
    const RGB known=own[std::size_t(vessel)];
    if (livery<=0 || livery>=LiveryCount) return known;
    // Gold stands in for the one that comes too close to its own.
    const RGB other=shared[std::size_t(livery-1)];
    int apart=0;
    for (int shift:{0,8,16}) apart+=std::abs(int(known>>shift&255)-int(other>>shift&255));
    return apart<80 ? 0xe3a018 : other;
}

Watercraft watercraft(Vessel vessel,int livery,int detail) {
    // In the order of Vessel.
    constexpr std::array<void(*)(Watercraft&,Mat,int),BoatCount> builders{
        rxpX,midge,zodiac,masterCraft,whaler,cigarette,mystic,hydroplane,selkie,riva,wally,sableStar,ac75,spindrift,airboat,damen,rimehook,cormorant,response,constable,elco,griffon,nocturne,ember,gondola,ion};
    Watercraft out;
    builders[std::size_t(vessel)](out,lacquer(boatColor(vessel,livery)),detail);
    return out;
}

Frame partFrame(const Watercraft::Part& part,const Boat& boat,double time,bool helm) {
    using enum Watercraft::Moves;
    switch (part.how) {
        case Rudder: return pose(part.pivot,-radians(35)*boat.rudder);
        case Outboard: return pose(part.pivot,-radians(30)*boat.rudder);
        case Screw: case Fan: {
            const Frame spin=pose(part.steers ? part.pivot-part.hinge : part.pivot,0,0,part.side<0 ? -boat.shaft : boat.shaft);
            return part.steers ? pose(part.hinge,-radians(30)*boat.rudder).compose(spin) : spin;
        }
        case Radar: return pose(part.pivot,float(std::fmod(time*2.6,double(Tau))));
        case Foil: case Crew: case CrewBody: return pose(part.pivot,0);
        case Boom: return pose(part.pivot,-boat.boom);
        case Wheel:
            // A round rim slides through the gloves. A cut yoke or bar must stay in the palms.
            if (helm && (boat.vessel==Vessel::Selkie || boat.vessel==Vessel::Ion || boat.vessel==Vessel::Gondola))
                return pose(part.pivot,0);
            return pose(part.pivot,0,0,2.4f*boat.rudder);
    }
    return pose(part.pivot,0);
}

void boatLights(Mesh& out,std::vector<Lamp>& lamps,const Boat& boat,const Frame& eye,double time,float dark) {
    const Hull& h=hullOf(boat.vessel);
    const Frame body=boat.frame();
    if ((boat.vessel==Vessel::RXPX || boat.vessel==Vessel::Midge) && len2(eye.origin-body.point(h.eye))<16.f) {
        const auto mph=std::to_string(std::lround(len(boat.velocity.xy())*(3600.f/MetersPerMile)));
        if (boat.vessel==Vessel::RXPX) rxpXDisplay({out,body},boat,mph);
        else midgeDisplay({out,body},boat,mph);
    }
    const float length=h.bow+h.stern,rail=std::max(.35f,std::min(.35f*h.height,.11f*length));
    if (dark>.05f) {
        // Enough light ahead to read the next wave.
        const float reach=55+3.2f*length;
        lamps.push_back({body.point({.8f*h.bow,0,rail+.5f}),0xf3f6ff,std::min(reach,170.f),(5200+190*length)*dark,unit(body.x-(.10f+.0012f*length)*body.z),30});
    }
    if (boat.vessel==Vessel::Constable || boat.vessel==Vessel::Response) for (float side:{-1.f,1.f}) {
        const float flash=std::max(blink(time+(side<0 ? 0 : .35),.7),blink(time+(side<0 ? .12 : .47),.7));
        if (flash<.02f) continue;
        const V3 p=boat.vessel==Vessel::Constable ? V3{0,side*.50f,2.77f} : V3{-1.22f,side*.36f,5.38f};
        Glare{out,body,eye.origin}(p,.10f,.0012f,0x2f6bff,12*flash);
        lamps.push_back({body.point(p+Up*.3f),0x2f6bff,16,900*flash});
    }
    // Nitro burns out of the transom just above the water, or straight out of the fans.
    if (boat.boost>.02f) {
        const bool aloft=h.drive==Drive::Air || h.drive==Drive::Ion;
        const V3 tail=aloft ? h.screw : V3{std::min(h.screw.x,-h.stern),h.screw.y,std::max(.20f+.02f*length,h.screw.z)};
        const float bore=std::min(.055f+.014f*length,.70f);
        for (float side:{-1.f,1.f}) if (side>0 || tail.y>0)
            nitroStream(out,{body.point({tail.x,side*tail.y,tail.z}),body.x,body.y,body.z},{bore,bore},eye,smooth(0,1,boat.boost),time);
        lamps.push_back({body.point({tail.x-.1f*length,0,tail.z+.2f}),0x49c8ff,8+.8f*length,(1500+240*length)*boat.boost});
    }
}

} // namespace night
