#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "GameFramework/Pawn.h"
#include "NightspanGameMode.generated.h"

class UCameraComponent;
class UFont;
struct FNightspanRuntime;

UCLASS()
class NIGHTSPAN_API ANightspanGameMode final : public AGameModeBase
{
    GENERATED_BODY()

public:
    ANightspanGameMode();
    virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;
};

UCLASS()
class NIGHTSPAN_API ANightspanPawn final : public APawn
{
    GENERATED_BODY()

public:
    ANightspanPawn();
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult) override;
    void DrawInstruments(UCanvas* Target) const;

private:
    void SuspendDrive();
    void UpdateLens(APlayerController* Driver, bool Cut);

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UCameraComponent> Camera;

    UPROPERTY(Transient)
    TObjectPtr<UFont> DisplayFont;

    float GarageOffsetX = 0;
    TSharedPtr<FNightspanRuntime> Runtime;
};

UCLASS()
class NIGHTSPAN_API ANightspanHUD final : public AHUD
{
    GENERATED_BODY()

public:
    virtual void DrawHUD() override;
};
