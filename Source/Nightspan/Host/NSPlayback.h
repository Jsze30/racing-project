#pragma once

#include "Host/NSPresentation.h"

#if !UE_BUILD_SHIPPING
namespace night::host {
// Created only for explicitly requested development drives.
class Playback {
public:
    virtual ~Playback() = default;
    virtual bool usePlayerInput() const = 0;
    virtual void frame(Game& game, float& delta, Controls& controls, uint64 inputStart) = 0;
};
TUniquePtr<Playback> createPlayback(Game& game);
} // namespace night::host
#endif
