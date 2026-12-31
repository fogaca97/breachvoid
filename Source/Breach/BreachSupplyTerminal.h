#pragma once

#include "BreachMap.h"
#include "GameFramework/Actor.h"
#include "BreachSupplyTerminal.generated.h"

class UMaterialInstanceDynamic;
class UStaticMeshComponent;
class UTextRenderComponent;

namespace BreachSupply
{
    inline const FVector Dimensions(75,90,150);
    FTransform Placement(const FBreachMapDescriptor& Map, const FBreachMapMarker& Marker);
}

UCLASS()
class ABreachSupplyTerminal : public AActor
{
    GENERATED_BODY()

public:
    ABreachSupplyTerminal();
    void Build(const FBreachMapMarker& Marker, int32 Id);
    void SetAvailability(bool bAvailable);
    void PlayCycle();
    void Tick(float DeltaSeconds) override;

private:
    void Refresh();
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Hatch;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Signal;
    UPROPERTY() TObjectPtr<UTextRenderComponent> Display;
    FLinearColor Accent = FLinearColor::White;
    double Elapsed = -1.;
    int32 DisplayState = INDEX_NONE;
    bool bAvailable = false;
};
