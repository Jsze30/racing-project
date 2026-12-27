#pragma once
#include "Drive/NSGame.h"
#include "Engine/Texture2D.h"
#include "UObject/StrongObjectPtr.h"

namespace night::host {
struct SpotifyLink;
// The Spotify app on this Mac, for the music bar. Nothing here waits for it.
class SpotifyPlayer {
    std::shared_ptr<SpotifyLink> link;
    bool awake=false,open=false,focused=false;
    int sent=-1; // The volume, 0 to 100.
    TStrongObjectPtr<UTexture2D> pictures[2]; // The cover of the last song while it fades, and of this one.
public:
    SpotifyPlayer() = default;
    SpotifyPlayer(const SpotifyPlayer&) = delete;
    SpotifyPlayer& operator=(const SpotifyPlayer&) = delete;
    ~SpotifyPlayer();
    void update(Game& game,bool focus,bool automated);
    std::array<UTexture2D*,2> covers() const {return {pictures[0].Get(),pictures[1].Get()};}
};
} // namespace night::host
