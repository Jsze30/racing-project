#pragma once
#include "CoreMinimal.h"
#include "Drive/NSGame.h"
#include "Drive/NSSurroundings.h"

class AActor;
class UProceduralMeshComponent;
class UMaterialInterface;
class UCameraComponent;
class UCanvas;
class UFont;
class UTexture2D;
class UTextureCube;
class USceneCaptureComponentCube;
class UWorld;
class UObject;
class ISceneViewExtension;

namespace night::host {
// Owner and its registered components live through destruction of each presenter.
class Scene {
public:
    virtual ~Scene() = default;
    virtual void update(const Game& game, bool lit, float dt) = 0; // Lit: the light of the city around the driver is known.
    virtual std::span<const Lamp> vehicleLights() const = 0;
    virtual std::span<const Lamp> streetLights() = 0;
    virtual std::vector<std::shared_ptr<const LitTile>> surroundings() const = 0; // Tiles whose light can reach the driver.
    virtual bool ready() const = 0;
    virtual const People& onFoot() const = 0; // Whom the last picture showed on their feet, for the steps after it.
};
class Lighting {
public:
    virtual ~Lighting() = default;
    virtual void backdrop(const Canvas& canvas) = 0;
    virtual void update(const Game& game, std::span<const Lamp> vehicles,
                        std::span<const Lamp> street, std::vector<std::shared_ptr<const LitTile>> tiles, float dt) = 0;
    virtual bool settled() const = 0; // Knows the light around the driver.
};
class Audio {
public:
    virtual ~Audio() = default;
    virtual void update(const Game& game,float dt) = 0;
};
TUniquePtr<Scene> createScene(AActor* owner,const Game& game);
TUniquePtr<Lighting> createLighting(AActor* owner,UCameraComponent* camera,Quality quality);
TUniquePtr<Audio> createAudio(AActor* owner);
UProceduralMeshComponent* createSky(AActor* owner);
UTextureCube* createAmbientCube();
// What lacquer and glass mirror, see Mirror.ush. The camera films only what it is told to show.
USceneCaptureComponentCube* createMirror(AActor* owner,const TCHAR* target);
void setAround(UObject* world,FName parameter,FLinearColor value);
UFont* createFont(UObject* outer);
void drawCanvas(UCanvas* target,const Canvas& canvas,UFont* font,const std::array<UTexture2D*,2>& covers={},
                TConstArrayView<UTexture2D*> appIcons={}); // In AppIconNumbers order.
void applyQuality(Quality quality,FIntPoint viewport);
void capFrames(Quality quality,bool foreground);
TSharedPtr<ISceneViewExtension> createUpscaler();
} // namespace night::host
