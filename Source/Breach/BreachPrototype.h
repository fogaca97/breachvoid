#pragma once

#include "CoreMinimal.h"
#include "BreachMatchSetup.h"
#include "BreachSkills.h"
#include "BreachMapV2.h"
#include "BreachInventory.h"
#include "BreachSession.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerState.h"
#include "BreachPrototype.generated.h"

class UCameraComponent;
class UStaticMesh;
class UStaticMeshComponent;
class ABreachInfected;
class ABreachOperationTarget;

UENUM()
enum class EBreachHitMark : uint8 { None, Hit, Critical, Blocked, Kill };

UCLASS()
class ABreachRunPlayerState : public APlayerState
{
    GENERATED_BODY()

public:
    void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    void AddXP(int32 Amount);
    int32 GetXP() const { return XP; }
    int32 GetCycle() const;
    int32 GetLevel() const;
    int32 GetCycleXP() const;
    int32 GetLevelStartXP() const;
    int32 GetThreatLevel() const;
    int32 GetPendingSkills() const;
    int32 GetSkillOpportunity() const { return FMath::Max(0,AcquiredSkills.Num()-1); }
    bool HasSkill(int32 Skill) const { return AcquiredSkills.Contains(Skill); }
    bool CanChooseSkill(int32 Skill) const;
    bool CanProgressSkills() const { return !bSkillProgressEnded; }
    int32 GetActiveSkill(int32 Slot) const { return ActiveSkills.IsValidIndex(Slot) ? ActiveSkills[Slot] : 0; }
    const TArray<int32>& GetAcquiredSkills() const { return AcquiredSkills; }
    void ChooseSkill(int32 Opportunity,int32 Skill);
    void EquipSkill(int32 Slot,int32 Skill);
    void EndSkillProgression();
    void ResetSkillProgression();
    int32 GetNextLevelXP() const;
    bool HasSearched(int32 Round) const { return LastSearchRound == Round; }
    void MarkSearch(int32 Round);
    int32 AmmoPrice(EBreachItemKind Kind) const;
    void RecordAmmoPurchase(EBreachItemKind Kind);
    int32 GetCharacterIndex() const { return CharacterIndex; }
    void AssignCharacter(int32 Index);
    void RecordCharacterKill(int32 HordeRound,bool bMelee,bool bUndetected);
    void RecordMissionDevice(int32 Device);
    void RecordBarricadeWork(int32 Round);
    void UpdateCharacterProgress(const ABreachGameState& State,const ABreachPlayer& Pawn,double Now);
    void MarkIncapacitated() { if (HasAuthority()) { bIncapacitated=true; } }

private:
    UPROPERTY(Replicated) TArray<int32> AcquiredSkills;
    UPROPERTY(Replicated) TArray<int32> ActiveSkills;
    UPROPERTY(Replicated) bool bSkillProgressEnded=false;
    int32 UnlockedOpportunities() const;
    void AcquireSkill(int32 Skill);
    void ResolveAutomaticSkills();
    UPROPERTY(Replicated) int32 CharacterIndex=INDEX_NONE;
    int32 RunMeleeKills=0;
    int32 LastKillRound=INDEX_NONE;
    int32 KillsInRound=0;
    int32 LastCompletedRound=INDEX_NONE;
    int32 SurvivedRounds=0;
    int32 DefenseRounds=0;
    int32 LastDefenseWork=INDEX_NONE;
    double NextRoomSample=0;
    bool bIncapacitated=false;
    bool bCreditedMission=false;
    TSet<int32> VisitedRooms;
    TSet<int32> CompletedDevices;
    UPROPERTY(Replicated) int32 XP = 0;
    UPROPERTY(Replicated) int32 LastSearchRound = INDEX_NONE;
    UPROPERTY(Replicated) TArray<int32> AmmoPurchases;
};

UCLASS(Config=Game)
class ABreachPlayer : public ACharacter
{
    GENERATED_BODY()

public:
    ABreachPlayer();
    void Tick(float DeltaSeconds) override;
    void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    void GetActorEyesViewPoint(FVector& Location, FRotator& Rotation) const override;
    void ReceiveHit(int32 Damage = 1, bool bBite = true,int32 SourceTier=INDEX_NONE);
    bool IsSurvival() const;
    bool HasInfiniteReserve(EBreachItemKind Kind) const;
    float GetDoorForceProgress() const { return DoorForceProgress; }
    const FBreachItem* GetActiveWeaponItem() const
    { return WeaponSlots.IsValidIndex(ActiveWeaponSlot) ? &WeaponSlots[ActiveWeaponSlot] : nullptr; }
    void SetOperationCarry(bool bCarry);
    int32 GetCombatWeaponIndex() const { return DevWeaponIndex; }
    UFUNCTION(Exec) void BreachEventoOperacao(int32 Tipo);
    bool StoreItem(const FBreachItem& Item);
    void ReleaseHeldActions();
    void CloseInventory();
    bool HasLuckyNecklace() const;

    int32 GetHealth() const { return Health; }
    static constexpr int32 MaxHealth = 3;
    int32 GetAmmo() const { return Ammo; }
    bool GrantXP(int32 Amount);
    EBreachItemKind GetAmmoKind() const { return BreachItems::AmmoForWeapon(EquippedWeaponIndex); }
    bool GetActiveDecoy(FVector& Location) const;
    bool HasGameplaySkill(int32 Skill) const;
    double SkillTimeLeft(int32 Skill,bool bCooldown=false) const;
    int32 GetEscalationStacks() const;
    bool IsSkillCamouflaged() const { return SkillTimeLeft(42)>0; }
    bool IsFortitudeReady() const;
    int32 GetSkillSpecialization(int32 Skill) const;
    int32 GetSkillSpecializationPreview() const { return SkillSpecializationPreview; }
    UFUNCTION(Server,Reliable) void ServerSkillSpecialization(int32 Skill,int32 Choice);
    float SkillInteractionSpeed(int32 Skill=0) const;
    void OnSkillHorde(int32 Round,bool bCompleted);
    void OnSkillKill();
    void OnSkillAcquired(int32 Skill);
    bool IsMedicalSlot(int32 BackpackIndex) const;
    const TArray<FBreachItem>& GetSkillLoot() const { return SkillLoot; }
    UFUNCTION(Server,Reliable) void ServerPickSkillLoot(int32 Index,FGuid Expected);
    UFUNCTION(Server,Reliable) void ServerActivateSkill(int32 Slot);
    int32 GetMagazineSize() const;
    int32 GetAmmoReserve(EBreachItemKind Kind) const;
    int32 GetAmmoCrateRefill() const;
    bool IsMapOpen() const { return bMapOpen; }
    bool IsSkillsOpen() const { return bSkillsOpen; }
    int32 GetSkillCursor() const { return SkillCursor; }
    bool CloseSkills();
    UFUNCTION(Server,Reliable) void ServerChooseSkill(int32 Opportunity,int32 Skill);
    UFUNCTION(Server,Reliable) void ServerEquipSkill(int32 Slot,int32 Skill);
    UFUNCTION(Exec) void BreachXP(FString Action,int32 Value=0);
    int32 GetAmmoCratePrice() const;
    void BuyAmmoAtCrate();
    FString GetFeedback() const;
    EBreachHitMark GetHitMark() const { return HitMark; }
    double GetHitMarkTime() const { return HitMarkUntil; }
    float GetBiteTint() const;
    bool IsReloading() const { return bReloading; }
    float GetReloadProgress() const;
    const TCHAR* GetWeaponName() const;
    bool IsDevArsenalAvailable() const;
    bool IsDevArsenalOpen() const { return bDevArsenalOpen; }
    bool IsInventoryOpen() const { return bInventoryOpen; }
    int32 GetInventorySelection() const { return InventorySelection; }
    int32 GetDraggedInventorySlot() const { return DraggedInventorySlot; }
    const TArray<FBreachItem>& GetInventory() const { return Inventory; }
    static constexpr int32 InventoryCapacity = 6;
    static constexpr int32 WeaponSlotCount = 3;
    const TArray<FBreachItem>& GetWeaponSlots() const { return WeaponSlots; }
    int32 GetActiveWeaponSlot() const { return ActiveWeaponSlot; }

    UFUNCTION(Client, Reliable) void ClientFeedback(const FString& Message, bool bRecoil, bool bBite = false,
        EBreachHitMark Mark=EBreachHitMark::None);
    UFUNCTION(Client, Reliable) void ClientSupplyCycle(int32 Marker);
    UFUNCTION(NetMulticast, Unreliable) void MulticastWeaponShot(int32 WeaponIndex, FVector_NetQuantize Location,
        FVector_NetQuantizeNormal Direction);
    UFUNCTION(NetMulticast, Unreliable) void MulticastSurfaceEffect(uint8 Effect,FVector_NetQuantize Location,
        FVector_NetQuantizeNormal Normal);
    UFUNCTION(Exec) void BreachMapDebug();
    UFUNCTION(Exec) void BreachExportMap();

protected:
    void SetupPlayerInputComponent(UInputComponent* Input) override;
    void BeginPlay() override;
    void Landed(const FHitResult& Hit) override;
    void OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;
    void OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;

private:
    void ToggleDevArsenal();
    void PreviousDevWeapon();
    void NextDevWeapon();
    void SelectDevWeapon(int32 Index);
    bool ApplyWeaponMesh(int32 Index);
    UFUNCTION() void OnEquippedWeapon();
    UPROPERTY(ReplicatedUsing=OnEquippedWeapon) int32 EquippedWeaponIndex = INDEX_NONE;
    UPROPERTY(Replicated) TArray<FBreachItem> Inventory;
    UPROPERTY(Replicated) int32 DefenseCharges = 0;
    FVector DecoyLocation = FVector::ZeroVector;
    double DecoyExpires = 0;
    UPROPERTY(Replicated) TArray<FBreachItem> WeaponSlots;
    UPROPERTY(Replicated) int32 ActiveWeaponSlot = INDEX_NONE;
    bool EquipWeaponSlot(int32 Slot);
    void EquipAnyWeapon();
    UPROPERTY(Replicated) TArray<int32> AmmoReserves;
    int32 InventorySelection = 0;
    int32 DraggedInventorySlot = INDEX_NONE;
    FGuid DraggedInventoryId;
    bool bInventoryOpen = false;
    UPROPERTY(ReplicatedUsing=UpdateRunSpeed) bool bOperationCarry = false;
    bool bMapOpen = false;
    bool bSkillsOpen=false;
    int32 SkillCursor=0;
    void ToggleSkills();
    void SkillLeft();
    void SkillRight();
    void SkillUp();
    void SkillDown();
    void ConfirmSkill();
    void ActiveSkillOne();
    void ActiveSkillTwo();
    void HandleActiveSkill(int32 Slot);
    void TickSkillEffects(float DeltaSeconds);
    void ClearSkillEffects();
    void SetSkillEffect(int32 Skill,double Duration,double Cooldown=0);
    float SkillRecoil(const BreachMatch::FWeapon& Weapon) const;
    float SkillDamage(const BreachMatch::FWeapon& Weapon,const ABreachInfected& Enemy,double Distance,bool bVulnerable) const;
    float SkillReloadTime(const BreachMatch::FWeapon& Weapon) const;
    float SkillMovement(bool bSprint) const;
    float SkillAttackInterval(const BreachMatch::FWeapon& Weapon) const;
    int32 SkillReserveLimit(EBreachItemKind Kind) const;
    bool IsSkillSolo() const;
    bool SkillAllyNearby(double Range,int32 EmitterSkill=0) const;
    void RecordSkillShot(ABreachInfected* Target);
    bool ConsumeSacrificeItem();
    float SkillIncomingDamage(int32 SourceTier) const;
    float SkillHandlingTime() const;
    UPROPERTY(Replicated) TArray<float> SkillExpires;
    UPROPERTY(Replicated) TArray<float> SkillCooldowns;
    UPROPERTY(Replicated) int32 EscalationStacks=0;
    UPROPERTY(Replicated) float SkillLastDamageAt=0;
    double NextSkillUpdate=0;
    float DamageRemainder=0;
    float DashRemaining=0;
    FVector DashDirection=FVector::ZeroVector;
    int32 SkillStartedRound=INDEX_NONE;
    int32 SkillCompletedRound=INDEX_NONE;
    int32 FocusStacks=0;
    double FocusExpires=0;
    TWeakObjectPtr<ABreachInfected> FocusTarget;
    bool bSacrificeUsed=false;
    double TreatmentEndsAt=0;
    FGuid TreatmentItem;
    UPROPERTY(Replicated) TArray<int32> SkillSpecializations;
    UPROPERTY(Replicated) float HandlingReadyAt=0;
    int32 SkillSpecializationPreview=0;
    double SkillCrouchedSince=-1;
    double SkillFiredAt=-100;
    double NextThreatScan=0;
    TSet<TWeakObjectPtr<ABreachInfected>> SkillSeenEnemies;
    UPROPERTY(Replicated) float EffectiveReloadDuration=0;
    UPROPERTY(Replicated) TArray<FBreachItem> SkillLoot;
    FBreachItem SkillLootExtra;
    int32 TimedSearch=INDEX_NONE;
    TWeakObjectPtr<ABreachOperationTarget> TimedDevice;
    double TimedInteractionEnds=0;
    void ToggleMap();
    void ToggleInventory();
    FBreachItem* FindInventorySlot(int32 Slot);
    int32 InventorySlotAtCursor() const;
    void BeginInventoryDrag();
    void ReleaseFireInput();
    void SelectInventorySlot(FKey Key);
    void UseInventorySelection();
    void DropInventorySelection();
    void DropInventoryOnDeath();
    FVector FindDropLocation(const FVector& Offset) const;
    UFUNCTION(Server, Reliable) void ServerUseInventory(int32 SlotIndex);
    UFUNCTION(Server, Reliable) void ServerDropInventory(int32 SlotIndex);
    UFUNCTION(Server, Reliable) void ServerMoveInventory(int32 From, int32 To, FGuid ExpectedFrom, FGuid ExpectedTo);
    bool IsPreviewOnlyWeapon() const;
    int32 DevWeaponIndex = INDEX_NONE;
    bool bDevArsenalOpen = false;
    FVector WeaponAnchor = FVector(32, 16, -16);
    FRotator WeaponAssetRotation = FRotator::ZeroRotator;

    void MoveForward(float Value);
    void MoveRight(float Value);
    void StartSprint();
    void StopSprint();
    void StartCrouch();
    void StopCrouch();
    void StartJump();
    UFUNCTION() void UpdateRunSpeed();
    UFUNCTION(Server, Reliable) void ServerSetSprinting(bool bEnabled);
    void FinishReload();

    UPROPERTY(Config, EditDefaultsOnly, Category="Movement", meta=(ClampMin="1"))
    float WalkSpeed = 365.0f;

    UPROPERTY(Config, EditDefaultsOnly, Category="Movement", meta=(ClampMin="1"))
    float SprintSpeed = 560.0f;

    UPROPERTY(Config, EditDefaultsOnly, Category="Movement", meta=(ClampMin="1"))
    float CrouchSpeed = 185.0f;

    UPROPERTY(Config, EditDefaultsOnly, Category="Movement", meta=(ClampMin="1"))
    float GroundAcceleration = 1100.0f;

    UPROPERTY(Config, EditDefaultsOnly, Category="Movement", meta=(ClampMin="1"))
    float GroundBraking = 1450.0f;

    UPROPERTY(Config, EditDefaultsOnly, Category="Feedback", meta=(ClampMin="0", ClampMax="1"))
    float ShotCameraMotion = 1.0f;

    UPROPERTY(Config, EditDefaultsOnly, Category="Feedback", meta=(ClampMin="0", ClampMax="1"))
    float ShotFlashStrength = 1.0f;

    UPROPERTY(Config, EditDefaultsOnly, Category="Movement", meta=(ClampMin="1"))
    float JumpStrength = 430.0f;

    bool bSprintHeld = false;
    void StartFiring();
    void StopFiring();
    void FireRound();
    UFUNCTION(Server, Reliable) void ServerSetFireHeld(bool bHeld);
    UFUNCTION(Server, Reliable) void ServerReload();
    UFUNCTION(Server, Reliable) void ServerInteract();
    UFUNCTION(Server, Reliable) void ServerReleaseInteract();
    friend class ABreachGameMode;
    friend class ABreachInfected;
    int32 ForceDoor=INDEX_NONE;
    double ForceDoorStarted=0;
    UPROPERTY(Replicated) float DoorForceProgress=0;
    UFUNCTION(Server, Reliable) void ServerRestartRound();

    UPROPERTY()
    TObjectPtr<UCameraComponent> Camera;

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> WeaponMesh;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> WorldWeaponMesh;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> OffhandWeaponMesh;

    float GetReloadDuration() const;
    float VisualRecoil = 0.0f;
    float VisualRecoilSide = 0.f;
    uint8 RecoilPatternIndex = 0;
    float WeaponWallPose = 0.0f;
    float CameraRecoil = 0.0f;
    float ShotRecoilAge = 0.f;
    float ShotRecoilSide = 1.f;
    void StartShotEffects(int32 WeaponIndex, const FVector& Location, const FVector& Direction, float Weight);
    void UpdateShotEffects(float DeltaSeconds);
    FVector GetMuzzleLocation(int32 WeaponIndex, const FVector& Fallback) const;

    struct FShotSmoke
    {
        TWeakObjectPtr<class UMaterialBillboardComponent> Sprite;
        FVector Origin = FVector::ZeroVector;
        FVector Velocity = FVector::ZeroVector;
        float Age = 1.f;
        float Strength = 1.f;
    };
    TArray<FShotSmoke, TInlineAllocator<8>> ShotSmoke;
    UPROPERTY(Transient) TObjectPtr<class UMaterialBillboardComponent> MuzzleFlash;
    UPROPERTY(Transient) TObjectPtr<class UPointLightComponent> MuzzleLight;
    float FlashRemaining = 0.f;
    float FlashWeight = 1.f;
    double BiteTintUntil = 0.0;
    UPROPERTY(Transient) TObjectPtr<class USoundAttenuation> ShotAttenuation;
    UPROPERTY(Replicated) int32 Health = MaxHealth;
    UPROPERTY(Replicated) int32 Ammo = 0;
    UPROPERTY(ReplicatedUsing=OnReloading) bool bReloading = false;
    UFUNCTION() void OnReloading();
    double ReloadStartedAt = 0;
    double NextFireAt = 0;
    double NextSurfaceEffectAt=0;
    FTimerHandle ReloadTimer;
    FTimerHandle AutomaticFireTimer;
    FString Feedback;
    double FeedbackUntil = 0.0;
    EBreachHitMark HitMark=EBreachHitMark::None;
    double HitMarkUntil=0.;
};

UCLASS()
class ABreachInfected : public ACharacter
{
    GENERATED_BODY()

    TSet<TWeakObjectPtr<ABreachPlayer>> DetectedPlayers;

public:
    bool IsSkillLight() const { return HitPoints>0 && ResistanceTier<=1 && !bSkillBoss; }
    bool IsSkillBoss() const { return bSkillBoss; }
    bool IsSkillSpecial() const { return bSkillBoss || bSkillAberration; }
    bool IsSkillWounded(float Fraction) const { return HitPoints<MaxHitPoints*Fraction; }
    bool ApplySkillStagger(const FVector& Direction,float Distance,float Seconds);
    void ApplySkillTaunt(ABreachPlayer& Player,float Seconds);
    ABreachInfected();
    void BeginPlay() override;
    void Tick(float DeltaSeconds) override;
    void Destroyed() override;
    void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    bool ReceiveImpact(float Impact, ABreachPlayer* Eliminator, int32 DamageTier = 1,
        const FVector* HitPoint = nullptr, int32 CausalWeapon = INDEX_NONE, double ImpactDistance=-1.);
    int32 GetResistanceTier() const { return ResistanceTier; }
    int32 GetEnemyId() const { return EnemyId; }
    int32 OperationArena = INDEX_NONE;
    FVector OperationHome = FVector::ZeroVector;
    void ConfigureSpawn(int32 Id, const FBreachEnemyChoice& Choice, float SpeedMultiplier);

private:
    UFUNCTION() void UpdateEnemyVisuals();
    void SetAttackPose(uint8 Pose);
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Body;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Weakpoint;
    UPROPERTY(ReplicatedUsing=UpdateEnemyVisuals) FLinearColor BodyColor = FLinearColor(0.65f, 0.08f, 0.04f);
    UPROPERTY(ReplicatedUsing=UpdateEnemyVisuals) FVector BodyScale = FVector(.68, .68, 1.75);
    UPROPERTY(ReplicatedUsing=UpdateEnemyVisuals) TObjectPtr<UStaticMesh> VisualMesh;
    UPROPERTY(ReplicatedUsing=UpdateEnemyVisuals) uint8 AttackPose = 0;
    UPROPERTY(ReplicatedUsing=UpdateEnemyVisuals) float WeakpointHeight = .5f;
    TWeakObjectPtr<ABreachPlayer> WindupTarget;
    TWeakObjectPtr<class ABreachOperationTarget> WindupRobot;
    int32 EnemyId = INDEX_NONE;
    float MaxHitPoints = 16;
    float HitPoints = 16;
    int32 ResistanceTier = 0;
    int32 PhasesLeft = 0;
    int32 XPReward = 1;
    int32 AttackDamage = 1;
    float AttackRange = 115;
    float Windup = .35f;
    float Recovery = 1;
    double AttackStateUntil = 0;
    bool bSkillBoss=false;
    bool bSkillAberration=false;
    bool bSkillSensory=false;
    double SkillStaggerImmuneUntil=0;
    double SkillStaggerUntil=0;
    double SkillTauntUntil=0;
    TWeakObjectPtr<ABreachPlayer> SkillTauntTarget;
    double NextMoveAt = 0.0;
    bool bConfirmedDeath = false;
    int32 ActiveVisualAnimation = INDEX_NONE;
};

UCLASS()
class ABreachHUD : public AHUD
{
    GENERATED_BODY()

public:
    void DrawHUD() override;

private:
    TWeakObjectPtr<const ABreachRunPlayerState> ObservedProgress;
    int32 ObservedXP = 0;
    int32 ObservedLevel = 1;
    int32 ObservedCycle = 1;
    FString XPNotice;
    double XPNoticeUntil = 0;
};

UCLASS()
class ABreachGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    const BreachMatch::FSetup& GetMatchSetup() const { return MatchSetup; }
    UBreachMapConfig* GetMapCatalogConfig() const;
    ABreachGameMode();
    void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
    void InitGameState() override;
    void BeginPlay() override;
    void Tick(float DeltaSeconds) override;
    void HandleStartingNewPlayer_Implementation(APlayerController* Player) override;
    void RegisterKill(int32 EnemyId);
    int32 HordeRoundFor(int32 EnemyId) const { return Spawns.HordeRoundFor(EnemyId); }
    void TryInteract(ABreachPlayer& Player);
    void TryRestart();

private:
    friend class ABreachOperation;
    struct FOpening
    {
        int32 Door;
        int32 Destination;
        double FinishAt;
    };

    void StartWaitingPlayers();
    void RefreshLocks();
    void UseMarker(ABreachPlayer& Player, int32 Id);
    void AttemptDoor(ABreachPlayer& Player, int32 Id);
    void PlaceAmmoCrates(const FBreachMapDescriptor& Map);
    void PlaceSurvivalAccessCards();
    bool DoorUnlocked(EBreachAccess Rule) const;
    TArray<ABreachPlayer*> ActivePlayers() const;

    UPROPERTY(EditDefaultsOnly, Category="Map") TObjectPtr<UBreachMapConfig> MapConfig;
    UPROPERTY(Config) TSoftObjectPtr<UBreachMapConfig> ConfigAsset;
    UPROPERTY() TObjectPtr<UBreachMapConfig> RuntimeConfig;
    BreachMatch::FSetup MatchSetup;
    BreachMapV2::FRequest MapRequest;
    FString ApprovedMapHash;
    FString ApprovedOperationHash;
    FString MapRequestError;
    bool bLegacyMap = false;
    TArray<TWeakObjectPtr<APlayerController>> WaitingPlayers;
    TArray<FOpening> OpeningDoors;
    FBreachHordeDirector Hordes;
    FBreachSpawnService Spawns;
    int32 WorldSeed = 0;
    int32 SessionSeed = 0;
    double BuildStartedAt = 0;
    double NextUpdateAt = 0;
    bool bRestarting = false;
    bool bDebugMap = false;
};
