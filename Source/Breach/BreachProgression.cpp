#include "BreachPrototype.h"

#include "Net/UnrealNetwork.h"

namespace
{
    // 05-Catalogos.md §5.7, valores iniciais de playtest.
    constexpr int32 Thresholds[] = {0, 10, 25, 45, 70, 100};
    constexpr int32 CycleSize = Thresholds[UE_ARRAY_COUNT(Thresholds) - 1];
}

void ABreachRunPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME_CONDITION(ABreachRunPlayerState, XP, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(ABreachRunPlayerState, LastSearchRound, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(ABreachRunPlayerState, AmmoPurchases, COND_OwnerOnly);
}

int32 ABreachRunPlayerState::AmmoPrice(EBreachItemKind Kind) const
{
    const int32 Index = static_cast<int32>(Kind);
    return 45 + (AmmoPurchases.IsValidIndex(Index) ? AmmoPurchases[Index] * 10 : 0);
}

void ABreachRunPlayerState::RecordAmmoPurchase(EBreachItemKind Kind)
{
    if (!HasAuthority() || Kind == EBreachItemKind::Empty) { return; }
    if (AmmoPurchases.IsEmpty()) { AmmoPurchases.SetNum(static_cast<int32>(EBreachItemKind::Count)); }
    const int32 Index = static_cast<int32>(Kind);
    if (!AmmoPurchases.IsValidIndex(Index)) { return; }
    AmmoPurchases[Index] = FMath::Min(6, AmmoPurchases[Index] + 1);
    ForceNetUpdate();
}

void ABreachRunPlayerState::MarkSearch(int32 Round)
{
    if (!HasAuthority()) { return; }
    LastSearchRound = Round;
    ForceNetUpdate();
}

void ABreachRunPlayerState::AddXP(int32 Amount)
{
    if (HasAuthority() && Amount > 0)
    {
        XP += FMath::Min(Amount, MAX_int32 - XP);
    }
}

int32 ABreachRunPlayerState::GetCycle() const
{
    return 1 + FMath::Max(0, XP - 1) / CycleSize;
}

int32 ABreachRunPlayerState::GetCycleXP() const
{
    return XP - (GetCycle() - 1) * CycleSize;
}

int32 ABreachRunPlayerState::GetLevel() const
{
    for (int32 Index = UE_ARRAY_COUNT(Thresholds) - 1; Index > 0; --Index)
    {
        if (GetCycleXP() >= Thresholds[Index]) { return Index + 1; }
    }
    return 1;
}

int32 ABreachRunPlayerState::GetNextLevelXP() const
{
    const int32 Level = GetLevel();
    return Level < static_cast<int32>(UE_ARRAY_COUNT(Thresholds)) ? Thresholds[Level] : CycleSize;
}

int32 ABreachRunPlayerState::GetLevelStartXP() const
{
    return Thresholds[GetLevel() - 1];
}

bool ABreachPlayer::GrantXP(int32 Amount)
{
    ABreachRunPlayerState* Progress = GetPlayerState<ABreachRunPlayerState>();
    const ABreachGameState* State = GetWorld()->GetGameState<ABreachGameState>();
    if (!HasAuthority() || !Progress || !State || !State->bMapReady || State->Mission == EBreachMission::Complete ||
        Amount <= 0) { return false; }

    Progress->AddXP(Amount);
    return true;
}
