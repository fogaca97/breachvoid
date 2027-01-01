#include "BreachPrototype.h"
#include "BreachSkillTuning.h"
#include "GameFramework/PlayerController.h"

namespace
{
    int32 SelectedSkill(const ABreachRunPlayerState& State,int32 Cursor)
    {
        const int32 Index=State.GetCharacterIndex();
        if (!BreachMatch::CharacterAt(Index) || Cursor<0 || Cursor>15) { return 0; }
        const auto& Tree=BreachSkills::Trees[Index];
        return Cursor==0 ? Tree.Initial : Tree.Rows[(Cursor-1)/3][(Cursor-1)%3];
    }
}

void ABreachPlayer::ToggleSkills()
{
    if (CloseSkills()) { return; }
    const auto* Profile=GetPlayerState<ABreachRunPlayerState>();
    const auto* State=GetWorld()->GetGameState<ABreachGameState>();
    if (!State || !State->bMapReady || !Profile || !BreachMatch::CharacterAt(Profile->GetCharacterIndex())) { return; }
    CloseInventory();
    bMapOpen=false;
    ReleaseHeldActions();
    bSkillsOpen=true;
    SkillCursor=0;
    if (Profile->GetPendingSkills()>0)
    {
        const int32 First=1+3*(Profile->GetSkillOpportunity()%5);
        for (int32 Column=0; Column<3; ++Column)
        {
            if (Profile->CanChooseSkill(SelectedSkill(*Profile,First+Column))) { SkillCursor=First+Column; break; }
        }
    }
}

bool ABreachPlayer::CloseSkills()
{
    const bool bWasOpen=bSkillsOpen;
    bSkillsOpen=false;
    return bWasOpen;
}

void ABreachPlayer::SkillLeft()
{
    if (bSkillsOpen && SkillCursor>0) { SkillCursor=1+((SkillCursor-1)/3)*3+(SkillCursor+1)%3; }
}

void ABreachPlayer::SkillRight()
{
    if (bSkillsOpen && SkillCursor>0) { SkillCursor=1+((SkillCursor-1)/3)*3+SkillCursor%3; }
}

void ABreachPlayer::SkillUp()
{
    if (bSkillsOpen) { SkillCursor=FMath::Max(0,SkillCursor-3); }
}

void ABreachPlayer::SkillDown()
{
    if (bSkillsOpen) { SkillCursor=SkillCursor==0 ? 1 : FMath::Min(12+(SkillCursor-1)%3+1,SkillCursor+3); }
}

void ABreachPlayer::ConfirmSkill()
{
    if (const auto* Profile=GetPlayerState<ABreachRunPlayerState>(); bSkillsOpen && Profile)
    {
        const int32 Skill=SelectedSkill(*Profile,SkillCursor);
        if (Profile->CanChooseSkill(Skill)) { ServerChooseSkill(Profile->GetSkillOpportunity(),Skill); }
        else if (HasGameplaySkill(Skill) && !GetSkillSpecialization(Skill) && (Skill==31 || Skill==56 || Skill==57))
        {
            const int32 Limit=Skill==31 ? 3 : Skill==56 ? 2 : BreachSkillTuning::WeaponCategories().Num();
            ServerSkillSpecialization(Skill,1+SkillSpecializationPreview%Limit);
        }
    }
}

void ABreachPlayer::ActiveSkillOne() { HandleActiveSkill(0); }
void ABreachPlayer::ActiveSkillTwo() { HandleActiveSkill(1); }

void ABreachPlayer::HandleActiveSkill(int32 Slot)
{
    const auto* Profile=GetPlayerState<ABreachRunPlayerState>();
    if (!Profile || Health<=0) { return; }
    if (bSkillsOpen)
    {
        const int32 Skill=SelectedSkill(*Profile,SkillCursor);
        const auto* Definition=BreachSkills::At(Skill);
        if (HasGameplaySkill(Skill) && !GetSkillSpecialization(Skill) && (Skill==31 || Skill==56 || Skill==57))
        {
            const int32 Limit=Skill==31 ? 3 : Skill==56 ? 2 : BreachSkillTuning::WeaponCategories().Num();
            SkillSpecializationPreview=(SkillSpecializationPreview+(Slot==0 ? Limit-1 : 1))%Limit;
            return;
        }
        if (Definition && Definition->bActive && Profile->HasSkill(Skill)) { ServerEquipSkill(Slot,Skill); }
    }
    else if (!bInventoryOpen && !bMapOpen) { ServerActivateSkill(Slot); }
}

void ABreachPlayer::ServerChooseSkill_Implementation(int32 Opportunity,int32 Skill)
{
    const auto* State=GetWorld()->GetGameState<ABreachGameState>();
    if (Health<=0 || !State || !State->bMapReady || State->Mission==EBreachMission::Complete) { return; }
    if (auto* Profile=GetPlayerState<ABreachRunPlayerState>()) { Profile->ChooseSkill(Opportunity,Skill); }
}

void ABreachPlayer::ServerEquipSkill_Implementation(int32 Slot,int32 Skill)
{
    const auto* State=GetWorld()->GetGameState<ABreachGameState>();
    if (Health<=0 || !State || !State->bMapReady || State->Mission==EBreachMission::Complete) { return; }
    if (auto* Profile=GetPlayerState<ABreachRunPlayerState>()) { Profile->EquipSkill(Slot,Skill); }
}

void ABreachPlayer::BreachXP(FString Action,int32 Value)
{
#if !UE_BUILD_SHIPPING && !UE_BUILD_TEST
    if (GetNetMode()!=NM_Standalone || !HasAuthority()) { return; }
    auto* Profile=GetPlayerState<ABreachRunPlayerState>();
    if (!Profile) { return; }
    if (Action==TEXT("add") || Action==TEXT("burst")) { Profile->AddXP(Value>0 ? Value : 100); }
    else if (Action==TEXT("level"))
    {
        const int32 Delta=BreachSkills::Threshold(Profile->GetCycle(),FMath::Clamp(Value,1,6))-Profile->GetCycleXP();
        if (Delta>0) { Profile->AddXP(Delta); }
    }
    else if (Action==TEXT("cycle"))
    {
        Profile->AddXP(BreachSkills::CycleStart(FMath::Min(3,Profile->GetCycle()+1))-Profile->GetXP());
    }
    else if (Action==TEXT("reset") && Health>0) { Profile->ResetSkillProgression(); }
    else if (Action==TEXT("complete"))
    {
        Profile->AddXP(BreachSkills::CycleStart(3)+BreachSkills::Threshold(3,6));
        const int32 Index=Profile->GetCharacterIndex();
        if (BreachMatch::CharacterAt(Index))
        {
            for (int32 Opportunity=Profile->GetSkillOpportunity(); Opportunity<10; Opportunity=Profile->GetSkillOpportunity())
            {
                if (!Profile->GetPendingSkills()) { break; }
                const auto& Row=BreachSkills::Trees[Index].Rows[Opportunity%5];
                for (int32 Skill : Row)
                {
                    if (Profile->CanChooseSkill(Skill)) { Profile->ChooseSkill(Opportunity,Skill); break; }
                }
                if (Opportunity==Profile->GetSkillOpportunity()) { break; }
            }
        }
    }
    else if (Action==TEXT("validate"))
    {
        UE_LOG(LogTemp,Display,TEXT("Breach skill trees structural validation: %s"),BreachSkills::ValidateTrees() ? TEXT("OK") : TEXT("FAIL"));
    }
    FString Acquired;
    for (int32 Id : Profile->GetAcquiredSkills())
    {
        if (const auto* Skill=BreachSkills::At(Id)) { Acquired+=FString(Skill->Id)+TEXT(" "); }
    }
    UE_LOG(LogTemp,Display,TEXT("Breach XP %d, cycle %d, level %d, pending %d, acquired: %s"),
        Profile->GetXP(),Profile->GetCycle(),Profile->GetLevel(),Profile->GetPendingSkills(),*Acquired);
#endif
}
