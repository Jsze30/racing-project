#include "Host/NSSpotify.h"
#include "HAL/PlatformTime.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "TextureResource.h"

#if PLATFORM_MAC
#include "Mac/MacSystemIncludes.h"
#import <AppKit/AppKit.h>
#import <Accelerate/Accelerate.h>
#import <ImageIO/ImageIO.h>
#import <CoreAudio/AudioHardware.h>
#import <CoreAudio/AudioHardwareTapping.h>
#import <CoreAudio/CATapDescription.h>
#include <atomic>
#include <functional>
#include <mutex>

// The observer that both notification centers ask for.
@interface NightspanSpotifyEar : NSObject {
@public
    std::function<void(NSNotification*)> heard;
}
- (void)hear:(NSNotification*)notification;
@end
@implementation NightspanSpotifyEar
- (void)hear:(NSNotification*)notification { heard(notification); }
@end

// Loads one cover into memory: no other address, nothing big, nothing on the disk.
@interface NightspanSpotifyCover : NSObject <NSURLSessionDataDelegate> {
@public
    std::function<void(NSData*)> done;
    NSMutableData* data;
}
@end
@implementation NightspanSpotifyCover
static constexpr int64_t Most=2<<20;
- (void)URLSession:(NSURLSession*)session task:(NSURLSessionTask*)task willPerformHTTPRedirection:(NSHTTPURLResponse*)response
        newRequest:(NSURLRequest*)request completionHandler:(void (^)(NSURLRequest*))handler { handler(nil); }
- (void)URLSession:(NSURLSession*)session dataTask:(NSURLSessionDataTask*)task didReceiveResponse:(NSURLResponse*)response
        completionHandler:(void (^)(NSURLSessionResponseDisposition))handler {
    const bool good=![response isKindOfClass:NSHTTPURLResponse.class] || static_cast<NSHTTPURLResponse*>(response).statusCode==200;
    handler(good && response.expectedContentLength<=Most ? NSURLSessionResponseAllow : NSURLSessionResponseCancel);
}
- (void)URLSession:(NSURLSession*)session dataTask:(NSURLSessionDataTask*)task didReceiveData:(NSData*)part {
    if (int64_t(data.length+part.length)>Most) [task cancel];
    else [data appendData:part];
}
- (void)URLSession:(NSURLSession*)session task:(NSURLSessionTask*)task didCompleteWithError:(NSError*)error { done(error ? nil : data); }
- (void)dealloc {
    [data release];
    [super dealloc];
}
@end

namespace night::host {
namespace {
// A code of four letters.
constexpr FourCharCode code(const char (&letters)[5]) {
    return FourCharCode(letters[0])<<24 | FourCharCode(letters[1])<<16 | FourCharCode(letters[2])<<8 | FourCharCode(letters[3]);
}

// The square middle of a picture at three sizes, the largest first, as the graphics chip wants it. Empty when it is none.
constexpr int CoverSizes[]{128,64,32};
std::vector<uint8> squares(NSData* data) {
    std::vector<uint8> pixels;
    if (!data.length) return pixels;
    CGImageSourceRef const source=CGImageSourceCreateWithData((__bridge CFDataRef)data,nullptr);
    if (!source) return pixels;
    CGImageRef const image=CGImageSourceCreateThumbnailAtIndex(source,0,(__bridge CFDictionaryRef)@{
        (__bridge NSString*)kCGImageSourceCreateThumbnailFromImageAlways:@YES,(__bridge NSString*)kCGImageSourceThumbnailMaxPixelSize:@256});
    CFRelease(source);
    if (!image) return pixels;
    CGColorSpaceRef const space=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    for (const int size:CoverSizes) {
        const std::size_t from=pixels.size();
        pixels.resize(from+size*size*4);
        CGContextRef const paper=CGBitmapContextCreate(&pixels[from],size,size,8,size*4,space,uint32(kCGImageAlphaNoneSkipFirst)|uint32(kCGBitmapByteOrder32Little));
        const double wide=CGImageGetWidth(image), tall=CGImageGetHeight(image), scale=size/std::min(wide,tall);
        CGContextSetInterpolationQuality(paper,kCGInterpolationHigh);
        CGContextDrawImage(paper,CGRectMake(.5*(size-wide*scale),.5*(size-tall*scale),wide*scale,tall*scale),image);
        CGContextRelease(paper);
        for (std::size_t i=from+3;i<pixels.size();i+=4) pixels[i]=255;
    }
    CGColorSpaceRelease(space);
    CGImageRelease(image);
    return pixels;
}
UTexture2D* texture(const std::vector<uint8>& pixels) {
    constexpr int size=CoverSizes[0];
    const uint8* from=pixels.data();
    auto* const made=UTexture2D::CreateTransient(size,size,PF_B8G8R8A8,NAME_None,TConstArrayView64<uint8>(from,size*size*4));
    for (const int smaller:CoverSizes) {
        const int bytes=smaller*smaller*4;
        if (smaller!=size) {
            auto* const mip=new FTexture2DMipMap(smaller,smaller,1);
            mip->BulkData.Lock(LOCK_READ_WRITE);
            FMemory::Memcpy(mip->BulkData.Realloc(bytes),from,bytes);
            mip->BulkData.Unlock();
            made->GetPlatformData()->Mips.Add(mip);
        }
        from+=bytes;
    }
    made->Filter=TF_Trilinear;
    made->AddressX=made->AddressY=TA_Clamp;
    made->NeverStream=true;
    made->UpdateResource();
    return made;
}

// How loud the song is from its bass to its treble, from the last 43 ms. All on the queue of the tap, and kept nowhere.
class Spectrum {
    static constexpr int Bits=11, Size=1<<Bits, Hop=512;
    FFTSetup setup=vDSP_create_fftsetup(Bits,kFFTRadix2);
    std::array<float,Size> past{},window{},frame{};
    std::array<float,Size/2> real{},imaginary{},power{};
    int at=0,fresh=0;
    float loudest=-60;
public:
    std::array<std::atomic<float>,Music::Bars> levels{};
    std::atomic<double> sounded{-10}; // When it last was more than silence.
    Spectrum() {vDSP_hann_window(window.data(),Size,vDSP_HANN_NORM);}
    ~Spectrum() {vDSP_destroy_fftsetup(setup);}
    void add(const float* samples,int frames,int channels,double rate) {
        for (int i=0;i<frames;++i) {
            float sum=0;
            for (int c=0;c<channels;++c) sum+=samples[i*channels+c];
            past[at]=sum/channels;
            at=(at+1)%Size;
            if (++fresh==Hop) {
                fresh=0;
                measure(rate);
            }
        }
    }
private:
    void measure(double rate) {
        for (int i=0;i<Size;++i) frame[i]=past[(at+i)%Size];
        float peak=0;
        vDSP_maxmgv(frame.data(),1,&peak,Size);
        if (peak>1.e-6f) sounded=FPlatformTime::Seconds();
        vDSP_vmul(frame.data(),1,window.data(),1,frame.data(),1,Size);
        DSPSplitComplex half{real.data(),imaginary.data()};
        vDSP_ctoz(reinterpret_cast<const DSPComplex*>(frame.data()),2,&half,1,Size/2);
        vDSP_fft_zrip(setup,&half,1,Bits,kFFTDirection_Forward);
        vDSP_zvmags(&half,1,power.data(),1,Size/2);
        constexpr std::array edges{40.f,59.f,87.f,129.f,191.f,282.f,417.f,616.f,911.f,1346.f,1990.f,2940.f,4350.f,6420.f,9490.f,14000.f};
        static_assert(edges.size()==Music::Bars+1);
        std::array<float,Music::Bars> loud{};
        float most=-90;
        for (int band=0;band<Music::Bars;++band) {
            const int from=std::max(1,int(edges[band]*Size/rate)), to=std::clamp(int(edges[band+1]*Size/rate),from+1,Size/2);
            float sum=0;
            for (int bin=from;bin<to;++bin) sum+=power[bin];
            // Music thins out toward the top, by about as much as this makes up for.
            loud[band]=10*std::log10(sum/(float(Size)*Size)+1.e-10f)+float(band);
            most=std::max(most,loud[band]);
        }
        // Measured against its own last seconds, so that a quiet song or a low volume moves as much as a loud one.
        loudest=std::max({most,loudest-float(2.5*Hop/rate),-72.f});
        for (int band=0;band<Music::Bars;++band) levels[band]=std::pow(sat((loud[band]-loudest+27)/27),1.5f);
    }
};
} // namespace

// Outlives the game's side of it for as long as a question to Spotify or macOS is still open.
struct SpotifyLink : std::enable_shared_from_this<SpotifyLink> {
    NSString* const app;
    const bool mayAsk;
    // Spotify is asked and told one thing after the other. The tap has queues of its own.
    dispatch_queue_t events=dispatch_queue_create("nightspan.spotify",DISPATCH_QUEUE_SERIAL);
    dispatch_queue_t tapping=dispatch_queue_create("nightspan.tap",DISPATCH_QUEUE_SERIAL);
    dispatch_queue_t sound=dispatch_queue_create("nightspan.sound",dispatch_queue_attr_make_with_qos_class(DISPATCH_QUEUE_SERIAL,QOS_CLASS_USER_INTERACTIVE,0));
    NightspanSpotifyEar* ear=nil;
    std::mutex lock;
    std::vector<Music::News> news;
    std::optional<std::vector<uint8>> cover; // The next one, empty for none.
    NSString* art=nil; // Where it is from. Only on the queue of events.
    std::atomic<bool> shown{false};
    std::atomic<int> covers{0};
    std::atomic<int> volume{0},wishes{0},attempt{0};
    std::atomic<bool> turning{false},listening{false},first{false},plays{false}; // First: the player has just opened the bar for the first time.
    Spectrum spectrum;
    AudioObjectID tap=kAudioObjectUnknown,device=kAudioObjectUnknown;
    AudioDeviceIOProcID reader=nullptr;

    SpotifyLink(NSString* id,bool ask) : app([id copy]),mayAsk(ask) {}
    ~SpotifyLink() {
        [app release];
        [art release];
        for (const auto queue:{events,tapping,sound}) dispatch_release(queue);
    }

    void tell(Music::News item) {
        const std::scoped_lock guard(lock);
        news.push_back(std::move(item));
    }
    void tell(Music::Phase phase) {tell(Music::News{.phase=phase});}
    void later(double seconds,dispatch_queue_t queue,std::function<void(SpotifyLink&)> work) {
        const std::weak_ptr<SpotifyLink> self=weak_from_this();
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW,int64_t(seconds*NSEC_PER_SEC)),queue,^{
            @autoreleasepool {if (const auto link=self.lock()) work(*link);}
        });
    }

    // Spotify tells of every change by itself, so nothing has to keep asking.
    void watch() {
        const std::weak_ptr<SpotifyLink> self=weak_from_this();
        ear=[NightspanSpotifyEar new];
        ear->heard=[self](NSNotification* notification) {if (const auto link=self.lock()) link->hear(notification);};
        NightspanSpotifyEar* const mine=ear;
        NSString* const name=[app stringByAppendingString:@".PlaybackStateChanged"];
        dispatch_async(dispatch_get_main_queue(),^{
            [NSDistributedNotificationCenter.defaultCenter addObserver:mine selector:@selector(hear:) name:name
                object:nil suspensionBehavior:NSNotificationSuspensionBehaviorDeliverImmediately];
            NSNotificationCenter* const apps=NSWorkspace.sharedWorkspace.notificationCenter;
            [apps addObserver:mine selector:@selector(hear:) name:NSWorkspaceDidLaunchApplicationNotification object:nil];
            [apps addObserver:mine selector:@selector(hear:) name:NSWorkspaceDidTerminateApplicationNotification object:nil];
        });
    }
    void leave() {
        ++attempt;
        listening=false;
        later(0,tapping,[](SpotifyLink& link) {link.closeTap();});
        NightspanSpotifyEar* const mine=ear;
        dispatch_async(dispatch_get_main_queue(),^{
            [NSDistributedNotificationCenter.defaultCenter removeObserver:mine];
            [NSWorkspace.sharedWorkspace.notificationCenter removeObserver:mine];
            [mine release];
        });
    }
    void hear(NSNotification* notification) {
        NSDictionary* const info=notification.userInfo;
        if ([notification.name hasSuffix:@".PlaybackStateChanged"]) {
            const auto text=[&](NSString* key) -> std::string {
                id value=info[key];
                return [value isKindOfClass:NSString.class] ? [value UTF8String] : "";
            };
            Music::News item{.playing=text(@"Player State")=="Playing"};
            if (*item.playing) plays=true;
            // As it starts and quits it only tells that it has stopped.
            if (info[@"Name"]) {
                item.song=Music::Song{text(@"Name"),text(@"Artist")};
                for (const double wait:{0.,1.}) later(wait,events,[](SpotifyLink& link) {link.picture();});
            }
            return tell(item);
        }
        NSRunningApplication* const other=info[NSWorkspaceApplicationKey];
        if (![other.bundleIdentifier isEqualToString:app]) return;
        if ([notification.name isEqualToString:NSWorkspaceDidLaunchApplicationNotification]) connect(true);
        else {
            ++attempt;
            tell(Music::Closed);
        }
    }

    // The next ones only on the queue of events.
    NSAppleEventDescriptor* send(FourCharCode suite,FourCharCode command,NSAppleEventDescriptor* object=nil,NSAppleEventDescriptor* data=nil) {
        NSRunningApplication* const player=[NSRunningApplication runningApplicationsWithBundleIdentifier:app].firstObject;
        if (!player) return nil;
        NSAppleEventDescriptor* const event=[NSAppleEventDescriptor appleEventWithEventClass:suite eventID:command
            targetDescriptor:[NSAppleEventDescriptor descriptorWithProcessIdentifier:player.processIdentifier]
            returnID:kAutoGenerateReturnID transactionID:kAnyTransactionID];
        if (object) [event setParamDescriptor:object forKeyword:keyDirectObject];
        if (data) [event setParamDescriptor:data forKeyword:keyAEData];
        // Only connect() may lead to a question by macOS.
        NSError* error=nil;
        NSAppleEventDescriptor* const reply=[event sendEventWithOptions:NSAppleEventSendOptions(kAEWaitReply|kAENeverInteract|kAEDoNotPromptForUserConsent)
            timeout:2 error:&error];
        if (error.code==errAEEventNotPermitted) tell(Music::Refused);
        return reply;
    }
    static NSAppleEventDescriptor* property(FourCharCode name,NSAppleEventDescriptor* of=nil) {
        NSAppleEventDescriptor* const record=[NSAppleEventDescriptor recordDescriptor];
        [record setDescriptor:[NSAppleEventDescriptor descriptorWithTypeCode:formPropertyID] forKeyword:keyAEDesiredClass];
        [record setDescriptor:[NSAppleEventDescriptor descriptorWithEnumCode:formPropertyID] forKeyword:keyAEKeyForm];
        [record setDescriptor:[NSAppleEventDescriptor descriptorWithTypeCode:name] forKeyword:keyAEKeyData];
        [record setDescriptor:of ? of : [NSAppleEventDescriptor nullDescriptor] forKeyword:keyAEContainer];
        return [record coerceToDescriptorType:typeObjectSpecifier];
    }
    bool look(bool sure) {
        const auto ask=[&](FourCharCode name,NSAppleEventDescriptor* of=nil) {
            return [send(kAECoreSuite,kAEGetData,property(name,of)) paramDescriptorForKeyword:keyDirectObject];
        };
        NSAppleEventDescriptor* const state=ask(code("pPlS"));
        if (!state) return false;
        Music::News item{.phase=Music::Ready,.playing=state.enumCodeValue==code("kPSP"),.song=Music::Song{},.sure=sure};
        if (NSAppleEventDescriptor* const level=ask(code("pVol"))) item.volume=.01f*level.int32Value;
        NSAppleEventDescriptor* const track=property(code("pTrk"));
        if (NSString* const title=ask(code("pnam"),track).stringValue) {
            item.song->title=title.UTF8String;
            if (NSString* const artist=ask(code("pArt"),track).stringValue) item.song->artist=artist.UTF8String;
        }
        if (*item.playing) plays=true;
        tell(std::move(item));
        picture();
        return true;
    }
    void picture() {
        if (!shown) return;
        NSString* place=[send(kAECoreSuite,kAEGetData,property(code("aUrl"),property(code("pTrk")))) paramDescriptorForKeyword:keyDirectObject].stringValue;
        if (!place) place=@"";
        if ([place isEqualToString:art]) return;
        [art release];
        art=[place copy];
        const int number=++covers;
        const std::weak_ptr<SpotifyLink> self=weak_from_this();
        const auto show=[self,number](std::vector<uint8> pixels) {
            const auto link=self.lock();
            if (!link || number!=link->covers) return;
            const std::scoped_lock guard(link->lock);
            link->cover=std::move(pixels);
        };
        NSURL* const url=[NSURL URLWithString:place];
        bool ours=false;
        for (NSString* const host in @[@"scdn.co",@"spotifycdn.com"])
            ours|=[url.host isEqualToString:host] || [url.host hasSuffix:[@"." stringByAppendingString:host]];
        ours&=[url.scheme isEqualToString:@"https"];
#if !UE_BUILD_SHIPPING
        ours|=!mayAsk && [url.scheme isEqualToString:@"data"]; // The stand-in sends its picture along.
#endif
        if (!ours) return show({});
        NSURLSessionConfiguration* const quiet=NSURLSessionConfiguration.ephemeralSessionConfiguration;
        quiet.URLCache=nil;
        quiet.timeoutIntervalForResource=15;
        NightspanSpotifyCover* const loader=[[NightspanSpotifyCover new] autorelease];
        loader->data=[NSMutableData new];
        loader->done=[show](NSData* data) {show(squares(data));};
        NSURLSession* const session=[NSURLSession sessionWithConfiguration:quiet delegate:loader delegateQueue:nil];
        [[session dataTaskWithURL:url] resume];
        [session finishTasksAndInvalidate];
    }
    void connect(bool ask) {
        const int turn=++attempt;
        later(0,events,[=](SpotifyLink& link) {link.reach(ask,turn,80);});
    }
    void reach(bool ask,int turn,int tries) {
        if (turn!=attempt) return;
        if (![NSWorkspace.sharedWorkspace URLForApplicationWithBundleIdentifier:app]) return tell(Music::Missing);
        NSRunningApplication* const player=[NSRunningApplication runningApplicationsWithBundleIdentifier:app].firstObject;
        if (!player) return tell(Music::Closed);
        NSAppleEventDescriptor* const target=[NSAppleEventDescriptor descriptorWithProcessIdentifier:player.processIdentifier];
        const auto allowed=[&](bool question) {return AEDeterminePermissionToAutomateTarget(target.aeDesc,typeWildCard,typeWildCard,question);};
        OSStatus status=allowed(false);
        if (status==errAEEventWouldRequireUserConsent) {
            tell(Music::Asking);
            if (!ask || !mayAsk) return;
            status=allowed(true); // Returns with the player's answer.
        }
        if (status==errAEEventNotPermitted) return tell(Music::Refused);
        [art release];
        art=nil;
        if (status==noErr && look(false)) {
            if (first.exchange(false)) welcome(4);
            return;
        }
        // It takes a moment to answer after its start.
        if (tries<=0) tell(Music::Closed);
        else later(.25,events,[=](SpotifyLink& link) {link.reach(ask,turn,tries-1);});
    }

    // Right after its own start Spotify takes the command and does nothing, so it counts once there is something playing.
    void welcome(int tries) {
        const int before=wishes;
        plays=false;
        NSAppleEventDescriptor* const reply=send(code("spfy"),code("PCtx"),[NSAppleEventDescriptor descriptorWithString:@"spotify:playlist:6uQ9XSaa95lpEYUzsnCgRK"]);
        const bool failed=[reply paramDescriptorForKeyword:keyErrorNumber].int32Value!=0;
        later(2.5,events,[=](SpotifyLink& link) {
            link.look(true);
            // Whoever presses a button by then has taken over.
            if (link.wishes!=before || (link.plays && !failed)) link.tell(Music::News{.started=true});
            else if (tries>1) link.welcome(tries-1);
        });
    }

    void start() {
        NSURL* const place=[NSWorkspace.sharedWorkspace URLForApplicationWithBundleIdentifier:app];
        if (!place) return tell(Music::Missing);
        // The game stays in front.
        NSWorkspaceOpenConfiguration* const how=[NSWorkspaceOpenConfiguration configuration];
        how.activates=NO;
        how.addsToRecentItems=NO;
        const auto self=shared_from_this();
        [NSWorkspace.sharedWorkspace openApplicationAtURL:place configuration:how completionHandler:^(NSRunningApplication*,NSError* error) {
            if (error) self->tell(Music::Closed);
            else self->connect(true);
        }];
    }
    void wish(FourCharCode command) {
        const int number=++wishes;
        const double asked=FPlatformTime::Seconds();
        later(0,events,[=](SpotifyLink& link) {
            // After a hang nobody wants what they pressed back then.
            if (FPlatformTime::Seconds()-asked<4) link.send(code("spfy"),command);
        });
        // Its answer right away would still be the old song.
        later(1.4,events,[=](SpotifyLink& link) {if (number==link.wishes) link.look(true);});
    }
    void turn(int level) {
        volume=level;
        if (turning.exchange(true)) return; // The one on its way takes this value along.
        later(0,events,[](SpotifyLink& link) {
            link.turning=false;
            link.send(kAECoreSuite,kAESetData,property(code("pVol")),[NSAppleEventDescriptor descriptorWithInt32:link.volume]);
        });
    }

    void listen(bool on) {
        if (listening.exchange(on)==on) return;
        later(0,tapping,[](SpotifyLink& link) {link.listening ? link.openTap() : link.closeTap();});
    }
    // The rest only on the queue for tapping. macOS asks the player at the first one.
    void openTap() {
        if (!listening || tap!=kAudioObjectUnknown) return;
        if (@available(macOS 14.4,*)) {
            NSArray<NSNumber*>* const players=processes();
            // It joins the audio system with its first sound.
            if (!players.count) return later(1,tapping,[](SpotifyLink& link) {link.openTap();});
            CATapDescription* const what=[[[CATapDescription alloc] initStereoMixdownOfProcesses:players] autorelease];
            what.name=@"Nightspan sound bars";
            what.privateTap=YES;
            what.muteBehavior=CATapUnmuted;
            if (AudioHardwareCreateProcessTap(what,&tap)!=noErr) return closeTap();
            NSDictionary* const parts=@{
                @kAudioAggregateDeviceNameKey:@"Nightspan sound bars",
                @kAudioAggregateDeviceUIDKey:NSUUID.UUID.UUIDString,
                @kAudioAggregateDeviceIsPrivateKey:@YES,
                @kAudioAggregateDeviceTapAutoStartKey:@YES,
                @kAudioAggregateDeviceTapListKey:@[@{@kAudioSubTapUIDKey:what.UUID.UUIDString,@kAudioSubTapDriftCompensationKey:@YES}]
            };
            if (AudioHardwareCreateAggregateDevice((__bridge CFDictionaryRef)parts,&device)!=noErr) return closeTap();
            AudioStreamBasicDescription format{};
            UInt32 size=sizeof(format);
            const AudioObjectPropertyAddress formatOf{kAudioTapPropertyFormat,kAudioObjectPropertyScopeGlobal,kAudioObjectPropertyElementMain};
            if (AudioObjectGetPropertyData(tap,&formatOf,0,nullptr,&size,&format)!=noErr || format.mSampleRate<=0) return closeTap();
            const double rate=format.mSampleRate;
            const std::weak_ptr<SpotifyLink> self=weak_from_this();
            const OSStatus made=AudioDeviceCreateIOProcIDWithBlock(&reader,device,sound,
                ^(const AudioTimeStamp*,const AudioBufferList* input,const AudioTimeStamp*,AudioBufferList*,const AudioTimeStamp*) {
                    const auto link=self.lock();
                    if (!link || !input->mNumberBuffers) return;
                    const AudioBuffer& buffer=input->mBuffers[0];
                    if (buffer.mData && buffer.mNumberChannels)
                        link->spectrum.add(static_cast<const float*>(buffer.mData),int(buffer.mDataByteSize/sizeof(float)/buffer.mNumberChannels),
                                           int(buffer.mNumberChannels),rate);
                });
            if (made!=noErr || AudioDeviceStart(device,reader)!=noErr) closeTap();
        }
    }
    NSArray<NSNumber*>* processes() {
        NSMutableArray<NSNumber*>* const found=[NSMutableArray array];
        const auto address=[](AudioObjectPropertySelector which) {
            return AudioObjectPropertyAddress{which,kAudioObjectPropertyScopeGlobal,kAudioObjectPropertyElementMain};
        };
        const auto list=address(kAudioHardwarePropertyProcessObjectList), name=address(kAudioProcessPropertyBundleID);
        UInt32 size=0;
        if (AudioObjectGetPropertyDataSize(kAudioObjectSystemObject,&list,0,nullptr,&size)!=noErr) return found;
        std::vector<AudioObjectID> all(size/sizeof(AudioObjectID));
        if (AudioObjectGetPropertyData(kAudioObjectSystemObject,&list,0,nullptr,&size,all.data())!=noErr) return found;
        for (const AudioObjectID process:all) {
            CFStringRef id=nullptr;
            UInt32 room=sizeof(id);
            if (AudioObjectGetPropertyData(process,&name,0,nullptr,&room,&id)!=noErr || !id) continue;
            // Its helpers have longer names that begin the same.
            if ([(__bridge NSString*)id hasPrefix:app]) [found addObject:@(process)];
            CFRelease(id);
        }
        return found;
    }
    void closeTap() {
        if (reader) {
            AudioDeviceStop(device,reader);
            AudioDeviceDestroyIOProcID(device,reader);
        }
        if (device!=kAudioObjectUnknown) AudioHardwareDestroyAggregateDevice(device);
        if (@available(macOS 14.4,*)) if (tap!=kAudioObjectUnknown) AudioHardwareDestroyProcessTap(tap);
        reader=nullptr;
        device=tap=kAudioObjectUnknown;
    }
};

SpotifyPlayer::~SpotifyPlayer() {
    if (link) link->leave();
}

void SpotifyPlayer::update(Game& game,bool focus,bool automated) {
    Music& music=game.music;
    NSString* app=@"com.spotify.client";
#if !UE_BUILD_SHIPPING
    // Another app that takes the same commands, for a test. A replay never asks the player of this Mac for anything.
    if (FString other; FParse::Value(FCommandLine::Get(),TEXT("NightSpotify="),other)) app=other.GetNSString();
    else
#endif
    if (automated) return;
    if (music.phase==Music::None) music.phase=Music::Closed;
    // A bar still open from the last time was not opened by the player.
    if (!std::exchange(awake,true)) open=music.shown;
    const bool opened=!std::exchange(open,music.shown) && music.shown;
    const bool returned=!std::exchange(focused,focus) && focus;
    // Until the bar is opened for the first time, macOS and Spotify hear nothing of the game.
    if (!music.met) return;
    const bool fresh=!link;
    if (fresh) {
        link=std::make_shared<SpotifyLink>(app,!automated);
        link->watch();
    }
    link->shown=music.shown;
    if (opened || !music.shown) link->first=opened && !music.started;
    if (fresh) link->connect(music.shown);
    else if (music.shown && (opened || returned) && music.phase!=Music::Opening) link->connect(true);

    for (const Action wish:std::exchange(music.wishes,{})) {
        if (wish!=Action::MusicPlay) link->wish(wish==Action::MusicNext ? code("Next") : code("Prev"));
        else if (music.phase==Music::Opening) link->start();
        else link->wish(music.playing ? code("Play") : code("Paus"));
    }
    if (const int level=int(std::lround(100*music.volume)); music.phase==Music::Ready && level!=sent) link->turn(level);
    std::vector<Music::News> news;
    std::optional<std::vector<uint8>> cover;
    {
        const std::scoped_lock guard(link->lock);
        news.swap(link->news);
        cover.swap(link->cover);
    }
    for (const auto& item:news) music.hear(item);
    if (music.phase!=Music::Ready) cover=pictures[1] ? std::optional(std::vector<uint8>{}) : std::nullopt;
    if (cover && (pictures[1] || !cover->empty())) {
        pictures[0]=pictures[1];
        pictures[1].Reset(cover->empty() ? nullptr : texture(*cover));
        music.picture(pictures[1].IsValid());
    } else if (music.developed>=1) pictures[0].Reset();
    sent=int(std::lround(100*music.volume));

    // Only while there is something to see of it.
    link->listen(link->mayAsk && music.phase==Music::Ready && music.open(game) && music.playing);
    if (link->listening && FPlatformTime::Seconds()-link->spectrum.sounded<1.5) {
        std::array<float,Music::Bars> levels;
        for (int i=0;i<Music::Bars;++i) levels[i]=link->spectrum.levels[i];
        music.levels=levels;
    } else music.levels.reset();
}
} // namespace night::host

#else
namespace night::host {
struct SpotifyLink {};
SpotifyPlayer::~SpotifyPlayer() = default;
void SpotifyPlayer::update(Game&,bool,bool) {}
} // namespace night::host
#endif
