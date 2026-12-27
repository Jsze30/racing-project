#include "NSGame.h"

namespace night {

std::string flightRadioBrake(const Game& game) {
    if (!game.filtered.stick) return {};
    if (game.transmitter.flightBrake()) return game.transmitter.automatic ? "SE" : "Handbrake switch";
    const auto brake=game.keys.forFlight().name(Action::Next,Keys::Keyboard,Keys::Road);
    return std::string(brake)+" on keyboard";
}

namespace {
constexpr RGB FlightInk=0x0d1219, FlightWhite=0xf8fbff, FlightSilver=0xccd4de;
constexpr RGB FlightMint=0x8cf4ec, FlightAmber=0xffb567, FlightRed=0xff856e;
constexpr V2 Instruments{300,154};

std::string airspeed(float speed) {
    return std::to_string(std::lround(speed*(3600.f/MetersPerMile)));
}

// World yaw starts at east. The compass starts at north and runs clockwise.
std::string bearing(float yaw) {
    const int angle=(int(std::lround(degrees(wrapAngle(yaw))))+450)%360;
    return std::to_string(1000+angle).substr(1);
}

void compass(Canvas& c,V2 top,float yaw) {
    c.glass(top-V2{154,0},{308,48},16,.68f);
    constexpr std::string_view marks[]{"N","030","060","E","120","150","S","210","240","W","300","330"};
    const float angle=degrees(wrapAngle(yaw))+90;
    const int first=int(std::floor(angle/10))-5;
    for (int i=first;i<=first+11;++i) {
        const float x=(10*i-angle)*2.8f;
        const float fade=smooth(140,119,std::abs(x))*smooth(35,51,std::abs(x));
        if (fade<=0) continue;
        const V2 tick=top+V2{x,35};
        c.line(tick,tick-V2{0,i%3==0 ? 9.f : 5.f},1.5f,FlightSilver,fade);
        if (i%3==0) c.text(tick-V2{0,27},marks[(i/3+12)%12],15,FlightSilver,Align::Center,fade,Typeface::Emphasis);
    }
    c.text(top+V2{0,4},bearing(yaw),26,FlightWhite,Align::Center,1,Typeface::Display);
    c.tri(top+V2{0,32},top+V2{-5,39},top+V2{5,39},FlightMint);
}

// Like the map, straight up is ahead of the aircraft, even in a bank.
void courseArrow(Canvas& c,V2 at,V2 to,float yaw,RGB color) {
    const V2 way=rotate(unit(to,dir(yaw)),-yaw-Pi*.5f), side=right(way);
    const V2 tip=at+way*8, base=at-way*6;
    c.line(base-side*8,tip,3,color);
    c.line(base+side*8,tip,3,color);
}

void flightPath(Canvas& c,const Lens& lens,const Airfield::Flight& plane) {
    // Project the direction of travel at infinity, independent of the chase camera's offset.
    const Frame eye=pose(lens.p,lens.yaw,lens.pitch,lens.roll);
    const float depth=dot(plane.velocity,eye.x);
    if (depth<=0) return;
    const float scale=.5f*c.width/(std::tan(.5f*radians(lens.fov))*std::max(1.25f,c.width/c.height));
    const V2 offset=V2{dot(plane.velocity,eye.y),-dot(plane.velocity,eye.z)}*(scale/depth);
    const V2 at=V2{c.width,c.height}*.5f+offset;
    if (std::abs(offset.x)>.45f*c.width || at.y<.05f*c.height || at.y>.95f*c.height-Instruments.y-24) return;
    // In a steep dive or a look around, let the cue leave the view rather than pinning it to a pane.
    for (const Draw& item:c.items) if (item.kind==Glyph::Glass) {
        const V2 p=at-item.a;
        if (p.x>-24 && p.y>-24 && p.x<item.b.x+24 && p.y<item.b.y+24) return;
    }
    const V3 wing=plane.frame().y;
    const V2 side=unit(V2{dot(wing,eye.y),-dot(wing,eye.z)},{1,0});
    const auto stroke=[&](float width,RGB color,float alpha) {
        V2 prev{7,0};
        for (int i=1;i<=16;++i) {
            const V2 next=dir(Tau*i/16)*7;
            c.line(at+prev,at+next,width,color,alpha);
            prev=next;
        }
        for (float sign:{-1.f,1.f}) c.line(at+side*(7*sign),at+side*(21*sign),width,color,alpha);
        c.line(at-right(side)*7,at-right(side)*15,width,color,alpha);
    };
    stroke(4,FlightInk,.75f);
    stroke(2,FlightMint,1);
}

V2 runwayCourse(const Airfield::Flight& plane) {
    const auto& strips=skyport::Runways;
    const auto& runway=*std::min_element(strips.begin(),strips.end(),[&](const auto& a,const auto& b) {
        return std::abs(a.a.y-plane.p.y)<std::abs(b.a.y-plane.p.y);
    });
    V2 to=(runway.a+runway.b)*.5f-plane.p.xy();
    // Once lined up over the strip, keep looking down the centre line past its midpoint.
    const float east=std::cos(plane.yaw);
    if (std::abs(to.y)<skyport::Runway::width && std::abs(east)>.9f && plane.p.x>runway.a.x && plane.p.x<runway.b.x)
        to.x=(east>0 ? runway.b.x : runway.a.x)-plane.p.x;
    return to;
}

void instruments(Canvas& c,V2 at,const Airfield::Flight& plane,const Airfield::Pilot& pilot,bool returning) {
    c.glass(at,Instruments,21,.68f);
    c.text(at+V2{74,7},airspeed(plane.speed),46,FlightWhite,Align::Center,1,Typeface::Display);
    c.text(at+V2{220,7},std::to_string(std::lround(plane.p.z/MetersPerFoot)),46,FlightWhite,Align::Center,1,Typeface::Display);
    c.text(at+V2{74,53},"Speed (mph)",16,FlightSilver,Align::Center,1,Typeface::Emphasis);
    c.text(at+V2{220,53},"Altitude (ft)",16,FlightSilver,Align::Center,1,Typeface::Emphasis);
    const float thrust=sat(pilot.plane.power);
    c.text(at+V2{18,83},"Thrust",17,FlightWhite,Align::Left,1,Typeface::Emphasis);
    c.rect(at+V2{83,90},{145,5},FlightSilver,.26f,2);
    c.rect(at+V2{83,90},{145*thrust,5},FlightMint,1,2);
    c.text(at+V2{282,83},std::to_string(std::lround(thrust*100))+"%",17,FlightMint,Align::Right,1,Typeface::Emphasis);
    c.line(at+V2{18,112},at+V2{282,112},1,FlightSilver,.24f);
    const bool moving=plane.stow>.01f && plane.stow<.99f;
    const auto gear=moving ? "Gear moving" : plane.stow<.5f ? "Gear down" : "Gear up";
    c.text(at+V2{18,122},gear,16,moving ? FlightAmber : FlightSilver,Align::Left,1,Typeface::Emphasis);
    if (pilot.grounded) {
        if (returning) return;
        const auto speed=airspeed(skyport::airframe(plane.craft).rotate);
        c.text(at+V2{282,122},"Takeoff  "+speed+" mph",16,FlightMint,Align::Right,1,Typeface::Emphasis);
    } else {
        const V2 to=runwayCourse(plane);
        courseArrow(c,at+V2{161,130},to,plane.yaw,FlightMint);
        c.text(at+V2{282,122},"Runway  "+bearing(heading(to)),16,FlightMint,Align::Right,1,Typeface::Emphasis);
    }
}

void flightMessage(Canvas& c,V2 top,std::string_view message,RGB color) {
    const float half=keyWidth(message,19)*.5f+20;
    c.glass(top-V2{half,0},{half*2,44},14,.84f);
    c.text(top+V2{0,12},message,19,color,Align::Center,1,Typeface::Emphasis);
}

void groundTips(Canvas& c,const Game& game,V2 top,bool atHangar,bool returning) {
    const auto& pilot=game.pilot;
    const auto& plane=pilot.plane;
    const bool radio=game.filtered.stick;
    const bool phone=!radio && game.filtered.tilt && game.phone.phase==Phone::Paired;
    const auto key=[&](Action action) {return std::string(game.key(action,Keys::Road));};
    if (returning) {
        if (!atHangar) flightMessage(c,top,"Stop in the Hangar 3 circle",FlightWhite);
        else if (phone) flightMessage(c,top,"Tap Garage",FlightMint);
        else {
            auto garage=key(Action::Garage);
            const auto select=game.key(Action::Confirm,Keys::Menu);
            if (!select.empty() && select!=garage) garage+=" / "+std::string(select);
            flightMessage(c,top,garage+"  Garage",FlightMint);
        }
        return;
    }
    if (plane.stage!=Airfield::Stage::LineUp) return;
    const bool taxi=skyport::taxiing(plane.p.xy());
    const auto thrust=radio ? "Raise the left stick" : phone ? "Hold Gas" : "Hold "+key(Action::Prev);
    if (!taxi && plane.speed>=skyport::airframe(plane.craft).rotate) {
        if (pilot.brake>0) return;
        const auto pull=radio ? "Pull the right stick back" : phone ? "Hold Nitro" :
                        game.gamepad ? thrust+" and pull the left stick back" : thrust+" + "+key(Action::Nitro);
        flightMessage(c,top,pull+" to take off",FlightMint);
        return;
    }
    std::string first=thrust+(taxi ? " to taxi straight out" : " for thrust"),second;
    if (phone) {
        first+="      Brake  Slow down      Tilt or slide  Steer / roll";
        second="Nitro  Pitch up at full thrust      Handbrake  Pitch down      Q / E on keyboard  Yaw";
    } else if (radio || game.gamepad) {
        if (radio) {
            first+="      "+flightRadioBrake(game)+"  Brake";
            second="Left stick  Yaw      Right stick";
        } else {
            const auto padKey=[&](std::string_view button) {return std::string(Keys::name(button,game.playstation));};
            first+="      "+key(Action::Next)+" / "+padKey("Gamepad_FaceButton_Bottom")+
                   "  Brake      "+padKey("Gamepad_LeftShoulder")+" / "+padKey("Gamepad_RightShoulder")+"  Yaw";
            second="Left stick";
        }
        second+="  Steer / roll      Pull back  Pitch up      Push forward  Pitch down";
    } else {
        first+="      "+key(Action::Next)+" arrow  Brake";
        second=key(Action::Nitro)+" / "+key(Action::Handbrake)+"  Pitch up / down      Q / E  Yaw      "+
               key(Action::Left)+" / "+key(Action::Right)+"  Steer / roll";
    }
    if (atHangar && !phone) first+="      "+key(Action::Garage)+"  Garage";
    const float units=std::max(keyWidth(first,1),keyWidth(second,1));
    const float size=std::min(17.f,(.9f*c.width-36)/units);
    const V2 extent{units*size+36,62};
    c.glass(top-V2{extent.x*.5f,0},extent,16,.84f);
    c.text(top+V2{0,9},first,size,FlightWhite,Align::Center,1,Typeface::Emphasis);
    c.text(top+V2{0,34},second,size,FlightSilver,Align::Center,1,Typeface::Emphasis);
}

bool flightWarning(Canvas& c,V2 top,const Airfield::Pilot& pilot,const Airfield::Flight& plane) {
    using Pilot=Airfield::Pilot;
    const bool crash=pilot.impact>0;
    const V2 toCity=Pilot::Center-plane.p.xy();
    const V2 travel=plane.velocity.xy();
    // Allow for the pilot's reaction and the roll into a coordinated turn.
    // A circular boundary also curves in on the outside wing. Check which
    // turn circle fits, even on a shallow crossing at maximum speed.
    const float radius=len2(travel)/(Gravity*std::tan(Pilot::MaxBank));
    const V2 ahead=travel*2.35f-toCity, offset=right(unit(travel))*radius;
    const float extent=std::min(len(ahead+offset),len(ahead-offset))+radius;
    const bool nearEdge=dot(toCity,travel)<0 && extent>=Pilot::Radius;
    const bool nearTop=plane.climb>0 && plane.p.z+plane.climb*(1.5f+plane.climb/(8*Gravity))>=Pilot::Ceiling;
    const bool high=plane.p.z>Pilot::Ceiling;
    const bool outside=pilot.outside>0 || pilot.beyond();
    if (!crash && outside) {
        const float left=std::max(0.f,Pilot::Grace-pilot.outside);
        const int ticks=int(std::ceil(left*10));
        const auto time=std::to_string(ticks/10)+"."+std::to_string(ticks%10)+" s";
        const RGB color=left<=2 ? FlightRed : FlightAmber;
        c.glass(top-V2{132,0},{264,54},16,.84f);
        if (!high) courseArrow(c,top+V2{-104,25},toCity,plane.yaw,color);
        c.text(top+V2{high ? -111.f : -80.f,12},high ? "DESCEND" : "TURN BACK",23,color,Align::Left,1,Typeface::Display);
        c.text(top+V2{112,12},time,23,FlightWhite,Align::Right,1,Typeface::Display);
        c.rect(top+V2{-112,43},{224*left/Pilot::Grace,3},color);
        top.y+=62;
    } else if (!crash && (nearEdge || nearTop)) {
        c.glass(top-V2{113,0},{226,42},14,.72f);
        if (!nearTop) courseArrow(c,top+V2{-89,21},toCity,plane.yaw,FlightAmber);
        c.text(top+V2{nearTop ? 0.f : 12.f,10},nearTop ? "Approaching ceiling" : "Turn toward the city",
               18,FlightAmber,Align::Center,1,Typeface::Emphasis);
        top.y+=50;
    }
    if (!crash && !pilot.stall && !pilot.bankLimited) return outside || nearEdge || nearTop;
    const auto message=crash ? "CRASH   Resetting" : pilot.stall ? "STALL   Lower nose" : "Level wings";
    flightMessage(c,top,message,FlightAmber);
    return true;
}
} // namespace

void flightHud(Canvas& c,const Game& game) {
    const auto& pilot=game.pilot;
    const auto plane=game.visiblePlane();
    const bool atHangar=game.nearbyGarage()==HangarPad;
    if (atHangar) c.offer(Action::Garage,-1,"Garage",{},true);
    const V2 top{c.width*.5f,c.height*.05f};
    const bool show=game.hud && pilot.impact<=0;
    // Share the space below the compass so the runway and cockpit stay clear.
    const V2 message=top+V2{0,show ? 58.f : 0.f};
    const bool warning=flightWarning(c,message,pilot,plane);
    if (!show) return;
    compass(c,top,plane.yaw);
    const V2 panel=V2{c.width,c.height}*.95f-Instruments;
    const bool returning=pilot.grounded && !game.departingHangar &&
                         (atHangar || skyport::returningToHangar(pilot.plane.p.xy(),pilot.plane.yaw));
    instruments(c,panel,plane,pilot,returning);
    if (!pilot.grounded) flightPath(c,game.camera(),plane);
    else if (!warning && game.noticeTime<=0 && game.resetTime<=0) groundTips(c,game,message,atHangar,returning);
}
} // namespace night
