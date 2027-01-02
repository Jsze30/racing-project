#include "NSGame.h"

namespace night {
namespace {
constexpr int Open=Keys::Road|Keys::Menu|Keys::Garage|Keys::Photo;

constexpr std::array<std::pair<std::string_view,std::string_view>,119> names{{
    {"A","A"},{"B","B"},{"C","C"},{"D","D"},{"E","E"},{"F","F"},{"G","G"},{"H","H"},{"I","I"},{"J","J"},{"K","K"},{"L","L"},{"M","M"},
    {"N","N"},{"O","O"},{"P","P"},{"Q","Q"},{"R","R"},{"S","S"},{"T","T"},{"U","U"},{"V","V"},{"W","W"},{"X","X"},{"Y","Y"},{"Z","Z"},
    {"Zero","0"},{"One","1"},{"Two","2"},{"Three","3"},{"Four","4"},{"Five","5"},{"Six","6"},{"Seven","7"},{"Eight","8"},{"Nine","9"},
    {"F1","F1"},{"F2","F2"},{"F3","F3"},{"F4","F4"},{"F5","F5"},{"F6","F6"},{"F7","F7"},{"F8","F8"},{"F9","F9"},{"F10","F10"},{"F11","F11"},{"F12","F12"},
    {"SpaceBar","Space"},{"Tab","Tab"},{"Enter","Enter"},{"Escape","Esc"},{"BackSpace","Backspace"},{"LeftShift","Shift"},{"LeftAlt","Option"},
    {"Up","Up"},{"Down","Down"},{"Left","Left"},{"Right","Right"},
    {"Delete","Delete"},{"Home","Home"},{"End","End"},{"PageUp","Page up"},{"PageDown","Page down"},
    {"NumPadZero","Num 0"},{"NumPadOne","Num 1"},{"NumPadTwo","Num 2"},{"NumPadThree","Num 3"},{"NumPadFour","Num 4"},
    {"NumPadFive","Num 5"},{"NumPadSix","Num 6"},{"NumPadSeven","Num 7"},{"NumPadEight","Num 8"},{"NumPadNine","Num 9"},
    {"Multiply","Num *"},{"Add","Num +"},{"Subtract","Num -"},{"Decimal","Num ."},{"Divide","Num /"},
    {"Semicolon",";"},{"Equals","="},{"Comma",","},{"Hyphen","-"},{"Period","."},{"Slash","/"},{"Tilde","`"},{"LeftBracket","["},
    {"Backslash","\\"},{"RightBracket","]"},{"Apostrophe","' \""},{"Section","\u00a7"},
    {"A_AccentGrave","\u00e0"},{"C_Cedille","\u00e7"},{"E_AccentAigu","\u00e9"},{"E_AccentGrave","\u00e8"},
    {"RightMouseButton","Mouse 2"},{"MiddleMouseButton","Mouse 3"},{"ThumbMouseButton","Mouse 4"},{"ThumbMouseButton2","Mouse 5"},
    {"Gamepad_FaceButton_Bottom","A"},{"Gamepad_FaceButton_Right","B"},{"Gamepad_FaceButton_Left","X"},{"Gamepad_FaceButton_Top","Y"},
    {"Gamepad_LeftShoulder","LB"},{"Gamepad_RightShoulder","RB"},{"Gamepad_LeftTrigger","LT"},{"Gamepad_RightTrigger","RT"},
    {"Gamepad_LeftThumbstick","LS"},{"Gamepad_RightThumbstick","RS"},{"Gamepad_Special_Left","View"},{"Gamepad_Special_Right","Menu"},
    {"Gamepad_RightStick_Down","Right stick down"},
    {"Gamepad_DPad_Up","D-pad up"},{"Gamepad_DPad_Down","D-pad down"},{"Gamepad_DPad_Left","D-pad left"},{"Gamepad_DPad_Right","D-pad right"}
}};

// What a PlayStation controller has there instead.
constexpr std::array<std::pair<std::string_view,std::string_view>,12> playstationNames{{
    {"Gamepad_FaceButton_Bottom","Cross"},{"Gamepad_FaceButton_Right","Circle"},{"Gamepad_FaceButton_Left","Square"},{"Gamepad_FaceButton_Top","Triangle"},
    {"Gamepad_LeftShoulder","L1"},{"Gamepad_RightShoulder","R1"},{"Gamepad_LeftTrigger","L2"},{"Gamepad_RightTrigger","R2"},
    {"Gamepad_LeftThumbstick","L3"},{"Gamepad_RightThumbstick","R3"},{"Gamepad_Special_Left","Touchpad"},{"Gamepad_Special_Right","Options"}
}};

// In the order of the page. The garage has its own horizontal shortcuts.
constexpr std::array table{
    Keys::Row{Action::Prev,"Accelerate","Accelerate",0,{{{"W",Keys::All},{"Gamepad_RightTrigger",Keys::Road}}}},
    Keys::Row{Action::Next,"Brake / reverse","Brake",0,{{{"S",Keys::All},{"Gamepad_LeftTrigger",Keys::Road}}}},
    Keys::Row{Action::Left,"Steer left","Left",0,{{{"A",Keys::All&~Keys::Garage}}}},
    Keys::Row{Action::Right,"Steer right","Right",0,{{{"D",Keys::All&~Keys::Garage}}}},
    Keys::Row{Action::Handbrake,"Handbrake","Handbrake",0,{{{"LeftShift",Keys::Road},{"Gamepad_LeftShoulder",Keys::Road}}}},
    Keys::Row{Action::Nitro,"Nitro","Nitro",0,{{{"SpaceBar",Keys::Road},{"Gamepad_FaceButton_Bottom",Keys::Road}}}},
    Keys::Row{Action::Reset,"Recover","Recover",0,{{{"BackSpace",Keys::Road},{"Gamepad_DPad_Down",Keys::Road}}}},
    Keys::Row{Action::Repair,"Repair","Repair",0,{{{"Q",Keys::Road|Keys::Menu},{"Gamepad_FaceButton_Top",Keys::Road}}}},
    Keys::Row{Action::RestartRace,"Restart race","Restart",0,{{{"Y",Keys::Road|Keys::Menu}}}},

    Keys::Row{Action::Camera,"Camera","Camera",1,{{{"C",Keys::Road},{"Gamepad_RightShoulder",Keys::Road}}}},
    Keys::Row{Action::LookBack,"Rear view","RearView",1,{{{"R",Keys::Road},{"Gamepad_LeftThumbstick",Keys::Road}}}},
    Keys::Row{Action::Photo,"Photo mode","PhotoMode",1,{{{"O",Keys::All},{"Gamepad_FaceButton_Left",Keys::Menu}}}},
    Keys::Row{Action::ShowPhoto,"Show in Finder","ShowPhoto",1,{{{"F",Keys::Photo},{"Gamepad_FaceButton_Left",Keys::Photo}}}},

    // On the road this one enters a race and skips its opening, where nitro may have the same key.
    Keys::Row{Action::Confirm,"Select","Select",2,{{{"SpaceBar",Keys::Paused&~Keys::Atlas},{"Gamepad_FaceButton_Bottom",Keys::Paused&~Keys::Atlas}}}},
    Keys::Row{Action::Garage,"Garage","Garage",2,{{{"G",Keys::All},{"Gamepad_RightThumbstick",Keys::Road}}}},
    Keys::Row{Action::Atlas,"City atlas","Atlas",2,{{{"M",Keys::All},{"Gamepad_FaceButton_Left",Keys::Road}}}},
    Keys::Row{Action::Routes,"Routes","Routes",2,{{{"Tab",Open|Keys::Map}}}},
    Keys::Row{Action::EnterRace,"Race","Race",2,{{{"K",Keys::Road}}}},
    Keys::Row{Action::EnterChase,"Chase","Chase",2,{{{"J",Keys::Road}}}},
    Keys::Row{Action::PlayTogether,"Play together","Together",2,{{{"N",Keys::Road|Keys::Menu}}}},
    Keys::Row{Action::PairPhone,"Phone controller","Phone",2,{{{"P",Keys::All}}}},
    Keys::Row{Action::Time,"Time & weather","Time",2,{{{"T",Open|Keys::Clock},{"Gamepad_FaceButton_Top",Keys::Photo|Keys::Clock}}}},
    Keys::Row{Action::Weather,"Weather","Weather",2,{{{"Tab",Keys::Clock},{"Gamepad_FaceButton_Left",Keys::Clock}}}},
    Keys::Row{Action::Hud,"Instruments","Instruments",2,{{{"H",Keys::All}}}},
    Keys::Row{Action::FriendArrows,"Friend arrows","FriendArrows",2,{{{"F",Keys::Road}}}},
    Keys::Row{Action::QualitySwitch,"Graphics","Graphics",2,{{{"F6",Keys::All}}}},

    Keys::Row{Action::Teleport,"Teleport","Teleport",3,{{{"SpaceBar",Keys::Atlas},{"Gamepad_FaceButton_Bottom",Keys::Atlas}}}},
    Keys::Row{Action::SetRoute,"Directions","Directions",3,{{{"F",Keys::Atlas},{"Gamepad_FaceButton_Left",Keys::Atlas}}}},
    Keys::Row{Action::ClearRoute,"Clear route","ClearRoute",3,{{{"X",Keys::Atlas},{"Gamepad_LeftShoulder",Keys::Atlas}}}},
    Keys::Row{Action::MapGarage,"Nearest garage","MapGarage",3,{{{},{"Gamepad_FaceButton_Top",Keys::Atlas}}}},
    Keys::Row{Action::Pin,"Center pin","Pin",3,{{{"E",Keys::Atlas},{"Gamepad_RightStick_Down",Keys::Atlas}}}},
    Keys::Row{Action::Areas,"Areas","Areas",3,{{{"Tab",Keys::Pin},{"Gamepad_LeftThumbstick",Keys::Pin}}}},
    Keys::Row{Action::Level,"Switch level","Level",3,{{{"L",Keys::Pin},{"Gamepad_RightShoulder",Keys::Pin}}}},
    Keys::Row{Action::Fit,"Fit","Fit",3,{{{"Home",Keys::Atlas},{"Gamepad_RightThumbstick",Keys::Atlas}}}},
    Keys::Row{Action::ZoomIn,"Zoom in","ZoomIn",3,{{{"Equals",Keys::Atlas}}}},
    Keys::Row{Action::ZoomOut,"Zoom out","ZoomOut",3,{{{"Hyphen",Keys::Atlas}}}},

    Keys::Row{Action::MusicBar,"Music bar","MusicBar",4,{{{"Apostrophe",Keys::All&~Keys::Photo}}}},
    Keys::Row{Action::MusicPrev,"Previous song","MusicPrevious",4,{{{"Comma",Keys::All},{"Gamepad_DPad_Left",Keys::Road}}}},
    Keys::Row{Action::MusicNext,"Next song","MusicNext",4,{{{"Period",Keys::All},{"Gamepad_DPad_Right",Keys::Road}}}},
    Keys::Row{Action::MusicPlay,"Play / pause","MusicPlay",4,{{{"Slash",Keys::All},{"Gamepad_DPad_Up",Keys::Road}}}},
    Keys::Row{Action::MusicQuieter,"Music quieter","MusicQuieter",4,{{{"Hyphen",Keys::All&~Keys::Atlas}}}},
    Keys::Row{Action::MusicLouder,"Music louder","MusicLouder",4,{{{"Equals",Keys::All&~Keys::Atlas}}}},
    Keys::Row{Action::CarsQuieter,"Cars quieter","CarsQuieter",4,{{{"LeftBracket",Keys::All&~Keys::Garage}}}},
    Keys::Row{Action::CarsLouder,"Cars louder","CarsLouder",4,{{{"RightBracket",Keys::All&~Keys::Garage}}}},

    // What always works, so that nobody can lock themselves out.
    Keys::Row{Action::Back,{},{},0,{{{"Escape",Keys::All},{"Gamepad_FaceButton_Right",Keys::Paused,Keys::Road}}}},
    Keys::Row{Action::Pause,{},{},0,{{{"Escape",Keys::All},{"Gamepad_Special_Right",Keys::All}}}},
    Keys::Row{Action::JoinEvent,{},{},0,{{{"Enter",Keys::All},{"Gamepad_Special_Left",Keys::All}}}},
    Keys::Row{Action::Prev,{},{},0,{{{"Up",Keys::Paused,Keys::Road},{"Gamepad_DPad_Up",Keys::Paused}}}},
    Keys::Row{Action::Next,{},{},0,{{{"Down",Keys::Paused,Keys::Road},{"Gamepad_DPad_Down",Keys::Paused}}}},
    Keys::Row{Action::Left,{},{},0,{{{"Q",0,Keys::Garage}}}},
    Keys::Row{Action::Right,{},{},0,{{{"E",0,Keys::Garage}}}},
    Keys::Row{Action::Left,{},{},0,{{{"Left",Keys::Paused,Keys::Road},{"Gamepad_DPad_Left",Keys::Paused&~Keys::Photo}}}},
    Keys::Row{Action::Right,{},{},0,{{{"Right",Keys::Paused,Keys::Road},{"Gamepad_DPad_Right",Keys::Paused&~Keys::Photo}}}},
    Keys::Row{Action::Left,{},{},0,{{{},{"Gamepad_LeftShoulder",0,Keys::Photo}}}},
    Keys::Row{Action::Right,{},{},0,{{{},{"Gamepad_RightShoulder",0,Keys::Photo}}}},
    Keys::Row{Action::ZoomIn,{},{},0,{{{},{"Gamepad_RightTrigger",Keys::Paused}}}},
    Keys::Row{Action::ZoomOut,{},{},0,{{{},{"Gamepad_LeftTrigger",Keys::Paused}}}},
    Keys::Row{Action::Adjust,{},{},0,{{{},{"Gamepad_RightStick_Down",Keys::All&~Keys::Atlas}}}}, // Reserve the camera stick outside the map.
    Keys::Row{Action::Select,{},{},0,{{{"RightMouseButton",Keys::Paused}}}}, // Turns the vehicle in the garage.
    Keys::Row{Action::Cars,{},{},0,{{{"C",0,Keys::Garage}}}},
    Keys::Row{Action::Bikes,{},{},0,{{{"B",0,Keys::Garage}}}},
    Keys::Row{Action::Craft,{},{},0,{{{"F",0,Keys::Garage}}}},
    Keys::Row{Action::Drones,{},{},0,{{{"U",0,Keys::Garage}}}},
    Keys::Row{Action::Helicopters,{},{},0,{{{"J",0,Keys::Garage}}}},
    Keys::Row{Action::NextType,{},{},0,{{{"X",0,Keys::Garage},{"Gamepad_FaceButton_Left",0,Keys::Garage}}}},
    Keys::Row{Action::PrevClass,{},{},0,{{{"A",0,Keys::Garage},{"Gamepad_LeftShoulder",0,Keys::Garage}}}},
    Keys::Row{Action::NextClass,{},{},0,{{{"D",0,Keys::Garage},{"Gamepad_RightShoulder",0,Keys::Garage}}}},
    Keys::Row{Action::PrevClass,{},{},0,{{{"LeftBracket",0,Keys::Garage}}}},
    Keys::Row{Action::NextClass,{},{},0,{{{"RightBracket",0,Keys::Garage}}}},
    Keys::Row{Action::Pick1,{},{},0,{{{"One",0,Keys::All}}}},
    Keys::Row{Action::Pick2,{},{},0,{{{"Two",0,Keys::All}}}},
    Keys::Row{Action::Pick3,{},{},0,{{{"Three",0,Keys::All}}}},
    Keys::Row{Action::Pick4,{},{},0,{{{"Four",0,Keys::All}}}},
    Keys::Row{Action::Pick5,{},{},0,{{{"Five",0,Keys::All}}}},
    Keys::Row{Action::Pick6,{},{},0,{{{"Six",0,Keys::All}}}},
    Keys::Row{Action::Pick7,{},{},0,{{{"Seven",0,Keys::All}}}},
    Keys::Row{Action::Pick8,{},{},0,{{{"Eight",0,Keys::All}}}},
    Keys::Row{Action::Pick9,{},{},0,{{{"Nine",0,Keys::All}}}}
};
static_assert(!table[Keys::Count-1].label.empty() && table[Keys::Count].label.empty());

const auto* known(std::string_view key) {
    const auto at=std::ranges::find(names,key,&std::pair<std::string_view,std::string_view>::first);
    return at==names.end() || key.empty() ? nullptr : &*at;
}

std::string_view keyOf(const Keys& keys,int row,int device) {return row<Keys::Count ? keys.now[device][row] : table[row].standard[device].key;}

Keys::Use useOf(const Keys& keys,int row,int device) {
    if (!skyport::RotorcraftEnabled && (table[row].action==Action::Drones || table[row].action==Action::Helicopters)) return {};
    const auto& use=table[row].standard[device];
    auto key=keyOf(keys,row,device);
    // A garage shortcut inherits the key freed by a remap, following swaps back to a free key.
    // For example, selecting with Square moves the type switch to Cross.
    if (use.spare==Keys::Garage) {
        for (int step=0;step<Keys::Count;++step) {
            const auto previous=key;
            for (int i=0;i<Keys::Count;++i) {
                const auto& binding=table[i].standard[device];
                if ((binding.places&Keys::Garage) && keys.now[device][i]==key) {
                    key=binding.key;
                    break;
                }
            }
            if (key==previous) return {key,Keys::Garage};
        }
    }
    int spare=use.spare;
    for (int i=0;spare && i<Keys::Count;++i) if (keys.now[device][i]==key) spare&=~table[i].standard[device].places;
    return {key,use.places|spare};
}

// Two actions on one key in the same place. An arrow may have its own direction twice.
bool clash(const Keys& keys,int a,int b,int device) {
    return table[a].action!=table[b].action && (table[a].standard[device].places&table[b].standard[device].places) &&
           keyOf(keys,a,device)==keyOf(keys,b,device);
}
} // namespace

std::span<const Keys::Row> Keys::rows() {return table;}

std::string_view Keys::name(std::string_view key,bool playstation) {
    const auto printed=std::ranges::find(playstationNames,key,&std::pair<std::string_view,std::string_view>::first);
    if (playstation && printed!=playstationNames.end()) return printed->second;
    const auto* entry=known(key);
    return entry ? entry->second : std::string_view{};
}

Keys::Keys() {
    for (int device=0;device<2;++device) for (int i=0;i<Count;++i) now[device][i]=table[i].standard[device].key;
}

std::vector<Keys::Bound> Keys::bound() const {
    std::vector<Bound> all;
    for (int device=0;device<2;++device) for (int i=0;i<int(table.size());++i)
        if (const auto use=useOf(*this,i,device); !use.key.empty()) all.push_back({table[i].action,Device(device),use.key,use.places});
    return all;
}

std::string_view Keys::name(Action action,Device device,int place,bool playstation) const {
    for (int i=0;i<int(table.size());++i) if (table[i].action==action) {
        const auto use=useOf(*this,i,device);
        if (!use.key.empty() && (use.places&place)) return name(use.key,playstation);
    }
    return {};
}

bool Keys::bind(int row,Device device,std::string_view key) {
    const auto* wanted=known(key);
    if (!wanted) return false;
    // Every action in the way takes the other one of the two keys, and so does whatever is in its way there.
    Keys next=*this;
    const std::string_view old=now[device][row];
    std::vector<int> moved{row};
    next.now[device][row]=wanted->first;
    for (std::size_t k=0;k<moved.size();++k) for (int i=0;i<int(table.size());++i) {
        if (std::ranges::find(moved,i)!=moved.end() || !clash(next,moved[k],i,device)) continue;
        if (i>=Count) return false;
        next.now[device][i]=next.now[device][i]==old ? wanted->first : old;
        moved.push_back(i);
    }
    *this=next;
    return true;
}

void Keys::load(Device device,const std::array<std::string_view,Count>& saved) {
    auto& mine=now[device];
    const auto standard=Keys().now[device];
    std::array<bool,Count> chosen{};
    for (int i=0;i<Count;++i) if (const auto* key=known(saved[i]); key && !standard[i].empty()) {
        mine[i]=key->first;
        chosen[i]=true;
    }
    const auto taken=[&](int row) {
        for (int i=0;i<int(table.size());++i) if (clash(*this,row,i,device)) return true;
        return false;
    };
    // The player's own keys stay. An action that is new since then takes one they have left.
    for (int i=0;i<Count;++i) if (!chosen[i]) for (int j=0;j<Count && taken(i);++j) if (!standard[j].empty()) mine[i]=standard[j];
    for (int i=0;i<Count;++i) if (!standard[i].empty() && taken(i)) {
        mine=standard;
        return;
    }
}

Keys Keys::forJump() const {
    // Restore the flight controls on a copy. Follow any road swap to its
    // other end so a camera or menu key never doubles as a flight control.
    Keys result=*this;
    for (int device=0; device<2; ++device) {
        auto& set=result.now[device];
        const auto onRoad=[&](int i){return table[i].standard[device].places&Road;};
        // The right bumper yaws, so the camera takes the repair button until the wheels are down.
        const auto standard=[&](int i){return table[i].action==Action::Camera ? table[std::ranges::find(table,device==Gamepad ? Action::Repair : Action::Camera,&Row::action)-table.begin()].standard[device].key : table[i].standard[device].key;};
        for (int i=0;i<Count;++i) {
            const auto action=table[i].action;
            // In flight Q steers the rudder and K fires, even with remapped road controls.
            if (action==Action::Repair || action==Action::EnterRace) {
                set[i]={};
                continue;
            }
            const bool flight=action==Action::Prev || action==Action::Next || action==Action::Left || action==Action::Right ||
                              action==Action::Handbrake || action==Action::Nitro;
            const auto key=set[i];
            const bool extra=key=="Q" || key=="E" || key=="V" || key==FireKey || key==FireButton ||
                             key=="Gamepad_LeftShoulder" || key=="Gamepad_RightShoulder";
            if (!onRoad(i) || (!flight && !extra && key!="Down")) continue;
            int row=i;
            while (row<Count && set[row]!=standard(row)) {
                const auto original=standard(row);
                set[row]=original;
                int other=0;
                while (other<Count && (other==row || !onRoad(other) || set[other]!=original)) ++other;
                row=other;
            }
        }
    }
    return result;
}

Keys Keys::forFlight() const {
    // Aircraft share their three axes with jumps, but have a separate throttle and airbrake.
    Keys result=forJump();
    const auto key=[&](Action action) -> std::string_view& {
        return result.now[Keyboard][std::ranges::find(table,action,&Row::action)-table.begin()];
    };
    std::swap(key(Action::Prev),key(Action::Nitro));
    std::swap(key(Action::Handbrake),key(Action::Next)); // S pitches down and Shift is the airbrake.
    // Select also works at the hangar pad. Neither Shift should activate it in flight.
    if (key(Action::Confirm)=="LeftShift") key(Action::Confirm)=key(Action::Prev);
    return result;
}

std::string_view Game::key(Action command,int where) const {
    const int area=where ? where : place();
    const auto device=gamepad ? Keys::Gamepad : Keys::Keyboard;
    if (pilot.active && (area==Keys::Road || (screen==Screen::Drive && command==Action::Confirm)))
        return keys.forFlight().name(command,device,area,playstation);
    // The road offer takes A/Cross. In menus it stays on View/Touchpad so Select can act on the focused row, and in
    // planes and boats so that a brake or nitro never gives up the vehicle.
    if (gamepad && area==Keys::Road && mode()==Mode::Road && command==Action::JoinEvent) return Keys::name("Gamepad_FaceButton_Bottom",playstation);
    if (jumping() && area==Keys::Road) return keys.forJump().name(command,device,area,playstation);
    return keys.name(command,device,area,playstation);
}

int Game::place() const {
    if (screen==Screen::Garage) return Keys::Garage;
    if (inMap()) return onList() ? Keys::Map : Keys::Pin;
    return screen==Screen::Time ? Keys::Clock : screen==Screen::Photo ? Keys::Photo : paused() ? Keys::Menu : Keys::Road;
}

std::optional<V2> Game::controlsRow(int row) const {
    constexpr float gap=.6f;
    std::array<float,3> lines{};
    for (int i=0,group=-1;i<Keys::Count;++i) {
        if (table[i].standard[gamepad].key.empty()) continue;
        const int column=std::clamp(table[i].group-1,0,2);
        float& line=lines[column];
        if (table[i].group!=group) line+=line>0 ? 1+gap : 1; // The name of the group.
        group=table[i].group;
        if (i==row) return V2{float(column),line};
        line+=1;
    }
    if (gamepad) {
        lines[2]+=gap;
        if (row==Keys::VibrationRow) return V2{2,lines[2]};
        lines[2]+=1;
    }
    if (!transmitter.name.empty()) {
        const int column=gamepad ? 2 : 1;
        if (!gamepad) lines[column]+=gap;
        if (row==Keys::TransmitterRow) return V2{float(column),lines[column]};
        lines[column]+=1;
    }
    const float bottom=*std::ranges::max_element(lines)+gap;
    if (row==Keys::ResetRow) return V2{0,bottom};
    if (row==Keys::BackRow) return V2{2,bottom};
    return {};
}

void Game::bindKey(std::string_view key,bool pad) {
    const auto name=Keys::name(key,playstation);
    if (!binding || name.empty()) return;
    const auto device=pad ? Keys::Gamepad : Keys::Keyboard;
    binding=!table[selection].standard[device].key.empty() && !keys.bind(selection,device,key);
    noticeTime=0;
    if (binding) notify(std::string(name)+" can't be used here");
}
} // namespace night
