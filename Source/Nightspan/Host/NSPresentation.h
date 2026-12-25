#pragma once
#include "CoreMinimal.h"
#include "Drive/NSGame.h"

class AActor;
class UProceduralMeshComponent;
class UMaterialInterface;
class UCameraComponent;
class UCanvas;
class UFont;
class UTextureCube;
class UWorld;
class UObject;
class ISceneViewExtension;

namespace night::host {
// Owner and its registered components live through destruction of each presenter.
class Scene {
public:
    virtual ~Scene() = default;
    virtual void update(const Game& game, float dt, float horizontalFov) = 0;
    virtual std::span<const Lamp> vehicleLights() const = 0;
    virtual std::span<const Lamp> streetLights() = 0;
    virtual bool ready() const = 0;
};
class Lighting {
public:
    virtual ~Lighting() = default;
    virtual void backdrop(const Canvas& canvas) = 0;
    virtual void update(const Game& game, std::span<const Lamp> vehicles,
                        std::span<const Lamp> street, float dt) = 0;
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
UFont* createFont(UObject* outer);
void drawCanvas(UCanvas* target,const Canvas& canvas,UFont* font);
void applyQuality(Quality quality,FIntPoint viewport);
void capFrames(Quality quality,bool foreground);
TSharedPtr<ISceneViewExtension> createUpscaler();
} // namespace night::host
