#pragma once

#include "BreachMap.h"
#include "BreachLootBoxes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "BreachMapV2.generated.h"

namespace BreachMapV2
{
    enum EParameter : uint8 { Coherence, Geometry, Angular, Offset, Compactness, Outdoor, Corridor, Loops,
        Identity, Diversity, Degradation, TallRooms, ParameterCount };

    struct FRequest
    {
        uint64 Seed = 0;
        int32 Profile = 0;
        int32 Size = INDEX_NONE;
        TArray<int32> Overrides;
        int32 Version = 0; // 0 resolves to the development default
        int32 Organization = 0;
        int32 Preset = 0;
        int32 InsertionRoll = 0;
        int32 PreferredAttempt = INDEX_NONE;
        int32 Operation = 0;
        int32 Hydraulic = 0;
        bool bSurvival = false;
        TArray<int32> Architectural;
        TArray<FBreachLootBoxWeights> LootBoxes = GetDefault<UBreachLootBoxSettings>()->Rooms;
    };

    struct FProfile
    {
        FString Id;
        FString Name;
        int32 Size = 0;
        TArray<int32> Defaults;
    };

    uint64 NewSeed();
    bool ReadSeed(const FString& Text, uint64& Seed);
    bool GetProfile(int32 Index, FProfile& Profile, FString& Error);
    const TCHAR* SizeLabel(int32 Index);
    const TCHAR* ParameterLabel(int32 Index);
    int32 ParameterMax(int32 Profile, int32 Index);
    FString Options(const FRequest& Request);
    bool ReadOptions(int32 Profile, const FString& Options, FRequest& Request, FString& Error);
    bool Generate(const FRequest& Request, FBreachMapDescriptor& Out, FString& Error, const TAtomic<bool>* Cancel = nullptr);
    bool GenerateSelected(const FRequest& Request, FBreachMapDescriptor& Out, FString& Error, const TAtomic<bool>* Cancel = nullptr);
    bool Validate(const FBreachMapDescriptor& Map, FString& Error);
    bool Triangulate(const TArray<FVector2D>& Polygon, TArray<int32>& Indices);
}

UCLASS()
class UBreachMapTravel : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    void Approve(const FBreachMapDescriptor& Manifest) { Approved = Manifest; }
    bool Consume(const FString& Hash, int32 Profile, FBreachMapDescriptor& Out);

private:
    UPROPERTY() FBreachMapDescriptor Approved;
};
