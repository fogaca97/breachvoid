#include "BreachPrototype.h"
#include "BreachSkillTuning.h"
#include "BreachPackEffects.h"
#include "BreachSurvival.h"
#include "BreachInventoryLayout.h"
#include "BreachInterfaceAudio.h"

#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "TimerManager.h"

namespace
{
    int32 SlotForWeapon(int32 Index)
    {
        const auto* Weapon = BreachMatch::WeaponAt(Index);
        if (!Weapon || Weapon->bPreviewOnly) { return INDEX_NONE; }
        if (Weapon->AmmoFamily == BreachMatch::EAmmoFamily::Melee) { return 2; }
        return Weapon->Id[0] == TEXT('P') ? 1 : 0;
    }
}

bool ABreachPlayer::IsSurvival() const
{
    const auto* State=GetWorld()->GetGameState<ABreachGameState>();
    return State && State->bSurvival;
}

bool ABreachPlayer::HasInfiniteReserve(EBreachItemKind Kind) const
{
    return IsSurvival() && BreachItems::CanonicalAmmo(Kind) != EBreachItemKind::Empty;
}

int32 ABreachPlayer::GetAmmoReserve(EBreachItemKind Kind) const
{
    const int32 Index = static_cast<int32>(BreachItems::CanonicalAmmo(Kind));
    return AmmoReserves.IsValidIndex(Index) ? AmmoReserves[Index] : 0;
}

int32 ABreachPlayer::GetAmmoCratePrice() const
{
    const auto* State = GetWorld()->GetGameState<ABreachGameState>();
    const auto* Progress = GetPlayerState<ABreachRunPlayerState>();
    const EBreachItemKind Kind = GetAmmoKind();
    if (!State || State->bSurvival || !Progress || Kind == EBreachItemKind::Empty || DevWeaponIndex != EquippedWeaponIndex)
    {
        return INDEX_NONE;
    }
    return State->DoorPrice == 0 ? 0 : Progress->AmmoPrice(Kind);
}

int32 ABreachPlayer::GetAmmoCrateRefill() const
{
    const auto* Weapon = BreachMatch::WeaponAt(EquippedWeaponIndex);
    const EBreachItemKind Kind = GetAmmoKind();
    if (!Weapon || Kind == EBreachItemKind::Empty) { return 0; }
    const int32 Capacity=HasGameplaySkill(62) ? SkillReserveLimit(Kind) : Weapon->Reserve;
    return FMath::Max(0, Capacity - GetAmmoReserve(Kind)) + FMath::Max(0, Weapon->Capacity - Ammo);
}

void ABreachPlayer::BuyAmmoAtCrate()
{
    if (!HasAuthority() || Health <= 0) { return; }
    const int32 Price = GetAmmoCratePrice();
    if (Price == INDEX_NONE)
    {
        ClientFeedback(TEXT("Equipe uma arma que use munição."), false);
        return;
    }
    const EBreachItemKind Kind = GetAmmoKind();
    const auto* Weapon = BreachMatch::WeaponAt(EquippedWeaponIndex);
    const int32 Amount = GetAmmoCrateRefill();
    if (!Weapon || Amount <= 0)
    {
        ClientFeedback(TEXT("Munição já está cheia."), false);
        return;
    }
    auto* State = GetWorld()->GetGameState<ABreachGameState>();
    if (!State->SpendCoins(Price))
    {
        ClientFeedback(FString::Printf(TEXT("Faltam %d moedas."), Price - State->Coins), false);
        return;
    }
    int32& Reserve = AmmoReserves[static_cast<int32>(Kind)];
    Reserve = FMath::Max(Reserve,HasGameplaySkill(62) ? SkillReserveLimit(Kind) : Weapon->Reserve);
    Ammo = Weapon->Capacity;
    GetWorldTimerManager().ClearTimer(ReloadTimer);
    bReloading = false;
    if (Price > 0) { GetPlayerState<ABreachRunPlayerState>()->RecordAmmoPurchase(Kind); }
    State->MulticastLootSound(GetActorLocation());
    ClientFeedback(FString::Printf(TEXT("Munição completa · +%d para %s"), Amount, GetWeaponName()), false);
}

bool ABreachPlayer::StoreItem(const FBreachItem& Item)
{
    if (!HasAuthority() || Health <= 0 || Item.IsEmpty()) { return false; }
    if (const int32 Amount = BreachItems::AmmoPickupCount(Item.Kind, Item.Charges); Amount > 0)
    {
        if (HasInfiniteReserve(Item.Kind)) { return true; }
        const auto Kind=BreachItems::CanonicalAmmo(Item.Kind);
        int32& Reserve = AmmoReserves[static_cast<int32>(Kind)];
        const int32 Space=FMath::Max(0,SkillReserveLimit(Kind)-Reserve);
        if (Space==0) { return false; }
        Reserve += FMath::Min(Amount,Space);
        return true;
    }
    FBreachItem Stored=Item;
    if (Item.Kind == EBreachItemKind::Weapon)
    {
        const int32 Slot = SlotForWeapon(Item.Weapon);
        if (!WeaponSlots.IsValidIndex(Slot)) { return false; }
        if (IsSurvival() && Stored.Durability<0)
        {
            if (const auto* Weapon=BreachMatch::WeaponAt(Stored.Weapon)) { Stored.Durability=BreachSurvival::MaxWear(*Weapon); }
        }
        if (WeaponSlots[Slot].IsEmpty())
        {
            WeaponSlots[Slot] = Stored;
            if (ActiveWeaponSlot == INDEX_NONE) { EquipWeaponSlot(Slot); }
            return true;
        }
    }

    const int32 MedicalIndex=InventoryCapacity+(HasGameplaySkill(61) ? 2 : 0);
    int32 EmptySlot=INDEX_NONE;
    if (Stored.Kind==EBreachItemKind::Medical && IsMedicalSlot(MedicalIndex) &&
        Inventory.IsValidIndex(MedicalIndex) && Inventory[MedicalIndex].IsEmpty()) { EmptySlot=MedicalIndex; }
    for (int32 Index=0; EmptySlot==INDEX_NONE && Index<Inventory.Num(); ++Index)
    {
        if (Inventory[Index].IsEmpty() && !IsMedicalSlot(Index)) { EmptySlot=Index; }
    }
    if (EmptySlot == INDEX_NONE) { return false; }
    Inventory[EmptySlot] = Stored;
    Inventory[EmptySlot].bEquipped = false;
    return true;
}

bool ABreachPlayer::EquipWeaponSlot(int32 Slot)
{
    if ((bOperationCarry && Slot != 1) || !WeaponSlots.IsValidIndex(Slot) || WeaponSlots[Slot].IsEmpty() ||
        (bReloading && Slot == ActiveWeaponSlot) ||
        !ApplyWeaponMesh(WeaponSlots[Slot].Weapon)) { return false; }
    GetWorldTimerManager().ClearTimer(ReloadTimer);
    bReloading = false;
    GetWorldTimerManager().ClearTimer(AutomaticFireTimer);
    if (WeaponSlots.IsValidIndex(ActiveWeaponSlot) && Slot != ActiveWeaponSlot)
    {
        WeaponSlots[ActiveWeaponSlot].LoadedAmmo = Ammo;
    }
    if (Slot != ActiveWeaponSlot || EquippedWeaponIndex != WeaponSlots[Slot].Weapon)
    {
        EquippedWeaponIndex = WeaponSlots[Slot].Weapon;
        Ammo = FMath::Clamp(WeaponSlots[Slot].LoadedAmmo, 0, GetMagazineSize());
        if (const auto* State=GetWorld()->GetGameState<ABreachGameState>())
        { HandlingReadyAt=State->GetServerWorldTimeSeconds()+SkillHandlingTime(); }
    }
    ActiveWeaponSlot = Slot;
    bDevArsenalOpen = false;
    VisualRecoil = 0;
    return true;
}

void ABreachPlayer::SetOperationCarry(bool bCarry)
{
    if (!HasAuthority() || bOperationCarry==bCarry) { return; }
    bOperationCarry=bCarry;
    if (bCarry)
    {
        StopSprint();
        StopFiring();
        if (!EquipWeaponSlot(1)) { GetWorldTimerManager().ClearTimer(ReloadTimer); bReloading=false; }
    }
    UpdateRunSpeed();
    ForceNetUpdate();
}

void ABreachPlayer::EquipAnyWeapon()
{
    GetWorldTimerManager().ClearTimer(ReloadTimer);
    bReloading = false;
    ActiveWeaponSlot = INDEX_NONE;
    EquippedWeaponIndex = INDEX_NONE;
    Ammo = 0;
    bDevArsenalOpen = false;
    GetWorldTimerManager().ClearTimer(AutomaticFireTimer);
    for (int32 Slot = 0; Slot < WeaponSlots.Num(); ++Slot)
    {
        if (EquipWeaponSlot(Slot)) { return; }
    }
    OnEquippedWeapon();
}

bool ABreachPlayer::HasLuckyNecklace() const
{
    return Inventory.ContainsByPredicate([](const FBreachItem& Item)
    {
        return Item.Kind == EBreachItemKind::Spotlight && Item.bEquipped;
    });
}

void ABreachPlayer::ToggleInventory()
{
    CloseSkills();
    if (bInventoryOpen)
    {
        CloseInventory();
        BreachInterfaceAudio::Play(this, BreachInterfaceAudio::EEvent::Close);
        return;
    }
    auto* PC = Cast<APlayerController>(Controller);
    const auto* State = GetWorld()->GetGameState<ABreachGameState>();
    if (Health <= 0 || !PC || !State || !State->bMapReady || State->Mission == EBreachMission::Complete) { return; }
    ReleaseHeldActions();
    bMapOpen = false;
    bInventoryOpen = true;
    BreachInterfaceAudio::Play(this, BreachInterfaceAudio::EEvent::Open);
    InventorySelection = ActiveWeaponSlot == INDEX_NONE ? WeaponSlotCount : ActiveWeaponSlot;
    FInputModeGameAndUI Mode;
    Mode.SetHideCursorDuringCapture(false);
    Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
    PC->SetInputMode(Mode);
    PC->SetIgnoreLookInput(true);
    PC->SetIgnoreMoveInput(true);
    PC->bShowMouseCursor = true;
}

void ABreachPlayer::ToggleMap()
{
    CloseSkills();
    const auto* State = GetWorld()->GetGameState<ABreachGameState>();
    if (!State || !State->bMapReady) { return; }
    if (!bMapOpen)
    {
        CloseInventory();
        ReleaseHeldActions();
    }
    bMapOpen = !bMapOpen;
    BreachInterfaceAudio::Play(this, bMapOpen ? BreachInterfaceAudio::EEvent::Open : BreachInterfaceAudio::EEvent::Close);
}

void ABreachPlayer::CloseInventory()
{
    if (!bInventoryOpen) { return; }
    bInventoryOpen = false;
    DraggedInventorySlot = INDEX_NONE;
    if (auto* PC = Cast<APlayerController>(Controller))
    {
        PC->SetIgnoreLookInput(false);
        PC->SetIgnoreMoveInput(false);
        PC->bShowMouseCursor = false;
        PC->SetInputMode(FInputModeGameOnly());
    }
}

FBreachItem* ABreachPlayer::FindInventorySlot(int32 Slot)
{
    if (Slot < WeaponSlotCount) { return WeaponSlots.IsValidIndex(Slot) ? &WeaponSlots[Slot] : nullptr; }
    const int32 Index = Slot - WeaponSlotCount;
    return Inventory.IsValidIndex(Index) ? &Inventory[Index] : nullptr;
}

int32 ABreachPlayer::InventorySlotAtCursor() const
{
    const auto* PC = Cast<APlayerController>(Controller);
    float X, Y;
    int32 Width, Height;
    if (!PC || !PC->GetMousePosition(X, Y)) { return INDEX_NONE; }
    PC->GetViewportSize(Width, Height);
    if (Width <= 0 || Height <= 0) { return INDEX_NONE; }
    const FBreachInventoryLayout Grid{FVector2D(Width, Height)};
    const FVector2D Point = FVector2D(X, Y) / Grid.Scale;
    for (int32 Slot = 0; Slot < WeaponSlotCount + Inventory.Num(); ++Slot)
    {
        if (Grid.SlotBounds(Slot).IsInsideOrOn(Point)) { return Slot; }
    }
    return INDEX_NONE;
}

void ABreachPlayer::BeginInventoryDrag()
{
    const int32 Slot = InventorySlotAtCursor();
    if (Slot == INDEX_NONE) { return; }
    InventorySelection = Slot;
    if (const FBreachItem* Item = FindInventorySlot(Slot); Item && !Item->IsEmpty())
    {
        DraggedInventorySlot = Slot;
        DraggedInventoryId = Item->Id;
    }
}

void ABreachPlayer::ReleaseFireInput()
{
    if (!bInventoryOpen) { StopFiring(); return; }
    const int32 From = DraggedInventorySlot;
    DraggedInventorySlot = INDEX_NONE;
    const int32 To = InventorySlotAtCursor();
    if (const FBreachItem* Target = FindInventorySlot(To); Target && From != INDEX_NONE && From != To)
    {
        InventorySelection = To;
        ServerMoveInventory(From, To, DraggedInventoryId, Target->Id);
    }
}

void ABreachPlayer::ServerMoveInventory_Implementation(int32 From, int32 To, FGuid ExpectedFrom, FGuid ExpectedTo)
{
    const auto* State = GetWorld()->GetGameState<ABreachGameState>();
    if (Health <= 0 || !State || !State->bMapReady || State->Mission == EBreachMission::Complete || From == To) { return; }
    FBreachItem* Source = FindInventorySlot(From);
    FBreachItem* Target = FindInventorySlot(To);
    if (!Source || !Target || Source->IsEmpty() || Source->Id != ExpectedFrom || Target->Id != ExpectedTo) { return; }
    const auto Fits = [this](const FBreachItem& Item, int32 Slot)
    {
        if (IsMedicalSlot(Slot-WeaponSlotCount)) { return Item.IsEmpty() || Item.Kind==EBreachItemKind::Medical; }
        return Item.IsEmpty() || Slot >= WeaponSlotCount ||
            (Item.Kind == EBreachItemKind::Weapon && SlotForWeapon(Item.Weapon) == Slot);
    };
    if (!Fits(*Source, To) || !Fits(*Target, From))
    {
        ClientFeedback(TEXT("Use um espaço compatível com o item."), false);
        return;
    }
    const bool bMovesActive = ActiveWeaponSlot != INDEX_NONE && (From == ActiveWeaponSlot || To == ActiveWeaponSlot);
    if (bMovesActive)
    {
        WeaponSlots[ActiveWeaponSlot].LoadedAmmo = Ammo;
    }
    Swap(*Source, *Target);
    if (bMovesActive && !WeaponSlots[ActiveWeaponSlot].IsEmpty())
    {
        const int32 Slot = ActiveWeaponSlot;
        ActiveWeaponSlot = INDEX_NONE;
        if (EquipWeaponSlot(Slot)) { return; }
    }
    if (bMovesActive || ActiveWeaponSlot == INDEX_NONE) { EquipAnyWeapon(); }
}

void ABreachPlayer::SelectInventorySlot(FKey Key)
{
    if (Health <= 0) { return; }
    const FKey Keys[] = {EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six,
        EKeys::Seven, EKeys::Eight, EKeys::Nine};
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Keys); ++Index)
    {
        if (Key != Keys[Index]) { continue; }
        if (!bInventoryOpen && !bMapOpen && !bSkillsOpen && SkillLoot.IsValidIndex(Index))
        { ServerPickSkillLoot(Index,SkillLoot[Index].Id); }
        else if (bInventoryOpen) { InventorySelection = Index; }
        else if (Index < WeaponSlotCount) { ServerUseInventory(Index); }
        return;
    }
}

void ABreachPlayer::UseInventorySelection()
{
    if (bInventoryOpen) { ServerUseInventory(InventorySelection); }
}

void ABreachPlayer::DropInventorySelection()
{
    if (bInventoryOpen) { ServerDropInventory(InventorySelection); }
}

bool ABreachPlayer::GetActiveDecoy(FVector& Location) const
{
    if (ForceDoor!=INDEX_NONE) { Location=GetActorLocation(); return true; }
    if (DecoyExpires <= GetWorld()->GetTimeSeconds()) { return false; }
    Location = DecoyLocation;
    return true;
}

void ABreachPlayer::ServerUseInventory_Implementation(int32 SlotIndex)
{
    const ABreachGameState* State = GetWorld()->GetGameState<ABreachGameState>();
    if (Health <= 0 || !State || !State->bMapReady || State->Mission == EBreachMission::Complete || SlotIndex < 0) { return; }
    if (SlotIndex < WeaponSlotCount)
    {
        if (EquipWeaponSlot(SlotIndex)) { ClientFeedback(FString::Printf(TEXT("%s equipada."), GetWeaponName()), false); }
        return;
    }
    SlotIndex -= WeaponSlotCount;
    if (!Inventory.IsValidIndex(SlotIndex)) { return; }

    FBreachItem& Selected = Inventory[SlotIndex];
    switch (Selected.Kind)
    {
        case EBreachItemKind::Grenade:
        {
            if (!State->bSurvival || Selected.Charges <= 0) { return; }
            FVector Eye;
            FRotator Aim;
            GetActorEyesViewPoint(Eye, Aim);
            FCollisionQueryParams Query(SCENE_QUERY_STAT(BreachGrenade), false, this);
            FVector Center = Eye + Aim.Vector() * 750;
            FHitResult Hit;
            if (GetWorld()->LineTraceSingleByChannel(Hit, Eye, Center, ECC_Visibility, Query))
            {
                Center = Hit.ImpactPoint + Hit.ImpactNormal * 10;
            }
            Selected = FBreachItem();
            MulticastSurfaceEffect(static_cast<uint8>(BreachPackEffects::EEffect::Grenade),Center,FVector::UpVector);
            constexpr float Radius = 250;
            for (TActorIterator<ABreachInfected> It(GetWorld()); It; ++It)
            {
                const FVector Target = It->GetActorLocation();
                const double Distance = FVector::Dist(Center, Target);
                if (Distance >= Radius) { continue; }
                if (!GetWorld()->LineTraceSingleByChannel(Hit, Center, Target, ECC_Visibility, Query) ||
                    Hit.GetActor() == *It)
                {
                    It->ReceiveImpact(100.f * (1.f - .6f * Distance / Radius), this, 2);
                }
            }
            ClientFeedback(TEXT("Granada utilizada."), false);
            break;
        }
        case EBreachItemKind::RepairKit:
        {
            if (!State->bSurvival || !WeaponSlots.IsValidIndex(ActiveWeaponSlot)) { return; }
            auto& Active=WeaponSlots[ActiveWeaponSlot];
            const auto* Weapon=BreachMatch::WeaponAt(Active.Weapon);
            const int32 Max=Weapon ? BreachSurvival::MaxWear(*Weapon) : -1;
            if (Max<0 || Active.Durability<0 || Active.Durability>=Max)
            { ClientFeedback(TEXT("Equipe uma arma reparável e danificada."),false); return; }
            const int32 Percent=FMath::Clamp(GetDefault<UBreachSurvivalSettings>()->RepairPercent,1,100);
            Active.Durability=FMath::Min(Max,Active.Durability+FMath::RoundToInt32(Max*(Percent/100.)));
            Selected=FBreachItem();
            ClientFeedback(TEXT("Arma reparada."),false);
            break;
        }
        case EBreachItemKind::Medical:
            if (Health >= MaxHealth && DamageRemainder<=0) { ClientFeedback(TEXT("A vida já está cheia."), false); return; }
            if (TreatmentEndsAt>0) { return; }
            TreatmentEndsAt=State->GetServerWorldTimeSeconds()+FMath::Max(.1f,
                BreachSkillTuning::Value(TEXT("TreatmentSeconds"),1.35f)/SkillInteractionSpeed(32));
            TreatmentItem=Selected.Id;
            ClientFeedback(TEXT("Aplicando kit médico…"), false);
            break;
        case EBreachItemKind::XPSupply:
            if (GrantXP(Selected.Charges)) { Selected = FBreachItem(); }
            break;
        case EBreachItemKind::Vest:
            if (Selected.bEquipped)
            {
                Selected.bEquipped = false;
                ClientFeedback(TEXT("Colete removido."), false);
            }
            else
            {
                for (FBreachItem& Item : Inventory)
                {
                    if (Item.Kind == EBreachItemKind::Vest) { Item.bEquipped = false; }
                }
                Selected.bEquipped = true;
                ClientFeedback(TEXT("Colete equipado."), false);
            }
            break;
        case EBreachItemKind::Spotlight:
        {
            const bool bEnable = !Selected.bEquipped;
            for (FBreachItem& Item : Inventory)
            {
                if (Item.Kind == EBreachItemKind::Spotlight) { Item.bEquipped = false; }
            }
            Selected.bEquipped = bEnable;
            ClientFeedback(bEnable ? TEXT("Cordão da Sorte equipado · dois itens por pesquisa.") :
                TEXT("Cordão da Sorte removido."), false);
            break;
        }
        case EBreachItemKind::Defense:
            if (DefenseCharges > 0) { ClientFeedback(TEXT("Já existe um suporte de defesa ativo."), false); return; }
            DefenseCharges = Selected.Charges;
            Selected = FBreachItem();
            ClientFeedback(TEXT("Suporte de defesa ativo até o próximo impacto."), false);
            break;
        case EBreachItemKind::Detector:
        {
            bool bMotion = false;
            for (TActorIterator<ABreachInfected> Enemy(GetWorld()); Enemy; ++Enemy)
            {
                if (FVector::DistSquared(Enemy->GetActorLocation(), GetActorLocation()) <= FMath::Square(800.0) &&
                    Enemy->GetVelocity().SizeSquared2D() > FMath::Square(20.0))
                {
                    bMotion = true;
                    break;
                }
            }
            if (--Selected.Charges <= 0) { Selected = FBreachItem(); }
            ClientFeedback(bMotion ? TEXT("Movimento detectado nas proximidades.") :
                TEXT("Sem movimento detectado nas proximidades."), false);
            break;
        }
        case EBreachItemKind::Decoy:
        {
            if (DecoyExpires > GetWorld()->GetTimeSeconds())
            {
                ClientFeedback(TEXT("Já existe uma distração ativa."), false);
                return;
            }
            DecoyLocation = FindDropLocation(GetViewRotation().Vector().GetSafeNormal2D() * 300);
            const float Duration=7.f*(HasGameplaySkill(72) ?
                1.f+BreachSkillTuning::Value(TEXT("ContainmentDuration"),.25f) : 1.f);
            if (!ABreachPickup::Place(*GetWorld(), Selected, DecoyLocation, this, Duration)) { return; }
            DecoyExpires = GetWorld()->GetTimeSeconds()+Duration;
            Selected = FBreachItem();
            ClientFeedback(TEXT("Distração ativa nas proximidades."), false);
            break;
        }
        case EBreachItemKind::Turret:
            if (!ABreachPickup::Place(*GetWorld(), Selected, FindDropLocation(GetActorForwardVector() * 100),
                this, 15.f*(HasGameplaySkill(72) ? 1.f+BreachSkillTuning::Value(TEXT("ContainmentDuration"),.25f) : 1.f)))
            { return; }
            Selected = FBreachItem();
            ClientFeedback(TEXT("Torreta defensiva implantada."), false);
            break;
        case EBreachItemKind::Weapon:
        {
            const int32 Slot = SlotForWeapon(Selected.Weapon);
            if (!WeaponSlots.IsValidIndex(Slot)) { return; }
            const bool bWasActive = Slot == ActiveWeaponSlot;
            if (bWasActive) { WeaponSlots[Slot].LoadedAmmo = Ammo; }
            Swap(Selected, WeaponSlots[Slot]);
            if (bWasActive) { ActiveWeaponSlot = INDEX_NONE; }
            if (!EquipWeaponSlot(Slot))
            {
                Swap(Selected, WeaponSlots[Slot]);
                if (bWasActive) { ActiveWeaponSlot = Slot; }
                return;
            }
            ClientFeedback(FString::Printf(TEXT("%s equipada."), GetWeaponName()), false);
            break;
        }
        default: break;
    }
}

FVector ABreachPlayer::FindDropLocation(const FVector& Offset) const
{
    const FVector Origin = GetActorLocation();
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(BreachDrop), false, this);
    FHitResult Wall;
    const bool bBlocked = GetWorld()->LineTraceSingleByChannel(Wall, Origin, Origin + Offset, ECC_WorldStatic, Query);
    const FVector Spot = bBlocked ? Wall.ImpactPoint + Wall.ImpactNormal * 18 : Origin + Offset;
    FHitResult Floor;
    if (GetWorld()->LineTraceSingleByChannel(Floor, Spot, Spot - FVector(0, 0, 220), ECC_WorldStatic, Query))
    {
        return Floor.ImpactPoint + FVector(0, 0, 13);
    }
    return Spot - FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 13);
}

void ABreachPlayer::ServerDropInventory_Implementation(int32 SlotIndex)
{
    const ABreachGameState* State = GetWorld()->GetGameState<ABreachGameState>();
    if (Health <= 0 || !State || !State->bMapReady || State->Mission == EBreachMission::Complete) { return; }
    const FVector Location = FindDropLocation(GetActorForwardVector() * 75);
    if (SlotIndex < 0) { return; }
    if (SlotIndex < WeaponSlotCount)
    {
        if (!WeaponSlots.IsValidIndex(SlotIndex) || (SlotIndex == ActiveWeaponSlot && bReloading)) { return; }
        FBreachItem Item = WeaponSlots[SlotIndex];
        if (SlotIndex == ActiveWeaponSlot) { Item.LoadedAmmo = Ammo; }
        if (!ABreachPickup::Place(*GetWorld(), Item, Location)) { return; }
        WeaponSlots[SlotIndex] = FBreachItem();
        if (SlotIndex == ActiveWeaponSlot) { EquipAnyWeapon(); }
        return;
    }
    SlotIndex -= WeaponSlotCount;
    if (Inventory.IsValidIndex(SlotIndex) &&
        ABreachPickup::Place(*GetWorld(), Inventory[SlotIndex], Location))
    {
        Inventory[SlotIndex] = FBreachItem();
    }
}

void ABreachPlayer::DropInventoryOnDeath()
{
    if (WeaponSlots.IsValidIndex(ActiveWeaponSlot)) { WeaponSlots[ActiveWeaponSlot].LoadedAmmo = Ammo; }
    const int32 Count = Inventory.Num() + WeaponSlots.Num();
    for (int32 Index = 0; Index < Count; ++Index)
    {
        FBreachItem& Item = Index < WeaponSlots.Num() ? WeaponSlots[Index] : Inventory[Index - WeaponSlots.Num()];
        const float Angle = Index * (360.0f / Count);
        if (ABreachPickup::Place(*GetWorld(), Item, FindDropLocation(FRotator(0, Angle, 0).Vector() * 75)))
        {
            Item = FBreachItem();
        }
    }
    int32 Pile = 0;
    for (const auto& Class : BreachItems::AmmoClasses())
    {
        int32& Reserve = AmmoReserves[static_cast<int32>(Class.Kind)];
        if (Reserve <= 0) { continue; }
        FBreachItem Item = FBreachItem::Make(Class.Kind);
        Item.Charges = Reserve;
        if (ABreachPickup::Place(*GetWorld(), Item, FindDropLocation(FRotator(0, 51 * Pile++, 0).Vector() * 115)))
        {
            Reserve = 0;
        }
    }
    ActiveWeaponSlot = INDEX_NONE;
    EquippedWeaponIndex = INDEX_NONE;
    Ammo = 0;
    bDevArsenalOpen = false;
    OnEquippedWeapon();
}
