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

// How to open the garage from the large pad. Held down, the same key works the engine, brake or nitro.
std::string garageTap(const Game& game) {
    if (onPhone(game)) return "Tap Garage";
    if (game.pilot.active && skyport::rotorcraft(game.pilot.plane.craft)) return std::string(game.key(Action::Garage,Keys::Road));
    const auto keys=game.pilot.active ? game.keys.forFlight() : game.keys;
    return "Tap "+std::string(keys.name(Action::Confirm,game.gamepad ? Keys::Gamepad : Keys::Keyboard,Keys::Menu,game.playstation));
}
std::string garageHint(const Game& game) {return garageTap(game)+(onPhone(game) ? "" : "  Garage");}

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

void flightPath(Canvas& c,const Lens& lens,const Airfield::Flight& plane,std::optional<V2> sight) {
    // Project the direction of travel at infinity, independent of the chase camera's offset.
    const Frame eye=pose(lens.p,lens.yaw,lens.pitch,lens.roll);
    const float depth=dot(plane.velocity,eye.x);
    if (depth<=0) return;
    const float scale=.5f*c.width/(std::tan(.5f*radians(lens.fov))*std::max(1.25f,c.width/c.height));
    const V2 offset=V2{dot(plane.velocity,eye.y),-dot(plane.velocity,eye.z)}*(scale/depth);
    const V2 at=V2{c.width,c.height}*.5f+offset;
    if ((sight && len2(offset-*sight)<42*42) || std::abs(offset.x)>.45f*c.width || at.y<.05f*c.height || at.y>.95f*c.height-Instruments.y-24) return;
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

bool needsNoRunway(skyport::Craft craft) {return skyport::airframe(craft).hover;}

// Four banks of five vanes, one second of full thrust per bank.
void afterburner(Canvas& c,V2 at,const Airfield::Pilot& pilot,float time) {
    const float charge=pilot.nitro;
    const bool waiting=pilot.spent || (charge<NitroMinimum && pilot.boost==0);
    const RGB glow=waiting ? FlightSilver : pilot.boost>0 ? 0xff9966 : FlightAmber;
    c.text(at,waiting ? "Recharging" : "Afterburner",16,glow,Align::Left,1,Typeface::Emphasis);
    c.text(at+V2{264,0},std::to_string(std::lround(charge*100))+"%",16,FlightWhite,Align::Right,1,Typeface::Emphasis);
    for (int i=0;i<20;++i) {
        const V2 foot=at+V2{12.f*i+5*(i/5),34},head=foot+V2{5,-12};
        const float amount=sat(charge*20-i);
        const auto vane=[&](float width,RGB color,float alpha) {
            if (width<=0) return;
            const V2 side{9*width,0};
            c.tri(foot,head,head+side,color,alpha);
            c.tri(foot,head+side,foot+side,color,alpha);
        };
        vane(1,FlightSilver,.22f);
        const float sweep=std::fmod(time*26,26.f)-i;
        vane(amount,mixColor(glow,FlightWhite,pilot.boost*smooth(3,0,std::abs(sweep))),1);
    }
}

void instruments(Canvas& c,V2 at,const Airfield::Flight& plane,const Airfield::Pilot& pilot,float time) {
    c.glass(at,Instruments,21,.68f);
    const bool rotor=skyport::rotorcraft(plane.craft);
    const float thrust=rotor ? sat(plane.power) : sat(plane.power/.9f);
    const std::string power=std::to_string(std::lround(100*thrust))+"%";
    const auto speed=airspeed(pilot.startPad>=0 ? 0 : plane.speed);
    const auto altitude=std::to_string(std::lround(plane.p.z/MetersPerFoot));
    const auto value=[&](V2 p,const std::string& number,float size,std::string_view unit) {
        c.text(at+p,number,size,FlightWhite,Align::Center,1,Typeface::Display);
        c.text(at+p+V2{0,size},unit,16,FlightSilver,Align::Center,1,Typeface::Emphasis);
    };
    const auto status=[&](V2 p,std::string_view normal,RGB color,Align align) {
        std::string text(normal);
        if (pilot.protection>0) {
            text="Protected  "+std::to_string(int(std::ceil(pilot.protection)))+" s";
            color=FlightMint;
        } else if (plane.damage>0) {
            text="Hull  "+std::to_string(std::lround(100*sat(1-plane.damage)))+"%";
            color=plane.damage>.6f ? FlightRed : FlightAmber;
        }
        c.text(at+p,text,16,color,align,1,Typeface::Emphasis);
    };

    if (rotor) {
        // The power dial frames airspeed. The separate climb scale has
        // its zero in the middle, so hover and descent read at a glance.
        std::array<V2,61> ring;
        for (int i=0;i<=60;++i) ring[i]=at+V2{76,76}+dir(radians(132+276*i/60.f))*55;
        c.sweep(ring,thrust,FlightMint,20);
        value({76,41},speed,48,"mph");
        c.text(at+V2{76,119},"PWR "+power,16,FlightMint,Align::Center,1,Typeface::Emphasis);
        value({202,19},altitude,altitude.size()>4 ? 35.f : 40.f,"ft");
        const auto rate=std::lround(plane.velocity.z/MetersPerFoot);
        const RGB color=rate<0 ? FlightAmber : FlightMint;
        c.text(at+V2{202,83},(rate>0 ? "+" : "")+std::to_string(rate)+" ft/s",20,color,Align::Center,1,Typeface::Emphasis);
        const auto state=pilot.grounded ? "Landed" : rate>3 ? "Climbing" : rate<-3 ? "Descending" :
                         len2(plane.velocity.xy())<1 ? "Hovering" : "In flight";
        status({202,119},state,FlightSilver,Align::Center);
        const V2 zero=at+V2{279,77};
        const float full=skyport::climbSpeed(plane.craft)*(rate<0 ? .72f : 1.f);
        const V2 level=zero-V2{0,54*clamp(plane.velocity.z/full,-1,1)};
        c.line(zero-V2{0,54},zero+V2{0,54},3,FlightSilver,.25f);
        for (int i=-4;i<=4;++i) {
            const V2 tick=zero+V2{0,13.5f*i};
            c.line(tick+V2{4,0},tick+V2{i%4 ? 7.f : 10.f,0},1.5f,FlightSilver,.8f);
        }
        c.line(zero,level,3,color);
        c.tri(level-V2{2,0},level-V2{11,5},level+V2{-11,5},color);
        return;
    }

    // The outer parts of the thrust scale sweep back like a jet's wings.
    std::array<V2,61> wing;
    for (int i=0;i<=60;++i) {
        const float side=(i-30)/30.f,edge=smooth(.46f,1.f,std::abs(side));
        wing[i]=at+V2{150+side*(151-17*edge),17+39*edge};
    }
    c.sweep(wing,thrust,FlightMint,20);
    value({94,29},speed,39,"mph");
    value({206,29},altitude,altitude.size()>4 ? 34.f : 39.f,"ft");
    const bool moving=plane.stow>.01f && plane.stow<.99f;
    status({18,86},moving ? "Gear moving" : plane.stow<.5f ? "Gear down" : "Gear up",
           moving ? FlightAmber : FlightSilver,Align::Left);
    std::string mode="Thrust  "+power;
    if (pilot.grounded && plane.stage==Airfield::Stage::LineUp)
        mode=needsNoRunway(plane.craft) ? "Vertical takeoff" : "Takeoff  "+airspeed(skyport::airframe(plane.craft).rotate)+" mph";
    c.text(at+V2{282,86},mode,16,FlightMint,Align::Right,1,Typeface::Emphasis);
    afterburner(c,at+V2{18,108},pilot,time);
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
    std::string thrust,burner,pull,sink,brake,steer,yaw,drive,stop,takeoff; // The last three on the ground.
    Hands(const Game& game) {
        const auto key=[&](Action action) {return std::string(game.key(action,Keys::Road));};
        const auto button=[&](std::string_view name) {return std::string(Keys::name(name,game.playstation));};
        if (game.filtered.stick) {
            thrust="Raise the left stick"; pull="pull the right stick back"; sink="Right stick forward";
            brake=stop=flightRadioBrake(game); steer="Right stick"; yaw="Left stick left / right";
            drive="Raise the left stick a little"; takeoff=thrust; burner=game.transmitter.automatic ? "SD" : "Nitro switch";
        } else if (onPhone(game)) {
            thrust=drive="Hold Gas"; pull="hold Nose up"; sink="Nose down"; brake=stop="Brake"; steer="Tilt or slide"; yaw="Q / E on keyboard";
            takeoff="Hold Nose up";
        } else if (game.gamepad) {
            thrust=drive="Hold "+key(Action::Prev); pull="pull the left stick back"; sink="Left stick forward";
            brake=stop=key(Action::Next); steer="Left stick"; burner=button("Gamepad_FaceButton_Bottom"); takeoff="Hold "+burner;
            yaw=button("Gamepad_LeftShoulder")+" / "+button("Gamepad_RightShoulder");
        } else {
            thrust=takeoff="Hold "+key(Action::Prev); pull="hold "+key(Action::Nitro); sink=stop=key(Action::Handbrake); drive="Hold "+key(Action::Nitro);
            brake=key(Action::Next); steer=key(Action::Left)+" / "+key(Action::Right); yaw="Q / E"; burner="V";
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
    if (skyport::rotorcraft(plane.craft)) {
        const auto key=[&](Action action) {return std::string(game.key(action,Keys::Road));};
        const auto fire=game.filtered.stick && game.transmitter.flightBrake() ? flightRadioBrake(game) :
            std::string(game.gamepad ? Keys::name(Keys::FireButton,game.playstation) : Keys::FireKey);
        const auto lift=game.filtered.stick ? "Left stick   Up / down" : onPhone(game) ? "Gas   Up      Brake   Down" :
                        key(Action::Prev)+"   Up      "+key(Action::Next)+"   Down";
        const auto fly=game.filtered.stick ? "Right stick   Fly      Left stick   Yaw" : game.gamepad ?
                       "Left stick   Fly      "+Hands(game).yaw+"   Yaw" :
                       key(Action::Nitro)+"   Forward      "+key(Action::Handbrake)+"   Back      "+Hands(game).steer+"   Roll      Q / E   Yaw";
        const auto stunts=!skyport::drone(plane.craft) || onPhone(game) ? std::string{} :
            (game.filtered.stick ? "      SD + stick" : game.gamepad ? "      "+Hands(game).burner+" + stick" : "      V + direction")+std::string("   Flip / roll");
        tips(c,top,lift+"      "+fire+"   Fire"+(atHangar ? "      "+garageHint(game) : ""),fly+stunts);
        return;
    }
    if (returning) {
        craftMessage(c,top,garageHint(game),FlightMint);
        return;
    }
    const Hands hands(game);
    const bool phone=onPhone(game); // Its buttons already carry their names.
    if (plane.stage==Airfield::Stage::Taxi) {
        if (!game.departing) return;
        const bool runway=std::ranges::any_of(skyport::Runways,[&](const auto& r) {
            return std::abs(plane.p.y-r.a.y)<skyport::Runway::width*.5f && std::abs(plane.p.x)<r.b.x;
        });
        const bool ready=needsNoRunway(plane.craft) ? skyport::hangarDepth(plane.p,30)<=0 : runway && std::abs(std::sin(plane.yaw))<.3f;
        const auto takeoff=hands.takeoff+" to take off";
        if (ready) craftMessage(c,top,takeoff,FlightMint);
        else if (phone || !atHangar) craftMessage(c,top,hands.drive+" to taxi to the runway",FlightWhite);
        else tips(c,top,hands.drive+" to taxi to the runway      "+garageHint(game),
                  hands.stop+"  Brake / back up      "+hands.steer+"  Steer      "+hands.takeoff+"  Takeoff");
        return;
    }
    if (plane.stage!=Airfield::Stage::LineUp) return;
    if (needsNoRunway(plane.craft)) {
        if (phone) craftMessage(c,top,capital(hands.pull)+" to lift off",FlightWhite);
        else tips(c,top,capital(hands.pull)+" to lift off",
             hands.thrust+"  Fly ahead      "+hands.brake+"  Stop      "+hands.sink+"  Sink      "+hands.steer+"  Turn");
        return;
    }
    if (plane.speed>=type.rotate) {
        if (pilot.brake<=0) craftMessage(c,top,capital(hands.pull)+" to take off",FlightMint);
        return;
    }
    const auto roll=hands.thrust+" to speed up";
    if (phone) craftMessage(c,top,roll,FlightWhite);
    else tips(c,top,roll+"      "+hands.burner+"  Afterburner      "+hands.brake+"  Brake",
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
    if (!crash && plane.damage>=1) {
        craftMessage(c,top,"Engine disabled",FlightRed);
        return true;
    }
    if (!crash && !pilot.stall && !pilot.bankLimited) return outside || nearEdge || nearTop;
    const auto message=crash ? "CRASH   Resetting" : pilot.stall ? "STALL   Lower nose" : "Level wings";
    craftMessage(c,top,message,FlightAmber);
    return true;
}
} // namespace

static void gunsight(Canvas& c,const Game& game) {
    const auto offset=game.gunSight({c.width,c.height});
    if (!offset) return;
    const V2 center=V2{c.width,c.height}*.5f+*offset;
    const Gun& gun=game.gun;
    const float kick=gun.recoil(),hit=smooth(0,.06f,gun.hit);
    const RGB mark=gun.disabled ? FlightRed : FlightMint;
    const auto stroke=[&](V2 axis,float inner,float outer,RGB color,float alpha) {
        const V2 a=center+axis*inner,b=center+axis*outer;
        c.line(a,b,4,FlightInk,.78f*alpha);
        c.line(a,b,2,color,alpha);
    };
    // Only the arms recoil. The pin stays exactly on the projected crossing.
    const bool paired=fittings(game.pilot.plane.craft).muzzle.y!=0;
    for (float side:{-1.f,1.f}) {
        const float punch=(!paired || gun.left==(side<0) ? 1.f : .45f)*kick;
        stroke({side,0},8+4*punch,17+5*punch,mixColor(FlightWhite,FlightAmber,punch),1);
        stroke({0,side},8+2*kick,13+2*kick,FlightWhite,.94f);
        if (hit>0) for (float up:{-1.f,1.f}) {
            const float pop=smooth(.09f,0,gun.hitAge());
            stroke(V2{side,up}*.707107f,5+3*pop,(gun.disabled ? 18.f : 12.f)+5*pop,mark,hit);
        }
    }
    c.rect(center-V2{2.25f,2.25f},{4.5f,4.5f},FlightInk,.84f,2);
    c.rect(center-V2{1.25f,1.25f},{2.5f,2.5f},hit>0 ? mark : FlightWhite,1,1);
    if (hit>0 && gun.disabled) {
        const V2 label{clamp(center.x,42,c.width-42),center.y+(center.y<c.height-46 ? 24.f : -42.f)};
        c.text(label+V2{0,2},"Disabled",16,FlightInk,Align::Center,.92f*hit,Typeface::Emphasis);
        c.text(label,"Disabled",16,FlightRed,Align::Center,hit,Typeface::Emphasis);
    }
}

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
    const auto& own=pilot.plane;
    const bool returning=pilot.taxiing() && !game.departing && atHangar;
    instruments(c,panel,plane,pilot,float(game.seconds));
    if (!game.filtered.lookBack && plane.damage<1) gunsight(c,game);
    const bool quiet=!game.race.active && !warning && game.noticeTime<=0 && game.resetTime<=0;
    if (pilot.grounded) {
        if (quiet) groundTips(c,game,message,atHangar,returning);
    } else if (skyport::rotorcraft(own.craft)) {
        if (quiet && pilot.aloft<3 && own.speed<4) craftMessage(c,message,"Release the controls to hover",FlightMint);
    } else if (own.tilt<=.75f) {
        if (game.lastView!=View::Chase) flightPath(c,game.camera(),plane,game.gunSight({c.width,c.height}));
        // The one thing to know near a runway: let go, and it comes down by itself.
        if (quiet && pilot.landing) craftMessage(c,message,"Landing",FlightMint);
        else if (quiet && pilot.inReach && own.p.z<Shelf+350) craftMessage(c,message,"Let go to land",FlightWhite);
    }
    else if (quiet && own.speed<12 && own.p.z<Shelf+40) {
        const Hands hands(game);
        craftMessage(c,message,hands.thrust+"  Fly ahead      "+hands.sink+"  Sink      Let go to stay",FlightWhite);
    }
}
} // namespace night
