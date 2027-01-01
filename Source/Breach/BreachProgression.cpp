#include "BreachPrototype.h"

#include "Net/UnrealNetwork.h"

#include "Misc/ConfigCacheIni.h"
#include "Algo/Find.h"

namespace
{
    struct FSkillCurve
    {
        int32 Thresholds[6]={0,10,25,45,70,100};
        double Multipliers[3]={1.,1.5,2.};

        FSkillCurve()
        {
            TArray<FString> Values;
            const TCHAR* Section=TEXT("Breach.SkillProgression");
            if (GConfig && GConfig->GetArray(Section,TEXT("Thresholds"),Values,GGameIni)==6)
            {
                for (int32 I=1; I<6; ++I)
                {
                    int32 Value=Thresholds[I];
                    LexTryParseString(Value,*Values[I]);
                    Thresholds[I]=FMath::Clamp(Value,Thresholds[I-1]+1,1000000+I);
                }
            }
            if (GConfig)
            {
                GConfig->GetDouble(Section,TEXT("Cycle2Multiplier"),Multipliers[1],GGameIni);
                GConfig->GetDouble(Section,TEXT("Cycle3Multiplier"),Multipliers[2],GGameIni);
                for (int32 I=1; I<3; ++I)
                {
                    Multipliers[I]=FMath::IsFinite(Multipliers[I]) ? FMath::Clamp(Multipliers[I],1.,10.) : 1.;
                }
            }
        }
    };
}

int32 BreachSkills::Threshold(int32 Cycle,int32 Level)
{
    static const FSkillCurve Curve;
    return FMath::CeilToInt(Curve.Thresholds[FMath::Clamp(Level,1,6)-1]*Curve.Multipliers[FMath::Clamp(Cycle,1,3)-1]);
}

int32 BreachSkills::CycleStart(int32 Cycle)
{
    return (Cycle>=2 ? Threshold(1,6) : 0)+(Cycle>=3 ? Threshold(2,6) : 0);
}

bool BreachSkills::ValidateTrees()
{
    if (UE_ARRAY_COUNT(Catalog)!=75 || UE_ARRAY_COUNT(Trees)!=UE_ARRAY_COUNT(BreachMatch::Characters)) { return false; }
    TSet<int32> Initials;
    for (const FTree& Tree : Trees) { Initials.Add(Tree.Initial); }
    if (Initials.Num()!=UE_ARRAY_COUNT(Trees)) { return false; }
    for (int32 Index=0; Index<UE_ARRAY_COUNT(Trees); ++Index)
    {
        const auto& Tree=Trees[Index];
        const auto* Initial=At(Tree.Initial);
        if (!Initial || !Initial->bAvailable || FCString::Strcmp(Initial->Id,BreachMatch::Characters[Index].SkillId)!=0)
        { return false; }
        TSet<int32> Unique;
        for (const auto& Row : Tree.Rows)
        {
            for (int32 Id : Row)
            {
                const auto* Skill=At(Id);
                if (!Skill || !Skill->bAvailable || Initials.Contains(Id) || Unique.Contains(Id)) { return false; }
                Unique.Add(Id);
            }
        }
        TSet<uint64> Paths;
        for (int32 Path=0; Path<243; ++Path)
        {
            int32 Digits=Path;
            uint64 Signature=0;
            for (const auto& Row : Tree.Rows)
            {
                Signature=(Signature<<7)|Row[Digits%3];
                Digits/=3;
            }
            Paths.Add(Signature);
        }
        if (Paths.Num()!=243) { return false; }
    }
    return true;
}

void ABreachRunPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ABreachRunPlayerState, CharacterIndex);
    DOREPLIFETIME_CONDITION(ABreachRunPlayerState, XP, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(ABreachRunPlayerState, AcquiredSkills, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(ABreachRunPlayerState, ActiveSkills, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(ABreachRunPlayerState, bSkillProgressEnded, COND_OwnerOnly);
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
    if (!HasAuthority() || !CanProgressSkills() || Amount<=0 || AcquiredSkills.IsEmpty()) { return; }
    XP+=FMath::Min(Amount,MAX_int32-XP);
    ResolveAutomaticSkills();
    ForceNetUpdate();
}

int32 ABreachRunPlayerState::GetCycle() const
{
    return XP>=BreachSkills::CycleStart(3) ? 3 : XP>=BreachSkills::CycleStart(2) ? 2 : 1;
}

int32 ABreachRunPlayerState::GetCycleXP() const
{
    return FMath::Min(XP-BreachSkills::CycleStart(GetCycle()),BreachSkills::Threshold(GetCycle(),6));
}

int32 ABreachRunPlayerState::GetLevel() const
{
    for (int32 Level=6; Level>1; --Level)
    {
        if (GetCycleXP()>=BreachSkills::Threshold(GetCycle(),Level)) { return Level; }
    }
    return 1;
}

int32 ABreachRunPlayerState::GetNextLevelXP() const
{
    return BreachSkills::Threshold(GetCycle(),FMath::Min(6,GetLevel()+1));
}

int32 ABreachRunPlayerState::GetLevelStartXP() const
{
    return BreachSkills::Threshold(GetCycle(),GetLevel());
}

int32 ABreachRunPlayerState::GetThreatLevel() const
{
    return GetCycle()>1 ? 6 : GetLevel();
}

int32 ABreachRunPlayerState::UnlockedOpportunities() const
{
    return (GetCycle()-1)*5+GetLevel()-1;
}

int32 ABreachRunPlayerState::GetPendingSkills() const
{
    return CanProgressSkills() && !AcquiredSkills.IsEmpty() ?
        FMath::Max(0,UnlockedOpportunities()-GetSkillOpportunity()) : 0;
}

bool ABreachRunPlayerState::CanChooseSkill(int32 Skill) const
{
    const int32 Opportunity=GetSkillOpportunity();
    return BreachMatch::CharacterAt(CharacterIndex) && GetPendingSkills()>0 && Opportunity<10 &&
        !HasSkill(Skill) && Algo::Find(BreachSkills::Trees[CharacterIndex].Rows[Opportunity%5],Skill)!=nullptr;
}

void ABreachRunPlayerState::AcquireSkill(int32 Skill)
{
    const auto* Definition=BreachSkills::At(Skill);
    if (!Definition || !Definition->bAvailable || HasSkill(Skill)) { return; }
    AcquiredSkills.Add(Skill);
    if (auto* Pawn=GetPawn<ABreachPlayer>()) { Pawn->OnSkillAcquired(Skill); }
    if (Definition->bActive)
    {
        const int32 Empty=ActiveSkills.Find(0);
        if (Empty!=INDEX_NONE) { ActiveSkills[Empty]=Skill; }
    }
}

void ABreachRunPlayerState::ResolveAutomaticSkills()
{
    if (!BreachMatch::CharacterAt(CharacterIndex)) { return; }
    while (GetPendingSkills()>0 && GetSkillOpportunity()>=10)
    {
        const auto& Row=BreachSkills::Trees[CharacterIndex].Rows[GetSkillOpportunity()%5];
        const auto* Remaining=Algo::FindByPredicate(Row,[this](uint8 Skill){ return !HasSkill(Skill); });
        if (!Remaining) { break; }
        AcquireSkill(*Remaining);
    }
}

void ABreachRunPlayerState::ChooseSkill(int32 Opportunity,int32 Skill)
{
    if (!HasAuthority() || Opportunity!=GetSkillOpportunity() || !CanChooseSkill(Skill)) { return; }
    AcquireSkill(Skill);
    ResolveAutomaticSkills();
    ForceNetUpdate();
}

void ABreachRunPlayerState::EquipSkill(int32 Slot,int32 Skill)
{
    const auto* Definition=BreachSkills::At(Skill);
    if (!HasAuthority() || !CanProgressSkills() || !ActiveSkills.IsValidIndex(Slot) || !Definition ||
        !Definition->bActive || !HasSkill(Skill)) { return; }
    const int32 Other=ActiveSkills.Find(Skill);
    if (Other!=INDEX_NONE && Other!=Slot) { ActiveSkills.Swap(Other,Slot); }
    else { ActiveSkills[Slot]=Skill; }
    ForceNetUpdate();
}

void ABreachRunPlayerState::EndSkillProgression()
{
    if (!HasAuthority()) { return; }
    bSkillProgressEnded=true;
    ActiveSkills.Init(0,2);
    ForceNetUpdate();
}

void ABreachRunPlayerState::ResetSkillProgression()
{
    if (!HasAuthority() || !BreachMatch::CharacterAt(CharacterIndex)) { return; }
    XP=0;
    AcquiredSkills.Reset();
    ActiveSkills.Init(0,2);
    bSkillProgressEnded=false;
    AcquireSkill(BreachSkills::Trees[CharacterIndex].Initial);
    ForceNetUpdate();
}

bool ABreachPlayer::GrantXP(int32 Amount)
{
    ABreachRunPlayerState* Progress = GetPlayerState<ABreachRunPlayerState>();
    const ABreachGameState* State = GetWorld()->GetGameState<ABreachGameState>();
    if (!HasAuthority() || !Progress || !State || !State->bMapReady || State->Mission == EBreachMission::Complete ||
        Amount <= 0 || Health<=0 || !Progress->CanProgressSkills()) { return false; }

    Progress->AddXP(Amount);
    return true;
}
