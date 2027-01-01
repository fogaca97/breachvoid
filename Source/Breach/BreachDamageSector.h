#pragma once

#include "BreachArchitectureKit.h"
#include "GameFramework/Actor.h"
#include "BreachDamageSector.generated.h"

class UAudioComponent;
class UPointLightComponent;
class USoundWaveProcedural;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialBillboardComponent;
class UParticleSystemComponent;

namespace BreachDamage
{
    enum class ECondition:uint8 { Preserved, Interrupted, Abandoned, Damaged, Destroyed, Contaminated };
    struct FSection { int32 Severity=0; int32 Pattern=0; bool bRoof=false; };
    TMap<int32,FSection> Select(const FBreachMapDescriptor& Map,bool bOrbital);
    FBox2D RoofCut(const FBreachChunk& Chunk,const FSection* Damage);
    void CutTriangles(const FBox2D& Cut,const TArray<FVector2D>& Outline,
        TArray<FVector2D>& Points,TArray<int32>& Triangles);
    void Dress(const TArray<FBreachWallSpan>& Walls,const TArray<FBreachConnection>& Doors,const FBreachChunk& Chunk,int32 Ceiling,
        const FSection& Damage,const FBox2D& Roof,int32 Seed,
        BreachArchitectureKit::FPlace Place,BreachArchitectureKit::FPlaceOriented Oriented,FVector& EffectOrigin,FVector& LeakOrigin);
    ECondition Condition(const FBreachMapDescriptor& Map,const FBreachChunk& Chunk,const TMap<int32,FSection>& Sectors);
    void DressFloor(const FBreachChunk& Chunk,int32 Seed,ECondition State,BreachArchitectureKit::FPlace Place);
    inline constexpr TCHAR Spill[] = TEXT("FacilityFloorSpill");
    inline constexpr TCHAR Field[] = TEXT("EmergencyContainmentField");
    inline constexpr TCHAR FieldMaterial[] = TEXT("/Game/Breach/Environment/Architecture/Modular/M_EmergencyField.M_EmergencyField");
    inline constexpr TCHAR ClawMark[] = TEXT("FacilityClawMark");
    inline constexpr TCHAR ClawMaterial[] = TEXT("/Game/Breach/Environment/Architecture/Modular/M_ClawMark.M_ClawMark");
}

UCLASS()
class ABreachDamageSector : public AActor
{
    GENERATED_BODY()
public:
    ABreachDamageSector();
    void Build(int32 Seed,bool bSiren,int32 Severity,bool bHasCable,const FVector& LeakOrigin);
    void Tick(float DeltaSeconds) override;
private:
    UPROPERTY() TObjectPtr<UPointLightComponent> Beacon;
    UPROPERTY() TObjectPtr<UAudioComponent> Audio;
    UPROPERTY() TObjectPtr<USoundWaveProcedural> Sound;
    UPROPERTY() TArray<TObjectPtr<UMaterialBillboardComponent>> Vapor;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Spark;
    UPROPERTY() TObjectPtr<UParticleSystemComponent> PackSparks;
    TArray<int16> Samples;
    double Age=0.;
    int32 LastSparkCycle=INDEX_NONE;
    int32 Damage=0;
};
