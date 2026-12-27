#include "NSGame.h"

namespace night {

std::string flightRadioBrake(const Game& game) {
    if (!game.filtered.stick) return {};
    if (game.transmitter.flightBrake()) return game.transmitter.automatic ? "SE" : "Handbrake switch";
    const auto brake=game.keys.forFlight().name(Action::Next,Keys::Keyboard,Keys::Road);
    return std::string(brake)+" on keyboard";
}

bool onPhone(const Game& game) {return !game.filtered.stick && game.filtered.tilt && game.phone.phase==Phone::Paired;}

// A line at the top of the view, for planes and boats.
void craftMessage(Canvas& c,V2 top,std::string_view message,RGB color) {
    const float size=std::min(19.f,(.9f*c.width-40)/keyWidth(message,1));
    const float half=keyWidth(message,size)*.5f+20;
    c.glass(top-V2{half,0},{half*2,44},14,.84f);
    c.text(top+V2{0,21.5f-.5f*size},message,size,color,Align::Center,1,Typeface::Emphasis);
}

// How to open the garage from the large pad.
std::string garageHint(const Game& game) {
    if (onPhone(game)) return "Tap Garage";
    std::string keys(game.key(Action::Garage,Keys::Road));
    const auto select=game.key(Action::Confirm,Keys::Menu);
    if (!select.empty() && select!=keys) keys+=(keys.empty() ? "" : " / ")+std::string(select);
    return keys+"  Garage";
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

// Lands where it likes, so the way home leads to its own pad.
bool needsNoRunway(skyport::Craft craft) {return skyport::airframe(craft).hover;}

V2 homeCourse(const Airfield::Flight& plane) {
    if (needsNoRunway(plane.craft)) return skyport::PlanePad.p.xy()-plane.p.xy();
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
        const auto takeoff=needsNoRunway(plane.craft) ? "Vertical takeoff" : "Takeoff  "+airspeed(skyport::airframe(plane.craft).rotate)+" mph";
        c.text(at+V2{282,122},takeoff,16,FlightMint,Align::Right,1,Typeface::Emphasis);
    } else {
        const V2 to=homeCourse(plane);
        const auto course=(needsNoRunway(plane.craft) ? "Pad  " : "Runway  ")+bearing(heading(to));
        c.text(at+V2{282,122},course,16,FlightMint,Align::Right,1,Typeface::Emphasis);
        courseArrow(c,at+V2{264-keyWidth(course,16),130},to,plane.yaw,FlightMint);
    }
}

} // namespace

// Out of the area, with the seconds left. Without a way home it is too high.
void turnBackCard(Canvas& c,V2 top,float left,float grace,V2 home,float yaw) {
    left=std::max(0.f,left);
    const bool high=len2(home)==0;
    const int ticks=int(std::ceil(left*10));
    const auto time=std::to_string(ticks/10)+"."+std::to_string(ticks%10)+" s";
    const RGB color=left<=2 ? FlightRed : FlightAmber;
    c.glass(top-V2{132,0},{264,54},16,.84f);
    if (!high) courseArrow(c,top+V2{-104,25},home,yaw,color);
    c.text(top+V2{high ? -111.f : -80.f,12},high ? "DESCEND" : "TURN BACK",23,color,Align::Left,1,Typeface::Display);
    c.text(top+V2{112,12},time,23,FlightWhite,Align::Right,1,Typeface::Display);
    c.rect(top+V2{-112,43},{224*left/grace,3},color);
}

namespace {
// Two lines of controls. The first says what to do now.
void tips(Canvas& c,V2 top,std::string_view first,std::string_view second) {
    const float units=std::max(keyWidth(first,1),keyWidth(second,1));
    const float size=std::min(17.f,(.9f*c.width-36)/units);
    const V2 extent{units*size+36,62};
    c.glass(top-V2{extent.x*.5f,0},extent,16,.84f);
    c.text(top+V2{0,9},first,size,FlightWhite,Align::Center,1,Typeface::Emphasis);
    c.text(top+V2{0,34},second,size,FlightSilver,Align::Center,1,Typeface::Emphasis);
}

// The names of the controls on the device in use.
struct Hands {
    std::string thrust,pull,sink,brake,steer,yaw;
    Hands(const Game& game) {
        const auto key=[&](Action action) {return std::string(game.key(action,Keys::Road));};
        const auto button=[&](std::string_view name) {return std::string(Keys::name(name,game.playstation));};
        if (game.filtered.stick) {
            thrust="Raise the left stick"; pull="pull the right stick back"; sink="Right stick forward";
            brake=flightRadioBrake(game); steer="Right stick"; yaw="Left stick left / right";
        } else if (onPhone(game)) {
            thrust="Hold Gas"; pull="hold Nose up"; sink="Nose down"; brake="Brake"; steer="Tilt or slide"; yaw="Q / E on keyboard";
        } else if (game.gamepad) {
            thrust="Hold "+key(Action::Prev); pull="pull the left stick back"; sink="Left stick forward";
            brake=key(Action::Next)+" / "+button("Gamepad_FaceButton_Bottom"); steer="Left stick";
            yaw=button("Gamepad_LeftShoulder")+" / "+button("Gamepad_RightShoulder");
        } else {
            thrust="Hold "+key(Action::Prev); pull="hold "+key(Action::Nitro); sink=key(Action::Handbrake);
            brake=key(Action::Next)+" arrow"; steer=key(Action::Left)+" / "+key(Action::Right); yaw="Q / E";
        }
    }
};

std::string capital(std::string text) {
    if (!text.empty() && text[0]>='a' && text[0]<='z') text[0]-=32;
    return text;
}

void groundTips(Canvas& c,const Game& game,V2 top,bool atHangar,bool returning) {
    const auto& pilot=game.pilot;
    const auto& plane=pilot.plane;
    const auto& type=skyport::airframe(plane.craft);
    if (returning) {
        if (atHangar) craftMessage(c,top,garageHint(game),FlightMint);
        else craftMessage(c,top,"Stop on the yellow pad",FlightWhite);
        return;
    }
    if (plane.stage!=Airfield::Stage::LineUp) return;
    const Hands hands(game);
    const std::string garage=atHangar ? "      "+std::string(game.key(Action::Garage,Keys::Road))+"  Garage" : "";
    const bool phone=onPhone(game); // Its buttons already carry their names.
    if (needsNoRunway(plane.craft)) {
        if (phone) craftMessage(c,top,capital(hands.pull)+" to lift off",FlightWhite);
        else tips(c,top,capital(hands.pull)+" to lift off"+garage,
             hands.thrust+"  Fly ahead      "+hands.brake+"  Stop      "+hands.sink+"  Sink      "+hands.steer+"  Turn");
        return;
    }
    if (plane.speed>=type.rotate) {
        if (pilot.brake<=0) craftMessage(c,top,capital(hands.pull)+" to take off",FlightMint);
        return;
    }
    const auto roll=hands.thrust+" to speed up";
    if (phone) craftMessage(c,top,roll,FlightWhite);
    else tips(c,top,roll+"      "+hands.brake+"  Brake"+garage,
         capital(hands.pull)+"  Nose up      "+hands.steer+(game.filtered.stick || game.gamepad ? " left / right" : "")+"  Steer / roll      "+hands.yaw+"  Yaw");
}

bool flightWarning(Canvas& c,V2 top,const Airfield::Pilot& pilot,const Airfield::Flight& plane) {
    using Pilot=Airfield::Pilot;
    const bool crash=pilot.impact>0;
    const V2 toCity=Pilot::Center-plane.p.xy();
    const V2 travel=plane.velocity.xy();
    // Allow for the pilot's reaction and the roll into a coordinated turn.
    // A circular boundary also curves in on the outside wing. Check which
    // turn circle fits, even on a shallow crossing at maximum speed.
    const float radius=len2(travel)/(Gravity*std::tan(Pilot::turnBank(skyport::airframe(plane.craft))));
    const V2 ahead=travel*2.35f-toCity, offset=right(unit(travel))*radius;
    const float extent=std::min(len(ahead+offset),len(ahead-offset))+radius;
    const bool nearEdge=dot(toCity,travel)<0 && extent>=Pilot::Radius;
    const bool nearTop=plane.climb>0 && plane.p.z+plane.climb*(1.5f+plane.climb/(8*Gravity))>=Pilot::Ceiling;
    const bool high=plane.p.z>Pilot::Ceiling;
    const bool outside=pilot.outside>0 || pilot.beyond();
    if (!crash && outside) {
        turnBackCard(c,top,Pilot::Grace-pilot.outside,Pilot::Grace,high ? V2{} : toCity,plane.yaw);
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
    craftMessage(c,top,message,FlightAmber);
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
    // Rolling toward its pad, or stopped on it. Whoever opens the throttle on the pad wants to leave.
    const auto& own=pilot.plane;
    const V2 home=skyport::PlanePad.p.xy()-own.p.xy();
    const bool leaving=pilot.throttle>0 && skyport::PlanePad.holds(own.p,game.craftSize(Mode::Plane));
    const bool returning=pilot.grounded && !game.departing && !leaving &&
                         (atHangar || (len2(home)<220.f*220.f && own.speed<30 && dot(unit(home),dir(own.yaw))>.7f));
    instruments(c,panel,plane,pilot,returning);
    const bool quiet=!warning && game.noticeTime<=0 && game.resetTime<=0;
    if (pilot.grounded) {
        if (quiet) groundTips(c,game,message,atHangar,returning);
    } else if (own.tilt<=.75f) flightPath(c,game.camera(),plane);
    else if (quiet && own.speed<12 && own.p.z<Shelf+40) {
        const Hands hands(game);
        craftMessage(c,message,hands.thrust+"  Fly ahead      "+hands.sink+"  Sink      Let go to stay",FlightWhite);
    }
}
} // namespace night
