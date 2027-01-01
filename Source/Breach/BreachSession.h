#pragma once

#include "BreachMap.h"
#include "BreachMatchSetup.h"
#include "GameFramework/GameStateBase.h"
#include "BreachSession.generated.h"

class ABreachPlayer;
class ABreachPickup;
class ABreachSupplyTerminal;
class UMaterialInstanceDynamic;
class UStaticMesh;
class UStaticMeshComponent;

UENUM(BlueprintType)
enum class EBreachDoorState : uint8 { Locked, Closed, Opening, Open, Closing };

UENUM(BlueprintType)
enum class EBreachDiscovery : uint8 { Undiscovered, Discovering, Discovered };

UENUM(BlueprintType)
enum class EBreachEncounterState : uint8 { NotRolled, Planned, Spawning, Resolved, Failed };

UENUM(BlueprintType)
enum class EBreachMission : uint8 { RestorePower, SecureContainment, Extract, Complete };

UENUM(BlueprintType)
enum class EBreachRoundState : uint8 { Ready, Planning, Spawning, Fighting, Complete, Disabled };

USTRUCT(BlueprintType)
struct FBreachZoneStatus
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="Map") bool bAccessible = false;
    UPROPERTY(BlueprintReadOnly, Category="Map") EBreachDiscovery Discovery = EBreachDiscovery::Undiscovered;
    UPROPERTY(BlueprintReadOnly, Category="Map") EBreachEncounterState Encounter = EBreachEncounterState::NotRolled;
    UPROPERTY(BlueprintReadOnly, Category="Map") int32 EncounterId = INDEX_NONE;
};

UCLASS()
class ABreachGameState : public AGameStateBase
{
    GENERATED_BODY()

public:
    ABreachGameState();
    void Tick(float DeltaSeconds) override;
    void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;

    UPROPERTY(Replicated) TArray<FVector> SceneryExclusions;
    UPROPERTY(Replicated) TArray<int32> MobileSceneryZones;
    UPROPERTY(ReplicatedUsing=OnLayout) FIntVector OrbitalDistribution = FIntVector(-2,0,0);
    UPROPERTY(ReplicatedUsing=OnLayout) FBreachMapDescriptor Layout;
    UPROPERTY(ReplicatedUsing=OnDoors, BlueprintReadOnly, Category="Map") TArray<EBreachDoorState> Doors;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="Map") TArray<FBreachZoneStatus> Zones;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="Map") EBreachMission Mission = EBreachMission::RestorePower;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="Map") EBreachRoundState RoundState = EBreachRoundState::Ready;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="Map") int32 Round = 0;
    UPROPERTY(Replicated) double NextHordeAt = 0;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="Map") int32 ActiveEnemies = 0;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="Economy") int32 Coins = 50;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="Economy") int32 DoorPrice = 50;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="Map") bool bMapReady = false;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="Map") FString Failure;
    UPROPERTY(Replicated) TArray<int32> ObjectiveMarkers;
    UPROPERTY(Replicated) TObjectPtr<class ABreachOperation> Operation;
    UPROPERTY(Replicated) int32 OperationId = 0;
    UPROPERTY(Replicated) bool bSurvival = false;
    UPROPERTY(Replicated) TArray<uint8> DoorMethods;
    UPROPERTY(Replicated) TArray<int32> AccessCards;

    UFUNCTION() void OnLayout();
    void SetDoor(int32 Id, EBreachDoorState Value, double FinishAt = 0);
    void CreditKill(int32 ResistanceTier);
    bool SpendCoins(int32 Price);
    bool PayForDoor();
    void IgnoreDoorForRoute(int32 Door, FCollisionQueryParams& Query) const;
    void ConfigureInfectedDoorTraversal(ABreachInfected& Enemy) const;
    bool DoorwayOccupied(int32 Door) const;
    UFUNCTION(NetMulticast, Unreliable) void MulticastLootSound(FVector_NetQuantize Location);
    void PlaySupplyCycle(int32 Marker);
    FBox MapBounds() const;
    static const TCHAR* RoomLabel(const FBreachChunk& Chunk);
    bool FindInteraction(const ABreachPlayer& Player, int32& DoorId, int32& MarkerId, ABreachPickup*& Pickup,
        class ABreachOperationTarget** Objective = nullptr) const;

    UFUNCTION(BlueprintCallable, Category="Map") bool ExportLayout() const;
    UFUNCTION(BlueprintCallable, Category="Map") void DrawLayoutDebug(float Duration = 20) const;

private:
    UFUNCTION() void OnDoors();
    void AssemblePolygonalLayout();
    void BuildTerrestrialBackdrop();
    UStaticMeshComponent* AddBlock(const FVector& Position, const FVector& Dimensions, const FLinearColor& Color);
    UStaticMeshComponent* AddEnvironmentSkin(UStaticMeshComponent& Block, const TCHAR* Asset, const FVector& Size);
    void ApplyDoorAppearance(int32 Id);
    void RefreshSupplyTerminals();

    UPROPERTY() TObjectPtr<UStaticMesh> Cube;
    UPROPERTY() TObjectPtr<UMaterialInterface> BlockMaterial;
    UPROPERTY() TMap<int32, TObjectPtr<UStaticMeshComponent>> DoorMeshes;
    UPROPERTY() TMap<int32, TObjectPtr<UStaticMeshComponent>> DoorLeaves;
    UPROPERTY() TMap<int32, TObjectPtr<UMaterialInstanceDynamic>> DoorHeaderMaterials;
    TMap<int32, FVector> ClosedLeafLocations;
    TSet<int32> PlayedDoorSounds;
    UPROPERTY(ReplicatedUsing=OnDoors) TArray<FVector2D> DoorAnimationTimes;
    UPROPERTY() TMap<int32, TObjectPtr<UStaticMeshComponent>> MarkerMeshes;
    UPROPERTY() TMap<int32, TObjectPtr<ABreachSupplyTerminal>> SupplyTerminals;
    FTimerHandle SupplyRefreshTimer;
    FString BuiltHash;
};

enum class EBreachEnemyOrigin : uint8 { Horde, ZoneEncounter, SearchIncident };
namespace BreachEnemies
{
    TArray<FBreachEnemyChoice> GetCatalog(const UBreachMapConfig& Config);
}
enum class EBreachEnemyState : uint8 { Reserved, Spawned, Defeated };

struct FBreachSpawnRequest
{
    int32 Id = INDEX_NONE;
    TArray<int32> Markers;
    FBreachEnemyChoice Choice;
    int32 Cursor = 0;
};

struct FBreachSpawnPlan
{
    int32 Zone = INDEX_NONE;
    TArray<FBreachSpawnRequest> Pending;
    double RetryAt = 0;
    int32 Spawned = 0;
};

struct FBreachEnemyRecord
{
    EBreachEnemyOrigin Origin = EBreachEnemyOrigin::Horde;
    EBreachEnemyState State = EBreachEnemyState::Reserved;
    int32 OriginId = INDEX_NONE;
    int32 Round = INDEX_NONE;
    int32 Zone = INDEX_NONE;
    int32 Marker = INDEX_NONE;
    double SpawnedAt = 0;
    TWeakObjectPtr<ABreachInfected> Actor;
};

class FBreachSpawnService
{
public:
    BreachMatch::FDifficulty Difficulty;
    void Reserve(FBreachSpawnPlan& Plan, const FBreachEnemyChoice& Choice, TArray<int32> Markers,
        EBreachEnemyOrigin Origin, int32 OriginId, int32 Round);
    void Process(FBreachSpawnPlan& Plan, ABreachGameState& State, const UBreachMapConfig& Config,
        const TArray<ABreachPlayer*>& Players, double Now);
    void Defeat(int32 Id);
    int32 HordeRoundFor(int32 Id) const
    {
        return Records.IsValidIndex(Id) && Records[Id].Origin==EBreachEnemyOrigin::Horde ? Records[Id].Round : INDEX_NONE;
    }
    int32 CountAlive(int32 HordeRound = INDEX_NONE) const;

private:
    TArray<FBreachEnemyRecord> Records;
    TSet<int32> ActiveRecords;
    double NextSpawnAt = 0;
    int32 LastMarker = INDEX_NONE;
    int32 LastSpawnZone = INDEX_NONE;
    FVector LastSpawnPosition = FVector::ZeroVector;
    bool bHasLastSpawnPosition = false;
    TMap<int32, int32> ActiveHordeRounds;
};

class FBreachEncounterDirector
{
public:
    void Reserve(int32 Zone, int32 SessionSeed, ABreachGameState& State, const UBreachMapConfig& Config,
        FBreachSpawnService& Spawns);
    void Tick(ABreachGameState& State, const UBreachMapConfig& Config, FBreachSpawnService& Spawns,
        const TArray<ABreachPlayer*>& Players, double Now);

private:
    TArray<FBreachSpawnPlan> Plans;
};

class FBreachHordeDirector
{
public:
    void Tick(int32 SessionSeed, ABreachGameState& State, const UBreachMapConfig& Config,
        FBreachSpawnService& Spawns, const TArray<ABreachPlayer*>& Players, double Now);

private:
    void PlanRound(int32 SessionSeed, ABreachGameState& State, const UBreachMapConfig& Config,
        FBreachSpawnService& Spawns, const TArray<ABreachPlayer*>& Players);

    FBreachSpawnPlan Plan;
    TOptional<FRandomStream> HordeDraws;
    TOptional<FRandomStream> HordePositions;
};
