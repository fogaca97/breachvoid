#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Engine/DeveloperSettings.h"
#include "BreachOperations.generated.h"

class ABreachGameMode;
class ABreachGameState;
class ABreachPlayer;
class ABreachInfected;
class UBoxComponent;
class UStaticMeshComponent;
class ULocalLightComponent;
class UExponentialHeightFogComponent;
struct FBreachMapDescriptor;

UENUM()
enum class EBreachOpTarget : uint8
{
    Sample, Robot, Power, Sabotage, Alarm, Server, Data, Signal, Cart, Cover,
    Trial, Evidence, Origin, Control, Generator, Pump, Exit, Hazard
};

struct FBreachOpPoint
{
    EBreachOpTarget Kind;
    int32 Zone;
    FVector Position;
};

struct FBreachOpPlan
{
    TArray<FBreachOpPoint> Points;
    FString Hash;
    int32 Required = 0;
    int32 Arena = INDEX_NONE;
    int32 Secret = INDEX_NONE;
    TArray<int32> MobileDoors;
    TArray<int32> PerimeterDoors;
};

namespace BreachOperations
{
    FString Label(int32 Id, int32 Hydraulic = 0);
    const TCHAR* Brief(int32 Id);
    const TCHAR* TargetLabel(EBreachOpTarget Kind);
    bool Plan(const FBreachMapDescriptor& Map, int32 Id, int32 Hydraulic, FBreachOpPlan& Out, FString& Error);
    bool Route(const FBreachMapDescriptor& Map, int32 From, int32 To, double Width,
        const TSet<int32>& Excluded, TArray<int32>& Doors);
}

UCLASS(Config=Game, DefaultConfig, meta=(DisplayName="BREACH - Operações de desenvolvimento"))
class UBreachOperationTuning : public UDeveloperSettings
{
    GENERATED_BODY()
public:
    UPROPERTY(Config, EditAnywhere, Category="Mission") float DefenseSeconds = 45;
    UPROPERTY(Config, EditAnywhere, Category="Mission") float RescueSeconds = 160;
    UPROPERTY(Config, EditAnywhere, Category="Mission") float RescueLead = 65;
    UPROPERTY(Config, EditAnywhere, Category="Mission") float SealSeconds = 100;
    UPROPERTY(Config, EditAnywhere, Category="Mission") float CollapseSeconds = 240;
    UPROPERTY(Config, EditAnywhere, Category="Mission") float EventSeconds = 12;
    UPROPERTY(Config, EditAnywhere, Category="Mission") int32 TrialKills = 30;
    UPROPERTY(Config, EditAnywhere, Category="Mission") float DeviceHealth = 90;
};

UCLASS()
class ABreachOperationTarget : public AActor
{
    GENERATED_BODY()
public:
    ABreachOperationTarget();
    void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    void Setup(int32 Id, const FBreachOpPoint& Point);
    void Resolve();
    void EnableDamage(bool bEnabled);
    FString Prompt() const;
    UPROPERTY(Replicated) int32 TargetId = INDEX_NONE;
    UPROPERTY(Replicated) int32 Zone = INDEX_NONE;
    UPROPERTY(ReplicatedUsing=Refresh) EBreachOpTarget Kind = EBreachOpTarget::Sample;
    UPROPERTY(ReplicatedUsing=Refresh) bool bResolved = false;
    UPROPERTY(ReplicatedUsing=Refresh) bool bDamageable = false;
    UPROPERTY() TObjectPtr<UBoxComponent> Bounds;
private:
    UFUNCTION() void Refresh();
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Mesh;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> StatusPanel;
};

UCLASS()
class ABreachOperation : public AActor
{
    GENERATED_BODY()
public:
    ABreachOperation();
    void Tick(float DeltaSeconds) override;
    void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    bool Initialize(ABreachGameMode& Game, int32 Id, int32 Hydraulic, const FString& ApprovedHash, FString& Error);
    void Advance(double Now, const TArray<ABreachPlayer*>& Players);
    void Interact(ABreachPlayer& Player, ABreachOperationTarget& Target);
    bool Shoot(ABreachOperationTarget& Target, float Damage);
    void EnemyKilled(const ABreachInfected& Enemy, const ABreachPlayer* Killer, int32 Weapon);
    void EnemyLost(const ABreachInfected& Enemy);
    bool TriggerEvent(int32 Kind);
    bool DoorBlocked(int32 Door) const;
    const TArray<FBreachOpPoint>& SceneryTargets() const { return PlanData.Points; }
    const TArray<int32>& SceneryMobileDoors() const { return PlanData.MobileDoors; }
    bool SuppressSpawns() const { return !bStarted || bStoppedSpawns; }
    bool CanSpawnIn(int32 Zone) const { return !bStoppedSpawns && !(Id == 5 && Phase >= 2 && Zone == PlanData.Arena); }
    bool Carrying(const ABreachPlayer& Player) const;
    ABreachOperationTarget* EscortRobot() const;
    void RobotStruck(const ABreachOperationTarget& Target);
    bool IsFinished() const { return bFinished; }
    bool ContainsInZone(int32 Zone, const FVector& Position) const;
    UPROPERTY(Replicated) int32 Id = 0;
    UPROPERTY(Replicated) FGuid RunId;
    UPROPERTY(Replicated) int32 Revision = 0;
    UPROPERTY(Replicated) int32 Phase = 0;
    UPROPERTY(Replicated) FString Objective;
    UPROPERTY(Replicated) FString Alert;
    UPROPERTY(Replicated) bool bHasPin = false;
    UPROPERTY(Replicated) FVector Pin = FVector::ZeroVector;
    UPROPERTY(Replicated) double PublicDeadline = 0;
    UPROPERTY(Replicated) bool bFinished = false;
    UPROPERTY(Replicated) bool bWon = false;
    UPROPERTY(ReplicatedUsing=ApplyLighting) bool bBlackout = false;
    UPROPERTY(ReplicatedUsing=ApplyLighting) TArray<int32> EnergizedZones;
    UFUNCTION() void ApplyLighting();
    UFUNCTION(NetMulticast, Unreliable) void BurstAt(FVector_NetQuantize Location);
private:
    ABreachOperationTarget* SpawnPoint(int32 Index);
    ABreachOperationTarget* Find(EBreachOpTarget Kind) const;
    void Update(const FString& Text, ABreachOperationTarget* Point = nullptr);
    void Extract();
    void Finish(bool bSuccess, const TCHAR* Reason);
    void ReleaseCart();
    bool CloseDoor(int32 Door);
    bool DoorwayClear(int32 Door) const;
    bool SealPerimeter(FString& Error);
    bool CheckPhysicalPlan(FString& Error);
    bool CheckMobileRoute(FString& Error);
    void LogDoorBudget() const;
    bool CoverLaneOccupied() const;
    int32 HostilesIn(int32 Zone) const;
    void RefreshStatus();
    UPROPERTY() TObjectPtr<ABreachGameMode> Mode;
    UPROPERTY() TObjectPtr<ABreachGameState> State;
    UPROPERTY() TMap<int32, TObjectPtr<ABreachOperationTarget>> Targets;
    UPROPERTY() TWeakObjectPtr<ABreachPlayer> Carrier;
    UPROPERTY() TWeakObjectPtr<ABreachInfected> Boss;
    TMap<TWeakObjectPtr<ULocalLightComponent>, float> LightLevels;
    UPROPERTY() TObjectPtr<UExponentialHeightFogComponent> EventFog;
    UPROPERTY(ReplicatedUsing=ApplyLighting) int32 EventKind = 0;
    FBreachOpPlan PlanData;
    TSet<int32> Completed;
    TSet<int32> SealedDoors;
    TSet<int32> EventDoors;
    FVector LastCarrierPosition=FVector::ZeroVector;
    TArray<FVector> RobotWaypoints;
    TMap<int32,int32> RobotDoorAtWaypoint;
    int32 RobotWaypoint=0;
    TMap<int32,float> Durability;
    double BeganAt = 0, LastTick = 0, Timer = 0, EventUntil = 0;
    double PlanWaitSince = -1;
    double NextPlanCheck = 0;
    int32 Policy = 0, NextSeal = 0, TrialCount = 0;
    bool bStarted = false, bExtract = false, bStoppedSpawns = false, bRobotStopped = false;
    bool bLightingReady = false;
};
