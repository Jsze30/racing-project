#include "Host/NSAppIcons.h"
#include "Host/NSPictures.h"
#include "Async/Async.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#if PLATFORM_MAC
#include "Mac/MacSystemIncludes.h"
#import <AppKit/AppKit.h>
#endif

namespace night::host {
namespace {
constexpr int IconSizes[]{512,256,128,64,32};

TArray<uint8> readIcon(int number) {
    const FString path = FPaths::ProjectContentDir() / FString::Printf(TEXT("AppIcons/%d.png"),number);
    TArray<uint8> bytes;
    if (!FFileHelper::LoadFileToArray(bytes,*path)) return {};
    return bytes;
}
} // namespace

void AppIcons::updateDock(int number) {
#if PLATFORM_MAC && !WITH_EDITOR
    NSData* data=nil;
    if (requested!=number) {
        requested=number;
        // A late read of the previous choice must never undo a newer one.
        if (number!=AppIconNumbers.front()) {
            dock=Async(EAsyncExecution::ThreadPool,[number] {return readIcon(number);});
            return;
        }
        dock={};
    } else {
        if (!dock.IsReady()) return;
        const auto bytes=dock.Consume();
        if (!bytes.IsEmpty()) data=[NSData dataWithBytes:bytes.GetData() length:bytes.Num()];
    }
    // nil restores the signed bundle's original icon.
    dispatch_async(dispatch_get_main_queue(),^{
        NSImage* const icon=data ? [[NSImage alloc] initWithData:data] : nil;
        NSApp.applicationIconImage=icon;
        [icon release];
    });
#endif
}

TConstArrayView<UTexture2D*> AppIcons::previews() {
    if (!std::exchange(opened,true)) {
        for (std::size_t i=0; i<AppIconNumbers.size(); ++i) {
            pending[i]=Async(EAsyncExecution::ThreadPool,[number=AppIconNumbers[i]] {
                const auto bytes=readIcon(number);
                return squarePixels(bytes,IconSizes,true);
            });
        }
    }
    for (std::size_t i=0; i<AppIconNumbers.size(); ++i) {
        if (!pending[i].IsReady()) continue;
        pictures[i].Reset(squareTexture(pending[i].Consume(),IconSizes));
        textures[i]=pictures[i].Get();
    }
    return textures;
}
} // namespace night::host
