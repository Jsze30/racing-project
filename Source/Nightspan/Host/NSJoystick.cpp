#include "Host/NSJoystick.h"
#include "HAL/PlatformTime.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/CoreMisc.h"
#include <algorithm>
#include <cctype>
#include <vector>
#if PLATFORM_MAC
#include "Mac/MacSystemIncludes.h"
#import <GameController/GameController.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/hid/IOHIDLib.h>
#endif

namespace night::host {
#if PLATFORM_MAC
struct HidJoystick {
    IONotificationPortRef port = IONotificationPortCreate(kIOMainPortDefault);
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
        IONotificationPortDestroy(port);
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

    // The registry tells what something is without opening it. macOS asks for permission as soon as anyone looks closer at
    // a keyboard, so whatever it guards has to be passed over here.
    static bool plain(io_service_t service) {
        const long usage = number(service,CFSTR(kIOHIDPrimaryUsageKey));
        return number(service,CFSTR(kIOHIDPrimaryUsagePageKey))==kHIDPage_GenericDesktop &&
               (usage==kHIDUsage_GD_Joystick || usage==kHIDUsage_GD_GamePad || usage==kHIDUsage_GD_MultiAxisController) &&
               !number(service,CFSTR("RequiresTCCAuthorization"));
    }

    void search() {
        if (!arrivals) {
            CFRunLoopAddSource(CFRunLoopGetCurrent(),IONotificationPortGetRunLoopSource(port),Mode);
            if (IOServiceAddMatchingNotification(port,kIOFirstMatchNotification,IOServiceMatching(kIOHIDDeviceKey),
                                                 [](void*,io_iterator_t){},nullptr,&arrivals)!=KERN_SUCCESS) return;
        }
        while (const io_service_t service = device ? 0 : IOIteratorNext(arrivals)) {
            if (plain(service)) open(service);
            IOObjectRelease(service);
        }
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
        loop = CFRunLoopGetCurrent();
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
        IOHIDDeviceRegisterRemovalCallback(device,[](void* context,IOReturn,void*) {static_cast<HidJoystick*>(context)->gone = true;},this);
        IOHIDDeviceScheduleWithRunLoop(device,loop,Mode);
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

TransmitterReader::TransmitterReader() = default;
TransmitterReader::~TransmitterReader() = default;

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
    stick.search();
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
TransmitterReader::TransmitterReader() = default;
TransmitterReader::~TransmitterReader() = default;
void TransmitterReader::update(Game&, Controls&, bool, float) {}
#endif
} // namespace night::host
