#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "BreachMap.generated.h"

class ABreachInfected;
class UStaticMesh;

UENUM(BlueprintType)
enum class EBreachZone : uint8 { Start, Junction, Power, Hangar, Containment, Extraction, Annex };

UENUM(BlueprintType)
enum class EBreachAccess : uint8 { Free, Power, Containment };

UENUM(BlueprintType)
enum class EBreachSocketType : uint8 { Horizontal, Vertical, Technical };

UENUM(BlueprintType)
enum class EBreachMarker : uint8 { PlayerStart, Horde, Encounter, Objective, Search };

UENUM()
enum class EBreachLootBox : uint8 { Miscellaneous, Weapon, Item };

USTRUCT(BlueprintType)
struct FBreachSocket
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category="Map") FName Id;
    UPROPERTY(EditAnywhere, Category="Map") FIntVector Cell = FIntVector::ZeroValue;
    UPROPERTY(EditAnywhere, Category="Map") FIntVector Direction = FIntVector(1, 0, 0);
    UPROPERTY(EditAnywhere, Category="Map") EBreachSocketType Type = EBreachSocketType::Horizontal;
    UPROPERTY(EditAnywhere, Category="Map") FName Profile = TEXT("Standard");
    // X is the offset along the edge, Y is the height above the floor.
    UPROPERTY(EditAnywhere, Category="Map") FVector2D Offset = FVector2D::ZeroVector;
    UPROPERTY(EditAnywhere, Category="Map") FVector2D Size = FVector2D(260, 270);
};

USTRUCT(BlueprintType)
struct FBreachModuleMarker
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category="Map") EBreachMarker Role = EBreachMarker::Horde;
    UPROPERTY(EditAnywhere, Category="Map") FIntVector Cell = FIntVector::ZeroValue;
    UPROPERTY(EditAnywhere, Category="Map") FVector Offset = FVector(0, 0, 0);
    UPROPERTY(EditAnywhere, Category="Map") FName AgentTag = NAME_None;
};

UCLASS(BlueprintType)
class UBreachChunkModule : public UPrimaryDataAsset
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, Category="Map") FName ModuleId;
    UPROPERTY(EditAnywhere, Category="Map") int32 Version = 1;
    UPROPERTY(EditAnywhere, Category="Map") EBreachZone Zone = EBreachZone::Annex;
    UPROPERTY(EditAnywhere, Category="Map") TArray<FIntVector> Footprint;
    UPROPERTY(EditAnywhere, Category="Map") TArray<int32> Rotations = {0, 1, 2, 3};
    UPROPERTY(EditAnywhere, Category="Map") TArray<FBreachSocket> Sockets;
    UPROPERTY(EditAnywhere, Category="Map") TArray<FBreachModuleMarker> Markers;
    UPROPERTY(EditAnywhere, Category="Map", meta=(ClampMin="1")) int32 Weight = 1;
    // Optional presentation actor. The builder owns gameplay collision and connectors.
    UPROPERTY(EditAnywhere, Category="Map") TSubclassOf<AActor> Presentation;
};

USTRUCT(BlueprintType)
struct FBreachEnemyChoice
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category="Spawn") FText DisplayName;
    UPROPERTY(EditAnywhere, Category="Bestiary") FName EnemyType;
    UPROPERTY(EditAnywhere, Category="Bestiary") FText Role;
    UPROPERTY(EditAnywhere, Category="Combat") int32 ResistanceTier = 0;
    // For bosses this is the health of one phase.
    UPROPERTY(EditAnywhere, Category="Combat", meta=(ClampMin="0")) int32 MaxHealth = 0;
    UPROPERTY(EditAnywhere, Category="Combat") int32 BossPhases = 0;
    UPROPERTY(EditAnywhere, Category="Combat") float AttackRange = 115.0f;
    UPROPERTY(EditAnywhere, Category="Combat") float Windup = .35f;
    UPROPERTY(EditAnywhere, Category="Combat") float Recovery = 1.0f;
    UPROPERTY(EditAnywhere, Category="Combat") float WeakpointHeight = .5f;
    UPROPERTY(EditAnywhere, Category="Combat") int32 AttackDamage = 1;
    UPROPERTY(EditAnywhere, Category="Visual") FVector BodyScale = FVector(.68, .68, 1.75);
    UPROPERTY(EditAnywhere, Category="Visual") TSoftObjectPtr<UStaticMesh> VisualMesh;
    UPROPERTY(EditAnywhere, Category="Spawn") int32 Weight = 1;
    UPROPERTY(EditAnywhere, Category="Spawn") int32 MinCount = 1;
    UPROPERTY(EditAnywhere, Category="Spawn") int32 MaxCount = 1;
    UPROPERTY(EditAnywhere, Category="Spawn") int32 MinChunks = 1;
    UPROPERTY(EditAnywhere, Category="Spawn") int32 Health = 1;
    UPROPERTY(EditAnywhere, Category="Progression", meta=(ClampMin="0")) int32 XPReward = 1;
    UPROPERTY(EditAnywhere, Category="Spawn") float Speed = 230;
    UPROPERTY(EditAnywhere, Category="Spawn") FName AgentTag = TEXT("Humanoid");
    UPROPERTY(EditAnywhere, Category="Spawn") TSubclassOf<ABreachInfected> EnemyClass;
    UPROPERTY(EditAnywhere, Category="Spawn") FLinearColor Color = FLinearColor(0.65f, 0.08f, 0.04f);
};

UCLASS(BlueprintType)
class UBreachEncounterProfile : public UPrimaryDataAsset
{
    GENERATED_BODY()

public:
    // A choice with MaxCount = 0 is an empty encounter.
    UPROPERTY(EditAnywhere, Category="Spawn") TArray<FBreachEnemyChoice> Choices;
};

UCLASS(BlueprintType)
class UBreachHordeProfile : public UPrimaryDataAsset
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, Category="Spawn") TArray<FBreachEnemyChoice> Choices;
    UPROPERTY(EditAnywhere, Category="Spawn") int32 InitialEnemies = 12;
    UPROPERTY(EditAnywhere, Category="Spawn") float EnemiesPerRound = 2.5f;
    UPROPERTY(EditAnywhere, Category="Spawn") int32 EnemiesPerExtraPlayer = 5;
    UPROPERTY(EditAnywhere, Category="Spawn") int32 GrowthStepRounds = 4;
    UPROPERTY(EditAnywhere, Category="Spawn") int32 EnemiesPerGrowthStep = 4;
    UPROPERTY(EditAnywhere, Category="Spawn", meta=(ClampMin="0")) int32 EnemiesPerThreatLevel = 1;
    UPROPERTY(EditAnywhere, Category="Spawn") int32 MaxRoundSize = 120;
    UPROPERTY(EditAnywhere, Category="Spawn") int32 InitialActiveLimit = 8;
    UPROPERTY(EditAnywhere, Category="Spawn") float ActivePerRound = .95f;
    UPROPERTY(EditAnywhere, Category="Spawn") int32 ActivePerExtraPlayer = 3;
    UPROPERTY(EditAnywhere, Category="Spawn") float InitialSpawnDelay = .65f;
    UPROPERTY(EditAnywhere, Category="Spawn") float SpawnDelayReduction = .035f;
    UPROPERTY(EditAnywhere, Category="Spawn") float MinSpawnDelay = .18f;
    UPROPERTY(EditAnywhere, Category="Spawn") int32 InitialGroupSize = 4;
    UPROPERTY(EditAnywhere, Category="Spawn") int32 GroupGrowthRounds = 5;
    UPROPERTY(EditAnywhere, Category="Spawn") int32 MaxGroupSize = 8;
    UPROPERTY(EditAnywhere, Category="Spawn") float GroupPause = .85f;
    UPROPERTY(EditAnywhere, Category="Spawn", meta=(ClampMin="200", ClampMax="1500")) float MinSpawnDistance = 800;
    UPROPERTY(EditAnywhere, Category="Spawn") float MaxSpawnDistance = 6500;
    UPROPERTY(EditAnywhere, Category="Spawn") float MaxHordeSpawnDistance = 3800;
    UPROPERTY(EditAnywhere, Category="Spawn") bool bCheckSpawnVisibility = true;
    UPROPERTY(EditAnywhere, Category="Spawn") float SpawnViewHalfAngle = 55;
    UPROPERTY(EditAnywhere, Category="Spawn") float SpawnRetryDelay = .35f;
    UPROPERTY(EditAnywhere, Category="Spawn") int32 CandidatesPerAttempt = 32;
    UPROPERTY(EditAnywhere, Category="Spawn", meta=(ClampMin="0")) float FirstWaveDelay = 3.0f;
    UPROPERTY(EditAnywhere, Category="Spawn", meta=(ClampMin="0")) float BetweenWavesDelay = 5.0f;
    UPROPERTY(EditAnywhere, Category="Spawn") bool bCountAllEnemies = false;
};

UCLASS(BlueprintType)
class UBreachMapConfig : public UPrimaryDataAsset
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, Category="Map") int32 CatalogVersion = 1;
    UPROPERTY(EditAnywhere, Category="Map") FIntPoint GridRadius = FIntPoint(4, 4);
    UPROPERTY(EditAnywhere, Category="Map") int32 ChunkSize = 1000;
    UPROPERTY(EditAnywhere, Category="Map") int32 FloorHeight = 400;
    UPROPERTY(EditAnywhere, Category="Map") int32 MinZones = 6;
    UPROPERTY(EditAnywhere, Category="Map") int32 MaxZones = 9;
    UPROPERTY(EditAnywhere, Category="Map") int32 MaxAttempts = 32;
    UPROPERTY(EditAnywhere, Category="Map") int32 PlacementBudget = 400;
    UPROPERTY(EditAnywhere, Category="Map") TArray<TObjectPtr<UBreachChunkModule>> Modules;
    UPROPERTY(EditAnywhere, Category="Spawn") TObjectPtr<UBreachEncounterProfile> Encounter;
    UPROPERTY(EditAnywhere, Category="Spawn") TMap<EBreachZone, TObjectPtr<UBreachEncounterProfile>> ZoneEncounters;
    UPROPERTY(EditAnywhere, Category="Spawn") TObjectPtr<UBreachHordeProfile> Horde;
    UPROPERTY(EditAnywhere, Category="Spawn") int32 EnemyCapacity = 36;
    UPROPERTY(EditAnywhere, Category="Spawn") float SpawnInterval = 0.10f;
    UPROPERTY(EditAnywhere, Category="Map") float DoorOpenTime = 0.65f;
};

USTRUCT()
struct FBreachChunk
{
    GENERATED_BODY()

    UPROPERTY() FIntVector Cell = FIntVector::ZeroValue;
    UPROPERTY() int32 Zone = INDEX_NONE;
    UPROPERTY() int32 Id = INDEX_NONE;
    UPROPERTY() FName ModuleId;
    UPROPERTY() int32 Rotation = 0;
    UPROPERTY() TArray<FVector2D> Outline;
    UPROPERTY() FVector2D Interior = FVector2D::ZeroVector;
    UPROPERTY() double Angle = 0;
    UPROPERTY() int32 Wing = INDEX_NONE;
    UPROPERTY() int32 Coverage = 0;
    UPROPERTY() int32 Degradation = 0;
    UPROPERTY() int32 CeilingHeight = 0;
    UPROPERTY() FString Room;
    UPROPERTY() FString Corridor;
    UPROPERTY() FString Kit;
    UPROPERTY() int32 MaterialVariant = 0;
    UPROPERTY() bool bHasProp = false;
    UPROPERTY() FVector2D Prop = FVector2D::ZeroVector;
};

USTRUCT()
struct FBreachZoneLayout
{
    GENERATED_BODY()

    UPROPERTY() EBreachZone Type = EBreachZone::Start;
    UPROPERTY() FIntVector Anchor = FIntVector::ZeroValue;
    UPROPERTY() FName ModuleId;
    UPROPERTY() int32 Rotation = 0;
    UPROPERTY() TArray<int32> Chunks;
    UPROPERTY() TSubclassOf<AActor> Presentation;
};

USTRUCT()
struct FBreachConnection
{
    GENERATED_BODY()

    UPROPERTY() int32 A = INDEX_NONE;
    UPROPERTY() int32 B = INDEX_NONE;
    UPROPERTY() EBreachAccess Rule = EBreachAccess::Free;
    UPROPERTY() FName SocketA;
    UPROPERTY() FName SocketB;
    UPROPERTY() FVector2D Offset = FVector2D::ZeroVector;
    UPROPERTY() FVector2D Size = FVector2D::ZeroVector;
    UPROPERTY() FVector2D Opening = FVector2D::ZeroVector;
    UPROPERTY() FVector2D Tangent = FVector2D::ZeroVector;
};

USTRUCT()
struct FBreachMapWing
{
    GENERATED_BODY()
    UPROPERTY() FVector2D Origin = FVector2D::ZeroVector;
    UPROPERTY() double Angle = 0;
    UPROPERTY() int32 StepCm = 50;
    UPROPERTY() TArray<int32> Chunks;
};

USTRUCT()
struct FBreachWallSpan
{
    GENERATED_BODY()
    UPROPERTY() FVector2D From = FVector2D::ZeroVector;
    UPROPERTY() FVector2D To = FVector2D::ZeroVector;
    UPROPERTY() int32 Bottom = 0;
    UPROPERTY() int32 Height = 0;
    UPROPERTY() bool bWindow = false;
    UPROPERTY() int32 Chunk = INDEX_NONE;
};

USTRUCT()
struct FBreachMapMarker
{
    GENERATED_BODY()

    UPROPERTY() int32 Zone = INDEX_NONE;
    UPROPERTY() EBreachMarker Role = EBreachMarker::Horde;
    UPROPERTY() FVector Position = FVector::ZeroVector;
    UPROPERTY() FName AgentTag;
    UPROPERTY() EBreachLootBox LootBox = EBreachLootBox::Miscellaneous;
};

USTRUCT()
struct FBreachMapDescriptor
{
    GENERATED_BODY()

    UPROPERTY() int32 GeneratorVersion = 1;
    UPROPERTY() int32 CatalogVersion = 1;
    UPROPERTY() int32 WorldSeed = 0;
    UPROPERTY() int32 AttemptIndex = INDEX_NONE;
    UPROPERTY() int32 ChunkSize = 1000;
    UPROPERTY() int32 FloorHeight = 400;
    UPROPERTY() FString ConfigHash;
    UPROPERTY() FString LayoutHash;
    UPROPERTY() TArray<FBreachChunk> Chunks;
    UPROPERTY() TArray<FBreachZoneLayout> Zones;
    UPROPERTY() TArray<FBreachConnection> Connections;
    UPROPERTY() TArray<FBreachMapMarker> Markers;
    UPROPERTY() FString MasterSeed;
    UPROPERTY() int32 Profile = 0;
    UPROPERTY() int32 SizeCategory = 0;
    UPROPERTY() int32 RequestedSize = INDEX_NONE;
    UPROPERTY() int32 MinChunks = 0;
    UPROPERTY() int32 MaxChunks = 0;
    UPROPERTY() int32 TargetChunks = 0;
    UPROPERTY() TArray<int32> Overrides;
    UPROPERTY() TArray<int32> Parameters;
    UPROPERTY() TArray<FBreachMapWing> Wings;
    UPROPERTY() TArray<FBreachWallSpan> Walls;
    UPROPERTY() double AreaM2 = 0;
    UPROPERTY() int32 Architecture = 0;
    UPROPERTY() int32 RequestedArchitecture = 0;
    UPROPERTY() int32 GenerationPreset = 0;
    UPROPERTY() int32 InsertionRoll = 0;
    UPROPERTY() TArray<int32> ArchitectureOverrides;
    UPROPERTY() double ArchitectureScore = 0;
    UPROPERTY() double Occupancy = 0;
    UPROPERTY() double InsertionRouteMeters = 0;
    UPROPERTY() int32 CorridorCount = 0;
    UPROPERTY() TArray<int32> CorridorClasses;
    UPROPERTY() double LongestCorridorMeters = 0;
    UPROPERTY() TArray<FString> RejectedCandidates;
    UPROPERTY() TArray<uint8> PlannedDoorMethods;
    UPROPERTY() TArray<FVector> PlannedCardsByDoor;

    FVector CellCenter(const FIntVector& Cell) const;
    FVector ChunkCenter(int32 Id) const;
    bool IsPolygonal() const { return !MasterSeed.IsEmpty(); }
    FString ToJson(bool bIncludeHash = true) const;
};

namespace BreachMap
{
    int32 DeriveSeed(int32 Root, const ANSICHAR* Domain, int32 Key);
    int32 NewSeed();
    bool Generate(const UBreachMapConfig& Config, int32 WorldSeed, FBreachMapDescriptor& Out, FString& Error);
    bool Validate(const FBreachMapDescriptor& Map, FString& Error);
    bool MatchesHash(const FBreachMapDescriptor& Map);
    FString HashLayout(const FBreachMapDescriptor& Map);
}
