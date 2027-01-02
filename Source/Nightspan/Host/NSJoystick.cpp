#include "Host/NSJoystick.h"
#include "HAL/PlatformTime.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/CoreMisc.h"
#include <algorithm>
#include <cctype>
#include <vector>
#if PLATFORM_MAC
#include "Framework/Application/SlateApplication.h"
#include "Mac/MacSystemIncludes.h"
#import <GameController/GameController.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/hid/IOHIDLib.h>
#include <IOKit/hidsystem/IOHIDLib.h>
#endif

namespace night::host {
#if PLATFORM_MAC
struct HidJoystick {
    IONotificationPortRef port = nullptr;
    io_iterator_t arrivals = 0;
    IOHIDDeviceRef device = nullptr;
    IOHIDQueueRef changes = nullptr;
    static constexpr int QueueDepth = 512;
    CFRunLoopRef loop = nullptr;
    std::vector<IOHIDElementRef> elements; // They belong to the device. The axes come first.
    std::vector<int> usages;
    std::vector<uint8> buffer, last;
    std::string name;
    int axes = 0;
    bool reported = false, steady = false, gone = false, changed = false;
    double heard = 0;

    // Only in a mode of its own, so nothing here runs outside of update.
    static inline const CFStringRef Mode = CFSTR("NightspanTransmitter");

    ~HidJoystick() {
        close();
        if (arrivals) IOObjectRelease(arrivals);
        if (port) IONotificationPortDestroy(port);
    }

    static long number(io_service_t service, CFStringRef key) {
        long value = 0;
        const CFTypeRef property = IORegistryEntryCreateCFProperty(service,key,kCFAllocatorDefault,0);
        if (!property) return 0;
        if (CFGetTypeID(property)==CFNumberGetTypeID()) CFNumberGetValue(CFNumberRef(property),kCFNumberLongType,&value);
        else if (CFGetTypeID(property)==CFBooleanGetTypeID()) value = CFBooleanGetValue(CFBooleanRef(property));
        CFRelease(property);
        return value;
    }

    static constexpr long NanoUSB = 0x0b4e, NanoBluetooth = 0x0b4f;

    static long nano(io_service_t service) {
        if (number(service,CFSTR(kIOHIDVendorIDKey))!=0x045e) return 0;
        const long id = number(service,CFSTR(kIOHIDProductIDKey));
        return id==NanoBluetooth || id==NanoUSB ? id : 0;
    }

    // The radio reader sees whole reports. Never give it a protected device or a mixed Xbox interface.
    static bool plain(io_service_t service) {
        const long usage = number(service,CFSTR(kIOHIDPrimaryUsageKey));
        return number(service,CFSTR(kIOHIDPrimaryUsagePageKey))==kHIDPage_GenericDesktop &&
               (usage==kHIDUsage_GD_Joystick || usage==kHIDUsage_GD_GamePad || usage==kHIDUsage_GD_MultiAxisController) &&
               !number(service,CFSTR("RequiresTCCAuthorization")) && !nano(service);
    }

    template<class Found>
    void search(Found found) {
        if (!port) {
            port = IONotificationPortCreate(kIOMainPortDefault);
            if (!port) return;
            CFRunLoopAddSource(CFRunLoopGetCurrent(),IONotificationPortGetRunLoopSource(port),Mode);
        }
        if (!arrivals) {
            if (IOServiceAddMatchingNotification(port,kIOFirstMatchNotification,IOServiceMatching(kIOHIDDeviceKey),
                                                 [](void*,io_iterator_t){},nullptr,&arrivals)!=KERN_SUCCESS) return;
        }
        while (const io_service_t service = device ? 0 : IOIteratorNext(arrivals)) {
            found(service);
            IOObjectRelease(service);
        }
    }

    void watchRemoval() {
        loop = CFRunLoopGetCurrent();
        IOHIDDeviceRegisterRemovalCallback(device,[](void* context,IOReturn,void*) {static_cast<HidJoystick*>(context)->gone = true;},this);
        IOHIDDeviceScheduleWithRunLoop(device,loop,Mode);
    }

    void open(io_service_t service) {
        device = IOHIDDeviceCreate(kCFAllocatorDefault,service);
        // The engine reads everything that Apple's framework knows.
        if (!device || [GCController supportsHIDDevice:device] || IOHIDDeviceOpen(device,kIOHIDOptionsTypeNone)!=kIOReturnSuccess) {
            close();
            return;
        }
        if (const CFTypeRef product = IOHIDDeviceGetProperty(device,CFSTR(kIOHIDProductKey)); product && CFGetTypeID(product)==CFStringGetTypeID())
            name = TCHAR_TO_UTF8(*FString((__bridge NSString*)product).Left(32));
        std::erase_if(name,[](char letter) {return letter<' ' || letter>'~';});
        if (name.empty()) name = "Transmitter";
        if (const CFArrayRef all = IOHIDDeviceCopyMatchingElements(device,nullptr,kIOHIDOptionsTypeNone)) {
            for (const bool axis : {true,false}) {
                for (CFIndex i=0; i<CFArrayGetCount(all); ++i) {
                    const auto element = IOHIDElementRef(CFArrayGetValueAtIndex(all,i));
                    const auto type = IOHIDElementGetType(element);
                    const uint32 page = IOHIDElementGetUsagePage(element), usage = IOHIDElementGetUsage(element);
                    if (type!=kIOHIDElementTypeInput_Misc && type!=kIOHIDElementTypeInput_Axis && type!=kIOHIDElementTypeInput_Button) continue;
                    const bool wanted = axis ? (page==kHIDPage_GenericDesktop && usage>=kHIDUsage_GD_X && usage<=kHIDUsage_GD_Wheel) || page==kHIDPage_Simulation
                                             : page==kHIDPage_Button;
                    if (!wanted || elements.size()>=64) continue;
                    elements.push_back(element);
                    if (axis) usages.push_back(page==kHIDPage_GenericDesktop ? int(usage) : 0);
                }
                if (axis) axes = int(elements.size());
            }
            CFRelease(all);
        }
        const long size = number(service,CFSTR(kIOHIDMaxInputReportSizeKey));
        if (!axes || size<=0 || size>4096) {
            close();
            return;
        }
        buffer.assign(size,0);
        // Read edges in report order. A spring-loaded switch can go down
        // and up again between two calls to the game's input update.
        changes = IOHIDQueueCreate(kCFAllocatorDefault,device,QueueDepth,kIOHIDOptionsTypeNone);
        if (changes) {
            for (const auto element : elements) IOHIDQueueAddElement(changes,element);
            IOHIDQueueStart(changes);
        }
        IOHIDDeviceRegisterInputReportCallback(device,buffer.data(),size,
            [](void* context,IOReturn,void*,IOHIDReportType,uint32_t,uint8_t* report,CFIndex length) {
                auto& self = *static_cast<HidJoystick*>(context);
                // Whoever repeats itself word for word speaks all the time, and its silence means something.
                const bool repeat = self.reported && std::equal(report,report+length,self.last.begin(),self.last.end());
                self.steady |= repeat;
                self.changed |= !repeat;
                self.last.assign(report,report+length);
                self.reported = true;
                self.heard = FPlatformTime::Seconds();
            },this);
        watchRemoval();
    }

    void close() {
        if (changes) {
            IOHIDQueueStop(changes);
            CFRelease(changes);
            changes = nullptr;
        }
        if (device) {
            if (loop) IOHIDDeviceUnscheduleFromRunLoop(device,loop,Mode);
            IOHIDDeviceClose(device,kIOHIDOptionsTypeNone);
            CFRelease(device);
        }
        device = nullptr;
        loop = nullptr;
        elements.clear();
        usages.clear();
        last.clear();
        name.clear();
        axes = 0;
        reported = steady = gone = changed = false;
    }

    static float scaled(IOHIDElementRef element,IOHIDValueRef value) {
        return Transmitter::scaled(IOHIDValueGetIntegerValue(value),IOHIDElementGetLogicalMin(element),
                                   IOHIDElementGetLogicalMax(element),IOHIDElementGetReportSize(element));
    }

    void read(Transmitter& radio) {
        const bool first = radio.name.empty();
        radio.now.resize(elements.size(),0.f);
        int count = 0;
        if (changes) while (count<QueueDepth) {
            const auto value = IOHIDQueueCopyNextValue(changes);
            if (!value) break;
            const auto element = IOHIDValueGetElement(value);
            const auto found = std::find(elements.begin(),elements.end(),element);
            if (found!=elements.end()) {
                if (!first) radio.receive(int(found-elements.begin()),scaled(element,value));
                ++count;
            }
            CFRelease(value);
        }
        // Establish a baseline at connection and resync if a queue filled
        // or a device delivered reports without individual element events.
        const bool needSnapshot = std::exchange(changed,false) && !count;
        if (!first && !needSnapshot && count<QueueDepth) return;
        for (size_t i=0; i<elements.size(); ++i) {
            IOHIDValueRef value = nullptr;
            const auto element = elements[i];
            if (IOHIDDeviceGetValue(device,element,&value)!=kIOReturnSuccess || !value) continue;
            if (first) radio.now[i] = scaled(element,value);
            else radio.receive(int(i),scaled(element,value));
        }
    }
};

// The Nano has a keyboard and a mouse on the same service. Only queue the
// controls of its gamepad collection, never a callback for whole reports.
struct XboxPad {
    explicit XboxPad(long productId) : product(productId) {}
    const long product;
    HidJoystick hid;
    static constexpr int Hat = 6;
    static constexpr int DPad = 10, Triggers = 14, Sticks = 16;
    static constexpr std::array<std::pair<uint32,uint32>,17> inputs{{
        {kHIDPage_GenericDesktop,kHIDUsage_GD_X}, {kHIDPage_GenericDesktop,kHIDUsage_GD_Y},
        {kHIDPage_GenericDesktop,kHIDUsage_GD_Z}, {kHIDPage_GenericDesktop,kHIDUsage_GD_Rz},
        {kHIDPage_Simulation,kHIDUsage_Sim_Brake}, {kHIDPage_Simulation,kHIDUsage_Sim_Accelerator},
        {kHIDPage_GenericDesktop,kHIDUsage_GD_Hatswitch},
        {kHIDPage_Button,1}, {kHIDPage_Button,2}, {kHIDPage_Button,4}, {kHIDPage_Button,5},
        {kHIDPage_Button,7}, {kHIDPage_Button,8}, {kHIDPage_Button,11}, {kHIDPage_Button,12},
        {kHIDPage_Button,14}, {kHIDPage_Button,15}
    }};
    std::array<bool,inputs.size()> masked{};
    std::array<bool,Sticks+8> down{};
    std::array<float,Hat> axes{}, sent{};
    bool resync = false;
    bool needsAccess = false, explained = false, announced = false, prompted = false;
    uint64_t pending = 0, opened = 0;
    int attempts = 0;
    double checkAt = 0;

    bool matches(io_service_t service) const {
        if (HidJoystick::nano(service)!=product || HidJoystick::number(service,CFSTR(kIOHIDGCSyntheticDeviceKey)) ||
            HidJoystick::number(service,CFSTR(kIOHIDPrimaryUsagePageKey))!=kHIDPage_GenericDesktop ||
            HidJoystick::number(service,CFSTR(kIOHIDPrimaryUsageKey))!=kHIDUsage_GD_GamePad) return false;
        const auto transport = IORegistryEntryCreateCFProperty(service,CFSTR(kIOHIDTransportKey),kCFAllocatorDefault,0);
        if (!transport) return false;
        const bool ok = product==HidJoystick::NanoUSB ? CFEqual(transport,CFSTR(kIOHIDTransportUSBValue)) :
            CFEqual(transport,CFSTR("Bluetooth Low Energy")) || CFEqual(transport,CFSTR(kIOHIDTransportBluetoothLowEnergyValue));
        CFRelease(transport);
        return ok;
    }

    bool descriptor() {
        const auto all = IOHIDDeviceCopyMatchingElements(hid.device,nullptr,kIOHIDOptionsTypeNone);
        if (!all) return false;
        hid.elements.assign(inputs.size(),nullptr);
        IOHIDElementRef gamepad = nullptr;
        for (CFIndex i=0; i<CFArrayGetCount(all); ++i) {
            const auto element = IOHIDElementRef(CFArrayGetValueAtIndex(all,i));
            const auto type = IOHIDElementGetType(element);
            if (type!=kIOHIDElementTypeInput_Misc && type!=kIOHIDElementTypeInput_Axis && type!=kIOHIDElementTypeInput_Button) continue;
            if (IOHIDElementGetReportID(element)!=1 || IOHIDElementIsRelative(element) || IOHIDElementIsArray(element)) continue;
            const auto usage = std::pair{IOHIDElementGetUsagePage(element),IOHIDElementGetUsage(element)};
            const auto found = std::ranges::find(inputs,usage);
            if (found==inputs.end()) continue;
            auto parent = IOHIDElementGetParent(element);
            while (parent && IOHIDElementGetCollectionType(parent)!=kIOHIDElementCollectionTypeApplication)
                parent = IOHIDElementGetParent(parent);
            if (!parent || IOHIDElementGetUsagePage(parent)!=kHIDPage_GenericDesktop ||
                IOHIDElementGetUsage(parent)!=kHIDUsage_GD_GamePad) continue;
            const int slot = int(found-inputs.begin());
            const int bits = slot<4 ? 16 : slot<Hat ? 10 : slot==Hat ? 4 : 1;
            if ((gamepad && gamepad!=parent) || hid.elements[slot] || IOHIDElementGetReportSize(element)!=uint32(bits) ||
                IOHIDElementGetLogicalMin(element)!=(slot==Hat ? 1 : 0) ||
                IOHIDElementGetLogicalMax(element)!=(slot==Hat ? 8 : (1<<bits)-1)) {
                CFRelease(all);
                return false;
            }
            gamepad = parent;
            hid.elements[slot] = element;
        }
        CFRelease(all);
        return std::ranges::find(hid.elements,nullptr)==hid.elements.end();
    }

    static bool approved() {
        return IOHIDCheckAccess(kIOHIDRequestTypeListenEvent)==kIOHIDAccessTypeGranted;
    }

    void open(io_service_t service) {
        // Even creating the device can ask for Input Monitoring. Only the
        // player can opt in, in System Settings, on either transport.
        needsAccess = !approved();
        if (needsAccess) return;
        hid.device = IOHIDDeviceCreate(kCFAllocatorDefault,service);
        if (!hid.device) return;
        if (!descriptor()) {
            pending = 0;
            hid.close();
            return;
        }
        // This service can have a GCMouse but no GCController. Defer to a
        // live controller, including one that Unreal has yet to poll.
        if ([GCController controllers].count || !approved() || IOHIDDeviceOpen(hid.device,kIOHIDOptionsTypeNone)!=kIOReturnSuccess) {
            hid.close();
            return;
        }
        hid.changes = IOHIDQueueCreate(kCFAllocatorDefault,hid.device,HidJoystick::QueueDepth,kIOHIDOptionsTypeNone);
        if (!hid.changes) {
            hid.close();
            return;
        }
        for (const auto element : hid.elements) {
            IOHIDQueueAddElement(hid.changes,element);
            if (!IOHIDQueueContainsElement(hid.changes,element)) {
                hid.close();
                return;
            }
        }
        hid.watchRemoval();
        IOHIDQueueStart(hid.changes);
        snapshot(true);
    }

    void search(double now) {
        if (!pending) {
            hid.search([&](io_service_t service) {
                if (!pending && matches(service)) IORegistryEntryGetRegistryEntryID(service,&pending);
            });
            if (!pending) return;
            attempts = 0;
        } else if (now<checkAt) return;
        // Retry only the matched registry entry. An access change doesn't
        // need a reconnect, and a transient open error gets two retries.
        const auto match = IORegistryEntryIDMatching(pending);
        const auto service = match ? IOServiceGetMatchingService(kIOMainPortDefault,match) : 0;
        if (!service || [GCController controllers].count) {
            close();
        } else {
            open(service);
            if (hid.device) {
                if (std::exchange(opened,pending)!=pending) announced = prompted = false;
                hid.heard = now;
            }
            if (hid.device || (!needsAccess && ++attempts>=3)) pending = 0;
            checkAt = now+1;
        }
        if (service) IOObjectRelease(service);
    }

    void close(bool keepNotice = false) {
        if (hid.device) {
            release();
            hid.close();
        }
        if (hid.arrivals) IOObjectRelease(std::exchange(hid.arrivals,0));
        if (!keepNotice) opened = 0;
        resync = false;
        needsAccess = false;
        pending = 0;
    }

    const char* connectedNotice() const {
        return product==HidJoystick::NanoUSB ? "Xbox Nano connected via USB" : "Xbox Nano connected via Bluetooth";
    }
    const char* prompt() const {
        return product==HidJoystick::NanoUSB ? "Xbox Nano    Press a button" : "Xbox Nano    Waiting for input. Try USB-C if needed.";
    }

    void button(int index,bool pressed);
    void receive(int slot,int raw,bool sync);
    void sendAxes();
    void release();
    void snapshot(bool sync);
    bool present() const { return hid.device || pending; }
    void read(double now, bool loading, XboxPad* previous = nullptr);
};

void XboxPad::button(int index,bool pressed) {
    if (std::exchange(down[index],pressed)==pressed) return;
    using K = FGamepadKeyNames;
    static const FName keys[]{K::FaceButtonBottom,K::FaceButtonRight,K::FaceButtonLeft,K::FaceButtonTop,
        K::LeftShoulder,K::RightShoulder,K::SpecialLeft,K::SpecialRight,K::LeftThumb,K::RightThumb,
        K::DPadUp,K::DPadRight,K::DPadDown,K::DPadLeft,K::LeftTriggerThreshold,K::RightTriggerThreshold,
        K::LeftStickLeft,K::LeftStickRight,K::LeftStickDown,K::LeftStickUp,
        K::RightStickLeft,K::RightStickRight,K::RightStickDown,K::RightStickUp};
    auto& mapper = IPlatformInputDeviceMapper::Get();
    const auto user = mapper.GetPrimaryPlatformUser();
    const auto device = mapper.GetPrimaryInputDeviceForUser(user);
    auto& slate = FSlateApplication::Get();
    if (pressed) slate.OnControllerButtonPressed(keys[index],user,device,false);
    else slate.OnControllerButtonReleased(keys[index],user,device,false);
}

void XboxPad::receive(int slot,int raw,bool sync) {
    // A control already held at connection or on return to the window has to rest first.
    if (slot<Hat) {
        const bool stick = slot<4;
        float value = stick ? float(raw-(raw>=32768 ? 32768 : 32767))/32767.f : float(raw)/1023.f;
        if (slot==1 || slot==3) value = -value; // Both sticks point up in Slate.
        if (sync || masked[slot]) {
            masked[slot] = std::abs(value)>(stick ? .08f : .02f);
            return;
        }
        axes[slot] = value;
        if (!stick) button(Triggers+(slot-4),value>=.12f);
        return;
    }
    if (slot==Hat && (raw<1 || raw>8)) raw = 0;
    if (sync || masked[slot]) {
        masked[slot] = raw!=0;
        return;
    }
    if (slot==Hat) {
        button(DPad,raw==8 || raw==1 || raw==2);
        button(DPad+1,raw>=2 && raw<=4);
        button(DPad+2,raw>=4 && raw<=6);
        button(DPad+3,raw>=6 && raw<=8);
    } else button(slot-Hat-1,raw!=0);
}

void XboxPad::sendAxes() {
    // PlayerInput adds all samples received in one frame. Send just the last.
    using K = FGamepadKeyNames;
    static const FName keys[]{K::LeftAnalogX,K::LeftAnalogY,K::RightAnalogX,K::RightAnalogY,
        K::LeftTriggerAnalog,K::RightTriggerAnalog};
    auto& mapper = IPlatformInputDeviceMapper::Get();
    const auto user = mapper.GetPrimaryPlatformUser();
    const auto device = mapper.GetPrimaryInputDeviceForUser(user);
    for (int i=0; i<Hat; ++i) if (std::exchange(sent[i],axes[i])!=axes[i]) {
        FSlateApplication::Get().OnControllerAnalog(keys[i],user,device,axes[i]);
        // Unreal also sends stick directions as buttons, which switch menu hints.
        if (i<4) {
            button(Sticks+2*i,axes[i]<=-.24f);
            button(Sticks+2*i+1,axes[i]>=.24f);
        }
    }
}

void XboxPad::release() {
    for (int i=0; i<int(down.size()); ++i) button(i,false);
    axes = {};
    sendAxes();
    masked = {};
}

void XboxPad::snapshot(bool sync) {
    for (int slot=0; slot<int(inputs.size()); ++slot) {
        IOHIDValueRef value = nullptr;
        if (IOHIDDeviceGetValueWithOptions(hid.device,hid.elements[slot],&value,kIOHIDDeviceGetValueWithoutUpdate)==kIOReturnSuccess &&
            value && IOHIDValueGetTimeStamp(value)) receive(slot,int(IOHIDValueGetIntegerValue(value)),sync);
    }
}

void XboxPad::read(double now, bool loading, XboxPad* previous) {
    if (!hid.device) search(now);
    if (!hid.device) return;
    if (hid.gone || (now>=checkAt && !approved())) {
        close();
        return;
    }
    if (now>=checkAt) checkAt = now+1;

    // Release once, then drain through the first ready poll. A held control must rest before it can act again.
    if (loading && !resync) release();
    const bool sync = loading || resync;
    resync = loading;
    int count = 0;
    while (count<HidJoystick::QueueDepth) {
        const auto value = IOHIDQueueCopyNextValue(hid.changes);
        if (!value) break;
        const auto found = std::ranges::find(hid.elements,IOHIDValueGetElement(value));
        if (found!=hid.elements.end() && IOHIDValueGetTimeStamp(value)) {
            // Release the previous controls before sending the first wired input.
            if (!hid.reported && previous) previous->close();
            hid.reported = true;
            receive(int(found-hid.elements.begin()),int(IOHIDValueGetIntegerValue(value)),sync);
        }
        CFRelease(value);
        ++count;
    }
    if ((sync && !loading) || (count==HidJoystick::QueueDepth && hid.reported)) snapshot(sync);
    if (!sync && count && hid.reported) sendAxes();
}

TransmitterReader::TransmitterReader()
    : wired(std::make_unique<XboxPad>(HidJoystick::NanoUSB)),
      wireless(std::make_unique<XboxPad>(HidJoystick::NanoBluetooth)) {}
TransmitterReader::~TransmitterReader() = default;

bool TransmitterReader::gamepad() const {
    return wired->hid.reported || wireless->hid.reported;
}

void TransmitterReader::updateGamepad(Game& game,bool focused,bool native,bool loading) {
    if (!focused || native || (loading && !gamepad()) ||
        ((wired->present() || wireless->present()) && [GCController controllers].count)) {
        // Don't repeat the connection notice on each trip out of the game and back.
        wired->close(true);
        wireless->close(true);
        return;
    }
    const double now = FPlatformTime::Seconds();
    if (wired->hid.device || wireless->hid.device) CFRunLoopRunInMode(HidJoystick::Mode,0,false);
    // macOS can keep a silent Bluetooth service when the cable is plugged in.
    wired->read(now,loading,wireless.get());
    if (!wired->hid.reported) wireless->read(now,loading);
    if (loading) return;
    auto& pad = wired->present() && !wireless->hid.reported ? *wired : *wireless;
    const bool visible = game.screen==Screen::Drive || game.screen==Screen::Pause || game.screen==Screen::Controls;
    if (game.noticeTime>0) {
        for (const auto* source : {wired.get(), wireless.get()}) {
            if ((game.notice==source->prompt() && (gamepad() || !source->hid.device)) ||
                (game.notice==source->connectedNotice() && !source->hid.reported)) game.noticeTime = 0;
        }
    }
    if (!visible || game.noticeTime>0) return;
    if (gamepad() && !pad.announced) {
        game.notify(pad.connectedNotice());
        pad.announced = true;
    } else if (pad.hid.device && !pad.hid.reported && !pad.prompted && !pad.announced && now-pad.hid.heard>=3) {
        game.notify(pad.prompt());
        pad.prompted = true;
    } else if (pad.needsAccess && !pad.explained) {
        game.notify("To use Xbox Nano, allow The Racing Project in Input Monitoring");
        game.noticeTime = 5;
        pad.explained = true;
    }
}

static FString settingKey(const Transmitter& radio) {
    FString key = TEXT("Transmitter");
    for (const char letter : radio.name) if (std::isalnum(static_cast<unsigned char>(letter))) key.AppendChar(letter);
    return key+FString::Printf(TEXT("%d"),int(radio.now.size()));
}

static bool load(Transmitter& radio, std::span<const int> usages) {
    FString text;
    if (!GConfig || !GConfig->GetString(TEXT("Nightspan"),*settingKey(radio),text,GGameUserSettingsIni)) return false;
    TArray<FString> parts;
    text.ParseIntoArray(parts,TEXT(" "));
    // Repair was appended. The earlier rear view was inserted before Recover and Camera.
    const bool beforeRearView = parts.Num()==4*(Transmitter::Repair-1);
    const bool beforeRepair = beforeRearView || parts.Num()==4*Transmitter::Repair;
    if (!beforeRepair && parts.Num()!=4*Transmitter::Count) return false;
    Transmitter::Layout layout{};
    for (int i=0; i<parts.Num()/4; ++i) {
        Transmitter::Input input{FCString::Atoi(*parts[4*i]),FCString::Atof(*parts[4*i+1]),FCString::Atof(*parts[4*i+2]),FCString::Atof(*parts[4*i+3])};
        const bool usable = input.valid(i==Transmitter::Steering) && input.index<int(radio.now.size());
        if (usable) layout[i+(beforeRearView && i>=Transmitter::LookBack)] = input;
    }
    if (beforeRepair) radio.adopt(layout,usages,beforeRearView);
    else radio.layout = layout;
    return true;
}

static void save(const Transmitter& radio) {
    if (!GConfig) return;
    TArray<FString> parts;
    for (const auto& input : radio.layout) parts.Add(FString::Printf(TEXT("%d %.4f %.4f %.4f"),input.index,input.rest,input.full,input.left));
    GConfig->SetString(TEXT("Nightspan"),*settingKey(radio),*FString::Join(parts,TEXT(" ")),GGameUserSettingsIni);
    GConfig->Flush(false,GGameUserSettingsIni);
}

void TransmitterReader::update(Game& game, Controls& input, bool focused, float dt) {
    auto& radio = game.transmitter;
    if (!joystick) joystick = std::make_unique<HidJoystick>();
    auto& stick = *joystick;
    CFRunLoopRunInMode(HidJoystick::Mode,0,false);
    stick.search([&](io_service_t service) { if (HidJoystick::plain(service)) stick.open(service); });
    if (!stick.device) return;
    if (stick.gone) {
        const bool known = !radio.name.empty();
        stick.close();
        // Another one may have been waiting.
        IOObjectRelease(std::exchange(stick.arrivals,0));
        if (!known) return;
        const bool learning = game.screen==Screen::Transmitter;
        radio.lost(game,input);
        radio = {};
        if (learning) game.action(Action::Back);
        else if (game.screen==Screen::Controls && !game.controlsRow(game.selection)) game.selection = 0;
        game.notify("Transmitter disconnected");
        return;
    }
    if (!stick.reported) return; // Before the first report every stick would lie in its corner.
    stick.read(radio);
    if (radio.name.empty()) {
        radio.name = stick.name;
        radio.axes = stick.axes;
        const bool known = radio.guess(stick.usages), loaded = load(radio,stick.usages);
        if (loaded) {
            radio.automatic=false;
            radio.syncSwitches();
        }
        saved = radio.layout;
        game.notify(known || loaded ? radio.name+" connected" : radio.name+" connected    Set it up in Controls");
    }
    radio.listen(dt);
    if (radio.learning<0 && !radio.automatic && radio.layout!=saved) save(radio);
    if (radio.learning<0) saved = radio.layout;
    radio.drive(game,input,focused,stick.steady ? float(FPlatformTime::Seconds()-stick.heard) : 0.f);
}
#else
struct HidJoystick {};
struct XboxPad {};
TransmitterReader::TransmitterReader() = default;
TransmitterReader::~TransmitterReader() = default;
void TransmitterReader::updateGamepad(Game&,bool,bool,bool) {}
bool TransmitterReader::gamepad() const { return false; }
void TransmitterReader::update(Game&, Controls&, bool, float) {}
#endif
} // namespace night::host
