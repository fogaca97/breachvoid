#include "BreachCharacterProfile.h"
#include "Kismet/GameplayStatics.h"

namespace
{
    const FString SaveSlot(TEXT("BreachCharacterProfileV1"));
    const FName MetricKeys[] = {
        TEXT("Kills"), TEXT("HordeKills"), TEXT("HordesSurvived"), TEXT("MeleeKills"),
        TEXT("RunMeleeKills"), TEXT("MissionMeleeKills"), TEXT("RoomsExplored"), TEXT("UndetectedKills"),
        TEXT("MissionExploration"), TEXT("Barricades"), TEXT("MissionDevices"), TEXT("DefenseHordes")
    };
}

void UBreachCharacterProfile::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    Data=Cast<UBreachCharacterSave>(UGameplayStatics::LoadGameFromSlot(SaveSlot,0));
    if (!Data) { Data=NewObject<UBreachCharacterSave>(this); }
}

bool UBreachCharacterProfile::CanSelect(int32 Index) const
{
    const auto* Character=BreachMatch::CharacterAt(Index);
    return Character && (Character->IsStarter() || IsPreviewEnabled() ||
        (Data && Data->Unlocked.Contains(FName(Character->Id))));
}

int32 UBreachCharacterProfile::Value(BreachMatch::ECharacterMetric Metric) const
{
    return Data ? Data->Progress.FindRef(MetricKeys[static_cast<int32>(Metric)]) : 0;
}

void UBreachCharacterProfile::Record(BreachMatch::ECharacterMetric Metric,int32 Amount,bool bBest)
{
    if (!Data || IsPreviewEnabled() || Amount<=0) { return; }
    int32& Current=Data->Progress.FindOrAdd(MetricKeys[static_cast<int32>(Metric)]);
    const int32 Next=bBest ? FMath::Max(Current,Amount) : int32(FMath::Min<int64>(int64(Current)+Amount,MAX_int32));
    bDirty |= Current!=Next;
    Current=Next;
}

void UBreachCharacterProfile::Save()
{
    if (!bDirty || !Data) { return; }
    for (const auto& Character : BreachMatch::Characters)
    {
        if (Character.IsStarter()) { continue; }
        bool bEarned=true;
        for (const auto& Requirement : Character.Requirements)
        {
            bEarned &= Value(Requirement.Metric)>=Requirement.Minimum;
        }
        if (bEarned) { Data->Unlocked.Add(FName(Character.Id)); }
    }
    bDirty=!UGameplayStatics::SaveGameToSlot(Data,SaveSlot,0);
}

bool UBreachCharacterProfile::IsPreviewEnabled() const
{
#if !UE_BUILD_SHIPPING && !UE_BUILD_TEST
    return bPreview;
#else
    return false;
#endif
}

void UBreachCharacterProfile::SetPreviewEnabled(bool bEnabled)
{
#if !UE_BUILD_SHIPPING && !UE_BUILD_TEST
    bPreview=bEnabled;
#endif
}
