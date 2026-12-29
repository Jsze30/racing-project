#pragma once
#include "Drive/NSGame.h"
#include "Async/Future.h"
#include "Engine/Texture2D.h"
#include "UObject/StrongObjectPtr.h"

namespace night::host {
class AppIcons {
#if PLATFORM_MAC && !WITH_EDITOR
    int requested = AppIconNumbers.front();
    TFuture<TArray<uint8>> dock;
#endif
    bool opened = false;
    TFuture<std::vector<uint8>> pending[AppIconNumbers.size()];
    TStrongObjectPtr<UTexture2D> pictures[AppIconNumbers.size()];
    UTexture2D* textures[AppIconNumbers.size()]{};
public:
    void updateDock(int number);
    TConstArrayView<UTexture2D*> previews();
};
} // namespace night::host
