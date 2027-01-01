#include "BreachPrototype.h"
#include "BreachCombat.h"
#include "BreachVisuals.h"
#include "BreachOperations.h"
#include "BreachSurvival.h"
#include "BreachSkillTuning.h"
#include "BreachPackEffects.h"
#include "BreachInterfaceAudio.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"

#include "AIController.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Navigation/PathFollowingComponent.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWave.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

DEFINE_LOG_CATEGORY_STATIC(LogBreachLoadout, Log, All);

namespace
{
    const FVector WeaponRestLocation(32, 16, -16);

    struct FWeaponPackSounds
    {
        const TCHAR* Shot;
        const TCHAR* Tail;
        const TCHAR* Reload;
        const TCHAR* Equip;
    };

    const FWeaponPackSounds* PackSounds(const BreachMatch::FWeapon& Weapon)
    {
        static const FWeaponPackSounds Handgun = {
            TEXT("Handgun/Gunshots/sfx_wpn_hgn_gunshot_01"), TEXT("Handgun/Gunshots/sfx_wpn_hgn_tail_01"),
            TEXT("Handgun/Reload/sfx_wpn_hgn_reload_02_magOut"), TEXT("Handgun/Foley/sfx_wpn_hgn_foley_equip_01")};
        static const FWeaponPackSounds Rifle = {
            TEXT("AssaultRifle/Gunshots/sfx_wpn_ar_gunshot_01"), TEXT("AssaultRifle/Gunshots/sfx_wpn_ar_tail_01"),
            TEXT("AssaultRifle/Reload/sfx_wpn_ar_reload_01_magOut"), TEXT("AssaultRifle/Foley/sfx_wpn_ar_foley_equip_01")};
        static const FWeaponPackSounds Shotgun = {
            TEXT("Shotgun/Gunshots/sfx_wpn_sgn_gunshot_01"), TEXT("Shotgun/Gunshots/sfx_wpn_sgn_tail_01"),
            TEXT("Shotgun/Reload/sfx_wpn_sgn_reload_02_pumpBack"), TEXT("Shotgun/Foley/sfx_wpn_sgn_foley_equip_01")};
        static const FWeaponPackSounds Launcher = {
            TEXT("GrenadeLauncher/sfx_wpn_gl_fire"), nullptr, TEXT("GrenadeLauncher/sfx_wpn_gl_reload_01_breechOpen"), nullptr};
        using Family = BreachMatch::EAmmoFamily;
        switch (Weapon.AmmoFamily)
        {
            case Family::Melee: case Family::Fuel: case Family::Energy: return nullptr;
            case Family::Explosive: return &Launcher;
            case Family::Shell: return &Shotgun;
            default: return FStringView(Weapon.Id).StartsWith(TEXT("P")) ? &Handgun : &Rifle;
        }
    }

    USoundWave* LoadPackWave(const TCHAR* Clip)
    {
        if (!Clip) { return nullptr; }
        const FString Relative(Clip);
        const FString Path=TEXT("/Game/FreeWeaponSFX/Wav/")+Relative+TEXT(".")+FPaths::GetCleanFilename(Relative);
        return LoadObject<USoundWave>(nullptr,*Path,nullptr,LOAD_NoWarn);
    }

    float ShotWeight(const BreachMatch::FWeapon& Weapon)
    {
        using Family = BreachMatch::EAmmoFamily;
        switch (Weapon.AmmoFamily)
        {
            case Family::Shell:
            case Family::Heavy:
            case Family::Explosive: return 1.25f;
            case Family::Light: return .72f;
            case Family::Fuel: return .5f;
            default: return 1.f;
        }
    }
}

ABreachPlayer::ABreachPlayer()
{
    PrimaryActorTick.bCanEverTick = true;
    Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("FirstPersonCamera"));
    Camera->SetupAttachment(GetCapsuleComponent());
    Camera->SetRelativeLocation(FVector(0, 0, 62));
    Camera->bUsePawnControlRotation = true;
    auto* Movement = GetCharacterMovement();
    Movement->GetNavAgentPropertiesRef().bCanCrouch = true;
    Movement->SetCrouchedHalfHeight(48.0f);

    WeaponMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FirstPersonWeapon"));
    WeaponMesh->SetupAttachment(Camera);
    WeaponMesh->SetRelativeLocation(WeaponRestLocation);
    WeaponMesh->SetRelativeScale3D(FVector(0.55));
    WeaponMesh->SetOnlyOwnerSee(true);
    WeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    WeaponMesh->SetCastShadow(false);
    WorldWeaponMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WorldWeapon"));
    WorldWeaponMesh->SetupAttachment(GetCapsuleComponent());
    WorldWeaponMesh->SetOwnerNoSee(true);
    WorldWeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    WorldWeaponMesh->SetCanEverAffectNavigation(false);
    OffhandWeaponMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("OffhandWeapon"));
    OffhandWeaponMesh->SetupAttachment(Camera);
    OffhandWeaponMesh->SetOnlyOwnerSee(true);
    OffhandWeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    OffhandWeaponMesh->SetCanEverAffectNavigation(false);
    OffhandWeaponMesh->SetCastShadow(false);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> VectorAsset(
        TEXT("/Game/Weapons/Vector/SM_BreachVector.SM_BreachVector"));
    if (VectorAsset.Succeeded()) { WeaponMesh->SetStaticMesh(VectorAsset.Object); }

    UStaticMeshComponent* Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CoopBody"));
    Body->SetupAttachment(GetCapsuleComponent());
    Body->SetRelativeScale3D(FVector(0.62, 0.62, 1.55));
    Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Body->SetOwnerNoSee(true);
    Body->SetCanEverAffectNavigation(false);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    if (Sphere.Succeeded()) { Body->SetStaticMesh(Sphere.Object); }
}

void ABreachPlayer::BeginPlay()
{
    Super::BeginPlay();
    auto* Movement = GetCharacterMovement();
    Movement->MaxAcceleration = GroundAcceleration;
    Movement->BrakingDecelerationWalking = GroundBraking;
    Movement->GroundFriction = 6.f;
    Inventory.SetNum(InventoryCapacity);
    WeaponSlots.SetNum(WeaponSlotCount);
    AmmoReserves.SetNum(static_cast<int32>(EBreachItemKind::Count));
    if (const ABreachGameMode* Mode = GetWorld()->GetAuthGameMode<ABreachGameMode>())
    {
        const int32 StartingIndex = Mode->GetMatchSetup().Weapon;
        const auto& Weapon = BreachMatch::Weapons[StartingIndex];
        const int32 FangIndex = BreachMatch::Find(BreachMatch::Weapons, TEXT("ML01"));
        const bool bGiveFang = FangIndex != INDEX_NONE && FangIndex != StartingIndex;
        const bool bSelectedMelee = Weapon.AmmoFamily == BreachMatch::EAmmoFamily::Melee;
        if (bGiveFang && bSelectedMelee)
        {
            StoreItem(FBreachItem::Make(EBreachItemKind::Weapon, FangIndex));
        }
        StoreItem(FBreachItem::Make(EBreachItemKind::Weapon, StartingIndex, Weapon.Capacity));
        if (bGiveFang && !bSelectedMelee)
        {
            StoreItem(FBreachItem::Make(EBreachItemKind::Weapon, FangIndex));
        }
        if (const EBreachItemKind Kind = BreachItems::AmmoForWeapon(StartingIndex);
            Kind != EBreachItemKind::Empty && !HasInfiniteReserve(Kind))
        {
            AmmoReserves[static_cast<int32>(Kind)] = Weapon.Reserve;
        }
    }
    OnEquippedWeapon();
    UpdateRunSpeed();
    Movement->MaxWalkSpeedCrouched = CrouchSpeed;
    GetCharacterMovement()->JumpZVelocity = JumpStrength;
}

void ABreachPlayer::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ABreachPlayer, Health);
    DOREPLIFETIME_CONDITION(ABreachPlayer, DoorForceProgress, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(ABreachPlayer, bOperationCarry, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(ABreachPlayer, Ammo, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(ABreachPlayer, AmmoReserves, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(ABreachPlayer, bReloading, COND_OwnerOnly);
    DOREPLIFETIME(ABreachPlayer, EquippedWeaponIndex);
    DOREPLIFETIME_CONDITION(ABreachPlayer, Inventory, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(ABreachPlayer, WeaponSlots, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(ABreachPlayer, ActiveWeaponSlot, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(ABreachPlayer, DefenseCharges, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(ABreachPlayer, SkillExpires, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(ABreachPlayer, SkillCooldowns, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(ABreachPlayer, EscalationStacks, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(ABreachPlayer, SkillLastDamageAt, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(ABreachPlayer, EffectiveReloadDuration, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(ABreachPlayer, SkillLoot, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(ABreachPlayer, SkillSpecializations, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(ABreachPlayer, HandlingReadyAt, COND_OwnerOnly);
}

void ABreachPlayer::GetActorEyesViewPoint(FVector& Location, FRotator& Rotation) const
{
    Location = Camera->GetComponentLocation();
    Rotation = GetViewRotation();
}

void ABreachPlayer::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (HasAuthority() || IsLocallyControlled()) { TickSkillEffects(DeltaSeconds); }
    if (HasAuthority() && IsSurvival())
    {
        const double Now = GetWorld()->GetTimeSeconds();
        const float Cooling = FMath::Max(.1f, GetDefault<UBreachSurvivalSettings>()->EnergyCoolingRate) * DeltaSeconds;
        const auto Cool = [Now, Cooling](FBreachItem& Item)
        {
            if (Item.Heat <= 0 || Now <= Item.HeatTime + .4) { return; }
            Item.Heat = FMath::Max(0.f, Item.Heat - Cooling);
            if (Item.Heat <= 35) { Item.bOverheated = false; }
        };
        for (FBreachItem& Item : WeaponSlots) { Cool(Item); }
        for (FBreachItem& Item : Inventory) { Cool(Item); }
    }
    UpdateShotEffects(DeltaSeconds);
    if (!IsLocallyControlled()) { return; }
    if (bInventoryOpen)
    {
        const auto* State = GetWorld()->GetGameState<ABreachGameState>();
        if (Health <= 0 || (State && State->Mission == EBreachMission::Complete)) { CloseInventory(); }
    }
    FVector CameraOffset = Camera->GetRelativeLocation();
    const float TargetHeight = bIsCrouched ? 42.0f : 62.0f;
    CameraOffset.Z = FMath::FInterpTo(CameraOffset.Z, TargetHeight, DeltaSeconds, 15.0f);
    Camera->SetRelativeLocation(CameraOffset);

    const float WeaponKick = VisualRecoil;
    const float SideKick=VisualRecoilSide;
    const float Recovery=HasGameplaySkill(13) ? 1.f+BreachSkillTuning::Value(TEXT("SteadyRecovery"),.2f) : 1.f;
    VisualRecoil *= FMath::Exp(-(CameraRecoil>.01f ? 7.8f : 11.f)*DeltaSeconds*Recovery);
    VisualRecoilSide *= FMath::Exp(-9.5f * DeltaSeconds*Recovery);
    Camera->ClearAdditiveOffset();
    if (CameraRecoil > .01f && ShotCameraMotion > 0.f)
    {
        const float Kick = CameraRecoil * FMath::Clamp(ShotCameraMotion, 0.f, 1.f);
        const float Side = SideKick*ShotCameraMotion;
        const float Shake = FMath::Cos(ShotRecoilAge * 76.f)*Kick*ShotRecoilSide;
        Camera->AddAdditiveOffset(FTransform(FRotator(2.1f*Kick, 1.35f*Side+.42f*Shake, .65f*Side+.35f*Shake),
            FVector(-3.f*Kick, .9f*Side, .55f*Kick)), 0.f);
    }
    ShotRecoilAge += DeltaSeconds;
    CameraRecoil *= FMath::Exp(-12.f * DeltaSeconds);
    const auto* PoseState=GetWorld()->GetGameState<ABreachGameState>();
    const float DrawPose=PoseState ? FMath::Clamp(float((HandlingReadyAt-PoseState->GetServerWorldTimeSeconds())*5),0.f,1.f) : 0.f;
    const float ReloadPose = bReloading ? FMath::Sin(PI * GetReloadProgress()) : DrawPose*.72f;
    const FVector Eye = Camera->GetComponentLocation();
    const FTransform View = Camera->GetComponentTransform();
    const FCollisionQueryParams ObstacleQuery(SCENE_QUERY_STAT(BreachWeaponClearance),false,this);
    float Obstruction = 0.f;
    if (IsLocallyControlled() && WeaponMesh->GetStaticMesh())
    {
        const FVector Extent = WeaponMesh->GetStaticMesh()->GetBounds().BoxExtent * WeaponMesh->GetRelativeScale3D();
        const double Reach = FMath::Clamp(WeaponAnchor.X+Extent.GetMax(),40.,115.);
        const FCollisionObjectQueryParams Solids(ECC_WorldStatic);
        const int32 Sides = OffhandWeaponMesh->GetStaticMesh() ? 2 : 1;
        for (int32 Side=0; Side<Sides; ++Side)
        {
            FHitResult Hit;
            const FVector Tip = View.TransformPosition(FVector(Reach,WeaponAnchor.Y*(Side == 0 ? 1 : -1),WeaponAnchor.Z*.65));
            if (GetWorld()->SweepSingleByObjectType(Hit,Eye,Tip,FQuat::Identity,Solids,
                FCollisionShape::MakeSphere(8.f),ObstacleQuery))
            {
                Obstruction = FMath::Max(Obstruction,1.f-Hit.Time*.88f);
            }
        }
    }
    WeaponWallPose = FMath::FInterpTo(WeaponWallPose,Obstruction,DeltaSeconds,
        Obstruction > WeaponWallPose ? 24.f : 10.f);
    const float Visible=1.f-.68f*WeaponWallPose;
    WeaponMesh->SetRelativeLocation(WeaponAnchor+FVector(-5.8f*WeaponKick*Visible-46.f*WeaponWallPose,
        3.1f*SideKick*Visible,2.3f*WeaponKick*Visible-7.f*ReloadPose-16.f*WeaponWallPose));
    const FRotator Pose(13.f*WeaponKick*Visible-22.f*ReloadPose-43.f*WeaponWallPose,
        7.5f*SideKick*Visible,27.f*ReloadPose-4.1f*SideKick*Visible);
    WeaponMesh->SetRelativeRotation(Pose.Quaternion()*WeaponAssetRotation.Quaternion());
    const FVector WeaponPosition = WeaponMesh->GetRelativeLocation();
    OffhandWeaponMesh->SetRelativeLocation(FVector(WeaponPosition.X, -WeaponPosition.Y, WeaponPosition.Z));
    OffhandWeaponMesh->SetRelativeRotation(FRotator(Pose.Pitch,-Pose.Yaw,-Pose.Roll).Quaternion()*
        WeaponAssetRotation.Quaternion());
}

void ABreachPlayer::SetupPlayerInputComponent(UInputComponent* Input)
{
    Super::SetupPlayerInputComponent(Input);
    Input->BindAxis(TEXT("MoveForward"), this, &ABreachPlayer::MoveForward);
    Input->BindAxis(TEXT("MoveRight"), this, &ABreachPlayer::MoveRight);
    Input->BindAxis(TEXT("Turn"), this, &APawn::AddControllerYawInput);
    Input->BindAxis(TEXT("LookUp"), this, &APawn::AddControllerPitchInput);
    Input->BindAction(TEXT("Fire"), IE_Pressed, this, &ABreachPlayer::StartFiring);
    Input->BindAction(TEXT("Fire"), IE_Released, this, &ABreachPlayer::ReleaseFireInput);
    Input->BindAction(TEXT("Reload"), IE_Pressed, this, &ABreachPlayer::ServerReload);
    Input->BindAction(TEXT("Interact"), IE_Pressed, this, &ABreachPlayer::ServerInteract);
    Input->BindAction(TEXT("Interact"), IE_Released, this, &ABreachPlayer::ServerReleaseInteract);
    Input->BindAction(TEXT("Restart"), IE_Pressed, this, &ABreachPlayer::ServerRestartRound);
    Input->BindAction(TEXT("Sprint"), IE_Pressed, this, &ABreachPlayer::StartSprint);
    Input->BindAction(TEXT("Sprint"), IE_Released, this, &ABreachPlayer::StopSprint);
    Input->BindAction(TEXT("Crouch"), IE_Pressed, this, &ABreachPlayer::StartCrouch);
    Input->BindAction(TEXT("Crouch"), IE_Released, this, &ABreachPlayer::StopCrouch);
    Input->BindAction(TEXT("Jump"), IE_Pressed, this, &ABreachPlayer::StartJump);
    Input->BindAction(TEXT("Jump"), IE_Released, this, &ACharacter::StopJumping);
    Input->BindKey(EKeys::Tab, IE_Pressed, this, &ABreachPlayer::ToggleInventory);
    Input->BindKey(EKeys::M, IE_Pressed, this, &ABreachPlayer::ToggleMap);
    Input->BindKey(EKeys::CapsLock, IE_Pressed, this, &ABreachPlayer::ToggleMap);
    Input->BindAction(TEXT("Skills"),IE_Pressed,this,&ABreachPlayer::ToggleSkills);
    Input->BindAction(TEXT("SkillConfirm"),IE_Pressed,this,&ABreachPlayer::ConfirmSkill);
    Input->BindAction(TEXT("ActiveSkill1"),IE_Pressed,this,&ABreachPlayer::ActiveSkillOne);
    Input->BindAction(TEXT("ActiveSkill2"),IE_Pressed,this,&ABreachPlayer::ActiveSkillTwo);
    Input->BindKey(EKeys::Left,IE_Pressed,this,&ABreachPlayer::SkillLeft);
    Input->BindKey(EKeys::Right,IE_Pressed,this,&ABreachPlayer::SkillRight);
    Input->BindKey(EKeys::Up,IE_Pressed,this,&ABreachPlayer::SkillUp);
    Input->BindKey(EKeys::Down,IE_Pressed,this,&ABreachPlayer::SkillDown);
    Input->BindKey(EKeys::F, IE_Pressed, this, &ABreachPlayer::UseInventorySelection);
    Input->BindKey(EKeys::G, IE_Pressed, this, &ABreachPlayer::DropInventorySelection);
    for (const FKey& Key : {EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine})
    {
        Input->BindKey(Key, IE_Pressed, this, &ABreachPlayer::SelectInventorySlot);
    }
#if !UE_BUILD_SHIPPING && !UE_BUILD_TEST
    Input->BindKey(EKeys::J, IE_Pressed, this, &ABreachPlayer::ToggleDevArsenal);
    Input->BindKey(EKeys::K, IE_Pressed, this, &ABreachPlayer::PreviousDevWeapon);
    Input->BindKey(EKeys::L, IE_Pressed, this, &ABreachPlayer::NextDevWeapon);
#endif
}

const TCHAR* ABreachPlayer::GetWeaponName() const
{
    return DevWeaponIndex == INDEX_NONE ? TEXT("Sem arma") : BreachMatch::Weapons[DevWeaponIndex].Name;
}

bool ABreachPlayer::IsDevArsenalAvailable() const
{
#if !UE_BUILD_SHIPPING && !UE_BUILD_TEST
    return IsLocallyControlled() && GetNetMode() == NM_Standalone;
#else
    return false;
#endif
}

bool ABreachPlayer::IsPreviewOnlyWeapon() const
{
    return DevWeaponIndex == INDEX_NONE || BreachMatch::Weapons[DevWeaponIndex].bPreviewOnly;
}

void ABreachPlayer::ToggleDevArsenal()
{
    if (!IsDevArsenalAvailable() || Health <= 0) { return; }
    if (bDevArsenalOpen && DevWeaponIndex != EquippedWeaponIndex) { SelectDevWeapon(EquippedWeaponIndex); }
    bDevArsenalOpen = !bDevArsenalOpen;
}

void ABreachPlayer::PreviousDevWeapon()
{
    if (bDevArsenalOpen) { SelectDevWeapon((DevWeaponIndex + UE_ARRAY_COUNT(BreachMatch::Weapons) - 1) % UE_ARRAY_COUNT(BreachMatch::Weapons)); }
}

void ABreachPlayer::NextDevWeapon()
{
    if (bDevArsenalOpen) { SelectDevWeapon((DevWeaponIndex + 1) % UE_ARRAY_COUNT(BreachMatch::Weapons)); }
}

void ABreachPlayer::SelectDevWeapon(int32 Index)
{
    if (!IsDevArsenalAvailable() || Health <= 0) { return; }
    if (!ApplyWeaponMesh(Index))
    {
        ClientFeedback(FString::Printf(TEXT("Falha ao carregar %s"), BreachMatch::Weapons[Index].Name), false);
        return;
    }
    StopFiring();
    GetWorldTimerManager().ClearTimer(ReloadTimer);
    bReloading = false;
    ClientFeedback(IsPreviewOnlyWeapon() ? TEXT("Somente visualizacao") : FString(), false);
}

void ABreachPlayer::OnEquippedWeapon()
{
    if (!ApplyWeaponMesh(EquippedWeaponIndex))
    {
        UE_LOG(LogBreachLoadout, Error, TEXT("Initial weapon %s failed to load; equipped %s"),
            BreachMatch::Weapons[EquippedWeaponIndex].Id, GetWeaponName());
        return;
    }
    UE_LOG(LogBreachLoadout, Log, TEXT("Equipped %s on %s"), GetWeaponName(),
        *GetClass()->GetPathName());
}

bool ABreachPlayer::ApplyWeaponMesh(int32 Index)
{
    const auto ResetRecoil=[this]()
    {
        VisualRecoil=0.f;
        VisualRecoilSide=0.f;
        CameraRecoil=0.f;
        RecoilPatternIndex=0;
    };
    if (Index == INDEX_NONE)
    {
        ResetRecoil();
        DevWeaponIndex = INDEX_NONE;
        WeaponMesh->SetStaticMesh(nullptr);
        WorldWeaponMesh->SetStaticMesh(nullptr);
        OffhandWeaponMesh->SetStaticMesh(nullptr);
        return true;
    }
    if (!BreachMatch::WeaponAt(Index)) { return false; }
    const BreachMatch::FWeapon& Entry = BreachMatch::Weapons[Index];
    const FString Path = BreachVisuals::WeaponPath(Index);
    UStaticMesh* SelectedMesh = LoadObject<UStaticMesh>(nullptr, *Path);
    if (!SelectedMesh) { return false; }
    if (Index!=DevWeaponIndex)
    {
        ResetRecoil();
        if (IsLocallyControlled() && DevWeaponIndex!=INDEX_NONE)
        {
            const auto* Pack=PackSounds(Entry);
            if (auto* Wave=Pack ? LoadPackWave(Pack->Equip) : nullptr)
            {
                UGameplayStatics::PlaySound2D(this,Wave,.32f);
            }
        }
    }
    DevWeaponIndex = Index;
    WeaponMesh->SetStaticMesh(SelectedMesh);
    WeaponAnchor = WeaponRestLocation;
    const FBoxSphereBounds Bounds = SelectedMesh->GetBounds();
    WeaponAssetRotation = FRotator::ZeroRotator;
    if (Path.StartsWith(TEXT("/Game/Breach/FreeAssets/Weapons/")) && Bounds.BoxExtent.Y > Bounds.BoxExtent.X)
    {
        WeaponAssetRotation.Yaw = -90;
    }
    double Scale = 0.55;
    if (Entry.DisplayLength > 0)
    {
        Scale = Entry.DisplayLength / FMath::Max(1.0, Bounds.BoxExtent.GetMax() * 2.0);
        const FVector RearCenter = WeaponAssetRotation.RotateVector(Bounds.Origin) -
            FVector(WeaponAssetRotation.Yaw == 0 ? Bounds.BoxExtent.X : Bounds.BoxExtent.Y, 0, 0);
        WeaponAnchor = FVector(23, 15, -16) - RearCenter * Scale;
    }
    WeaponMesh->SetRelativeScale3D(FVector(Scale));
    WeaponMesh->SetRelativeLocation(WeaponAnchor);
    WeaponMesh->SetRelativeRotation(WeaponAssetRotation);
    const double MeshLength = FMath::Max(1.0, SelectedMesh->GetBounds().BoxExtent.GetMax() * 2.0);
    WorldWeaponMesh->SetStaticMesh(SelectedMesh);
    WorldWeaponMesh->SetRelativeRotation(WeaponAssetRotation);
    WorldWeaponMesh->SetRelativeScale3D(FVector((Entry.DisplayLength > 0 ? Entry.DisplayLength * 1.7 : 52.0) / MeshLength));
    WorldWeaponMesh->SetRelativeLocation(FVector(32, 20, 23) -
        WeaponAssetRotation.RotateVector(Bounds.Origin) * WorldWeaponMesh->GetRelativeScale3D());
    OffhandWeaponMesh->SetStaticMesh(FCString::Stricmp(Entry.Id, TEXT("P03")) == 0 ? SelectedMesh : nullptr);
    OffhandWeaponMesh->SetRelativeScale3D(FVector(Scale));
    return true;
}

void ABreachPlayer::StartSprint()
{
    if (Health > 0 && !bSprintHeld && !bOperationCarry)
    {
        bSprintHeld = true;
        UpdateRunSpeed();
        if (!HasAuthority())
        {
            ServerSetSprinting(true);
        }
    }
}

void ABreachPlayer::StopSprint()
{
    if (bSprintHeld)
    {
        bSprintHeld = false;
        UpdateRunSpeed();
        if (!HasAuthority())
        {
            ServerSetSprinting(false);
        }
    }
}

void ABreachPlayer::ServerSetSprinting_Implementation(bool bEnabled)
{
    bSprintHeld = bEnabled && Health > 0;
    UpdateRunSpeed();
}

void ABreachPlayer::UpdateRunSpeed()
{
    if (Health<=0) { return; }
    const bool bSprinting=bSprintHeld && !bIsCrouched;
    GetCharacterMovement()->MaxWalkSpeed = bOperationCarry ? WalkSpeed * .55f :
        (bSprinting ? SprintSpeed : WalkSpeed)*SkillMovement(bSprinting);
    if (TreatmentEndsAt>0 && IsSkillSolo() && HasGameplaySkill(73))
    { GetCharacterMovement()->MaxWalkSpeed=WalkSpeed*BreachSkillTuning::Value(TEXT("ParamedicWalk"),.4f); }
}

void ABreachPlayer::StartCrouch()
{
    if (Health > 0)
    {
        Crouch();
    }
}

void ABreachPlayer::StopCrouch()
{
    UnCrouch();
}

void ABreachPlayer::OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
    Super::OnStartCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);
    UpdateRunSpeed();
    if (IsLocallyControlled())
    {
        Camera->AddRelativeLocation(FVector(0, 0, HalfHeightAdjust));
    }
}

void ABreachPlayer::OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
    Super::OnEndCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);
    UpdateRunSpeed();
    if (IsLocallyControlled())
    {
        Camera->AddRelativeLocation(FVector(0, 0, -HalfHeightAdjust));
    }
}

void ABreachPlayer::StartJump()
{
    if (Health > 0 && GetCharacterMovement()->IsMovingOnGround() && !bIsCrouched)
    {
        Jump();
    }
}

void ABreachPlayer::Landed(const FHitResult& Hit)
{
    Super::Landed(Hit);
    StopJumping();
}

void ABreachPlayer::ReleaseHeldActions()
{
    if (IsSurvival()) { ServerReleaseInteract(); }
    StopSprint();
    StopCrouch();
    StopJumping();
    ConsumeMovementInputVector();
    StopFiring();
}

void ABreachPlayer::MoveForward(float Value)
{
    if (Health > 0) { AddMovementInput(GetActorForwardVector(), Value); }
}

void ABreachPlayer::MoveRight(float Value)
{
    if (Health > 0) { AddMovementInput(GetActorRightVector(), Value); }
}

void ABreachPlayer::StartFiring()
{
    if (bInventoryOpen) { BeginInventoryDrag(); return; }
    if (bMapOpen || bSkillsOpen) { return; }
    if (Health > 0 && !IsPreviewOnlyWeapon())
    {
        ServerSetFireHeld(true);
    }
}

void ABreachPlayer::StopFiring()
{
    ServerSetFireHeld(false);
}

void ABreachPlayer::ServerSetFireHeld_Implementation(bool bHeld)
{
    FTimerManager& Timers = GetWorldTimerManager();
    if (!bHeld)
    {
        Timers.ClearTimer(AutomaticFireTimer);
        return;
    }
    const auto* Weapon = BreachMatch::WeaponAt(DevWeaponIndex);
    if (Health <= 0 || !Weapon || Timers.IsTimerActive(AutomaticFireTimer)) { return; }
    const float Interval = static_cast<float>(1.0 / Weapon->AttacksPerSecond);
    FireRound();
    if (Weapon->bAutomatic && (Weapon->Capacity == 0 || Ammo >= Weapon->Cost || DevWeaponIndex != EquippedWeaponIndex))
    {
        Timers.SetTimer(AutomaticFireTimer, this, &ABreachPlayer::FireRound, Interval, true);
    }
}

void ABreachPlayer::FireRound()
{
    const auto* Weapon = BreachMatch::WeaponAt(DevWeaponIndex);
    const ABreachGameState* State = GetWorld()->GetGameState<ABreachGameState>();
    const double Now = GetWorld()->GetTimeSeconds();
    if (Health <= 0 || !Weapon || ForceDoor!=INDEX_NONE ||
        (bOperationCarry && (ActiveWeaponSlot != 1 || DevWeaponIndex != EquippedWeaponIndex)) ||
        Weapon->bPreviewOnly || bReloading || Now + .001 < NextFireAt ||
        !State || !State->bMapReady || State->Mission == EBreachMission::Complete) { return; }
    if (State->GetServerWorldTimeSeconds()<HandlingReadyAt || TreatmentEndsAt>0) { return; }

    FBreachItem* Active=IsSurvival() && WeaponSlots.IsValidIndex(ActiveWeaponSlot) && DevWeaponIndex==EquippedWeaponIndex ?
        &WeaponSlots[ActiveWeaponSlot] : nullptr;
    if (Active && (Active->Durability==0 || Active->bOverheated))
    {
        GetWorldTimerManager().ClearTimer(AutomaticFireTimer);
        ClientFeedback(Active->Durability==0 ? TEXT("Arma quebrada · use um kit de reparo.") : TEXT("Arma superaquecida."),false);
        return;
    }
    if (Weapon->Capacity > 0 && DevWeaponIndex == EquippedWeaponIndex)
    {
        if (Ammo < Weapon->Cost)
        {
            GetWorldTimerManager().ClearTimer(AutomaticFireTimer);
            ClientFeedback(TEXT("Sem recurso. R para recarregar."), false);
            return;
        }
        Ammo -= Weapon->Cost;
    }
    NextFireAt = Now + SkillAttackInterval(*Weapon);
    SkillFiredAt=State->GetServerWorldTimeSeconds();
    if (SkillExpires.IsValidIndex(42)) { SkillExpires[42]=0; SkillCrouchedSince=-1; }
    FVector Start;
    FRotator View;
    GetActorEyesViewPoint(Start, View);
    const FVector Direction = View.Vector();
    const bool bMelee = Weapon->AmmoFamily == BreachMatch::EAmmoFamily::Melee;
    const bool bSkillPierce=!bMelee && HasGameplaySkill(18);
    const bool bCleave=bMelee && HasGameplaySkill(46);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(BreachFire), false, this);
    if (Weapon->Capacity > 0)
    {
        FHitResult Cover;
        double FlashDistance = 35.;
        if (GetWorld()->LineTraceSingleByChannel(Cover,Start,Start+Direction*FlashDistance,ECC_Visibility,Query))
        {
            FlashDistance = FMath::Max(0.,static_cast<double>(Cover.Distance)-4.);
        }
        MulticastWeaponShot(DevWeaponIndex, Start+Direction*FlashDistance, Direction);
    }
    if (bMelee) { Start = FMath::Lerp(GetActorLocation(), Start, .35); }
    const FVector Origin=Start;

    const double Critical = FMath::FRand() * 100 < Weapon->CriticalChance ? Weapon->CriticalMultiplier : 1.0;
    const double BaseRange=Weapon->Range*100;
    const double ExtraRange=!bMelee && HasGameplaySkill(54) ? BaseRange*BreachSkillTuning::Value(TEXT("RangeExtension"),.25f) : 0.;
    double RemainingRange=BaseRange+ExtraRange;
    float RelativeSpeed = 1.0f;
    int32 Damaged = 0;
    bool bHitInfected = false;
    bool bEliminated=false;
    TWeakObjectPtr<ABreachInfected> PrimaryHit;
    const int32 MaxTargets=bSkillPierce || bCleave ? 2 : Weapon->Penetration.MaxTargets;
    for (int32 Target = 0; Target < MaxTargets && RemainingRange > 0; ++Target)
    {
        FHitResult Hit;
        const FVector End = Start + Direction * RemainingRange;
        if (bMelee)
        {
            GetWorld()->SweepSingleByChannel(Hit, Start, End, FQuat::Identity, ECC_Visibility,
                FCollisionShape::MakeSphere(32), Query);
        }
        else
        {
            GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Query);
        }
        auto* Infected = Cast<ABreachInfected>(Hit.GetActor());
        if (Target==0 && Hit.bBlockingHit && !Infected && Now>=NextSurfaceEffectAt)
        {
            using BreachPackEffects::EEffect;
            const auto* Component=Hit.GetComponent();
            const auto* Material=Component ? Component->GetMaterial(0) : nullptr;
            const auto Effect=Material && Material->GetName().Contains(TEXT("Concrete")) ?
                EEffect::Concrete : EEffect::Hit;
            MulticastSurfaceEffect(static_cast<uint8>(Effect),Hit.ImpactPoint,Hit.ImpactNormal);
            NextSurfaceEffectAt=Now+.08;
        }
        if (!bMelee && !Infected && State->Operation)
        {
            if (auto* TargetActor = Cast<ABreachOperationTarget>(Hit.GetActor()))
            {
                State->Operation->Shoot(*TargetActor, static_cast<float>(Weapon->Damage) * FMath::Square(RelativeSpeed));
            }
        }
        if (!Infected) { break; }
        bHitInfected = true;
        const int32 Resistance = Infected->GetResistanceTier();
        Query.AddIgnoredActor(Infected);
        const float Secondary=Target>0 && (bSkillPierce || bCleave) ?
            BreachSkillTuning::Value(TEXT("SkillSecondImpact"),.6f) : 1.f;
        const double Distance=FVector::Distance(Origin,Hit.ImpactPoint);
        const float Falloff=ExtraRange>0 ? FMath::Clamp(float(1.-(Distance-BaseRange)/ExtraRange),0.f,1.f) : 1.f;
        const float Damage = static_cast<float>(Weapon->Damage * Critical) * FMath::Square(RelativeSpeed)*Secondary*Falloff;
        if (!Infected->ReceiveImpact(Damage, this, Weapon->DamageTier, &Hit.ImpactPoint, DevWeaponIndex,
            Distance)) { break; }
        bEliminated |= Infected->IsActorBeingDestroyed();
        if (Target==0 && Now>=NextSurfaceEffectAt)
        {
            MulticastSurfaceEffect(static_cast<uint8>(BreachPackEffects::EEffect::Blood),Hit.ImpactPoint,Hit.ImpactNormal);
            NextSurfaceEffectAt=Now+.08;
        }
        if (Target==0) { PrimaryHit=Infected; }
        if (bMelee && HasGameplaySkill(47))
        {
            const float Impact=BreachSkillTuning::Value(TEXT("BruteImpact"),.4f);
            Infected->ApplySkillStagger(Direction.GetSafeNormal2D(),45.f*Impact,.5f*Impact);
        }
        ++Damaged;
        if (bCleave) { continue; }
        const float Retention = FMath::Max(bSkillPierce ? .65f : 0.f,
            Weapon->Penetration.SpeedRetention - .10f * FMath::Max(0, Resistance - 1));
        RelativeSpeed *= Retention;
        if (RelativeSpeed < .38f) { break; }
        Start = Hit.ImpactPoint + Direction * .1;
        RemainingRange = (RemainingRange - Hit.Distance - .1) * Retention;
    }
    if (!bMelee) { RecordSkillShot(PrimaryHit.Get()); }
    const auto Mark=bEliminated ? EBreachHitMark::Kill :
        Damaged>0 ? (Critical>1 ? EBreachHitMark::Critical : EBreachHitMark::Hit) :
        bHitInfected ? EBreachHitMark::Blocked : EBreachHitMark::None;
    if (Active)
    {
        if (Active->Durability>0 && (!bMelee || bHitInfected))
        {
            const int32 Wear=BreachSurvival::Continuous(*Weapon) ?
                FMath::Max(1,FMath::RoundToInt32(BreachSurvival::WearUnit*10./Weapon->AttacksPerSecond)) :
                BreachSurvival::WearUnit;
            Active->Durability=FMath::Max(0,Active->Durability-Wear);
        }
        if (Weapon->AmmoFamily==BreachMatch::EAmmoFamily::Energy)
        {
            const FStringView Id(Weapon->Id);
            const float Added=Id==TEXT("EX03") || Id==TEXT("EX06") ? 22.f : Id==TEXT("EX04") || Id==TEXT("EX08") ? 7.f : 12.f;
            Active->Heat=FMath::Min(100.f,Active->Heat+Added);
            Active->HeatTime=Now;
            Active->bOverheated=Active->Heat>=100;
        }
    }
    ClientFeedback(Active && Active->Durability==0 ? FString(TEXT("Arma quebrada · use um kit de reparo.")) : FString(),
        true,false,Mark);
}

void ABreachPlayer::MulticastWeaponShot_Implementation(int32 WeaponIndex, FVector_NetQuantize Location,
    FVector_NetQuantizeNormal Direction)
{
    if (GetNetMode() == NM_DedicatedServer) { return; }
    const auto* Weapon = BreachMatch::WeaponAt(WeaponIndex);
    if (!Weapon) { return; }
    StartShotEffects(WeaponIndex, Location, Direction, ShotWeight(*Weapon));

    const FStringView Id(Weapon->Id);
    const TCHAR* Cue = nullptr;
    if (Id == TEXT("P02")) { Cue = TEXT("Revolver"); }
    else if (Id.StartsWith(TEXT("P"))) { Cue = TEXT("Pistol"); }
    else if (Id.StartsWith(TEXT("SM"))) { Cue = TEXT("SMG"); }
    else if (Id.StartsWith(TEXT("SR"))) { Cue = TEXT("Sniper"); }
    else if (Id.StartsWith(TEXT("SG")) || Id == TEXT("HW06")) { Cue = TEXT("Shotgun"); }
    else if (Weapon->AmmoFamily == BreachMatch::EAmmoFamily::Energy) { Cue = TEXT("Energy"); }
    else if (Id.StartsWith(TEXT("MG")) || Id.StartsWith(TEXT("AR")) || Id == TEXT("HW01") || Id == TEXT("HW04"))
    {
        Cue = TEXT("MachineGun");
    }
    const auto* Pack=PackSounds(*Weapon);
    USoundWave* Sound = Cue ? LoadObject<USoundWave>(nullptr,
        *FString::Printf(TEXT("/Game/Breach/Audio/Weapons/S_%s.S_%s"), Cue, Cue), nullptr, LOAD_NoWarn) : nullptr;
    USoundWave* Tail = Sound && Pack ? LoadPackWave(Pack->Tail) : nullptr;
    if (!Sound && Pack) { Sound=LoadPackWave(Pack->Shot); }
    if (!Sound) { return; }
    if (IsLocallyControlled())
    {
        const float Weight = ShotWeight(*Weapon);
        UGameplayStatics::PlaySound2D(this, Sound, .74f + .08f * Weight, 1.02f - .09f * Weight);
        if (Tail) { UGameplayStatics::PlaySound2D(this,Tail,.15f); }
        return;
    }
    if (!ShotAttenuation)
    {
        ShotAttenuation = NewObject<USoundAttenuation>(this);
        ShotAttenuation->Attenuation.AttenuationShapeExtents = FVector(250, 0, 0);
        ShotAttenuation->Attenuation.FalloffDistance = 2500;
    }
    UGameplayStatics::PlaySoundAtLocation(this, Sound, Location, .70f, 1.0f, 0.0f, ShotAttenuation);
    if (Tail) { UGameplayStatics::PlaySoundAtLocation(this,Tail,Location,.20f,1.f,0.f,ShotAttenuation); }
}

int32 ABreachPlayer::GetMagazineSize() const
{
    const auto* Weapon = BreachMatch::WeaponAt(EquippedWeaponIndex);
    return Weapon ? Weapon->Capacity : 0;
}

float ABreachPlayer::GetReloadDuration() const
{
    const auto* Weapon = BreachMatch::WeaponAt(EquippedWeaponIndex);
    if (bReloading && EffectiveReloadDuration>0) { return EffectiveReloadDuration; }
    return Weapon ? SkillReloadTime(*Weapon) : 1.35f;
}

void ABreachPlayer::ServerReload_Implementation()
{
    if (Health <= 0 || IsPreviewOnlyWeapon() || DevWeaponIndex != EquippedWeaponIndex || Ammo >= GetMagazineSize() || bReloading) { return; }
    const EBreachItemKind AmmoKind = GetAmmoKind();
    if (AmmoKind == EBreachItemKind::Empty) { return; }
    if (IsSurvival())
    {
        const auto* Item=GetActiveWeaponItem();
        if (Item && Item->Durability==0) { return; }
    }
    if (!HasInfiniteReserve(AmmoKind) && GetAmmoReserve(AmmoKind) == 0)
    {
        ClientFeedback(TEXT("Sem munição compatível na reserva."), false);
        return;
    }
    EffectiveReloadDuration=GetReloadDuration();
    bReloading = true;
    OnReloading();
    GetWorldTimerManager().SetTimer(ReloadTimer, this, &ABreachPlayer::FinishReload, GetReloadDuration());
}

void ABreachPlayer::OnReloading()
{
    if (!bReloading) { return; }
    ReloadStartedAt = GetWorld()->GetTimeSeconds();
    if (IsLocallyControlled())
    {
        const auto* Weapon=BreachMatch::WeaponAt(EquippedWeaponIndex);
        const auto* Pack=Weapon ? PackSounds(*Weapon) : nullptr;
        if (auto* Wave=Pack ? LoadPackWave(Pack->Reload) : nullptr)
        {
            UGameplayStatics::PlaySound2D(this,Wave,.43f);
        }
    }
}

float ABreachPlayer::GetReloadProgress() const
{
    const double Elapsed = GetWorld()->GetTimeSeconds() - ReloadStartedAt;
    return FMath::Clamp(static_cast<float>(Elapsed / GetReloadDuration()), 0.0f, 1.0f);
}

void ABreachPlayer::FinishReload()
{
    bReloading = false;
    const EBreachItemKind Kind = GetAmmoKind();
    if (Health <= 0 || Kind == EBreachItemKind::Empty) { return; }
    if (HasInfiniteReserve(Kind)) { Ammo=GetMagazineSize(); return; }
    int32& Reserve = AmmoReserves[static_cast<int32>(Kind)];
    const int32 Loaded = FMath::Min(FMath::Max(0, GetMagazineSize() - Ammo), Reserve);
    Ammo += Loaded;
    Reserve -= Loaded;
}

void ABreachPlayer::ServerInteract_Implementation()
{
    if (ABreachGameMode* Mode = GetWorld()->GetAuthGameMode<ABreachGameMode>()) { Mode->TryInteract(*this); }
}

void ABreachPlayer::ServerReleaseInteract_Implementation()
{
    ForceDoor=INDEX_NONE;
    DoorForceProgress=0;
    TimedSearch=INDEX_NONE;
    TimedDevice.Reset();
    TimedInteractionEnds=0;
}

void ABreachPlayer::ServerRestartRound_Implementation()
{
    if (ABreachGameMode* Mode = GetWorld()->GetAuthGameMode<ABreachGameMode>()) { Mode->TryRestart(); }
}

void ABreachPlayer::ReceiveHit(int32 Damage, bool bBite,int32 SourceTier)
{
    if (!HasAuthority() || Health <= 0) { return; }
    const ABreachGameMode* Mode = GetWorld()->GetAuthGameMode<ABreachGameMode>();
    if (Mode && Mode->GetMatchSetup().Difficulty.bGodMode) { return; }
    const ABreachGameState* State = GetWorld()->GetGameState<ABreachGameState>();
    if (!State || State->Mission == EBreachMission::Complete) { return; }
    ServerReleaseInteract_Implementation();

    using BreachSkillTuning::Value;
    const double Now=State->GetServerWorldTimeSeconds();
    if (SourceTier>=0 && IsFortitudeReady())
    {
        SkillLastDamageAt=Now;
        ClientFeedback(TEXT("Durão · impacto neutralizado"),false);
        return;
    }
    float LifeDamage=FMath::Max(1,Damage)*SkillIncomingDamage(SourceTier);
    if (DefenseCharges > 0)
    {
        --DefenseCharges;
        ClientFeedback(TEXT("O suporte de defesa absorveu o impacto."), false);
        return;
    }
    for (FBreachItem& Item : Inventory)
    {
        if (Item.Kind != EBreachItemKind::Vest || !Item.bEquipped || Item.Charges+Item.ArmorFraction<=0) { continue; }
        const float Available=Item.Charges+Item.ArmorFraction;
        const float Remaining=FMath::Max(0.f,Available-1.f);
        if (Remaining<=0)
        {
            Item = FBreachItem();
            ClientFeedback(TEXT("Impacto absorvido. Colete destruído."), false);
        }
        else
        {
            Item.Charges=FMath::FloorToInt(Remaining);
            Item.ArmorFraction=Remaining-Item.Charges;
            ClientFeedback(TEXT("O colete absorveu o impacto."), false);
        }
        if (Available>=1.f) { return; }
        LifeDamage*=1.f-Available;
        break;
    }

    SkillLastDamageAt=Now;
    TreatmentEndsAt=0;
    const float Before=Health-DamageRemainder;
    float Life=FMath::Max(0.f,Before-LifeDamage);
    if (Life<=0 && ConsumeSacrificeItem()) { Life=1.f; }
    Health=FMath::CeilToInt(Life);
    DamageRemainder=Health-Life;
    const float Critical=MaxHealth*Value(TEXT("CriticalHealth"),.3334f);
    if (Life>0 && Life<=Critical && Before>Critical)
    {
        if (HasGameplaySkill(68) && SkillTimeLeft(68,true)<=0)
        { SetSkillEffect(68,Value(TEXT("AdrenalineDuration"),5),Value(TEXT("AdrenalineCooldown"),60)); }
        if (IsSkillSolo() && HasGameplaySkill(67) && SkillTimeLeft(67,true)<=0)
        { SetSkillEffect(67,Value(TEXT("LastStandDuration"),8),Value(TEXT("LastStandCooldown"),60)); }
    }
    ClientFeedback(TEXT("Voce foi atingido"), false, bBite);
    if (Health == 0)
    {
        ClearSkillEffects();
        if (auto* Profile=GetPlayerState<ABreachRunPlayerState>())
        {
            Profile->MarkIncapacitated();
            Profile->EndSkillProgression();
        }
        GetWorldTimerManager().ClearTimer(ReloadTimer);
        GetWorldTimerManager().ClearTimer(AutomaticFireTimer);
        bReloading = false;
        DropInventoryOnDeath();
        GetCharacterMovement()->DisableMovement();
        GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
    }
}

void ABreachPlayer::ClientSupplyCycle_Implementation(int32 Marker)
{
    if (auto* State=GetWorld()->GetGameState<ABreachGameState>()) { State->PlaySupplyCycle(Marker); }
}

void ABreachPlayer::ClientFeedback_Implementation(const FString& Message,bool bRecoil,bool bBite,EBreachHitMark Mark)
{
    const double Now=GetWorld()->GetTimeSeconds();
    if (!bRecoil || !Message.IsEmpty())
    {
        Feedback=Message;
        FeedbackUntil=Now+1.2;
    }
    if (Mark!=EBreachHitMark::None &&
        (HitMark!=EBreachHitMark::Kill || Mark==EBreachHitMark::Kill || Now>=HitMarkUntil))
    {
        if (Mark==EBreachHitMark::Kill && (HitMark!=Mark || Now>=HitMarkUntil))
        { BreachInterfaceAudio::Play(this,BreachInterfaceAudio::EEvent::Confirm); }
        HitMark=Mark;
        HitMarkUntil=Now+(Mark==EBreachHitMark::Kill ? .19 : .12);
    }
    if (bRecoil)
    {
        const auto* Weapon = BreachMatch::WeaponAt(DevWeaponIndex);
        if (Weapon && Weapon->Capacity > 0)
        {
            const float Weight = ShotWeight(*Weapon)*SkillRecoil(*Weapon);
            constexpr float Pattern[]={.72f,.93f,.42f,-.48f,-.84f,-.53f,.30f,-.36f};
            const float Side=Pattern[RecoilPatternIndex];
            RecoilPatternIndex=(RecoilPatternIndex+1)%UE_ARRAY_COUNT(Pattern);
            using Family=BreachMatch::EAmmoFamily;
            const float Horizontal=Weapon->AmmoFamily==Family::Shell ? 1.23f :
                Weapon->AmmoFamily==Family::Heavy ? .95f : Weapon->bAutomatic ? 1.25f : .86f;
            const float Carry = Weapon->bAutomatic ? .88f : .52f;
            VisualRecoil = FMath::Min(2.15f, VisualRecoil*Carry+1.32f*Weight);
            VisualRecoilSide=FMath::Clamp(VisualRecoilSide*.76f+Side*Horizontal*Weight,-1.75f,1.75f);
            CameraRecoil = FMath::Min(1.9f,CameraRecoil*Carry+1.14f*Weight);
            ShotRecoilAge = 0.f;
            ShotRecoilSide=Side;
        }
        else { VisualRecoil = 1.f; }
    }
    if (bBite) { BiteTintUntil = GetWorld()->GetTimeSeconds() + .45; }
}

float ABreachPlayer::GetBiteTint() const
{
    const double Remaining = FMath::Clamp((BiteTintUntil - GetWorld()->GetTimeSeconds()) / .45, 0.0, 1.0);
    return static_cast<float>(Remaining * Remaining * .16);
}

FString ABreachPlayer::GetFeedback() const
{
    if (bReloading) { return TEXT("Recarregando..."); }
    return GetWorld()->GetTimeSeconds() < FeedbackUntil ? Feedback : FString();
}

void ABreachPlayer::BreachMapDebug()
{
    if (const ABreachGameState* State = GetWorld()->GetGameState<ABreachGameState>()) { State->DrawLayoutDebug(); }
}

void ABreachPlayer::BreachExportMap()
{
    if (const ABreachGameState* State = GetWorld()->GetGameState<ABreachGameState>())
    {
        UE_LOG(LogTemp, Display, TEXT("Breach layout export: %s"), State->ExportLayout() ? TEXT("Saved") : TEXT("Failed"));
    }
}

ABreachInfected::ABreachInfected()
{
    PrimaryActorTick.bCanEverTick = true;
    GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
    GetCapsuleComponent()->SetCanEverAffectNavigation(false);
    GetCharacterMovement()->MaxWalkSpeed = 230;
    GetCharacterMovement()->bOrientRotationToMovement = true;
    bUseControllerRotationYaw = false;
    AIControllerClass = AAIController::StaticClass();
    AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

    Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
    Body->SetupAttachment(GetCapsuleComponent());
    Body->SetRelativeScale3D(FVector(0.68, 0.68, 1.75));
    Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Body->SetCanEverAffectNavigation(false);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    if (Sphere.Succeeded()) { Body->SetStaticMesh(Sphere.Object); }
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Material(
        TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    if (Material.Succeeded()) { Body->SetMaterial(0, Material.Object); }
    static ConstructorHelpers::FObjectFinder<USkeletalMesh> InfectedMesh(
        TEXT("/Game/Breach/FreeAssets/Infected/Rig/Zombie.Zombie"));
    if (InfectedMesh.Succeeded())
    {
        GetMesh()->SetSkeletalMeshAsset(InfectedMesh.Object);
        GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        GetMesh()->SetCanEverAffectNavigation(false);
        Body->SetVisibility(false);
    }

    Weakpoint = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WeakpointCue"));
    Weakpoint->SetupAttachment(GetCapsuleComponent());
    Weakpoint->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Weakpoint->SetCanEverAffectNavigation(false);
    Weakpoint->SetVisibility(false);
    Weakpoint->SetRelativeScale3D(FVector(.20, .30, .15));
    if (Sphere.Succeeded()) { Weakpoint->SetStaticMesh(Sphere.Object); }
    if (Material.Succeeded()) { Weakpoint->SetMaterial(0, Material.Object); }
}

void ABreachInfected::BeginPlay()
{
    Super::BeginPlay();
    if (HasAuthority())
    {
        if (const auto* State = GetWorld()->GetGameState<ABreachGameState>())
        {
            State->ConfigureInfectedDoorTraversal(*this);
        }
    }
    UpdateEnemyVisuals();
}

void ABreachInfected::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ABreachInfected, BodyColor);
    DOREPLIFETIME(ABreachInfected, BodyScale);
    DOREPLIFETIME(ABreachInfected, VisualMesh);
    DOREPLIFETIME(ABreachInfected, AttackPose);
    DOREPLIFETIME(ABreachInfected, WeakpointHeight);
}

void ABreachInfected::ConfigureSpawn(int32 Id, const FBreachEnemyChoice& Choice, float SpeedMultiplier)
{
    EnemyId = Id;
    MaxHitPoints = Choice.MaxHealth > 0 ? static_cast<float>(Choice.MaxHealth) :
        FMath::Max(1, Choice.Health) * BreachCombat::LegacyHitPoints;
    HitPoints = MaxHitPoints;
    ResistanceTier = FMath::Clamp(Choice.ResistanceTier, 0, 3);
    PhasesLeft = FMath::Max(0, Choice.BossPhases);
    bSkillBoss=PhasesLeft>0;
    bSkillAberration=Choice.EnemyType==TEXT("ENM-15") || Choice.EnemyType==TEXT("ENM-16") ||
        Choice.EnemyType==TEXT("ENM-17") || Choice.EnemyType==TEXT("ENM-18");
    bSkillSensory=Choice.EnemyType==TEXT("ENM-12");
    XPReward = FMath::Max(0, Choice.XPReward);
    AttackDamage = FMath::Max(1, Choice.AttackDamage);
    AttackRange = FMath::Max(100.0f, Choice.AttackRange);
    Windup = FMath::Max(.1f, Choice.Windup);
    Recovery = FMath::Max(.35f, Choice.Recovery);
    BodyColor = Choice.Color;
    BodyScale = Choice.BodyScale;
    VisualMesh = Choice.VisualMesh.LoadSynchronous();
    WeakpointHeight = Choice.WeakpointHeight;
    GetCharacterMovement()->MaxWalkSpeed = FMath::Clamp(Choice.Speed, 50.0f, 700.0f) * SpeedMultiplier;
    UpdateEnemyVisuals();
}

void ABreachInfected::UpdateEnemyVisuals()
{
    const bool bAnimated = !VisualMesh && GetMesh()->GetSkeletalMeshAsset();
    GetMesh()->SetVisibility(bAnimated);
    Body->SetVisibility(!bAnimated);
    if (bAnimated)
    {
        const FBoxSphereBounds Bounds = GetMesh()->GetSkeletalMeshAsset()->GetBounds();
        const double Fit = 172 / FMath::Max(1.0, Bounds.BoxExtent.Z * 2);
        const FVector Scale = FVector(BodyScale.X / .68, BodyScale.Y / .68, BodyScale.Z / 1.75) * Fit;
        const FRotator Rotation(0, -90, 0);
        const FVector Feet(Bounds.Origin.X, Bounds.Origin.Y, Bounds.Origin.Z - Bounds.BoxExtent.Z);
        GetMesh()->SetRelativeTransform(FTransform(Rotation,
            FVector(0, 0, -GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()) - Rotation.RotateVector(Feet * Scale),
            Scale));
    }
    else if (VisualMesh && VisualMesh != Body->GetStaticMesh()) { Body->SetStaticMesh(VisualMesh); }
    Body->SetRelativeScale3D(BodyScale * FVector(1, 1, AttackPose == 1 ? .88 : 1.0));
    Body->SetRelativeLocation(FVector(0, 0, FMath::Min(0.0, (BodyScale.Z - 1.75) * 45)));
    Body->SetVectorParameterValueOnMaterials(TEXT("Color"), FVector(BodyColor.R, BodyColor.G, BodyColor.B));
    Weakpoint->SetVisibility(AttackPose == 2);
    Weakpoint->SetRelativeLocation(FVector(38, 0, (WeakpointHeight - .5f) * 135));
    if (AttackPose == 2)
    {
        Weakpoint->SetVectorParameterValueOnMaterials(TEXT("Color"), FVector(1, .47, .04));
    }
}

void ABreachInfected::SetAttackPose(uint8 Pose)
{
    if (AttackPose == Pose) { return; }
    AttackPose = Pose;
    UpdateEnemyVisuals();
    ForceNetUpdate();
}

void ABreachInfected::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (GetNetMode() != NM_DedicatedServer && GetMesh()->IsVisible() && GetMesh()->GetSkeletalMeshAsset())
    {
        const double Speed = GetVelocity().Size2D();
        const int32 Pose = AttackPose == 1 ? 3 : (Speed > 265 ? 2 : (Speed > 12 ? 1 : 0));
        if (Pose != ActiveVisualAnimation)
        {
            static const TCHAR* Clips[] = {
                TEXT("/Game/Breach/FreeAssets/Infected/Rig/Zombie_Anim_Zombie_ZombieIdle.Zombie_Anim_Zombie_ZombieIdle"),
                TEXT("/Game/Breach/FreeAssets/Infected/Rig/Zombie_Anim_Zombie_ZombieWalk.Zombie_Anim_Zombie_ZombieWalk"),
                TEXT("/Game/Breach/FreeAssets/Infected/Rig/Zombie_Anim_Zombie_ZombieRun.Zombie_Anim_Zombie_ZombieRun"),
                TEXT("/Game/Breach/FreeAssets/Infected/Rig/Zombie_Anim_Zombie_ZombieBite.Zombie_Anim_Zombie_ZombieBite"),
            };
            if (UAnimSequence* Clip = LoadObject<UAnimSequence>(nullptr, Clips[Pose]))
            {
                GetMesh()->PlayAnimation(Clip, Pose != 3);
            }
            ActiveVisualAnimation = Pose;
        }
        GetMesh()->SetPlayRate(Pose == 2 ? FMath::Clamp(Speed / 350.0, .75, 1.75) :
            Pose == 1 ? FMath::Clamp(Speed / 190.0, .65, 1.45) : 1.0);
    }
    if (!HasAuthority()) { return; }
    if (GetWorld()->GetTimeSeconds()<SkillStaggerUntil) { return; }
    const ABreachGameState* State = GetWorld()->GetGameState<ABreachGameState>();
    AAIController* AI = Cast<AAIController>(GetController());
    if (!State || !State->bMapReady || !AI) { return; }
    if (OperationArena != INDEX_NONE && State->Operation &&
        !State->Operation->ContainsInZone(OperationArena,GetActorLocation()))
    {
        AI->StopMovement();
        SetActorLocation(OperationHome,false,nullptr,ETeleportType::TeleportPhysics);
        return;
    }
    if (State->Mission == EBreachMission::Complete)
    {
        AI->StopMovement();
        return;
    }

    ABreachPlayer* Target = nullptr;
    FVector Distraction = FVector::ZeroVector;
    double NearestDistraction = FMath::Square(850.0);
    bool bDistracted = false;
    double BestDistance = TNumericLimits<double>::Max();
    for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
    {
        const APlayerController* PlayerController = It->Get();
        ABreachPlayer* Player = PlayerController ? Cast<ABreachPlayer>(PlayerController->GetPawn()) : nullptr;
        if (!Player || Player->GetHealth() <= 0) { continue; }
        if (OperationArena != INDEX_NONE && State->Operation &&
            !State->Operation->ContainsInZone(OperationArena,Player->GetActorLocation())) { continue; }
        FVector Candidate;
        if (Player->GetActiveDecoy(Candidate))
        {
            const double DistanceToDecoy = FVector::DistSquared(Candidate, GetActorLocation());
            if (DistanceToDecoy < NearestDistraction)
            {
                Distraction = Candidate;
                NearestDistraction = DistanceToDecoy;
                bDistracted = true;
            }
        }
        const double Distance = FVector::DistSquared(Player->GetActorLocation(), GetActorLocation());
        if (!IsSkillSpecial() && !bSkillSensory && Player->IsSkillCamouflaged() &&
            !DetectedPlayers.Contains(TWeakObjectPtr<ABreachPlayer>(Player)) &&
            Distance>FMath::Square(BreachSkillTuning::Value(TEXT("VisualDetectionRange"),1800)*
                (1.f-BreachSkillTuning::Value(TEXT("CamouflageReduction"),.50f)))) { continue; }
        if (Distance < BestDistance)
        {
            BestDistance = Distance;
            Target = Player;
        }
    }
    if (!Target)
    {
        AI->StopMovement();
        return;
    }
    if (ABreachPlayer* Taunted=SkillTauntTarget.Get(); Taunted && Taunted->GetHealth()>0 &&
        GetWorld()->GetTimeSeconds()<SkillTauntUntil &&
        (OperationArena==INDEX_NONE || (State->Operation && State->Operation->ContainsInZone(OperationArena,Taunted->GetActorLocation()))))
    {
        Target=Taunted;
        bDistracted=false;
    }

    const double Now = GetWorld()->GetTimeSeconds();
    if (AttackPose == 0 && bDistracted && Now >= NextMoveAt)
    {
        if (AI->MoveToLocation(Distraction, 50) != EPathFollowingRequestResult::Failed)
        {
            NextMoveAt = Now + 0.55;
            return;
        }
    }
    else if (AttackPose == 0 && bDistracted) { return; }
    const auto CanStrike = [this](ABreachPlayer* Player)
    {
        if (!IsValid(Player) || Player->GetHealth() <= 0 ||
            FVector::DistSquared(Player->GetActorLocation(), GetActorLocation()) > FMath::Square(AttackRange)) { return false; }
        const auto* Session = GetWorld()->GetGameState<ABreachGameState>();
        if (OperationArena != INDEX_NONE && Session && Session->Operation &&
            !Session->Operation->ContainsInZone(OperationArena,Player->GetActorLocation())) { return false; }
        FCollisionQueryParams Query(SCENE_QUERY_STAT(BreachEnemyAttack), false, this);
        Query.AddIgnoredActor(Player);
        return !GetWorld()->LineTraceTestByChannel(GetActorLocation(), Player->GetActorLocation(), ECC_Visibility, Query);
    };
    const auto CanStrikeRobot = [this](const ABreachOperationTarget* Robot)
    {
        if (!IsValid(Robot)||FVector::DistSquared2D(GetActorLocation(),Robot->GetActorLocation())>
            FMath::Square(AttackRange)) { return false; }
        FCollisionQueryParams Query(SCENE_QUERY_STAT(BreachRobotAttack),false,this);
        Query.AddIgnoredActor(Robot);
        return !GetWorld()->LineTraceTestByChannel(GetActorLocation(),Robot->GetActorLocation(),ECC_Visibility,Query);
    };
    if (AttackPose == 1)
    {
        if (Now >= AttackStateUntil)
        {
            ABreachPlayer* Victim = WindupTarget.Get();
            if (CanStrike(Victim)) { Victim->ReceiveHit(AttackDamage,true,bSkillBoss ? 0 : ResistanceTier); }
            if (State->Operation && CanStrikeRobot(WindupRobot.Get())) { State->Operation->RobotStruck(*WindupRobot.Get()); }
            WindupTarget.Reset();
            WindupRobot.Reset();
            AttackStateUntil = Now + Recovery;
            SetAttackPose(ResistanceTier > 1 ? 2 : 3);
        }
        return;
    }
    if (Now < AttackStateUntil) { return; }
    SetAttackPose(0);
    if (auto* Robot = State->Operation ? State->Operation->EscortRobot() : nullptr; CanStrikeRobot(Robot))
    {
        AI->StopMovement();
        SetActorRotation((Robot->GetActorLocation()-GetActorLocation()).GetSafeNormal2D().Rotation());
        WindupRobot=Robot;
        AttackStateUntil=Now+Windup;
        SetAttackPose(1);
        return;
    }
    if (CanStrike(Target))
    {
        DetectedPlayers.Add(TWeakObjectPtr<ABreachPlayer>(Target));
        AI->StopMovement();
        const FVector Facing = Target->GetActorLocation() - GetActorLocation();
        SetActorRotation(FRotator(0, Facing.Rotation().Yaw, 0));
        WindupTarget = Target;
        AttackStateUntil = Now + Windup;
        SetAttackPose(1);
    }
    else if (Now >= NextMoveAt)
    {
        NextMoveAt = Now + 0.55;
        if (AI->MoveToActor(Target, 55, false, true, true, nullptr, false) != EPathFollowingRequestResult::Failed)
        {
            DetectedPlayers.Add(TWeakObjectPtr<ABreachPlayer>(Target));
        }
        else if (OperationArena == INDEX_NONE)
        {
            // A nearer player may be separated by a sealed route. Try other players before waiting.
            for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
            {
                const APlayerController* PlayerController = It->Get();
                ABreachPlayer* Other = PlayerController ? Cast<ABreachPlayer>(PlayerController->GetPawn()) : nullptr;
                if (Other && Other != Target && Other->GetHealth() > 0 &&
                    AI->MoveToActor(Other, 55, false, true, true, nullptr, false) != EPathFollowingRequestResult::Failed)
                {
                    DetectedPlayers.Add(TWeakObjectPtr<ABreachPlayer>(Other));
                    break;
                }
            }
        }
    }
}

bool ABreachInfected::ReceiveImpact(float Impact, ABreachPlayer* Eliminator, int32 DamageTier,
    const FVector* HitPoint, int32 CausalWeapon, double ImpactDistance)
{
    if (!HasAuthority() || IsActorBeingDestroyed() || Impact <= 0 || HitPoints <= 0) { return false; }
    const FVector Local = HitPoint ? GetActorTransform().InverseTransformPosition(*HitPoint) : FVector::ZeroVector;
    const bool bWeakpoint = HitPoint && ResistanceTier > 1 && AttackPose == 2 && Local.X >= 0 &&
        FMath::Abs(Local.Z - (WeakpointHeight - .5f) * 135) <= 23;
    const int32 Protection = bWeakpoint ? BreachCombat::WeakpointTier : ResistanceTier;
    if (DamageTier < Protection || (PhasesLeft > 0 && AttackPose != 2)) { return false; }

    float Multiplier = BreachCombat::Torso;
    if (bWeakpoint) { Multiplier = BreachCombat::Weakpoint; }
    else if (HitPoint)
    {
        const UCapsuleComponent* Capsule = GetCapsuleComponent();
        const double RelativeHeight = Local.Z / Capsule->GetUnscaledCapsuleHalfHeight();
        if (RelativeHeight > .52) { Multiplier = BreachCombat::Head; }
        else if (RelativeHeight < -.40) { Multiplier = BreachCombat::Leg; }
        else if (FMath::Abs(Local.Y) > Capsule->GetUnscaledCapsuleRadius() * .65) { Multiplier = BreachCombat::Arm; }
        else if (ResistanceTier >= 2 && Local.X > 0) { Multiplier = BreachCombat::Armor; }
    }
    if (IsValid(Eliminator) && ImpactDistance>=0.)
    {
        if (const auto* Weapon=BreachMatch::WeaponAt(CausalWeapon))
        { Impact*=Eliminator->SkillDamage(*Weapon,*this,ImpactDistance,bWeakpoint || Multiplier==BreachCombat::Head); }
    }
    HitPoints -= Impact * Multiplier;
    if (HitPoints > 0) { return true; }

    if (PhasesLeft > 0)
    {
        if (--PhasesLeft > 0)
        {
            HitPoints = MaxHitPoints;
            WeakpointHeight = WeakpointHeight >= .5f ? .30f : .72f;
            AttackStateUntil = GetWorld()->GetTimeSeconds() + .6;
            SetAttackPose(3);
            return true;
        }
    }
    if (IsValid(Eliminator))
    {
        Eliminator->OnSkillKill();
        Eliminator->GrantXP(XPReward);
        if (auto* Profile=Eliminator->GetPlayerState<ABreachRunPlayerState>())
        {
            const auto* Mode=GetWorld()->GetAuthGameMode<ABreachGameMode>();
            const auto* Weapon=BreachMatch::WeaponAt(CausalWeapon);
            Profile->RecordCharacterKill(Mode ? Mode->HordeRoundFor(EnemyId) : INDEX_NONE,
                Weapon && Weapon->AmmoFamily==BreachMatch::EAmmoFamily::Melee,
                !DetectedPlayers.Contains(TWeakObjectPtr<ABreachPlayer>(Eliminator)));
        }
        if (auto* State = GetWorld()->GetGameState<ABreachGameState>()) { State->CreditKill(ResistanceTier); }
    }
    if (auto* Session = GetWorld()->GetGameState<ABreachGameState>(); Session && Session->Operation)
    {
        Session->Operation->EnemyKilled(*this,Eliminator,CausalWeapon);
    }
    bConfirmedDeath = true;
    Destroy();
    return true;
}

void ABreachPlayer::BreachEventoOperacao(int32 Tipo)
{
#if !UE_BUILD_SHIPPING
    if (auto* State=GetWorld()->GetGameState<ABreachGameState>(); HasAuthority() && State && State->Operation)
    {
        if (!State->Operation->TriggerEvent(Tipo)) { ClientFeedback(TEXT("Evento incompatível com a fase atual."),false); }
    }
#endif
}

void ABreachInfected::Destroyed()
{
    if (HasAuthority() && GetWorld())
    {
        if (!bConfirmedDeath && !GetWorld()->bIsTearingDown)
        {
            if (auto* Session=GetWorld()->GetGameState<ABreachGameState>(); Session && Session->Operation)
            { Session->Operation->EnemyLost(*this); }
        }
        if (ABreachGameMode* Mode = GetWorld()->GetAuthGameMode<ABreachGameMode>()) { Mode->RegisterKill(EnemyId); }
    }
    Super::Destroyed();
}
