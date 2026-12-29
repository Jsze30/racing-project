#pragma once
#include "CoreMinimal.h"
#include <vector>

class UTexture2D;

namespace night::host {
// Center crop on a worker. Each sRGB BGRA square is half the size of the last, largest first.
std::vector<uint8> squarePixels(TConstArrayView<uint8> data, TConstArrayView<int> sizes, bool alpha);
// Upload on the game thread. The caller keeps the texture alive.
UTexture2D* squareTexture(const std::vector<uint8>& pixels, TConstArrayView<int> sizes);
} // namespace night::host
