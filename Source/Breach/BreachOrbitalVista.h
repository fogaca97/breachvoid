#pragma once

#include "BreachMap.h"
#include "Engine/DeveloperSettings.h"
#include "GameFramework/Actor.h"
#include "BreachOrbitalVista.generated.h"

class UStaticMeshComponent;
class UMaterialInstanceDynamic;

UCLASS(Config=Game, DefaultConfig, meta=(DisplayName="BREACH - Ambiente orbital"))
class UBreachOrbitalSettings : public UDeveloperSettings
{
    GENERATED_BODY()

public:
    // Zero-based profile indices from the map catalog.
    UPROPERTY(Config, EditAnywhere, Category="Distribuição") TArray<int32> Profiles = {5};
    UPROPERTY(Config, EditAnywhere, Category="Distribuição", meta=(ClampMin="0",ClampMax="100"))
    int32 CorridorChance = 20;
    UPROPERTY(Config, EditAnywhere, Category="Distribuição", meta=(ClampMin="0",ClampMax="100"))
    int32 RoomChance = 15;
    UPROPERTY(Config, EditAnywhere, Category="Distribuição", meta=(ClampMin="0",ClampMax="100"))
    int32 FullPanoramaChance = 5;
};

namespace BreachOrbital
{
    enum class EWindow : uint8 { Horizontal, Industrial, Chamfered, Segmented, Observation, Porthole, Gallery };
    struct FOpening
    {
        FVector2D Center;
        FVector2D Outward;
        double Width;
        int32 Sill;
        int32 Height;
        EWindow Style;
    };
    FIntVector Distribution(int32 Profile);
    TMap<int32,FOpening> Plan(const FBreachMapDescriptor& Map, const FIntVector& Chances);
}

UCLASS()
class ABreachOrbitalVista : public AActor
{
    GENERATED_BODY()

public:
    ABreachOrbitalVista();
    void Build(const FBreachMapDescriptor& Map, const FBox& Bounds, const TMap<int32,BreachOrbital::FOpening>& Openings);
    void Tick(float DeltaSeconds) override;

private:
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Planets;
    UPROPERTY() TObjectPtr<USceneComponent> Drift;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Beacon;
    FVector DriftOrigin = FVector::ZeroVector;
    double Age = 0.;
};
