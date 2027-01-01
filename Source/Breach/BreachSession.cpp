#include "BreachSession.h"
#include "BreachOrbitalVista.h"
#include "BreachSupplyTerminal.h"
#include "TimerManager.h"
#include "BreachOperations.h"
#include "BreachSurvival.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWave.h"

#include "BreachArchitectureKit.h"
#include "BreachBrand.h"
#include "BreachPrototype.h"
#include "BreachMapV2.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

DEFINE_LOG_CATEGORY_STATIC(LogBreachSession, Log, All);

namespace
{
    const FIntVector LegacyRoomDirections[] = {{1, 0, 0}, {0, 1, 0}, {-1, 0, 0}, {0, -1, 0}};
    const FLinearColor ClosedColor = BreachBrand::Gunmetal * 5.0f;
    const FLinearColor LockedColor = BreachBrand::CriticalRed;
    const FLinearColor OpeningColor = BreachBrand::HazardGold;

    FBreachEnemyChoice Enemy(const TCHAR* Id, const TCHAR* Name, const TCHAR* Role, int32 Weight, int32 Tier,
        int32 Phases, int32 MaxCount, int32 XP, float Speed, float Reach, float Windup, float Recovery,
        float Weakpoint, int32 Damage, float Width, float Height, int32 MaxHealth)
    {
        FBreachEnemyChoice Choice;
        Choice.EnemyType = FName(Id);
        Choice.DisplayName = FText::FromString(Name);
        Choice.Role = FText::FromString(Role);
        Choice.Weight = Weight;
        Choice.MinCount = MaxCount > 0 ? 1 : 0;
        Choice.MaxCount = MaxCount;
        Choice.ResistanceTier = Tier;
        Choice.MaxHealth = MaxHealth;
        Choice.BossPhases = Phases;
        Choice.XPReward = XP;
        Choice.Speed = Speed;
        Choice.AttackRange = Reach;
        Choice.Windup = Windup;
        Choice.Recovery = Recovery;
        Choice.WeakpointHeight = Weakpoint;
        Choice.AttackDamage = Damage;
        Choice.BodyScale = FVector(Width, Width * .86, Height);
        Choice.Color = Phases ? FLinearColor(.49f,.12f,.42f) : Tier == 3 ? FLinearColor(.27f,.14f,.41f) :
            Tier == 2 ? FLinearColor(.51f,.29f,.11f) : FLinearColor(.37f,.21f,.18f);
        return Choice;
    }

    const TArray<FBreachEnemyChoice>& DefaultChoices()
    {
        static const TArray<FBreachEnemyChoice> Choices = {
            Enemy(TEXT(""), TEXT(""), TEXT(""), 20, 0, 0, 0, 0, 230, 115, .35f, 1, .5f, 1, .68f, 1.75f, 1),
#include "BreachBestiary.inl"
        };
        return Choices;
    }

    bool Supports(const FBreachMapMarker& Marker, const FBreachEnemyChoice& Choice)
    {
        return Marker.AgentTag.IsNone() || Choice.AgentTag == Marker.AgentTag;
    }

    bool HasPath(UWorld& World, const FVector& Start, const FVector& Goal, double MaxLength)
    {
        if (FVector::DistSquared2D(Start, Goal) > FMath::Square(MaxLength)) { return false; }
        const UNavigationPath* Path = UNavigationSystemV1::FindPathToLocationSynchronously(&World, Start, Goal);
        return Path && Path->IsValid() && !Path->IsPartial() && Path->GetPathLength() <= MaxLength;
    }

    const UBreachHordeProfile& HordeProfile(const UBreachMapConfig& Config)
    {
        return *(Config.Horde ? Config.Horde.Get() : GetDefault<UBreachHordeProfile>());
    }

    float SpawnDelay(const UBreachHordeProfile& Profile, int32 Round)
    {
        return FMath::Max(FMath::Max(.1f, Profile.MinSpawnDelay),
            Profile.InitialSpawnDelay - FMath::Max(0.0f, Profile.SpawnDelayReduction) * FMath::Max(0, Round - 1));
    }

    int32 OpeningWaveRelief(int32 Round)
    {
        return FMath::Clamp(5 - Round, 0, 4);
    }

    enum class ESpawnView { Rejected, Offscreen, Occluded };

    ESpawnView SpawnVisibility(UWorld& World, const UBreachHordeProfile& Profile, const FVector& Spawn,
        float HalfHeight, const TArray<ABreachPlayer*>& Players, const FCollisionQueryParams& Query)
    {
        if (!Profile.bCheckSpawnVisibility) { return ESpawnView::Occluded; }
        const float ViewDot = FMath::Cos(FMath::DegreesToRadians(FMath::Clamp(Profile.SpawnViewHalfAngle, 5.0f, 89.0f)));
        bool bClear = false;
        for (const ABreachPlayer* Player : Players)
        {
            FVector Eye;
            FRotator View;
            Player->GetActorEyesViewPoint(Eye, View);
            for (const FVector Target : {Spawn, Spawn + FVector(0, 0, HalfHeight * .65f)})
            {
                if (World.LineTraceTestByChannel(Eye, Target, ECC_Visibility, Query)) { continue; }
                if (FVector::DotProduct(View.Vector(), (Target - Eye).GetSafeNormal()) >= ViewDot)
                {
                    return ESpawnView::Rejected;
                }
                bClear = true;
            }
        }
        return bClear ? ESpawnView::Offscreen : ESpawnView::Occluded;
    }

    int32 DrawChoice(const TArray<FBreachEnemyChoice>& Choices, const TArray<int32>& Eligible, FRandomStream& Random)
    {
        int32 Total = 0;
        for (int32 Index : Eligible) { Total += FMath::Clamp(Choices[Index].Weight, 0, 100000); }
        if (Total <= 0) { return INDEX_NONE; }
        int32 Roll = Random.RandRange(1, Total);
        for (int32 Index : Eligible)
        {
            Roll -= FMath::Clamp(Choices[Index].Weight, 0, 100000);
            if (Roll <= 0) { return Index; }
        }
        return INDEX_NONE;
    }

    struct FThreatSnapshot
    {
        int32 Level = 1;
        int32 MaxTier = 1;
    };

    FThreatSnapshot TeamThreat(const ABreachGameState& State)
    {
        FThreatSnapshot Threat;
        for (auto It = State.GetWorld()->GetPlayerControllerIterator(); It; ++It)
        {
            const APlayerController* Controller = It->Get();
            const ABreachPlayer* Player = Controller ? Cast<ABreachPlayer>(Controller->GetPawn()) : nullptr;
            if (!Player || Player->GetHealth() <= 0) { continue; }
            if (const auto* Progress = Player->GetPlayerState<ABreachRunPlayerState>())
            {
                Threat.Level = FMath::Max(Threat.Level, Progress->GetThreatLevel());
            }

            const auto ConsiderWeapon = [&](const FBreachItem& Item, int32 Loaded)
            {
                const auto* Weapon = Item.Kind == EBreachItemKind::Weapon ? BreachMatch::WeaponAt(Item.Weapon) : nullptr;
                if (!Weapon || Weapon->bPreviewOnly || Weapon->DamageTier <= Threat.MaxTier) { return; }
                if (State.bSurvival && Item.Durability==0) { return; }
                const EBreachItemKind Kind=BreachItems::AmmoForWeapon(Item.Weapon);
                const int32 Reserve = Player->HasInfiniteReserve(Kind) ? Weapon->Capacity :
                    Player->GetAmmoReserve(Kind);
                if (Weapon->Capacity == 0 || static_cast<int64>(Loaded) + Reserve >= Weapon->Cost)
                {
                    Threat.MaxTier = Weapon->DamageTier;
                }
            };
            const auto& Slots = Player->GetWeaponSlots();
            for (int32 Slot = 0; Slot < Slots.Num(); ++Slot)
            {
                ConsiderWeapon(Slots[Slot], Slot == Player->GetActiveWeaponSlot() ? Player->GetAmmo() : Slots[Slot].LoadedAmmo);
            }
            for (const FBreachItem& Item : Player->GetInventory()) { ConsiderWeapon(Item, Item.LoadedAmmo); }
        }
        Threat.Level = FMath::Clamp(Threat.Level, 1, 6);
        return Threat;
    }

    int32 DrawThreat(const TArray<FBreachEnemyChoice>& Choices, const TArray<int32>& Eligible,
        const FThreatSnapshot& Threat, int32 Round, FRandomStream& Random)
    {
        // Basis points conditional on a non-silent draw: R1, R2, R3.
        constexpr int32 Rates[6][3] = {
            {9700, 300, 0}, {9400, 600, 0}, {8700, 1200, 100},
            {7950, 1800, 250}, {7000, 2500, 500}, {6100, 3100, 800}
        };
        const int32 TierCap = FMath::Min(Threat.MaxTier, Round <= 2 ? 1 : Round <= 4 ? 2 : 3);
        TArray<int32> Groups[3];
        int32 Silence = 0, Total = 0;
        for (const int32 Id : Eligible)
        {
            const auto& Choice = Choices[Id];
            const int32 Weight = FMath::Clamp(Choice.Weight, 0, 100000);
            if (Weight == 0 || Choice.BossPhases > 0) { continue; }
            Total += Weight;
            if (Choice.MaxCount == 0) { Silence += Weight; }
            else
            {
                const int32 Tier = Choice.ResistanceTier > 0 ? Choice.ResistanceTier : Choice.Health;
                Groups[FMath::Clamp(Tier - 1, 0, 2)].Add(Id);
            }
        }
        if (Total == 0 || Random.RandRange(1, Total) <= Silence) { return INDEX_NONE; }

        const int32 AdditionalR2 = TierCap >= 2 ? FMath::Min(1200, FMath::Max(0, Round - 2) * 125) : 0;
        const int32 AdditionalR3 = TierCap >= 3 ? FMath::Min(450, FMath::Max(0, Round - 4) * 50) : 0;
        int32 Roll = Random.RandRange(1, 10000);
        int32 Group = 0;
        for (; Group < 2; ++Group)
        {
            Roll -= Rates[Threat.Level - 1][Group] + (Group == 0 ? -AdditionalR2 - AdditionalR3 : AdditionalR2);
            if (Roll <= 0) { break; }
        }
        if (Group >= TierCap) { Group = 0; }
        // A missing tier can only fall back to a weaker eligible tier.
        for (; Group >= 0; --Group)
        {
            if (!Groups[Group].IsEmpty()) { return DrawChoice(Choices, Groups[Group], Random); }
        }
        return INDEX_NONE;
    }

    void Shuffle(TArray<int32>& Values, FRandomStream& Random)
    {
        for (int32 Index = Values.Num() - 1; Index > 0; --Index)
        {
            Values.Swap(Index, Random.RandRange(0, Index));
        }
    }
}

TArray<FBreachEnemyChoice> BreachEnemies::GetCatalog(const UBreachMapConfig& Config)
{
    TArray<FBreachEnemyChoice> Entries;
    const auto Append = [&Entries](const TArray<FBreachEnemyChoice>& Choices)
    {
        for (const FBreachEnemyChoice& Choice : Choices)
        {
            if (Choice.Weight <= 0 || Choice.MaxCount <= 0) { continue; }
            if (!Entries.ContainsByPredicate([&Choice](const FBreachEnemyChoice& Other)
            {
                if (!Choice.EnemyType.IsNone()) { return Choice.EnemyType == Other.EnemyType; }
                return Choice.DisplayName.EqualTo(Other.DisplayName) && Choice.EnemyClass == Other.EnemyClass &&
                    Choice.Health == Other.Health && Choice.Speed == Other.Speed &&
                    Choice.XPReward == Other.XPReward && Choice.Color == Other.Color;
            }))
            {
                Entries.Add(Choice);
            }
        }
    };
    Append(DefaultChoices());
    Append(Config.Horde ? Config.Horde->Choices : DefaultChoices());
    Append(Config.Encounter ? Config.Encounter->Choices : DefaultChoices());
    for (const auto& Pair : Config.ZoneEncounters)
    {
        if (Pair.Value) { Append(Pair.Value->Choices); }
    }
    return Entries;
}

ABreachGameState::ABreachGameState()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Installation"));
    bAlwaysRelevant = true;
    // The game state owns the rendered components of the generated installation.
    SetHidden(false);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Shape(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Material(
        TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    Cube = Shape.Object;
    BlockMaterial = Material.Object;
}

void ABreachGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ABreachGameState, SceneryExclusions);
    DOREPLIFETIME(ABreachGameState, MobileSceneryZones);
    DOREPLIFETIME(ABreachGameState, OrbitalDistribution);
    DOREPLIFETIME(ABreachGameState, Layout);
    DOREPLIFETIME(ABreachGameState, Doors);
    DOREPLIFETIME(ABreachGameState, DoorAnimationTimes);
    DOREPLIFETIME(ABreachGameState, Zones);
    DOREPLIFETIME(ABreachGameState, Mission);
    DOREPLIFETIME(ABreachGameState, RoundState);
    DOREPLIFETIME(ABreachGameState, Round);
    DOREPLIFETIME(ABreachGameState, NextHordeAt);
    DOREPLIFETIME(ABreachGameState, ActiveEnemies);
    DOREPLIFETIME(ABreachGameState, Coins);
    DOREPLIFETIME(ABreachGameState, DoorPrice);
    DOREPLIFETIME(ABreachGameState, bMapReady);
    DOREPLIFETIME(ABreachGameState, Failure);
    DOREPLIFETIME(ABreachGameState, ObjectiveMarkers);
    DOREPLIFETIME(ABreachGameState, Operation);
    DOREPLIFETIME(ABreachGameState, OperationId);
    DOREPLIFETIME(ABreachGameState, bSurvival);
    DOREPLIFETIME(ABreachGameState, DoorMethods);
    DOREPLIFETIME(ABreachGameState, AccessCards);
}

void ABreachGameState::CreditKill(int32 ResistanceTier)
{
    if (!HasAuthority() || bSurvival || DoorPrice == 0 || Mission == EBreachMission::Complete) { return; }
    const int32 Reward = 10 + 10 * FMath::Clamp(ResistanceTier, 1, 3);
    Coins += FMath::Min(Reward, MAX_int32 - Coins);
    ForceNetUpdate();
}

bool ABreachGameState::SpendCoins(int32 Price)
{
    if (!HasAuthority() || bSurvival || Price < 0 || Coins < Price) { return false; }
    Coins -= Price;
    ForceNetUpdate();
    return true;
}

bool ABreachGameState::PayForDoor()
{
    if (!SpendCoins(DoorPrice)) { return false; }
    if (DoorPrice > 0) { DoorPrice = FMath::Min(100, DoorPrice + 10); }
    return true;
}

void ABreachGameState::IgnoreDoorForRoute(int32 Door, FCollisionQueryParams& Query) const
{
    if (const auto* Mesh = DoorMeshes.Find(Door)) { Query.AddIgnoredComponent(Mesh->Get()); }
}

void ABreachGameState::ConfigureInfectedDoorTraversal(ABreachInfected& Enemy) const
{
    for (const auto& Door : DoorMeshes)
    {
        if (Doors.IsValidIndex(Door.Key))
        {
            Enemy.GetCapsuleComponent()->IgnoreComponentWhenMoving(Door.Value.Get(),
                Doors[Door.Key] != EBreachDoorState::Locked);
        }
    }
}

bool ABreachGameState::DoorwayOccupied(int32 Door) const
{
    const auto* Box=DoorMeshes.Find(Door);
    if (!Box) { return true; }
    const auto* Mesh=Box->Get();
    const FVector Half=Mesh->Bounds.BoxExtent;
    const FBox Doorway(Mesh->GetComponentLocation()-Half-FVector(21,21,6),
        Mesh->GetComponentLocation()+Half+FVector(21,21,6));
    for (TActorIterator<AActor> It(GetWorld()); It; ++It)
    {
        if (!(It->IsA<APawn>()||It->IsA<ABreachPickup>()||It->IsA<ABreachOperationTarget>())) { continue; }
        if (It->GetComponentsBoundingBox(true).Intersect(Doorway)) { return true; }
    }
    return false;
}

UStaticMeshComponent* ABreachGameState::AddBlock(const FVector& Position, const FVector& Dimensions,
    const FLinearColor& Color)
{
    UStaticMeshComponent* Block = NewObject<UStaticMeshComponent>(this);
    Block->SetupAttachment(RootComponent);
    Block->SetMobility(EComponentMobility::Movable);
    Block->SetStaticMesh(Cube);
    Block->SetRelativeLocation(Position);
    Block->SetRelativeScale3D(Dimensions / 100.0);
    Block->SetCollisionProfileName(TEXT("BlockAll"));
    Block->SetGenerateOverlapEvents(false);
    Block->SetCanEverAffectNavigation(HasAuthority());
    if (BlockMaterial) { Block->SetMaterial(0, BlockMaterial); }
    Block->RegisterComponent();
    if (UMaterialInstanceDynamic* Material = Block->CreateDynamicMaterialInstance(0))
    {
        Material->SetVectorParameterValue(TEXT("Color"), Color);
    }
    return Block;
}

void ABreachGameState::OnLayout()
{
    if (Layout.LayoutHash.IsEmpty() || Layout.LayoutHash == BuiltHash) { return; }
    if (HasAuthority())
    {
        OrbitalDistribution=BreachOrbital::Distribution(Layout.IsPolygonal() ? Layout.Profile : INDEX_NONE);
    }
    else if (OrbitalDistribution.X==-2) { return; }

    FString Error;
    if (!Cube || !BreachMap::MatchesHash(Layout) ||
        !(Layout.IsPolygonal() ? BreachMapV2::Validate(Layout, Error) : BreachMap::Validate(Layout, Error)))
    {
        Failure = Error.IsEmpty() ? TEXT("Layout incompativel ou malha base ausente.") : Error;
        UE_LOG(LogBreachSession, Error, TEXT("Cannot build installation: %s"), *Failure);
        return;
    }
    BuiltHash = Layout.LayoutHash;
    if (OrbitalDistribution.X<0) { BuildTerrestrialBackdrop(); }

    if (Layout.IsPolygonal())
    {
        AssemblePolygonalLayout();
    }
    else
    {
    const double Half = Layout.ChunkSize * 0.5;
    const double Height = Layout.FloorHeight;
    constexpr double WallDepth = 28;
    const FLinearColor Wall = BreachBrand::Gunmetal * 6.0f;
    TMap<FIntVector, int32> Cells;
    for (const FBreachChunk& Chunk : Layout.Chunks) { Cells.Add(Chunk.Cell, Chunk.Id); }

    for (const FBreachChunk& Chunk : Layout.Chunks)
    {
        const FVector Center = Layout.CellCenter(Chunk.Cell);
        const bool bHangar = Layout.Zones[Chunk.Zone].Type == EBreachZone::Hangar;
        AddBlock(Center - FVector(0, 0, 20), FVector(Layout.ChunkSize, Layout.ChunkSize, 40),
            BreachBrand::Gunmetal * (bHangar ? 6.5f : 4.5f));

        if (GetNetMode() != NM_DedicatedServer)
        {
            UPointLightComponent* Light = NewObject<UPointLightComponent>(this);
            Light->SetupAttachment(RootComponent);
            Light->SetMobility(EComponentMobility::Movable);
            Light->SetRelativeLocation(Center + FVector(0, 0, Height - 32));
            Light->SetIntensity(4200);
            Light->SetAttenuationRadius(Layout.ChunkSize * 0.85f);
            Light->SetLightColor(bHangar ? FLinearColor(0.62f, 0.76f, 1) : FLinearColor(0.87f, 0.93f, 1));
            Light->SetCastShadows(false);
            Light->RegisterComponent();
        }

        for (const FIntVector& Direction : LegacyRoomDirections)
        {
            const int32* Neighbor = Cells.Find(Chunk.Cell + Direction);
            if (Neighbor && *Neighbor < Chunk.Id) { continue; }
            const int32 EdgeId = Neighbor ? Layout.Connections.IndexOfByPredicate(
                [&Chunk, Neighbor](const FBreachConnection& Edge)
                {
                    return (Edge.A == Chunk.Id && Edge.B == *Neighbor) ||
                        (Edge.B == Chunk.Id && Edge.A == *Neighbor);
                }) : INDEX_NONE;
            const FBreachConnection* Edge = EdgeId == INDEX_NONE ? nullptr : &Layout.Connections[EdgeId];
            if (Edge && Layout.Chunks[*Neighbor].Zone == Chunk.Zone) { continue; }

            const FVector Border = Center + FVector(Direction) * Half;
            const FVector Tangent(-Direction.Y, Direction.X, 0);
            const auto AddSegment = [&](double Along, double Bottom, double Width, double Tall,
                const FLinearColor& Color)
            {
                const FVector Size = Direction.X != 0 ? FVector(WallDepth, Width, Tall) : FVector(Width, WallDepth, Tall);
                return AddBlock(Border + Tangent * Along + FVector(0, 0, Bottom + Tall * 0.5), Size, Color);
            };
            if (!Edge)
            {
                AddSegment(0, 0, Layout.ChunkSize + WallDepth, Height, Wall);
                continue;
            }

            const double Offset = Edge->A == Chunk.Id ? Edge->Offset.X : -Edge->Offset.X;
            const double Left = Offset - Edge->Size.X * 0.5;
            const double Right = Offset + Edge->Size.X * 0.5;
            AddSegment((Left - Half) * 0.5, 0, Left + Half, Height, Wall);
            AddSegment((Half + Right) * 0.5, 0, Half - Right, Height, Wall);
            if (Height > Edge->Size.Y)
            {
                AddSegment(Offset, Edge->Size.Y, Edge->Size.X, Height - Edge->Size.Y, Wall);
            }
            DoorMeshes.Add(EdgeId, AddSegment(Offset, 0, Edge->Size.X, Edge->Size.Y, ClosedColor));
        }
    }

    for (const FBreachZoneLayout& Zone : Layout.Zones)
    {
        if (Zone.Presentation && GetNetMode() != NM_DedicatedServer)
        {
            AActor* Art = GetWorld()->SpawnActorDeferred<AActor>(Zone.Presentation,
                FTransform(FRotator(0, Zone.Rotation * 90.0, 0), Layout.CellCenter(Zone.Anchor)),
                this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
            if (Art)
            {
                Art->SetReplicates(false);
                Art->SetActorEnableCollision(false);
                Art->FinishSpawning(FTransform(FRotator(0, Zone.Rotation * 90.0, 0), Layout.CellCenter(Zone.Anchor)));
            }
        }
    }
    }

    for (int32 Id = 0; Id < Layout.Markers.Num(); ++Id)
    {
        const FBreachMapMarker& Marker = Layout.Markers[Id];
        if (OperationId && Marker.Role == EBreachMarker::Objective) { continue; }
        if (Marker.Role == EBreachMarker::Search)
        {
            const FTransform Placement=BreachSupply::Placement(Layout,Marker);
            const FVector Size=BreachSupply::Dimensions;
            auto* Mesh=AddBlock(Placement.GetLocation()+FVector(0,0,Size.Z*.5),Size,BreachBrand::Gunmetal*5.f);
            Mesh->SetRelativeRotation(Placement.GetRotation());
            MarkerMeshes.Add(Id,Mesh);
            if (GetNetMode()!=NM_DedicatedServer)
            {
                FActorSpawnParameters Spawn;
                Spawn.Owner=this;
                Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
                if (auto* Terminal=GetWorld()->SpawnActor<ABreachSupplyTerminal>(Placement.GetLocation(),Placement.Rotator(),Spawn))
                {
                    Terminal->Build(Marker,Id);
                    Mesh->SetHiddenInGame(true,false);
                    SupplyTerminals.Add(Id,Terminal);
                }
            }
        }
        else if (Marker.Role == EBreachMarker::Objective)
        {
            const FVector Size(76,68,82);
            auto* Mesh=AddBlock(Marker.Position+FVector(0,0,Size.Z*.5),Size,BreachBrand::OperationalGreen);
            Mesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
            Mesh->SetCanEverAffectNavigation(false);
            MarkerMeshes.Add(Id, Mesh);
        }
    }
    if (!SupplyTerminals.IsEmpty())
    {
        RefreshSupplyTerminals();
        GetWorldTimerManager().SetTimer(SupplyRefreshTimer,this,&ABreachGameState::RefreshSupplyTerminals,.16f,true);
    }
    if (GetNetMode() != NM_DedicatedServer)
    {
        const bool bModular = Layout.IsPolygonal();
        UMaterialInterface* DoorSteel = LoadObject<UMaterialInterface>(nullptr,
            TEXT("/Game/Breach/FreeAssets/Materials/M_RustSteel.M_RustSteel"), nullptr, LOAD_NoWarn);
        UMaterialInterface* Alloy = bModular ? LoadObject<UMaterialInterface>(nullptr,
            BreachArchitectureKit::Alloy, nullptr, LOAD_NoWarn) : nullptr;
        auto* DoorFace = Alloy ? UMaterialInstanceDynamic::Create(Alloy, this) : nullptr;
        auto* DoorTrim = Alloy ? UMaterialInstanceDynamic::Create(Alloy, this) : nullptr;
        if (DoorFace) { DoorFace->SetVectorParameterValue(TEXT("Color"), FLinearColor(.068f,.092f,.101f)); }
        if (DoorTrim) { DoorTrim->SetVectorParameterValue(TEXT("Color"), FLinearColor(.153f,.191f,.207f)); }
        auto* Signal = bModular ? LoadObject<UMaterialInterface>(nullptr,
            BreachArchitectureKit::Lamp, nullptr, LOAD_NoWarn) : nullptr;
        auto* DetailMesh = bModular ? LoadObject<UStaticMesh>(nullptr,
            TEXT("/Game/Breach/Environment/Architecture/Modular/SM_IndustrialChamfer.SM_IndustrialChamfer"),
            nullptr, LOAD_NoWarn) : nullptr;
        if (bModular && !DetailMesh) { DetailMesh = Cube; }
        for (const auto& Pair : DoorMeshes)
        {
            UStaticMeshComponent& Block = *Pair.Value;
            const FVector Size = Block.GetRelativeScale3D() * 100;
            if (auto* Leaf = AddEnvironmentSkin(Block, TEXT("Architecture/Doors/Door_DarkMetal"),
                FVector(Size.X, FMath::Max(24.0, Size.Y), Size.Z)))
            {
                if (DoorFace) { Leaf->SetMaterial(0, DoorFace); }
                else if (DoorSteel) { Leaf->SetMaterial(0, DoorSteel); }
                if (DetailMesh && DoorTrim)
                {
                    const FBoxSphereBounds Bounds = DetailMesh->GetBounds();
                    const FVector Scale = FVector(Size.X*.84, 7, 16) / (Bounds.BoxExtent*2);
                    for (const double Face : {-1.0, 1.0})
                    {
                        for (const double Height : {-.29, .29})
                        {
                            UStaticMeshComponent* Rail = NewObject<UStaticMeshComponent>(this);
                            Rail->SetupAttachment(Leaf);
                            Rail->SetMobility(EComponentMobility::Movable);
                            Rail->SetAbsolute(false, false, true);
                            Rail->SetCollisionProfileName(TEXT("NoCollision"));
                            Rail->SetCanEverAffectNavigation(false);
                            Rail->SetCastShadow(false);
                            Rail->SetStaticMesh(DetailMesh);
                            Rail->SetMaterial(0, DoorTrim);
                            const FVector Offset(0, Face*(FMath::Max(24.0,Size.Y)*.5+2.5), Size.Z*Height);
                            const FVector Position = Block.GetComponentLocation() +
                                Block.GetComponentQuat().RotateVector(Offset-Bounds.Origin*Scale);
                            Rail->SetRelativeLocation(Leaf->GetComponentTransform().InverseTransformPosition(Position));
                            Rail->SetRelativeScale3D(Scale);
                            Rail->SetCullDistance(4600.f);
                            Rail->RegisterComponent();
                        }
                    }
                }
                DoorLeaves.Add(Pair.Key, Leaf);
                ClosedLeafLocations.Add(Pair.Key, Leaf->GetRelativeLocation());
                Block.SetHiddenInGame(true, false);
            }
            const auto Frame = [&](const FVector& Offset, const FVector& Dimensions)
            {
                auto* Trim = AddBlock(Block.GetRelativeTransform().TransformPosition(Offset),
                    Dimensions, BreachBrand::HazardGold);
                Trim->SetRelativeRotation(Block.GetRelativeRotation());
                Trim->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                Trim->SetCanEverAffectNavigation(false);
                return Trim;
            };
            if (!bModular)
            {
                for (const double Side : {-1.0, 1.0})
                {
                    Frame(FVector(Side * 48, 0, 0), FVector(9, Size.Y + 14, Size.Z));
                }
            }
            auto* Header = bModular
                ? Frame(FVector(0, 0, 50 + 18*100/Size.Z), FVector(62, 95, 5))
                : Frame(FVector(0, 0, 48), FVector(Size.X + 8, Size.Y + 14, 11));
            auto* Paint = Signal ? Header->CreateDynamicMaterialInstance(0, Signal) :
                Cast<UMaterialInstanceDynamic>(Header->GetMaterial(0));
            if (Paint)
            {
                DoorHeaderMaterials.Add(Pair.Key, Paint);
            }
        }
    }
    OnDoors();
}

void ABreachGameState::RefreshSupplyTerminals()
{
    const auto* Controller=UGameplayStatics::GetPlayerController(this,0);
    const auto* Progress=Controller ? Controller->GetPlayerState<ABreachRunPlayerState>() : nullptr;
    const bool bCanSearch=Progress && bMapReady && Mission!=EBreachMission::Complete &&
        !Progress->HasSearched(FMath::Max(1,Round));
    for (const auto& Pair : SupplyTerminals)
    {
        const int32 Zone=Layout.Markers[Pair.Key].Zone;
        Pair.Value->SetAvailability(bCanSearch && Zones.IsValidIndex(Zone) && Zones[Zone].bAccessible);
    }
}

void ABreachGameState::PlaySupplyCycle(int32 Marker)
{
    if (const auto* Terminal=SupplyTerminals.Find(Marker))
    {
        (*Terminal)->SetAvailability(false);
        (*Terminal)->PlayCycle();
    }
}

void ABreachGameState::OnDoors()
{
    for (const auto& Door : DoorMeshes) { ApplyDoorAppearance(Door.Key); }
    SetActorTickEnabled(DoorLeaves.Num() > 0 && (Doors.Contains(EBreachDoorState::Opening)||Doors.Contains(EBreachDoorState::Closing)));
}

void ABreachGameState::SetDoor(int32 Id, EBreachDoorState Value, double FinishAt)
{
    if (!Doors.IsValidIndex(Id) || Doors[Id] == Value) { return; }
    const bool bWasLocked = Doors[Id] == EBreachDoorState::Locked;
    if (Value == EBreachDoorState::Opening || Value == EBreachDoorState::Closing)
    {
        DoorAnimationTimes.SetNum(Doors.Num());
        DoorAnimationTimes[Id] = FVector2D(GetServerWorldTimeSeconds(), FinishAt);
    }
    Doors[Id] = Value;
    ApplyDoorAppearance(Id);
    const bool bLocked = Value == EBreachDoorState::Locked;
    if (HasAuthority() && bWasLocked != bLocked)
    {
        if (const auto* Block = DoorMeshes.Find(Id))
        {
            for (TActorIterator<ABreachInfected> Enemy(GetWorld()); Enemy; ++Enemy)
            {
                Enemy->GetCapsuleComponent()->IgnoreComponentWhenMoving(Block->Get(), !bLocked);
            }
        }
    }
    SetActorTickEnabled(DoorLeaves.Num() > 0 && (Doors.Contains(EBreachDoorState::Opening)||Doors.Contains(EBreachDoorState::Closing)));
    ForceNetUpdate();
}

void ABreachGameState::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    for (const auto& Door : DoorLeaves)
    {
        if (Doors.IsValidIndex(Door.Key) &&
            (Doors[Door.Key] == EBreachDoorState::Opening||Doors[Door.Key] == EBreachDoorState::Closing))
        {
            ApplyDoorAppearance(Door.Key);
        }
    }
}

namespace
{
    void PlayFoley(ABreachGameState& State, const TCHAR* Path, const FVector& Location, float Volume)
    {
        if (State.GetNetMode() == NM_DedicatedServer) { return; }
        USoundWave* Wave = LoadObject<USoundWave>(nullptr, Path, nullptr, LOAD_NoWarn);
        if (!Wave) { return; }
        auto* Attenuation = NewObject<USoundAttenuation>(&State);
        Attenuation->Attenuation.bSpatialize = true;
        Attenuation->Attenuation.AttenuationShapeExtents = FVector(180, 0, 0);
        Attenuation->Attenuation.FalloffDistance = 950;
        UGameplayStatics::PlaySoundAtLocation(&State, Wave, Location, Volume, 1.0f, 0.0f, Attenuation);
    }
}

void ABreachGameState::MulticastLootSound_Implementation(FVector_NetQuantize Location)
{
    PlayFoley(*this, TEXT("/Game/Breach/FreeAssets/Sounds/S_CrateLatch.S_CrateLatch"), Location, .65f);
}

void ABreachGameState::ApplyDoorAppearance(int32 Id)
{
    const TObjectPtr<UStaticMeshComponent>* Block = DoorMeshes.Find(Id);
    if (!Block || !Doors.IsValidIndex(Id)) { return; }
    const EBreachDoorState State = Doors[Id];
    const bool bOpen = State == EBreachDoorState::Open;
    const bool bClosing=State==EBreachDoorState::Closing;
    const bool bBlocksNavigation = HasAuthority() && State == EBreachDoorState::Locked;
    if ((*Block)->CanEverAffectNavigation() != bBlocksNavigation)
    {
        (*Block)->SetCanEverAffectNavigation(bBlocksNavigation);
    }
    (*Block)->SetCollisionEnabled(bOpen || bClosing ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
    (*Block)->SetVisibility(!bOpen, true);
    if (const auto* Leaf = DoorLeaves.Find(Id))
    {
        double Alpha = 0;
        if ((State == EBreachDoorState::Opening || bClosing) && DoorAnimationTimes.IsValidIndex(Id))
        {
            const FVector2D Window = DoorAnimationTimes[Id];
            if (Window.Y > Window.X)
            {
                const double Elapsed = GetServerWorldTimeSeconds() - Window.X;
                Alpha = FMath::Clamp(Elapsed / (Window.Y - Window.X), 0.0, 1.0);
                if (bClosing) { Alpha=1-Alpha; }
                if (Elapsed < .45 && !PlayedDoorSounds.Contains(Id))
                {
                    PlayedDoorSounds.Add(Id);
                    PlayFoley(*this, TEXT("/Game/Breach/FreeAssets/Sounds/S_DoorSlide.S_DoorSlide"),
                        (*Block)->GetComponentLocation(), .72f);
                }
            }
        }
        const double Slide = 100.0 * FMath::SmoothStep(0.0, 1.0, Alpha);
        (*Leaf)->SetRelativeLocation(ClosedLeafLocations.FindChecked(Id) + FVector(0, 0, Slide));
    }
    if (bSurvival && State!=EBreachDoorState::Opening && !bClosing) { PlayedDoorSounds.Remove(Id); }
    if (const auto* Header = DoorHeaderMaterials.Find(Id))
    {
        const FLinearColor Color = State == EBreachDoorState::Locked ? LockedColor :
            bOpen ? BreachBrand::OperationalGreen :
            (State == EBreachDoorState::Opening || bClosing) ? OpeningColor : BreachBrand::HazardGold;
        (*Header)->SetVectorParameterValue(TEXT("Color"), Color);
    }
    if (UMaterialInstanceDynamic* Material = Cast<UMaterialInstanceDynamic>((*Block)->GetMaterial(0)))
    {
        const FLinearColor Color = State == EBreachDoorState::Locked ? LockedColor :
            (State == EBreachDoorState::Opening ? OpeningColor : ClosedColor);
        Material->SetVectorParameterValue(TEXT("Color"), Color);
    }
}

FBox ABreachGameState::MapBounds() const
{
    FBox Bounds(ForceInit);
    if (Layout.IsPolygonal())
    {
        for (const FBreachChunk& Chunk : Layout.Chunks)
        {
            for (const FVector2D& P : Chunk.Outline)
            {
                Bounds += FVector(P, 0);
                Bounds += FVector(P, FMath::Max(Layout.FloorHeight, Chunk.CeilingHeight));
            }
        }
        return Bounds.ExpandBy(FVector(150, 150, 150));
    }
    for (const FBreachChunk& Chunk : Layout.Chunks) { Bounds += Layout.CellCenter(Chunk.Cell); }
    return Bounds.ExpandBy(FVector(Layout.ChunkSize * 0.5 + 100, Layout.ChunkSize * 0.5 + 100,
        Layout.FloorHeight + 100));
}

bool ABreachGameState::FindInteraction(const ABreachPlayer& Player, int32& DoorId, int32& MarkerId, ABreachPickup*& Pickup,
    ABreachOperationTarget** Objective) const
{
    DoorId = INDEX_NONE;
    MarkerId = INDEX_NONE;
    Pickup = nullptr;
    if (Objective) { *Objective = nullptr; }
    FVector Eyes;
    FRotator View;
    Player.GetActorEyesViewPoint(Eyes, View);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(BreachInteraction), false, &Player);
    FHitResult Hit;
    const bool bHit=GetWorld()->LineTraceSingleByChannel(Hit, Eyes, Eyes + View.Vector() * 270, ECC_Visibility, Query);
    if (bSurvival)
    {
        const FVector Delta=View.Vector()*(bHit?Hit.Distance:270.);
        double Nearest=1.;
        for (const auto& Entry : DoorMeshes)
        {
            if (!Doors.IsValidIndex(Entry.Key)||Doors[Entry.Key]!=EBreachDoorState::Open) { continue; }
            const auto* Mesh=Entry.Value.Get();
            const FTransform Transform=Mesh->GetComponentTransform();
            const FVector LocalStart=Transform.InverseTransformPosition(Eyes);
            const FVector LocalDelta=Transform.InverseTransformVector(Delta);
            if (FMath::IsNearlyZero(LocalDelta.Y)) { continue; }
            const double T=-LocalStart.Y/LocalDelta.Y;
            const FVector Point=LocalStart+LocalDelta*T;
            if (T>=0 && T<Nearest && FMath::Abs(Point.X)<=50 && FMath::Abs(Point.Z)<=50)
            { Nearest=T; DoorId=Entry.Key; }
        }
        if (DoorId!=INDEX_NONE) { return true; }
    }
    if (!bHit)
    {
        return false;
    }

    Pickup = Cast<ABreachPickup>(Hit.GetActor());
    if (Pickup) { return true; }
    if (Objective && (*Objective = Cast<ABreachOperationTarget>(Hit.GetActor()))) { return true; }
    for (const auto& Pair : DoorMeshes)
    {
        if (Hit.GetComponent() == Pair.Value.Get()) { DoorId = Pair.Key; return true; }
    }
    for (const auto& Pair : MarkerMeshes)
    {
        if (Hit.GetComponent() == Pair.Value.Get()) { MarkerId = Pair.Key; return true; }
    }
    return false;
}

bool ABreachGameState::ExportLayout() const
{
    if (Layout.LayoutHash.IsEmpty()) { return false; }
    const FString Path = FPaths::Combine(FPaths::ProjectSavedDir(),
        FString::Printf(TEXT("BreachMap-%s.json"), *Layout.LayoutHash));
    return FFileHelper::SaveStringToFile(Layout.ToJson(), *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}

void ABreachGameState::DrawLayoutDebug(float Duration) const
{
#if !UE_BUILD_SHIPPING
    int32 Types[3] = {};
    int32 Rooms = 0, Corridors = 0;
    for (const auto& Chunk : Layout.Chunks)
    {
        Rooms += Chunk.Coverage == 0 && Chunk.Corridor.IsEmpty();
        Corridors += Chunk.Coverage == 3 || !Chunk.Corridor.IsEmpty();
    }
    for (const auto& Marker : Layout.Markers)
    {
        if (Marker.Role != EBreachMarker::Search) { continue; }
        ++Types[static_cast<int32>(Marker.LootBox)];
        UE_LOG(LogBreachSession, Display, TEXT("Loot seed=%s sala=%d tipo=%d posição=%s"),
            *Layout.MasterSeed, Marker.Zone, static_cast<int32>(Marker.LootBox), *Marker.Position.ToCompactString());
    }
    const int32 Total = Types[0] + Types[1] + Types[2];
    const double Percent = 100.0 / FMath::Max(1, Total);
    UE_LOG(LogBreachSession, Display, TEXT("Loot seed=%s salas=%d corredores=%d caixas=%d miscelânea=%d (%.1f%%) armamento=%d (%.1f%%) itens=%d (%.1f%%)"),
        *Layout.MasterSeed, Rooms, Corridors, Total, Types[0], Types[0] * Percent, Types[1], Types[1] * Percent,
        Types[2], Types[2] * Percent);
    for (const auto& Row : GetDefault<UBreachLootBoxSettings>()->Rooms)
    {
        UE_LOG(LogBreachSession, Display, TEXT("Loot %s pesos: %d/%d/%d"),
            *Row.Room.ToString(), Row.Miscellaneous, Row.Weapon, Row.Item);
    }
#endif
    for (const FBreachChunk& Chunk : Layout.Chunks)
    {
        const FVector Center = Layout.ChunkCenter(Chunk.Id);
        if (Layout.IsPolygonal())
        {
            for (int32 I = 0; I < Chunk.Outline.Num(); ++I)
            {
                DrawDebugLine(GetWorld(), FVector(Chunk.Outline[I], 12),
                    FVector(Chunk.Outline[(I+1)%Chunk.Outline.Num()], 12), FColor::Cyan, false, Duration, 0, 4);
            }
            DrawDebugString(GetWorld(), Center + FVector(0, 0, 160),
                FString::Printf(TEXT("Ala %d / %s / %s"), Chunk.Wing + 1, *Chunk.ModuleId.ToString(), *Chunk.Room),
                nullptr, FColor::White, Duration);
            continue;
        }
        DrawDebugBox(GetWorld(), Center + FVector(0, 0, 12),
            FVector(Layout.ChunkSize * 0.5, Layout.ChunkSize * 0.5, 12), FColor::Cyan, false, Duration);
        DrawDebugString(GetWorld(), Center + FVector(0, 0, 180),
            FString::Printf(TEXT("Zona %d / %s / %s"), Chunk.Zone, *Chunk.ModuleId.ToString(),
                *Chunk.Cell.ToString()), nullptr, FColor::White, Duration);
    }
    for (const FBreachConnection& Edge : Layout.Connections)
    {
        DrawDebugLine(GetWorld(), Layout.ChunkCenter(Edge.A) + FVector(0, 0, 125),
            Layout.ChunkCenter(Edge.B) + FVector(0, 0, 125),
            Edge.Rule == EBreachAccess::Free ? FColor::Green : FColor::Red, false, Duration, 0, 4);
    }
    for (const FBreachMapMarker& Marker : Layout.Markers)
    {
        DrawDebugSphere(GetWorld(), Marker.Position + FVector(0, 0, 70), 26, 8,
            Marker.Role == EBreachMarker::Search ? FColor::Yellow : FColor::Magenta, false, Duration);
        DrawDebugString(GetWorld(), Marker.Position + FVector(0, 0, 110),
            UEnum::GetValueAsString(Marker.Role), nullptr, FColor::White, Duration);
    }
}

void FBreachSpawnService::Reserve(FBreachSpawnPlan& Plan, const FBreachEnemyChoice& Choice,
    TArray<int32> Markers, EBreachEnemyOrigin Origin, int32 OriginId, int32 Round)
{
    FBreachSpawnRequest& Request = Plan.Pending.AddDefaulted_GetRef();
    Request.Id = Records.Num();
    Request.Choice = Choice;
    Request.Markers = MoveTemp(Markers);

    FBreachEnemyRecord& Record = Records.AddDefaulted_GetRef();
    Record.Origin = Origin;
    Record.OriginId = OriginId;
    Record.Round = Round;
    Record.Zone = Plan.Zone;
}

void FBreachSpawnService::Process(FBreachSpawnPlan& Plan, ABreachGameState& State, const UBreachMapConfig& Config,
    const TArray<ABreachPlayer*>& Players, double Now)
{
    if (Plan.Pending.IsEmpty() || Players.IsEmpty() || Now < NextSpawnAt || Now < Plan.RetryAt) { return; }
    const auto& Profile = HordeProfile(Config);
    const int32 Capacity = FMath::Clamp(Config.EnemyCapacity, 1, 100);
    const int32 Round = FMath::Max(1, State.Round);
    const int32 Relief = OpeningWaveRelief(Round);
    const int32 Limit = FMath::Clamp(Profile.InitialActiveLimit - (Relief + 1) / 2 +
        FMath::FloorToInt(FMath::Clamp(Profile.ActivePerRound, 0.0f, 8.0f) * FMath::Min(Round - 1, Capacity * 4)) +
        FMath::Clamp(Profile.ActivePerExtraPlayer, 0, Capacity) * (Players.Num() - 1), 1, Capacity);
    if (ActiveRecords.Num() >= Limit) { return; }

    UWorld& World = *State.GetWorld();
    const auto* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(&World);
    if (!Nav) { Plan.RetryAt = Now + FMath::Max(.1f, Profile.SpawnRetryDelay); return; }
    FBreachSpawnRequest& Request = Plan.Pending[0];
    FBreachEnemyRecord& Record = Records[Request.Id];
    const auto Class = Request.Choice.EnemyClass ? Request.Choice.EnemyClass :
        TSubclassOf<ABreachInfected>(ABreachInfected::StaticClass());
    const UCapsuleComponent* Capsule = Class.GetDefaultObject()->GetCapsuleComponent();
    const float HalfHeight = Capsule->GetUnscaledCapsuleHalfHeight();
    const FCollisionShape Collision = FCollisionShape::MakeCapsule(Capsule->GetUnscaledCapsuleRadius(), HalfHeight);
    const FCollisionResponseParams Responses(Capsule->GetCollisionResponseToChannels());

    const bool bHorde = Record.Origin == EBreachEnemyOrigin::Horde;
    const double MinDist = FMath::Clamp(Profile.MinSpawnDistance, 200.0f, 1500.0f);
    const double MaxDist = FMath::Max(MinDist + 100, static_cast<double>(bHorde ?
        FMath::Min(Profile.MaxSpawnDistance, Profile.MaxHordeSpawnDistance) : Profile.MaxSpawnDistance));
    const double MinSq = FMath::Square(MinDist), MaxSq = FMath::Square(MaxDist);
    const auto NearestDistanceSquared = [&](const FVector& Point)
    {
        double Nearest = TNumericLimits<double>::Max();
        for (const ABreachPlayer* Player : Players)
        {
            Nearest = FMath::Min(Nearest, FVector::DistSquared2D(Point, Player->GetActorLocation()));
        }
        return Nearest;
    };
    FCollisionQueryParams ViewQuery(SCENE_QUERY_STAT(BreachSpawnVisibility), false);
    TArray<FVector, TInlineAllocator<6>> Goals;
    for (const ABreachPlayer* Player : Players)
    {
        ViewQuery.AddIgnoredActor(Player);
        FNavLocation Goal;
        if (Nav->ProjectPointToNavigation(Player->GetActorLocation(), Goal, FVector(55,55,140))) { Goals.Add(Goal.Location); }
    }
    for (const int32 Id : ActiveRecords)
    {
        if (const ABreachInfected* Enemy = Records[Id].Actor.Get()) { ViewQuery.AddIgnoredActor(Enemy); }
    }

    int32 BestMarker = INDEX_NONE;
    int32 BestZone = INDEX_NONE;
    FVector BestPosition = FVector::ZeroVector;
    double BestScore = -TNumericLimits<double>::Max();
    const int32 Budget = FMath::Clamp(Profile.CandidatesPerAttempt, 1, 128);
    int32 Checked = 0;
    const auto CanSpawnIn = [&](int32 Zone)
    {
        return State.Zones.IsValidIndex(Zone) && (bHorde || State.Zones[Zone].bAccessible) &&
            (!State.Operation || State.Operation->CanSpawnIn(Zone));
    };
    const auto ConsiderSpawn = [&](const FVector& Point, int32 Zone, int32 MarkerId, double Extent)
    {
        FNavLocation Origin;
        if (!Nav->ProjectPointToNavigation(Point, Origin, FVector(Extent, Extent, 110))) { return; }
        const double DistanceSq = NearestDistanceSquared(Origin.Location);
        if (DistanceSq < MinSq || DistanceSq > MaxSq) { return; }

        FHitResult Floor;
        if (!World.LineTraceSingleByChannel(Floor, Origin.Location + FVector(0,0,45),
            Origin.Location - FVector(0,0,45), ECC_Visibility) ||
            Floor.GetActor() != &State || Floor.ImpactNormal.Z < .7f) { return; }
        const FVector Spawn = Floor.ImpactPoint + FVector(0, 0, HalfHeight + 3);
        const ESpawnView View = SpawnVisibility(World, Profile, Spawn, HalfHeight, Players, ViewQuery);
        if (View == ESpawnView::Rejected) { return; }
        const bool bRepeated = MarkerId == LastMarker ||
            (bHasLastSpawnPosition && FVector::DistSquared2D(Spawn, LastSpawnPosition) < FMath::Square(160.0));
        FRandomStream MarkerDraw(BreachMap::DeriveSeed(State.Layout.WorldSeed, "SpawnPoint",
            static_cast<int32>(HashCombineFast(GetTypeHash(Request.Id), GetTypeHash(MarkerId)))));
        const double LongApproachPenalty = bHorde ? FMath::Max(0.0, (FMath::Sqrt(DistanceSq) - 2400.0) / 800.0) : 0.0;
        const double Score = 2.0 * static_cast<int32>(View) + MarkerDraw.FRandRange(0.0f, 2.5f) -
            (Zone == LastSpawnZone ? 1.0 : 0.0) - (bRepeated ? 3.0 : 0.0) - LongApproachPenalty;
        if (Score <= BestScore || World.OverlapBlockingTestByChannel(Spawn, FQuat::Identity,
            Capsule->GetCollisionObjectType(), Collision, FCollisionQueryParams::DefaultQueryParam, Responses) ||
            !Goals.ContainsByPredicate([&](const FVector& Goal) { return HasPath(World, Origin.Location, Goal, MaxDist * 1.4); }))
        {
            return;
        }
        BestScore = Score;
        BestMarker = MarkerId;
        BestZone = Zone;
        BestPosition = Spawn;
    };

    for (int32 Scanned = 0; Scanned < Request.Markers.Num() && Checked < Budget; ++Scanned)
    {
        const int32 MarkerId = Request.Markers[Request.Cursor];
        Request.Cursor = (Request.Cursor + 1) % Request.Markers.Num();
        const auto& Marker = State.Layout.Markers[MarkerId];
        const double DistanceSq = NearestDistanceSquared(Marker.Position);
        if (!CanSpawnIn(Marker.Zone) || DistanceSq < MinSq || DistanceSq > MaxSq) { continue; }
        ++Checked;
        const double Extent = State.Layout.IsPolygonal() ? (Marker.Zone == 0 ? 75 : 28) : 55;
        ConsiderSpawn(Marker.Position, Marker.Zone, MarkerId, Extent);
        if (BestScore >= 6.35) { break; }
    }

    if (BestZone != INDEX_NONE)
    {
        ABreachInfected* EnemyActor = World.SpawnActorDeferred<ABreachInfected>(Class,
            FTransform(BestPosition), nullptr, nullptr, ESpawnActorCollisionHandlingMethod::DontSpawnIfColliding);
        if (EnemyActor)
        {
            EnemyActor->ConfigureSpawn(Request.Id, Request.Choice, Difficulty.SpeedMultiplier());
            EnemyActor->FinishSpawning(FTransform(BestPosition));
            if (IsValid(EnemyActor))
            {
                Record.State = EBreachEnemyState::Spawned;
                Record.Marker = BestMarker;
                Record.Zone = BestZone;
                Record.SpawnedAt = Now;
                Record.Actor = EnemyActor;
                LastMarker = BestMarker;
                LastSpawnZone = BestZone;
                LastSpawnPosition = BestPosition;
                bHasLastSpawnPosition = true;
                ++Plan.Spawned;
                const int32 GroupSize = FMath::Clamp(Profile.InitialGroupSize +
                    (Round - 1) / FMath::Max(1, Profile.GroupGrowthRounds), 1, FMath::Max(1, Profile.MaxGroupSize));
                const float ExtraDelay = bHorde && Plan.Spawned % GroupSize == 0 ?
                    FMath::Max(0.f, Profile.GroupPause) : 0.f;
                const float OpeningDelay = bHorde ? .10f * Relief : 0.f;
                NextSpawnAt = Now + SpawnDelay(Profile, Round) + OpeningDelay + ExtraDelay;
                ActiveRecords.Add(Request.Id);
                if (Record.Origin == EBreachEnemyOrigin::Horde) { ++ActiveHordeRounds.FindOrAdd(Record.Round); }
                UE_LOG(LogBreachSession, Verbose, TEXT("Enemy %d spawned at marker %d"), Request.Id, BestMarker);
                Plan.Pending.RemoveAt(0);
                return;
            }
        }
    }
    Plan.RetryAt = Now + FMath::Max(.1f, Profile.SpawnRetryDelay);
    if (Plan.Pending.Num() > 1)
    {
        FBreachSpawnRequest Retry = MoveTemp(Request);
        Plan.Pending.RemoveAt(0);
        Plan.Pending.Add(MoveTemp(Retry));
    }
}

void FBreachSpawnService::Defeat(int32 Id)
{
    if (!Records.IsValidIndex(Id) || Records[Id].State != EBreachEnemyState::Spawned) { return; }
    FBreachEnemyRecord& Record = Records[Id];
    Record.State = EBreachEnemyState::Defeated;
    ActiveRecords.Remove(Id);
    if (Record.Origin == EBreachEnemyOrigin::Horde)
    {
        if (int32* Count = ActiveHordeRounds.Find(Record.Round))
        {
            if (--(*Count) <= 0) { ActiveHordeRounds.Remove(Record.Round); }
        }
    }
}

int32 FBreachSpawnService::CountAlive(int32 HordeRound) const
{
    return HordeRound == INDEX_NONE ? ActiveRecords.Num() : ActiveHordeRounds.FindRef(HordeRound);
}

void FBreachEncounterDirector::Reserve(int32 Zone, int32 SessionSeed, ABreachGameState& State,
    const UBreachMapConfig& Config, FBreachSpawnService& Spawns)
{
    FBreachZoneStatus& Status = State.Zones[Zone];
    if (Status.Discovery != EBreachDiscovery::Undiscovered) { return; }

    Status.Discovery = EBreachDiscovery::Discovering;
    Status.EncounterId = Zone;
    Status.Encounter = EBreachEncounterState::Planned;
    FBreachSpawnPlan& Plan = Plans.AddDefaulted_GetRef();
    Plan.Zone = Zone;
    const FBreachZoneLayout& Layout = State.Layout.Zones[Zone];
    const UBreachEncounterProfile* Profile = Config.ZoneEncounters.FindRef(Layout.Type);
    if (!Profile) { Profile = Config.Encounter; }
    const TArray<FBreachEnemyChoice>& Choices = Profile ? Profile->Choices : DefaultChoices();

    TArray<TArray<int32>> CompatibleMarkers;
    CompatibleMarkers.SetNum(Choices.Num());
    TArray<int32> Eligible;
    for (int32 Index = 0; Index < Choices.Num(); ++Index)
    {
        const FBreachEnemyChoice& Choice = Choices[Index];
        if (Choice.BossPhases > 0) { continue; }
        for (int32 Id = 0; Id < State.Layout.Markers.Num(); ++Id)
        {
            const FBreachMapMarker& Marker = State.Layout.Markers[Id];
            if (Marker.Zone == Zone && Marker.Role == EBreachMarker::Encounter && Supports(Marker, Choice))
            {
                CompatibleMarkers[Index].Add(Id);
            }
        }
        if (Choice.MinCount >= 0 && Choice.MaxCount >= Choice.MinCount && Choice.MinChunks <= Layout.Chunks.Num() &&
            (Choice.MaxCount == 0 || (!CompatibleMarkers[Index].IsEmpty() &&
                Choice.MinCount <= CompatibleMarkers[Index].Num())))
        {
            Eligible.Add(Index);
        }
    }

    FRandomStream Random(BreachMap::DeriveSeed(SessionSeed, "Encounter", Zone));
    const int32 ChoiceId = DrawThreat(Choices, Eligible, TeamThreat(State), State.Round, Random);
    if (ChoiceId != INDEX_NONE)
    {
        const FBreachEnemyChoice& Choice = Choices[ChoiceId];
        TArray<int32>& Markers = CompatibleMarkers[ChoiceId];
        Shuffle(Markers, Random);
        const int32 LocalCount = Markers.Num();
        const int32 Count = Spawns.Difficulty.ScaleCount(
            Random.RandRange(Choice.MinCount, FMath::Min(Choice.MaxCount, Markers.Num())));
        for (int32 Id = 0; Id < State.Layout.Markers.Num(); ++Id)
        {
            const auto& Marker = State.Layout.Markers[Id];
            if (Marker.Role == EBreachMarker::Horde && Supports(Marker, Choice) &&
                State.Layout.Zones[Marker.Zone].Chunks.Num() >= Choice.MinChunks) { Markers.Add(Id); }
        }
        for (int32 Index = 0; Index < Count; ++Index)
        {
            TArray<int32> Ordered = Markers;
            Ordered.Swap(0, Index % LocalCount);
            Spawns.Reserve(Plan, Choice, MoveTemp(Ordered), EBreachEnemyOrigin::ZoneEncounter, Zone, INDEX_NONE);
        }
    }
    UE_LOG(LogBreachSession, Log, TEXT("Encounter %d reserved: %d enemies"), Zone, Plan.Pending.Num());
}

void FBreachEncounterDirector::Tick(ABreachGameState& State, const UBreachMapConfig& Config,
    FBreachSpawnService& Spawns, const TArray<ABreachPlayer*>& Players, double Now)
{
    for (int32 Index = 0; Index < Plans.Num();)
    {
        FBreachSpawnPlan& Plan = Plans[Index];
        FBreachZoneStatus& Status = State.Zones[Plan.Zone];
        if (!Status.bAccessible)
        {
            ++Index;
            continue;
        }

        if (!Plan.Pending.IsEmpty())
        {
            Status.Encounter = EBreachEncounterState::Spawning;
            Spawns.Process(Plan, State, Config, Players, Now);
        }
        if (Plan.Pending.IsEmpty())
        {
            Status.Discovery = EBreachDiscovery::Discovered;
            Status.Encounter = EBreachEncounterState::Resolved;
            State.ForceNetUpdate();
            Plans.RemoveAt(Index);
        }
        else
        {
            ++Index;
        }
    }
}

void FBreachHordeDirector::PlanRound(int32 SessionSeed, ABreachGameState& State, const UBreachMapConfig& Config,
    FBreachSpawnService& Spawns, const TArray<ABreachPlayer*>& Players)
{
    const auto& Profile = HordeProfile(Config);
    const auto& Choices = Profile.Choices.IsEmpty() ? DefaultChoices() : Profile.Choices;
    TArray<int32> Eligible;
    TArray<TArray<int32>> CompatibleMarkers;
    CompatibleMarkers.SetNum(Choices.Num());
    for (int32 Index = 0; Index < Choices.Num(); ++Index)
    {
        const auto& Choice = Choices[Index];
        if (Choice.BossPhases > 0 || Choice.MaxCount <= 0 || Choice.Weight <= 0) { continue; }
        auto& Markers = CompatibleMarkers[Index];
        for (int32 Id = 0; Id < State.Layout.Markers.Num(); ++Id)
        {
            const auto& Marker = State.Layout.Markers[Id];
            if (Marker.Role == EBreachMarker::Horde && Supports(Marker, Choice) &&
                State.Layout.Zones[Marker.Zone].Chunks.Num() >= Choice.MinChunks)
            {
                Markers.Add(Id);
            }
        }
        if (!Markers.IsEmpty()) { Eligible.Add(Index); }
    }
    if (Eligible.IsEmpty()) { return; }
    if (!HordeDraws.IsSet())
    {
        HordeDraws.Emplace(BreachMap::DeriveSeed(SessionSeed, "HordeDraw", 0));
        HordePositions.Emplace(BreachMap::DeriveSeed(State.Layout.WorldSeed, "HordePositions", 0));
    }

    const int32 Round = State.Round + 1;
    const int32 Budget = FMath::Clamp(Profile.MaxRoundSize, 1, 300);
    const int32 Progress = FMath::Min(Round - 1, 300);
    const int32 GrowthSteps = Progress / FMath::Max(1, Profile.GrowthStepRounds);
    const int32 Base = FMath::Clamp(FMath::FloorToInt(FMath::Clamp(Profile.EnemiesPerRound, 0.0f, 10.0f) * Progress) +
        GrowthSteps * FMath::Clamp(Profile.EnemiesPerGrowthStep, 0, Budget) +
        FMath::Clamp(Profile.InitialEnemies, 1, Budget) - OpeningWaveRelief(Round) +
        FMath::Clamp(Profile.EnemiesPerExtraPlayer, 0, Budget) * (Players.Num()-1), 1, Budget);
    const FThreatSnapshot Threat = TeamThreat(State);
    const int32 ThreatBonus=(Threat.Level-1)*FMath::Clamp(Profile.EnemiesPerThreatLevel,0,10);
    const int32 Count = FMath::Clamp(Spawns.Difficulty.ScaleCount(FMath::Min(Budget,Base+ThreatBonus)), 1, Budget);
    for (const int32 Id : Eligible) { Shuffle(CompatibleMarkers[Id], HordePositions.GetValue()); }
    FBreachSpawnPlan Draft;
    for (int32 Index = 0; Index < Count; ++Index)
    {
        const int32 ChoiceId = DrawThreat(Choices, Eligible, Threat, Round, HordeDraws.GetValue());
        if (ChoiceId == INDEX_NONE) { break; }
        const auto& Markers = CompatibleMarkers[ChoiceId];
        Spawns.Reserve(Draft, Choices[ChoiceId], Markers, EBreachEnemyOrigin::Horde, Round, Round);
        Draft.Pending.Last().Cursor = Index % Markers.Num();
    }
    if (Draft.Pending.IsEmpty()) { return; }
    Plan = MoveTemp(Draft);
    State.Round = Round;
    State.RoundState = EBreachRoundState::Spawning;
    State.ForceNetUpdate();
    UE_LOG(LogBreachSession, Log, TEXT("Horde round %d planned: %d enemies"), Round, Plan.Pending.Num());
}

void FBreachHordeDirector::Tick(int32 SessionSeed, ABreachGameState& State, const UBreachMapConfig& Config,
    FBreachSpawnService& Spawns, const TArray<ABreachPlayer*>& Players, double Now)
{
    if (Players.IsEmpty() || State.Mission == EBreachMission::Complete) { return; }
    if (Spawns.Difficulty.Population == 0)
    {
        State.RoundState = EBreachRoundState::Disabled;
        return;
    }
    const UBreachHordeProfile* Profile = Config.Horde ? Config.Horde.Get() : GetDefault<UBreachHordeProfile>();
    switch (State.RoundState)
    {
        case EBreachRoundState::Spawning:
            Spawns.Process(Plan, State, Config, Players, Now);
            if (Plan.Pending.IsEmpty()) { State.RoundState = EBreachRoundState::Fighting; }
            break;
        case EBreachRoundState::Fighting:
        {
            const bool bAll = State.Layout.IsPolygonal() || (Config.Horde && Config.Horde->bCountAllEnemies);
            if (Spawns.CountAlive(bAll ? INDEX_NONE : State.Round) == 0)
            {
                State.RoundState = EBreachRoundState::Complete;
                State.NextHordeAt = Now + FMath::Max(0.0f, Profile->BetweenWavesDelay);
                UE_LOG(LogBreachSession, Log, TEXT("Horde round %d completed"), State.Round);
            }
            break;
        }
        case EBreachRoundState::Ready:
            if (State.NextHordeAt == 0) { State.NextHordeAt = Now + FMath::Max(0.0f, Profile->FirstWaveDelay); }
            if (Now >= State.NextHordeAt) { State.RoundState = EBreachRoundState::Planning; }
            break;
        case EBreachRoundState::Complete:
            if (Now >= State.NextHordeAt) { State.RoundState = EBreachRoundState::Planning; }
            break;
        case EBreachRoundState::Planning:
            PlanRound(SessionSeed, State, Config, Spawns, Players);
            break;
        case EBreachRoundState::Disabled:
            break;
    }
}
