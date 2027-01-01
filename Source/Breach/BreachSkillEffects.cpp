#include "BreachPrototype.h"
#include "BreachSkillTuning.h"
#include "AIController.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/ConfigCacheIni.h"

float BreachSkillTuning::Value(const TCHAR* Key,float Default)
{
    static const TMap<FName,float> Values=[]
    {
        TMap<FName,float> Result;
        TArray<FString> Section;
        if (GConfig && GConfig->GetSection(TEXT("Breach.SkillEffects"),Section,GGameIni))
        {
            for (const FString& Entry : Section)
            {
                FString Key, Text;
                float Number=0;
                if (Entry.Split(TEXT("="),&Key,&Text) && LexTryParseString(Number,*Text) && FMath::IsFinite(Number) && Number>=0)
                { Result.Add(FName(*Key),Number); }
            }
        }
        return Result;
    }();
    const float* Found=Values.Find(FName(Key));
    return Found ? *Found : Default;
}

namespace
{
    using BreachSkillTuning::Value;

    double SkillClock(const AActor& Actor)
    {
        if (const auto* State=Actor.GetWorld()->GetGameState<ABreachGameState>()) { return State->GetServerWorldTimeSeconds(); }
        return Actor.GetWorld()->GetTimeSeconds();
    }

    TArray<ABreachInfected*> NearbySkillEnemies(const ABreachPlayer& Player,double Range)
    {
        TArray<ABreachInfected*> Enemies;
        TArray<FOverlapResult> Hits;
        const FVector Center=Player.GetActorLocation();
        FCollisionQueryParams Query(SCENE_QUERY_STAT(BreachSkillNearby),false,&Player);
        Player.GetWorld()->OverlapMultiByObjectType(Hits,Center,FQuat::Identity,FCollisionObjectQueryParams(ECC_Pawn),
            FCollisionShape::MakeSphere(Range),Query);
        for (const auto& Hit : Hits)
        {
            auto* Enemy=Cast<ABreachInfected>(Hit.GetActor());
            if (!IsValid(Enemy) || Enemy->IsActorBeingDestroyed()) { continue; }
            FCollisionQueryParams Sight(Query);
            Sight.AddIgnoredActor(Enemy);
            if (!Player.GetWorld()->LineTraceTestByChannel(Center,Enemy->GetActorLocation(),ECC_Visibility,Sight))
            { Enemies.AddUnique(Enemy); }
        }
        Enemies.Sort([&](const ABreachInfected& A,const ABreachInfected& B)
        { return FVector::DistSquared(A.GetActorLocation(),Center)<FVector::DistSquared(B.GetActorLocation(),Center); });
        return Enemies;
    }
}

TConstArrayView<FString> BreachSkillTuning::WeaponCategories()
{
    static const TArray<FString> Categories=[]
    {
        TArray<FString> Result;
        for (const auto& Weapon : BreachMatch::Weapons)
        {
            if (!Weapon.bPreviewOnly) { Result.AddUnique(FString(Weapon.Category)); }
        }
        return Result;
    }();
    return Categories;
}

namespace
{
    bool MatchesSkillCategory(const BreachMatch::FWeapon& Weapon,int32 Choice)
    {
        const auto Categories=BreachSkillTuning::WeaponCategories();
        return Categories.IsValidIndex(Choice-1) && Categories[Choice-1]==Weapon.Category;
    }
}

bool ABreachPlayer::HasGameplaySkill(int32 Skill) const
{
    const auto* Profile=GetPlayerState<ABreachRunPlayerState>();
    const auto* State=GetWorld()->GetGameState<ABreachGameState>();
    return Health>0 && Profile && (!State || State->Mission!=EBreachMission::Complete) &&
        Profile->CanProgressSkills() && Profile->HasSkill(Skill);
}

double ABreachPlayer::SkillTimeLeft(int32 Skill,bool bCooldown) const
{
    const auto& Times=bCooldown ? SkillCooldowns : SkillExpires;
    return Times.IsValidIndex(Skill) ? FMath::Max(0.,Times[Skill]-SkillClock(*this)) : 0.;
}

int32 ABreachPlayer::GetEscalationStacks() const
{
    return SkillTimeLeft(17)>0 ? EscalationStacks : 0;
}

bool ABreachPlayer::IsFortitudeReady() const
{
    return HasGameplaySkill(30) && SkillClock(*this)-SkillLastDamageAt>=Value(TEXT("FortitudeDelay"),60);
}

int32 ABreachPlayer::GetSkillSpecialization(int32 Skill) const
{
    return SkillSpecializations.IsValidIndex(Skill) ? SkillSpecializations[Skill] : 0;
}

void ABreachPlayer::ServerSkillSpecialization_Implementation(int32 Skill,int32 Choice)
{
    const int32 Limit=Skill==31 ? 3 : Skill==56 ? 2 : Skill==57 ? BreachSkillTuning::WeaponCategories().Num() : 0;
    if (Choice<1 || Choice>Limit || !HasGameplaySkill(Skill) || GetSkillSpecialization(Skill)>0) { return; }
    if (SkillSpecializations.IsEmpty()) { SkillSpecializations.SetNum(76); }
    SkillSpecializations[Skill]=Choice;
    ForceNetUpdate();
}

float ABreachPlayer::SkillIncomingDamage(int32 SourceTier) const
{
    float Reduction=0;
    if (SourceTier>0 && GetSkillSpecialization(31)==SourceTier && HasGameplaySkill(31))
    { Reduction+=Value(TEXT("AdaptiveResistance"),.35f); }
    if (IsSkillSolo())
    {
        if (SkillTimeLeft(67)>0) { Reduction+=Value(TEXT("LastStandSoloResistance"),.2f); }
    }
    else if (HasGameplaySkill(67))
    {
        const auto* State=GetWorld()->GetGameState<ABreachGameState>();
        int32 Incapacitated=0, Operational=0;
        if (State)
        {
            for (const APlayerState* Entry : State->PlayerArray)
            {
                const auto* Ally=Entry ? Cast<ABreachPlayer>(Entry->GetPawn()) : nullptr;
                if (Ally && Ally!=this) { Ally->GetHealth()>0 ? ++Operational : ++Incapacitated; }
            }
        }
        if (Incapacitated>0 && Operational==0) { Reduction+=Value(TEXT("LastStandTeamResistance"),.25f); }
    }
    return 1.f-FMath::Clamp(Reduction,0.f,FMath::Min(.9f,Value(TEXT("ResistanceCap"),.4f)));
}

float ABreachPlayer::SkillHandlingTime() const
{
    float Reduction=HasGameplaySkill(1) ? Value(TEXT("ReflexHandling"),.15f) : 0.f;
    if (SkillTimeLeft(19)>0) { Reduction+=Value(TEXT("CombatReflexHandling"),.30f); }
    const auto* Weapon=BreachMatch::WeaponAt(EquippedWeaponIndex);
    if (Weapon && HasGameplaySkill(57) && MatchesSkillCategory(*Weapon,GetSkillSpecialization(57)))
    { Reduction+=Value(TEXT("WeaponExpertDraw"),.15f); }
    const float Speed=SkillTimeLeft(2)>0 ? Value(TEXT("ReadinessSpeed"),.25f) : 0.f;
    return Value(TEXT("BaseHandlingSeconds"),.24f)*FMath::Max(.1f,1.f-Reduction)/(1.f+Speed);
}

void ABreachPlayer::SetSkillEffect(int32 Skill,double Duration,double Cooldown)
{
    const double Now=SkillClock(*this);
    if (SkillExpires.IsEmpty()) { SkillExpires.SetNum(76); SkillCooldowns.SetNum(76); }
    SkillExpires[Skill]=Now+Duration;
    if (Cooldown>0) { SkillCooldowns[Skill]=Now+Cooldown; }
    ForceNetUpdate();
}

bool ABreachPlayer::IsSkillSolo() const
{
    return GetNetMode()==NM_Standalone;
}

bool ABreachPlayer::SkillAllyNearby(double Range,int32 EmitterSkill) const
{
    const auto* State=GetWorld()->GetGameState<ABreachGameState>();
    if (!State || IsSkillSolo()) { return false; }
    for (const APlayerState* Entry : State->PlayerArray)
    {
        const auto* Ally=Entry ? Cast<ABreachPlayer>(Entry->GetPawn()) : nullptr;
        if (Ally && Ally!=this && Ally->GetHealth()>0 && (!EmitterSkill || Ally->HasGameplaySkill(EmitterSkill)) &&
            FVector::DistSquared(Ally->GetActorLocation(),GetActorLocation())<=FMath::Square(Range)) { return true; }
    }
    return false;
}

float ABreachPlayer::SkillInteractionSpeed(int32 Skill) const
{
    float Bonus=0;
    if (Skill==7 && HasGameplaySkill(7)) { Bonus+=Value(TEXT("TechnicalSpeed"),1.f/.65f-1.f); }
    if (Skill==32 && HasGameplaySkill(32)) { Bonus+=Value(TEXT("MedicalSpeed"),.4f); }
    if ((IsSkillSolo() && HasGameplaySkill(33)) || SkillAllyNearby(Value(TEXT("LeaderRange"),800),33))
    { Bonus+=Value(TEXT("LeaderSpeed"),.1f); }
    return 1.f+FMath::Min(Bonus,Value(TEXT("InteractionCap"),.6f));
}

float ABreachPlayer::SkillReloadTime(const BreachMatch::FWeapon& Weapon) const
{
    const auto Kind=GetAmmoKind();
    const bool bLowReserve=!HasInfiniteReserve(Kind) && GetAmmoReserve(Kind)<SkillReserveLimit(Kind)*Value(TEXT("LastMagazineThreshold"),.2f);
    float Reduction=HasGameplaySkill(1) ? Value(TEXT("ReflexReload"),.15f) : 0.f;
    if (Ammo>0 && HasGameplaySkill(60)) { Reduction+=Value(TEXT("TacticalReload"),.30f); }
    if (bLowReserve && HasGameplaySkill(59)) { Reduction+=Value(TEXT("LastMagazineReload"),.15f); }
    if (SkillTimeLeft(53)>0) { Reduction+=Value(TEXT("SurvivalReload"),.2f); }
    float Speed=SkillTimeLeft(2)>0 ? Value(TEXT("ReadinessSpeed"),.25f) : 0.f;
    if (SkillAllyNearby(Value(TEXT("LeaderRange"),800),33)) { Speed+=Value(TEXT("LeaderSpeed"),.1f); }
    const float Scale=FMath::Clamp((1.f-Reduction)/(1.f+Speed),1.f-FMath::Clamp(Value(TEXT("ReloadCap"),.45f),0.f,.9f),1.f);
    return FMath::Max(.1f,float(Ammo>0 ? Weapon.PartialReload : Weapon.EmptyReload)*Scale);
}

float ABreachPlayer::SkillAttackInterval(const BreachMatch::FWeapon& Weapon) const
{
    const bool bMelee=Weapon.AmmoFamily==BreachMatch::EAmmoFamily::Melee;
    const float Reduction=bMelee && HasGameplaySkill(3) ? Value(TEXT("RapidStrikes"),.2f) : 0.f;
    const float Speed=bMelee && SkillTimeLeft(20)>0 ? Value(TEXT("BloodlustSpeed"),.3f) :
        !bMelee && !Weapon.bAutomatic && HasGameplaySkill(4) ? Value(TEXT("QuickTrigger"),.12f) : 0.f;
    return FMath::Max(.035f,float((1.f-FMath::Clamp(Reduction,0.f,.85f))/(Weapon.AttacksPerSecond*(1.f+Speed))));
}

float ABreachPlayer::SkillRecoil(const BreachMatch::FWeapon& Weapon) const
{
    using Family=BreachMatch::EAmmoFamily;
    const auto Kind=GetAmmoKind();
    float Reduction=HasGameplaySkill(11) ? Value(TEXT("ControlRecoil"),.15f) : 0.f;
    if (HasGameplaySkill(59) && Weapon.AmmoFamily!=Family::Melee && !HasInfiniteReserve(Kind) &&
        GetAmmoReserve(Kind)<SkillReserveLimit(Kind)*Value(TEXT("LastMagazineThreshold"),.2f))
    { Reduction+=Value(TEXT("LastMagazineRecoil"),.2f); }
    if ((HasGameplaySkill(43) && (IsSkillSolo() ? Health==MaxHealth : SkillAllyNearby(Value(TEXT("BrothersRange"),600)))) ||
        SkillAllyNearby(Value(TEXT("BrothersRange"),600),43)) { Reduction+=Value(TEXT("BrothersRecoil"),.1f); }
    if (HasGameplaySkill(57) && MatchesSkillCategory(Weapon,GetSkillSpecialization(57)))
    { Reduction+=Value(TEXT("WeaponExpertRecoil"),.15f); }
    return 1.f-FMath::Clamp(Reduction,0.f,FMath::Min(.9f,Value(TEXT("RecoilCap"),.5f)));
}

float ABreachPlayer::SkillDamage(const BreachMatch::FWeapon& Weapon,const ABreachInfected& Enemy,double Distance,bool bVulnerable) const
{
    const bool bMelee=Weapon.AmmoFamily==BreachMatch::EAmmoFamily::Melee;
    float Bonus=HasGameplaySkill(8) ? Value(TEXT("CombatExperience"),.1f) : 0.f;
    if (bMelee && HasGameplaySkill(9)) { Bonus+=Value(TEXT("Brutality"),.25f); }
    if (!bMelee && HasGameplaySkill(10)) { Bonus+=Value(TEXT("Ballistics"),.15f); }
    if (bMelee && bVulnerable && HasGameplaySkill(12)) { Bonus+=Value(TEXT("PreciseStrike"),.3f); }
    if (!bMelee && bVulnerable && Distance>Value(TEXT("SniperDistance"),1200) && HasGameplaySkill(15))
    { Bonus+=Value(TEXT("SniperDamage"),.3f); }
    if (!bMelee && Distance<Value(TEXT("PointBlankDistance"),300) && HasGameplaySkill(16))
    { Bonus+=Value(TEXT("PointBlankDamage"),.25f); }
    Bonus+=GetEscalationStacks()*Value(TEXT("EscalationPerKill"),.05f);
    if (!bMelee && FocusTarget.Get()==&Enemy && SkillClock(*this)<FocusExpires)
    { Bonus+=FocusStacks*Value(TEXT("FocusPerHit"),.05f); }
    if (bMelee && HasGameplaySkill(45))
    {
        Bonus+=FMath::Min(8,NearbySkillEnemies(*this,Value(TEXT("PredatorRange"),400)).Num())*Value(TEXT("PredatorPerEnemy"),.05f);
    }
    if (HasGameplaySkill(69) && Enemy.IsSkillWounded(Value(TEXT("ExecutionThreshold"),.2f)))
    { Bonus+=Enemy.IsSkillBoss() ? Value(TEXT("ExecutionBoss"),.15f) : Value(TEXT("ExecutionDamage"),.30f); }
    if (HasGameplaySkill(70) && Enemy.IsSkillSpecial()) { Bonus+=Value(TEXT("AberrationDamage"),.2f); }
    if (HasGameplaySkill(56) && GetSkillSpecialization(56)==(bMelee ? 1 : 2))
    { Bonus+=Value(TEXT("OffensiveFocus"),.15f); }
    return 1.f+FMath::Min(Bonus,Value(TEXT("DamageCap"),.5f));
}

void ABreachPlayer::RecordSkillShot(ABreachInfected* Target)
{
    if (!HasGameplaySkill(44)) { return; }
    const double Now=SkillClock(*this);
    FocusStacks=IsValid(Target) ? (FocusTarget.Get()==Target && Now<FocusExpires ? FMath::Min(5,FocusStacks+1) : 1) : 0;
    FocusTarget=Target;
    FocusExpires=Now+Value(TEXT("FocusDuration"),4);
}

float ABreachPlayer::SkillMovement(bool bSprint) const
{
    float Bonus=SkillTimeLeft(26)>0 ? Value(TEXT("HitAndRunSpeed"),.10f) : 0.f;
    if (SkillTimeLeft(68)>0) { Bonus+=Value(TEXT("AdrenalineSpeed"),.20f); }
    if (bSprint && SkillTimeLeft(24)>0) { Bonus+=Value(TEXT("SprintBoost"),.25f); }
    if (!bSprint && !bIsCrouched)
    {
        if (BreachMatch::WeaponAt(EquippedWeaponIndex) && HasGameplaySkill(55)) { Bonus+=Value(TEXT("ForcedMarch"),.10f); }
        if (IsSkillSolo() && Health==1 && HasGameplaySkill(49)) { Bonus+=Value(TEXT("LifesaverSolo"),.15f); }
    }
    return 1.f+FMath::Min(Bonus,bSprint ? Value(TEXT("SprintCap"),.3f) : Value(TEXT("WalkCap"),.25f));
}

void ABreachPlayer::OnSkillKill()
{
    if (HasGameplaySkill(2)) { SetSkillEffect(2,Value(TEXT("ReadinessDuration"),4)); }
    if (HasGameplaySkill(17))
    {
        EscalationStacks=FMath::Min(5,GetEscalationStacks()+1);
        SetSkillEffect(17,Value(TEXT("EscalationDuration"),5));
    }
    if (HasGameplaySkill(26)) { SetSkillEffect(26,Value(TEXT("HitAndRunDuration"),3)); }
}

void ABreachPlayer::OnSkillHorde(int32 Round,bool bCompleted)
{
    if (!HasAuthority() || Health<=0 || Round<=0) { return; }
    if (bCompleted)
    {
        if (Round!=SkillCompletedRound && HasGameplaySkill(29))
        {
            for (auto& Item : Inventory)
            {
                if (Item.Kind!=EBreachItemKind::Vest || !Item.bEquipped || Item.Charges+Item.ArmorFraction<=0) { continue; }
                const float Capacity=FBreachItem::Make(EBreachItemKind::Vest).Charges*(HasGameplaySkill(28) ?
                    1.f+Value(TEXT("ArmorCapacity"),.3f) : 1.f);
                const float Restored=FMath::Min(Capacity,Item.Charges+Item.ArmorFraction+
                    Capacity*Value(TEXT("ArmorMaintenance"),.15f));
                Item.Charges=FMath::FloorToInt(Restored);
                Item.ArmorFraction=Restored-Item.Charges;
            }
        }
        SkillCompletedRound=Round;
    }
    else if (Round!=SkillStartedRound)
    {
        SkillStartedRound=Round;
        if (HasGameplaySkill(53)) { SetSkillEffect(53,Value(TEXT("SurvivalDuration"),10)); }
    }
}

void ABreachPlayer::OnSkillAcquired(int32 Skill)
{
    if (Skill==30) { SkillLastDamageAt=SkillClock(*this); }
    if (Skill==61)
    {
        if (HasGameplaySkill(74)) { Inventory.InsertDefaulted(InventoryCapacity,2); }
        else { Inventory.SetNum(InventoryCapacity+2); }
    }
    if (Skill==74) { Inventory.AddDefaulted(); }
    if (Skill==58)
    {
        const auto Item=FBreachItem::Make(EBreachItemKind::Medical);
        if (!StoreItem(Item)) { ABreachPickup::Place(*GetWorld(),Item,FindDropLocation(GetActorForwardVector()*100)); }
    }
}

bool ABreachPlayer::IsMedicalSlot(int32 BackpackIndex) const
{
    return HasGameplaySkill(74) && BackpackIndex==InventoryCapacity+(HasGameplaySkill(61) ? 2 : 0);
}

int32 ABreachPlayer::SkillReserveLimit(EBreachItemKind Kind) const
{
    static const auto Caps=[]
    {
        TMap<EBreachItemKind,int32> Result;
        for (int32 I=0; I<UE_ARRAY_COUNT(BreachMatch::Weapons); ++I)
        {
            const auto& Weapon=BreachMatch::Weapons[I];
            if (Weapon.bPreviewOnly) { continue; }
            int32& Cap=Result.FindOrAdd(BreachItems::AmmoForWeapon(I));
            Cap=FMath::Max(Cap,Weapon.Reserve);
        }
        return Result;
    }();
    const int32 Base=Caps.FindRef(Kind);
    return Base>0 ? FMath::FloorToInt(Base*(HasGameplaySkill(62) ? 1.f+Value(TEXT("AmmoCarry"),.30f) : 1.f)) : MAX_int32;
}

void ABreachPlayer::ServerPickSkillLoot_Implementation(int32 Index,FGuid Expected)
{
    const auto* State=GetWorld()->GetGameState<ABreachGameState>();
    if (Health<=0 || !State || State->Mission==EBreachMission::Complete || !SkillLoot.IsValidIndex(Index) ||
        SkillLoot[Index].Id!=Expected) { return; }
    const FBreachItem Chosen=SkillLoot[Index];
    const FVector Spot=FindDropLocation(GetActorForwardVector()*100.);
    if (!StoreItem(Chosen) && !ABreachPickup::Place(*GetWorld(),Chosen,Spot)) { return; }
    SkillLoot.Reset();
    if (!SkillLootExtra.IsEmpty())
    {
        if (!StoreItem(SkillLootExtra))
        { ABreachPickup::Place(*GetWorld(),SkillLootExtra,FindDropLocation(GetActorRightVector()*90.)); }
        SkillLootExtra=FBreachItem();
    }
    ClientFeedback(FString::Printf(TEXT("Saque selecionado · %s"),Chosen.Name()),false);
}

bool ABreachPlayer::ConsumeSacrificeItem()
{
    if (bSacrificeUsed || !HasGameplaySkill(52)) { return false; }
    for (const auto Kind : {EBreachItemKind::Medical,EBreachItemKind::RepairKit,EBreachItemKind::Decoy,EBreachItemKind::Grenade})
    {
        for (auto& Item : Inventory)
        {
            if (Item.Kind!=Kind || Item.bEquipped) { continue; }
            Item=FBreachItem();
            bSacrificeUsed=true;
            ClientFeedback(TEXT("Sacrifício · recurso consumido"),false);
            return true;
        }
    }
    return false;
}

void ABreachPlayer::ServerActivateSkill_Implementation(int32 Slot)
{
    auto* State=GetWorld()->GetGameState<ABreachGameState>();
    const auto* Profile=GetPlayerState<ABreachRunPlayerState>();
    if (!State || !State->bMapReady || State->Mission==EBreachMission::Complete || !Profile ||
        Health<=0 || bOperationCarry || ForceDoor!=INDEX_NONE) { return; }
    const int32 Skill=Profile->GetActiveSkill(Slot);
    if (!HasGameplaySkill(Skill) || SkillTimeLeft(Skill,true)>0) { return; }
    const FVector Forward=GetViewRotation().Vector().GetSafeNormal2D();
    if (Skill==20) { SetSkillEffect(20,Value(TEXT("BloodlustDuration"),8),Value(TEXT("BloodlustCooldown"),45)); }
    else if (Skill==21)
    {
        if (!GetCharacterMovement()->IsMovingOnGround() || bIsCrouched || DashRemaining>0 || Forward.IsNearlyZero()) { return; }
        DashDirection=Forward;
        DashRemaining=Value(TEXT("DashDistance"),300);
        SetSkillEffect(21,0,Value(TEXT("DashCooldown"),20));
    }
    else if (Skill==22)
    {
        int32 Count=0;
        for (auto* Enemy : NearbySkillEnemies(*this,Value(TEXT("ShoveRange"),200)))
        {
            const FVector Direction=(Enemy->GetActorLocation()-GetActorLocation()).GetSafeNormal2D();
            if (!Enemy->IsSkillLight() || FVector::DotProduct(Forward,Direction)<FMath::Cos(FMath::DegreesToRadians(Value(TEXT("ShoveHalfAngle"),50)))) { continue; }
            if (Enemy->ApplySkillStagger(Direction,Value(TEXT("ShoveDistance"),200),Value(TEXT("ShoveStagger"),.8f)) &&
                ++Count>=5) { break; }
        }
        if (!Count) { return; }
        SetSkillEffect(22,0,Value(TEXT("ShoveCooldown"),12));
    }
    else if (Skill==23)
    {
        auto Enemies=NearbySkillEnemies(*this,Value(TEXT("TauntRange"),1200));
        Enemies.RemoveAll([](const auto* Enemy) { return Enemy->IsSkillBoss(); });
        if (Enemies.IsEmpty()) { return; }
        const float Duration=Value(TEXT("TauntDuration"),8);
        for (auto* Enemy : Enemies) { Enemy->ApplySkillTaunt(*this,Duration); }
        State->MulticastLootSound(GetActorLocation());
        SetSkillEffect(23,Duration,Value(TEXT("TauntCooldown"),40));
    }
    else if (Skill==24)
    {
        if (bIsCrouched || !GetCharacterMovement()->IsMovingOnGround()) { return; }
        SetSkillEffect(24,Value(TEXT("SprintDuration"),5),Value(TEXT("SprintCooldown"),30));
    }
    else { return; }
    ClientFeedback(BreachSkills::At(Skill)->Name,false);
}

void ABreachPlayer::TickSkillEffects(float DeltaSeconds)
{
    const auto* State=GetWorld()->GetGameState<ABreachGameState>();
    if (Health<=0 || (State && State->Mission==EBreachMission::Complete))
    {
        if (!SkillExpires.IsEmpty() || DashRemaining>0) { ClearSkillEffects(); UpdateRunSpeed(); }
        return;
    }
    if (DashRemaining>0 && HasAuthority())
    {
        if (!GetCharacterMovement()->IsMovingOnGround()) { DashRemaining=0; }
        const float Step=FMath::Min(DashRemaining,Value(TEXT("DashSpeed"),1650)*DeltaSeconds);
        FHitResult Hit;
        GetCharacterMovement()->MoveUpdatedComponent(DashDirection*Step,GetActorQuat(),true,&Hit);
        DashRemaining-=Step;
        if (Hit.bBlockingHit)
        {
            if (auto* Enemy=Cast<ABreachInfected>(Hit.GetActor()); Enemy && Enemy->IsSkillLight())
            { Enemy->ApplySkillStagger(DashDirection,100,.45f); }
            else { DashRemaining=0; }
        }
    }
    const double Now=SkillClock(*this);
    if (Now>=NextSkillUpdate)
    {
        NextSkillUpdate=Now+.12;
        UpdateRunSpeed();
        if (HasAuthority() && TreatmentEndsAt>0)
        {
            const bool bMobile=IsSkillSolo() && HasGameplaySkill(73);
            auto* Item=Inventory.FindByPredicate([&](const FBreachItem& Entry)
            { return Entry.Id==TreatmentItem && Entry.Kind==EBreachItemKind::Medical; });
            if (!Item || (bMobile ? bSprintHeld : GetVelocity().SizeSquared2D()>FMath::Square(25.)))
            {
                TreatmentEndsAt=0;
                ClientFeedback(TEXT("Tratamento interrompido."),false);
            }
            else if (Now>=TreatmentEndsAt)
            {
                TreatmentEndsAt=0;
                if (Health<MaxHealth || DamageRemainder>0)
                {
                    Health=FMath::Min(Health+1,MaxHealth);
                    if (Health==MaxHealth) { DamageRemainder=0; }
                    *Item=FBreachItem();
                    ClientFeedback(TEXT("Kit médico usado."),false);
                }
            }
        }
        if (HasAuthority() && HasGameplaySkill(42))
        {
            if (!bIsCrouched || GetVelocity().SizeSquared2D()>4. || Now-SkillFiredAt<.25)
            {
                SkillCrouchedSince=-1;
                if (SkillExpires.IsValidIndex(42)) { SkillExpires[42]=0; }
            }
            else
            {
                if (SkillCrouchedSince<0) { SkillCrouchedSince=Now; }
                if (Now-SkillCrouchedSince>=Value(TEXT("CamouflageDelay"),4) && !IsSkillCamouflaged())
                { SetSkillEffect(42,86400.); }
            }
        }
        if (HasAuthority() && HasGameplaySkill(19) && SkillTimeLeft(19,true)<=0 && Now>=NextThreatScan)
        {
            NextThreatScan=Now+.45;
            const FVector Forward=GetViewRotation().Vector();
            for (auto* Enemy : NearbySkillEnemies(*this,Value(TEXT("CombatReflexRange"),600)))
            {
                if (FVector::DotProduct(Forward,(Enemy->GetActorLocation()-GetActorLocation()).GetSafeNormal())<.65) { continue; }
                const TWeakObjectPtr<ABreachInfected> Key(Enemy);
                if (SkillSeenEnemies.Contains(Key)) { continue; }
                SkillSeenEnemies.Add(Key);
                SetSkillEffect(19,Value(TEXT("CombatReflexDuration"),3),Value(TEXT("CombatReflexCooldown"),10));
                break;
            }
        }
    }
}

void ABreachPlayer::ClearSkillEffects()
{
    SkillExpires.Reset();
    SkillCooldowns.Reset();
    EscalationStacks=0;
    FocusStacks=0;
    FocusTarget.Reset();
    SkillSeenEnemies.Reset();
    DashRemaining=0;
    TreatmentEndsAt=0;
}

bool ABreachInfected::ApplySkillStagger(const FVector& Direction,float Distance,float Seconds)
{
    const double Now=GetWorld()->GetTimeSeconds();
    if (!HasAuthority() || !IsSkillLight() || Now<SkillStaggerImmuneUntil) { return false; }
    SkillStaggerUntil=Now+Seconds;
    SkillStaggerImmuneUntil=SkillStaggerUntil+.8;
    if (auto* AI=Cast<AAIController>(GetController())) { AI->StopMovement(); }
    FHitResult Hit;
    AddActorWorldOffset(Direction*Distance,true,&Hit);
    WindupTarget.Reset();
    WindupRobot.Reset();
    SetAttackPose(0);
    return true;
}

void ABreachInfected::ApplySkillTaunt(ABreachPlayer& Player,float Seconds)
{
    if (!HasAuthority() || bSkillBoss) { return; }
    SkillTauntTarget=&Player;
    SkillTauntUntil=GetWorld()->GetTimeSeconds()+Seconds;
}
