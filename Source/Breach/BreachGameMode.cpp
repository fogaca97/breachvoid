#include "BreachPrototype.h"
#include "BreachSkillTuning.h"
#include "BreachCharacterProfile.h"
#include "BreachSupplyTerminal.h"
#include "BreachOperations.h"
#include "BreachSurvival.h"
#include "BreachPlayerController.h"

#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformTime.h"
#include "Kismet/GameplayStatics.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "NavigationSystem.h"

DEFINE_LOG_CATEGORY_STATIC(LogBreachGame, Log, All);

ABreachGameMode::ABreachGameMode()
{
    DefaultPawnClass = ABreachPlayer::StaticClass();
    PlayerControllerClass = ABreachPlayerController::StaticClass();
    GameStateClass = ABreachGameState::StaticClass();
    PlayerStateClass = ABreachRunPlayerState::StaticClass();
    HUDClass = ABreachHUD::StaticClass();
    PrimaryActorTick.bCanEverTick = true;
}

UBreachMapConfig* ABreachGameMode::GetMapCatalogConfig() const
{
    if (RuntimeConfig) { return RuntimeConfig.Get(); }
    if (MapConfig) { return MapConfig.Get(); }
    if (UBreachMapConfig* Config = ConfigAsset.LoadSynchronous()) { return Config; }
    return GetMutableDefault<UBreachMapConfig>();
}

void ABreachGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
    Super::InitGame(MapName, Options, ErrorMessage);
    const auto ReadSetting = [&Options](const TCHAR* Key, int32 Default, int32 Minimum, int32 Maximum)
    {
        int32 Value = Default;
        const FString Text = UGameplayStatics::ParseOption(Options, Key);
        return LexTryParseString(Value, *Text) ? FMath::Clamp(Value, Minimum, Maximum) : Default;
    };
    auto& Difficulty = MatchSetup.Difficulty;
    Difficulty.bGodMode = GetNetMode() == NM_Standalone && ReadSetting(TEXT("BreachGod"), 0, 0, 1) == 1;
    Difficulty.Speed = ReadSetting(TEXT("BreachSpeed"), Difficulty.Standard, 1, Difficulty.Maximum);
    Difficulty.Population = ReadSetting(TEXT("BreachPopulation"), Difficulty.Standard, 0, Difficulty.Maximum);
    Spawns.Difficulty = Difficulty;
    const auto ReadChoice = [&Options](const auto& Catalog, const TCHAR* Key)
    {
        const FString Id = UGameplayStatics::ParseOption(Options, Key);
        if (Id.IsEmpty()) { return 0; }
        const int32 Index = BreachMatch::Find(Catalog, Id);
        if (Index != INDEX_NONE) { return Index; }
        UE_LOG(LogBreachGame, Warning, TEXT("Invalid %s=%s; using default"), Key, *Id);
        return 0;
    };
    MatchSetup.Map = ReadChoice(BreachMatch::Maps, TEXT("BreachMap"));
    MatchSetup.Character = ReadChoice(BreachMatch::Characters, TEXT("BreachCharacter"));
    MatchSetup.Weapon = ReadChoice(BreachMatch::Weapons, TEXT("BreachWeapon"));
    if (!BreachMatch::CanStartWithWeapon(BreachMatch::Weapons[MatchSetup.Weapon]))
    {
        UE_LOG(LogBreachGame, Warning, TEXT("Weapon %s is unavailable as starting equipment; using default"), BreachMatch::Weapons[MatchSetup.Weapon].Id);
        MatchSetup.Weapon = 0;
    }
    MatchSetup.Level = BreachMatch::Maps[MatchSetup.Map].Level;
    if (GetNetMode()==NM_Standalone &&
        !GetGameInstance()->GetSubsystem<UBreachCharacterProfile>()->CanSelect(MatchSetup.Character))
    {
        MatchSetup.Character = 0;
    }
    UE_LOG(LogBreachGame, Log, TEXT("Loaded %s with %s?%s"), *MapName, *MatchSetup.Level, *MatchSetup.Options());
    RuntimeConfig = GetMapCatalogConfig();

    WorldSeed = BreachMap::NewSeed();
    SessionSeed = BreachMap::NewSeed();
    const FString WorldOption = UGameplayStatics::ParseOption(Options, TEXT("WorldSeed"));
    const FString SessionOption = UGameplayStatics::ParseOption(Options, TEXT("SessionSeed"));
    if (!WorldOption.IsEmpty() && !LexTryParseString(WorldSeed, *WorldOption))
    {
        ErrorMessage = TEXT("WorldSeed invalida. Informe um inteiro de 32 bits.");
    }
    if (!SessionOption.IsEmpty() && !LexTryParseString(SessionSeed, *SessionOption))
    {
        ErrorMessage = TEXT("SessionSeed invalida. Informe um inteiro de 32 bits.");
    }
    bDebugMap = UGameplayStatics::HasOption(Options, TEXT("BreachDebug"));
    bLegacyMap = UGameplayStatics::HasOption(Options, TEXT("LegacyMap"));
    ApprovedMapHash = UGameplayStatics::ParseOption(Options, TEXT("MapHash"));
    if (UGameplayStatics::ParseOption(Options,TEXT("BreachMode"))==BreachSurvival::Mode) { MatchSetup.Mode=BreachSurvival::Mode; }
#if !UE_BUILD_SHIPPING
    MatchSetup.Operation = ReadSetting(TEXT("BreachOperation"), 0, 0, 15);
    MatchSetup.HydraulicPolicy = ReadSetting(TEXT("HydraulicPolicy"), 0, 0, 2);
    ApprovedOperationHash = UGameplayStatics::ParseOption(Options, TEXT("OperationHash"));
#endif
    if (!bLegacyMap && BreachMapV2::ReadOptions(MatchSetup.Map, Options, MapRequest, MapRequestError) &&
        !WorldOption.IsEmpty() && !UGameplayStatics::HasOption(Options, TEXT("MapSeed")))
    {
        MapRequest.Seed = static_cast<uint32>(WorldSeed);
    }
}

void ABreachGameMode::InitGameState()
{
    Super::InitGameState();
    ABreachGameState* State = GetGameState<ABreachGameState>();
    if (!State || !RuntimeConfig) { return; }

    const double Started = FPlatformTime::Seconds();
    FString Error;
    bool bGenerated = false;
    if (bLegacyMap)
    {
        bGenerated = BreachMap::Generate(*RuntimeConfig, WorldSeed, State->Layout, Error);
    }
    else if (!MapRequestError.IsEmpty())
    {
        Error = MapRequestError;
    }
    else if (!ApprovedMapHash.IsEmpty())
    {
        UBreachMapTravel* Travel = GetGameInstance()->GetSubsystem<UBreachMapTravel>();
        bGenerated = Travel && Travel->Consume(ApprovedMapHash, MatchSetup.Map, State->Layout);
        if (!bGenerated) { Error = TEXT("Manifesto do briefing ausente ou divergente."); }
    }
    else
    {
        MapRequest.Operation = MatchSetup.Operation;
        MapRequest.Hydraulic = MatchSetup.HydraulicPolicy;
        MapRequest.bSurvival = MatchSetup.Mode == BreachSurvival::Mode;
        bGenerated = BreachMapV2::GenerateSelected(MapRequest, State->Layout, Error);
    }
    if (!bGenerated)
    {
        State->Failure = FString::Printf(TEXT("Seed %d: %s"), WorldSeed, *Error);
        UE_LOG(LogBreachGame, Error, TEXT("Generation failed. WorldSeed=%d SessionSeed=%d Catalog=%d: %s"),
            WorldSeed, SessionSeed, RuntimeConfig->CatalogVersion, *Error);
        return;
    }
    WorldSeed = State->Layout.WorldSeed;
    const double Generated = FPlatformTime::Seconds();

    State->Zones.SetNum(State->Layout.Zones.Num());
    State->Zones[0].bAccessible = true;
    State->Zones[0].Discovery = EBreachDiscovery::Discovered;
    State->Zones[0].Encounter = EBreachEncounterState::Resolved;
    State->bSurvival=MatchSetup.Mode==BreachSurvival::Mode;
    if (State->bSurvival || MatchSetup.Difficulty.Population == 0)
    {
        State->Coins = 0;
        State->DoorPrice = 0;
    }
    State->Doors.Init(EBreachDoorState::Closed, State->Layout.Connections.Num());
    if (State->bSurvival && State->Layout.GeneratorVersion >= 8 &&
        State->Layout.PlannedDoorMethods.Num() == State->Doors.Num())
    {
        State->DoorMethods = State->Layout.PlannedDoorMethods;
    }
    else if (State->bSurvival)
    {
        FRandomStream DoorDraws(BreachMap::DeriveSeed(WorldSeed,"SurvivalDoors",0));
        const auto* Rules=GetDefault<UBreachSurvivalSettings>();
        for (int32 Id=0;Id<State->Doors.Num();++Id)
        {
            const int32 Roll=DoorDraws.RandRange(1,100);
            State->DoorMethods.Add(static_cast<uint8>(Roll<=Rules->CardWeight ? EBreachDoorMethod::Card :
                Roll<=Rules->CardWeight+Rules->ForcedWeight ? EBreachDoorMethod::Forced : EBreachDoorMethod::Manual));
        }
    }
    State->OperationId = MatchSetup.Operation;
    if (MatchSetup.Operation != 0)
    {
        State->Operation = GetWorld()->SpawnActor<ABreachOperation>();
        if (!State->Operation || !State->Operation->Initialize(*this, MatchSetup.Operation,
            MatchSetup.HydraulicPolicy, ApprovedOperationHash, Error))
        {
            State->Failure = Error.IsEmpty() ? TEXT("Falha ao iniciar operação.") : Error;
            return;
        }
    }
    RefreshLocks();

    FRandomStream Mission(BreachMap::DeriveSeed(SessionSeed, "Mission", 0));
    if (!State->Operation) for (const EBreachZone Type : {EBreachZone::Power, EBreachZone::Containment, EBreachZone::Extraction})
    {
        TArray<int32> Slots;
        for (int32 Index = 0; Index < State->Layout.Markers.Num(); ++Index)
        {
            const FBreachMapMarker& Marker = State->Layout.Markers[Index];
            if (Marker.Role == EBreachMarker::Objective && State->Layout.Zones[Marker.Zone].Type == Type)
            {
                Slots.Add(Index);
            }
        }
        if (Slots.IsEmpty())
        {
            State->Failure = TEXT("Manifesto sem marcador compatível com o objetivo existente.");
            return;
        }
        State->ObjectiveMarkers.Add(Slots[Mission.RandRange(0, Slots.Num() - 1)]);
    }

    if (State->Operation)
    {
        const auto& MobileDoors = State->Operation->SceneryMobileDoors();
        for (const auto& Target : State->Operation->SceneryTargets())
        {
            State->SceneryExclusions.Add(Target.Position);
            if (MobileDoors.Num() > 0 || State->OperationId == 2 || State->OperationId == 8)
            {
                State->MobileSceneryZones.AddUnique(Target.Zone);
            }
        }
        for (int32 Id : MobileDoors)
        {
            if (!State->Layout.Connections.IsValidIndex(Id)) { continue; }
            const auto& Door = State->Layout.Connections[Id];
            State->MobileSceneryZones.AddUnique(State->Layout.Chunks[Door.A].Zone);
            State->MobileSceneryZones.AddUnique(State->Layout.Chunks[Door.B].Zone);
        }
    }
    State->OnLayout();
    State->ForceNetUpdate();
    UE_LOG(LogBreachGame, Log,
        TEXT("Installation %s MapSeed=%s SessionSeed=%d Attempt=%d Zones=%d Chunks=%d generation=%.2fms build=%.2fms"),
        *State->Layout.LayoutHash, State->Layout.IsPolygonal() ? *State->Layout.MasterSeed : *FString::FromInt(WorldSeed),
        SessionSeed, State->Layout.AttemptIndex, State->Zones.Num(),
        State->Layout.Chunks.Num(), (Generated - Started) * 1000, (FPlatformTime::Seconds() - Generated) * 1000);
}

void ABreachGameMode::BeginPlay()
{
    Super::BeginPlay();
    ABreachGameState* State = GetGameState<ABreachGameState>();
    if (!State || !State->Failure.IsEmpty()) { return; }
    BuildStartedAt = GetWorld()->GetTimeSeconds();
    if (State->bSurvival) { PlaceSurvivalAccessCards(); }
    else { PlaceAmmoCrates(State->Layout); }

    const FBox Bounds = State->MapBounds();
    UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
    ANavMeshBoundsVolume* Volume = GetWorld()->SpawnActor<ANavMeshBoundsVolume>(
        Bounds.GetCenter(), FRotator::ZeroRotator);
    if (!Navigation || !Volume)
    {
        State->Failure = TEXT("Nao foi possivel preparar a navegacao da instalacao.");
        return;
    }
    UBoxComponent* Extent = NewObject<UBoxComponent>(Volume);
    Volume->AddInstanceComponent(Extent);
    Extent->SetupAttachment(Volume->GetRootComponent());
    Extent->SetBoxExtent(Bounds.GetExtent());
    Extent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Extent->SetCanEverAffectNavigation(false);
    Extent->RegisterComponent();
    Navigation->OnNavigationBoundsUpdated(Volume);

    if (bDebugMap)
    {
        State->ExportLayout();
        State->DrawLayoutDebug(60);
    }
}

void ABreachGameMode::PlaceSurvivalAccessCards()
{
    auto* State=GetGameState<ABreachGameState>();
    const auto& Map=State->Layout;
    if (Map.Chunks.IsEmpty()) { return; }
    if (Map.GeneratorVersion >= 8 && Map.PlannedCardsByDoor.Num() == State->DoorMethods.Num())
    {
        for (int32 Door = 0; Door < State->DoorMethods.Num(); ++Door)
        {
            if (State->DoorMethods[Door] != static_cast<uint8>(EBreachDoorMethod::Card)) { continue; }
            FBreachItem Card = FBreachItem::Make(EBreachItemKind::Keycard);
            Card.AccessDoor = Door;
            if (!ABreachPickup::Place(*GetWorld(), Card, Map.PlannedCardsByDoor[Door]))
            {
                State->DoorMethods[Door] = static_cast<uint8>(EBreachDoorMethod::Forced);
            }
        }
        return;
    }
    TArray<int32> Depth;
    Depth.Init(MAX_int32,Map.Chunks.Num());
    Depth[0]=0;
    TArray<int32> Queue{0};
    for (int32 I=0;I<Queue.Num();++I)
    {
        for (const auto& Edge : Map.Connections)
        {
            const int32 Other=Edge.A==Queue[I]?Edge.B:Edge.B==Queue[I]?Edge.A:INDEX_NONE;
            if (Depth.IsValidIndex(Other)&&Depth[Other]==MAX_int32) { Depth[Other]=Depth[Queue[I]]+1; Queue.Add(Other); }
        }
    }
    for (int32 Door=0;Door<State->DoorMethods.Num();++Door)
    {
        if (State->DoorMethods[Door]!=static_cast<uint8>(EBreachDoorMethod::Card)) { continue; }
        const auto& Edge=Map.Connections[Door];
        const FVector Center=Map.ChunkCenter(Depth[Edge.A]<=Depth[Edge.B]?Edge.A:Edge.B);
        FRandomStream Random(BreachMap::DeriveSeed(WorldSeed,"SurvivalCards",Door));
        const float StartAngle=Random.FRandRange(0,360);
        bool bPlaced=false;
        for (int32 Try=0;Try<36 && !bPlaced;++Try)
        {
            const FVector P=Center+FRotator(0,StartAngle+Try*137.5,0).Vector()*(140+25*Try);
            if (GetWorld()->LineTraceTestByChannel(Center+FVector(0,0,40),P+FVector(0,0,40),ECC_Visibility)) { continue; }
            FHitResult Floor;
            if (!GetWorld()->LineTraceSingleByChannel(Floor,P+FVector(0,0,45),P-FVector(0,0,45),ECC_Visibility) ||
                Floor.GetActor()!=State || Floor.ImpactNormal.Z<.7) { continue; }
            const FVector Location=Floor.ImpactPoint+FVector(0,0,16);
            if (GetWorld()->OverlapBlockingTestByChannel(Location,FQuat::Identity,ECC_Visibility,
                FCollisionShape::MakeBox(FVector(30,22,14)))) { continue; }
            FBreachItem Card=FBreachItem::Make(EBreachItemKind::Keycard);
            Card.AccessDoor=Door;
            bPlaced=ABreachPickup::Place(*GetWorld(),Card,Location)!=nullptr;
        }
        if (!bPlaced) { State->DoorMethods[Door]=static_cast<uint8>(EBreachDoorMethod::Forced); }
    }
}

void ABreachGameMode::PlaceAmmoCrates(const FBreachMapDescriptor& Map)
{
    if (Map.Chunks.IsEmpty()) { return; }
    UWorld& World = *GetWorld();
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(BreachAmmoCrate));
    const auto PlaceNear = [&](int32 ChunkId)
    {
        const FVector Center = Map.ChunkCenter(ChunkId);
        for (const double Radius : {175.0, 115.0, 70.0, 0.0})
        {
            const int32 Angles = Radius > 0 ? 8 : 1;
            for (int32 Index = 0; Index < Angles; ++Index)
            {
                const FVector Probe = Center + FRotator(0, Index * 45, 0).Vector() * Radius;
                const FVector Step(0, 0, 65);
                if (Radius > 0 && World.LineTraceTestByChannel(Center + Step, Probe + Step, ECC_Pawn, Query))
                {
                    continue;
                }
                FHitResult Floor;
                if (!World.LineTraceSingleByChannel(Floor, Probe + Step, Probe - Step, ECC_Visibility, Query) ||
                    Floor.GetActor() != GetGameState<ABreachGameState>() || Floor.ImpactNormal.Z < .7f) { continue; }
                const FVector Location = Floor.ImpactPoint + FVector(0, 0, 30);
                if (World.OverlapBlockingTestByChannel(Location, FQuat::Identity, ECC_Visibility,
                    FCollisionShape::MakeBox(FVector(36, 26, 27)), Query)) { continue; }
                if (ABreachPickup::Place(World, FBreachItem::Make(EBreachItemKind::AmmoCrate), Location)) { return true; }
            }
        }
        return false;
    };

    int32 SpawnChunk = 0;
    if (!Map.Zones.IsEmpty() && !Map.Zones[0].Chunks.IsEmpty()) { SpawnChunk = Map.Zones[0].Chunks[0]; }
    if (!PlaceNear(SpawnChunk))
    {
        // The crate only blocks interaction traces, so the verified room center is a safe fallback.
        ABreachPickup::Place(World, FBreachItem::Make(EBreachItemKind::AmmoCrate),
            Map.ChunkCenter(SpawnChunk) + FVector(0, 0, 30));
    }

    constexpr int32 Chance[] = {8, 10, 12, 14, 16};
    constexpr int32 Cap[] = {1, 2, 3, 4, 6};
    const int32 Size = FMath::Clamp(Map.SizeCategory, 0, 4);
    FRandomStream Random(BreachMap::DeriveSeed(WorldSeed, "AmmoCrates", 0));
    TArray<int32> Candidates;
    TSet<int32> SeenZones;
    SeenZones.Add(0);
    for (const FBreachChunk& Chunk : Map.Chunks)
    {
        if (SeenZones.Contains(Chunk.Zone) || (Map.IsPolygonal() && Chunk.Coverage != 0)) { continue; }
        SeenZones.Add(Chunk.Zone);
        if (Random.RandRange(1, 100) <= Chance[Size]) { Candidates.Add(Chunk.Id); }
    }
    int32 Placed = 0;
    while (!Candidates.IsEmpty() && Placed < Cap[Size])
    {
        const int32 Index = Random.RandRange(0, Candidates.Num()-1);
        if (PlaceNear(Candidates[Index])) { ++Placed; }
        Candidates.RemoveAtSwap(Index);
    }
}

void ABreachGameMode::HandleStartingNewPlayer_Implementation(APlayerController* Player)
{
    if (Player && !MustSpectate(Player))
    {
        auto* Profile=Player->GetPlayerState<ABreachRunPlayerState>();
        if (!Profile) { return; }
        if (Profile->GetCharacterIndex()==INDEX_NONE)
        {
            const auto IsTaken=[&](int32 Index)
            {
                return GameState->PlayerArray.ContainsByPredicate([&](const APlayerState* Other)
                {
                    const auto* Selected=Cast<ABreachRunPlayerState>(Other);
                    return Selected && Selected!=Profile && Selected->GetCharacterIndex()==Index;
                });
            };
            int32 Selection=MatchSetup.Character;
            if (GetNetMode()!=NM_Standalone &&
                (!BreachMatch::Characters[Selection].IsStarter() || IsTaken(Selection)))
            {
                Selection=INDEX_NONE;
                for (int32 Index=0; Index<UE_ARRAY_COUNT(BreachMatch::Characters); ++Index)
                {
                    if (BreachMatch::Characters[Index].IsStarter() && !IsTaken(Index))
                    {
                        Selection=Index;
                        break;
                    }
                }
            }
            if (Selection==INDEX_NONE) { Player->StartSpectatingOnly(); return; }
            Profile->AssignCharacter(Selection);
        }
        WaitingPlayers.AddUnique(TWeakObjectPtr<APlayerController>(Player));
    }
}

void ABreachGameMode::StartWaitingPlayers()
{
    const ABreachGameState* State = GetGameState<ABreachGameState>();
    const ABreachPlayer* DefaultPlayer = DefaultPawnClass->GetDefaultObject<ABreachPlayer>();
    if (!State || !DefaultPlayer || WaitingPlayers.IsEmpty()) { return; }

    const UCapsuleComponent* Capsule = DefaultPlayer->GetCapsuleComponent();
    const FCollisionShape Shape = FCollisionShape::MakeCapsule(
        Capsule->GetUnscaledCapsuleRadius(), Capsule->GetUnscaledCapsuleHalfHeight());
    TArray<FVector> Candidates;
    for (const FBreachMapMarker& Marker : State->Layout.Markers)
    {
        if (Marker.Role != EBreachMarker::PlayerStart || Marker.Zone != 0) { continue; }
        Candidates.Add(Marker.Position);
        if (State->Layout.IsPolygonal()) { continue; }
        for (const FVector& Offset : {FVector(128,128,0), FVector(-128,128,0),
            FVector(128,-128,0), FVector(-128,-128,0), FVector(240,0,0), FVector(-240,0,0)})
        {
            Candidates.Add(Marker.Position + Offset);
        }
    }
    FRandomStream Random(BreachMap::DeriveSeed(WorldSeed, "PlayerInsertion", 0));
    for (int32 I = Candidates.Num()-1; I > 0; --I) { Candidates.Swap(I, Random.RandRange(0, I)); }
    for (int32 Index = 0; Index < WaitingPlayers.Num();)
    {
        APlayerController* Player = WaitingPlayers[Index].Get();
        if (Player && !Player->GetPawn())
        {
            for (const FVector& Candidate : Candidates)
            {
                FHitResult Floor;
                if (!GetWorld()->LineTraceSingleByChannel(Floor, Candidate + FVector(0,0,45),
                    Candidate - FVector(0,0,55), ECC_Visibility) || Floor.GetActor() != State ||
                    Floor.ImpactNormal.Z < .7) { continue; }
                const FVector Point = Floor.ImpactPoint + FVector(0, 0, Capsule->GetUnscaledCapsuleHalfHeight() + 4);
                if (GetWorld()->OverlapBlockingTestByProfile(Point, FQuat::Identity,
                    Capsule->GetCollisionProfileName(), Shape)) { continue; }
                RestartPlayerAtTransform(Player, FTransform(Point));
                if (Player->GetPawn())
                {
                    UE_LOG(LogBreachGame, Log, TEXT("Player insertion %s"), *Point.ToString());
                    break;
                }
            }
        }

        if (!Player || Player->GetPawn()) { WaitingPlayers.RemoveAt(Index); }
        else { ++Index; }
    }
}

TArray<ABreachPlayer*> ABreachGameMode::ActivePlayers() const
{
    TArray<ABreachPlayer*> Result;
    for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
    {
        const APlayerController* Controller = It->Get();
        ABreachPlayer* Player = Controller ? Cast<ABreachPlayer>(Controller->GetPawn()) : nullptr;
        if (Player && Player->GetHealth() > 0) { Result.Add(Player); }
    }
    return Result;
}

void ABreachGameMode::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    ABreachGameState* State = GetGameState<ABreachGameState>();
    if (!State || !State->Failure.IsEmpty() || bRestarting) { return; }

    const double Now = GetWorld()->GetTimeSeconds();
    if (Now < NextUpdateAt) { return; }
    NextUpdateAt = Now + FMath::Clamp(RuntimeConfig->SpawnInterval, 0.1f, 1.0f);
    StartWaitingPlayers();
    if (!State->bMapReady)
    {
        if (ActivePlayers().IsEmpty())
        {
            if (!WaitingPlayers.IsEmpty() && Now - BuildStartedAt > 25)
            {
                State->Failure = FString::Printf(TEXT("Seed %d: sem piso livre para insercao."), WorldSeed);
                State->ForceNetUpdate();
                UE_LOG(LogBreachGame, Error, TEXT("%s"), *State->Failure);
            }
            return;
        }
        if (State->Layout.IsPolygonal())
        {
            const auto* Nav=FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
            if (Nav && UNavigationSystemV1::IsNavigationBeingBuiltOrLocked(GetWorld()) && Now-BuildStartedAt<25.)
            {
                return;
            }
            const auto* PlayerCapsule=DefaultPawnClass->GetDefaultObject<ABreachPlayer>()->GetCapsuleComponent();
            const auto* EnemyCapsule=GetDefault<ABreachInfected>()->GetCapsuleComponent();
            const double HalfWidth=FMath::Max(149.,double(PlayerCapsule->GetUnscaledCapsuleRadius()+
                EnemyCapsule->GetUnscaledCapsuleRadius())+24.);
            const double HalfHeight=FMath::Max(PlayerCapsule->GetUnscaledCapsuleHalfHeight(),
                EnemyCapsule->GetUnscaledCapsuleHalfHeight());
            const auto& Layout=State->Layout;
            const auto Players=ActivePlayers();
            for (int32 Id=0; Id<Layout.Connections.Num(); ++Id)
            {
                const auto& Door=Layout.Connections[Id];
                if (Layout.Chunks[Door.A].Corridor.IsEmpty() && Layout.Chunks[Door.B].Corridor.IsEmpty()) { continue; }
                FCollisionQueryParams Query(SCENE_QUERY_STAT(BreachCorridorClearance),false);
                State->IgnoreDoorForRoute(Id,Query);
                for (const auto* Player : Players) { Query.AddIgnoredActor(Player); }
                const FVector Axis(Door.Tangent,0), Normal(-Door.Tangent.Y,Door.Tangent.X,0);
                const FVector Center(Door.Opening,HalfHeight+3.);
                const bool bBlocked=GetWorld()->OverlapBlockingTestByChannel(Center,Axis.Rotation().Quaternion(),
                    ECC_Pawn,FCollisionShape::MakeBox(FVector(HalfWidth,13.,HalfHeight)),Query);
                FNavLocation Left,Right;
                const bool bReachable=Nav &&
                    Nav->ProjectPointToNavigation(Center+Normal*112,Left,FVector(38,38,145)) &&
                    Nav->ProjectPointToNavigation(Center-Normal*112,Right,FVector(38,38,145));
                UE_CLOG(bBlocked || !bReachable,LogBreachGame,Warning,
                    TEXT("Corredor: acesso %d com colisão=%d, navegação projetável=%d"),Id,bBlocked,bReachable);
            }
        }
        State->bMapReady = true;
        State->ForceNetUpdate();
    }

    for (int32 Index = 0; Index < OpeningDoors.Num();)
    {
        const FOpening Opening = OpeningDoors[Index];
        if (State->Doors[Opening.Door] == EBreachDoorState::Closing && State->DoorwayOccupied(Opening.Door))
        {
            State->SetDoor(Opening.Door, EBreachDoorState::Open);
            OpeningDoors.RemoveAtSwap(Index);
            continue;
        }
        if (Now < Opening.FinishAt)
        {
            ++Index;
            continue;
        }
        if (State->Doors[Opening.Door]==EBreachDoorState::Closing)
        {
            State->SetDoor(Opening.Door,State->DoorwayOccupied(Opening.Door) ? EBreachDoorState::Open : EBreachDoorState::Closed);
        }
        else
        {
            auto& Zone = State->Zones[Opening.Destination];
            Zone.bAccessible = true;
            Zone.Discovery = EBreachDiscovery::Discovered;
            Zone.Encounter = EBreachEncounterState::Resolved;
            State->SetDoor(Opening.Door, EBreachDoorState::Open);
        }
        OpeningDoors.RemoveAt(Index);
    }

    const TArray<ABreachPlayer*> Players = ActivePlayers();
    for (auto* Player : Players)
    {
        if (Player->TimedInteractionEnds<=0) { continue; }
        int32 Door=INDEX_NONE,Marker=INDEX_NONE;
        ABreachPickup* Pickup=nullptr;
        ABreachOperationTarget* Objective=nullptr;
        const bool bValid=State->Mission!=EBreachMission::Complete &&
            State->FindInteraction(*Player,Door,Marker,Pickup,&Objective) &&
            ((Player->TimedSearch!=INDEX_NONE && Player->TimedSearch==Marker && !Pickup && !Objective) ||
                (Objective && Objective==Player->TimedDevice.Get()));
        if (bValid && Now<Player->TimedInteractionEnds) { continue; }
        Player->ServerReleaseInteract_Implementation();
        if (!bValid) { continue; }
        if (Objective && State->Operation) { State->Operation->Interact(*Player,*Objective); }
        else if (Marker!=INDEX_NONE) { UseMarker(*Player,Marker); }
    }
    if (State->bSurvival)
    {
        for (ABreachPlayer* Player : Players)
        {
            if (Player->ForceDoor==INDEX_NONE) { continue; }
            int32 Door,Marker; ABreachPickup* Pickup=nullptr;
            if (!State->FindInteraction(*Player,Door,Marker,Pickup)||Door!=Player->ForceDoor||
                State->Doors[Door]!=EBreachDoorState::Closed || (State->Operation && State->Operation->DoorBlocked(Door)) ||
                State->DoorMethods[Door]!=static_cast<uint8>(EBreachDoorMethod::Forced) ||
                Player->GetVelocity().SizeSquared2D()>FMath::Square(25.0))
            { Player->ForceDoor=INDEX_NONE; Player->DoorForceProgress=0; continue; }
            const float Reduction=Player->HasGameplaySkill(63) ? BreachSkillTuning::Value(TEXT("ForcedDoorTime"),.35f) : 0.f;
            Player->DoorForceProgress=(Now-Player->ForceDoorStarted)/
                FMath::Max(.25f,GetDefault<UBreachSurvivalSettings>()->ForceSeconds*(1.f-Reduction));
            if (Player->DoorForceProgress>=1)
            {
                State->DoorMethods[Door]=static_cast<uint8>(EBreachDoorMethod::Manual);
                Player->ForceDoor=INDEX_NONE; Player->DoorForceProgress=0;
                AttemptDoor(*Player,Door);
            }
        }
    }
    if (State->Operation) { State->Operation->Advance(Now, Players); }
    if (!State->Operation || !State->Operation->SuppressSpawns())
    {
        Hordes.Tick(SessionSeed, *State, *RuntimeConfig, Spawns, Players, Now);
    }
    State->ActiveEnemies = Spawns.CountAlive();
    for (ABreachPlayer* Player : Players)
    {
        if (State->RoundState==EBreachRoundState::Spawning || State->RoundState==EBreachRoundState::Fighting ||
            State->RoundState==EBreachRoundState::Complete)
        {
            Player->OnSkillHorde(State->Round,State->RoundState==EBreachRoundState::Complete);
        }
        if (auto* Profile=Player->GetPlayerState<ABreachRunPlayerState>())
        {
            Profile->UpdateCharacterProgress(*State,*Player,Now);
        }
    }
}

bool ABreachGameMode::DoorUnlocked(EBreachAccess Rule) const
{
    if (GetGameState<ABreachGameState>()->OperationId) { return true; }
    const EBreachMission Mission = GetGameState<ABreachGameState>()->Mission;
    switch (Rule)
    {
        case EBreachAccess::Power: return Mission >= EBreachMission::SecureContainment;
        case EBreachAccess::Containment: return Mission >= EBreachMission::Extract;
        default: return true;
    }
}

void ABreachGameMode::RefreshLocks()
{
    ABreachGameState* State = GetGameState<ABreachGameState>();
    for (int32 Id = 0; Id < State->Doors.Num(); ++Id)
    {
        if (State->Doors[Id] == EBreachDoorState::Open || State->Doors[Id] == EBreachDoorState::Opening ||
            State->Doors[Id] == EBreachDoorState::Closing) { continue; }
        State->SetDoor(Id, DoorUnlocked(State->Layout.Connections[Id].Rule) ?
            EBreachDoorState::Closed : EBreachDoorState::Locked);
    }
}

void ABreachGameMode::AttemptDoor(ABreachPlayer& Player, int32 Id)
{
    ABreachGameState* State = GetGameState<ABreachGameState>();
    if (State->Operation && State->Operation->DoorBlocked(Id))
    {
        Player.ClientFeedback(TEXT("Acesso selado pela operação."), false);
        return;
    }
    const FBreachConnection& Edge = State->Layout.Connections[Id];
    if (!DoorUnlocked(Edge.Rule))
    {
        Player.ClientFeedback(Edge.Rule == EBreachAccess::Power ?
            TEXT("Porta bloqueada. Restaure a energia.") : TEXT("Porta bloqueada. Proteja a contencao."), false);
        return;
    }
    if (State->bSurvival && State->Doors[Id]==EBreachDoorState::Open)
    {
        if (State->DoorwayOccupied(Id)) { Player.ClientFeedback(TEXT("Vão ocupado."),false); return; }
        const double Ends=GetWorld()->GetTimeSeconds()+FMath::Clamp(RuntimeConfig->DoorOpenTime,.1f,10.f);
        State->SetDoor(Id,EBreachDoorState::Closing,Ends);
        OpeningDoors.Add({Id,INDEX_NONE,Ends});
        return;
    }
    if (State->Doors[Id] != EBreachDoorState::Closed) { return; }

    const FBreachChunk& A = State->Layout.Chunks[Edge.A];
    const FBreachChunk& B = State->Layout.Chunks[Edge.B];
    if (A.Zone == B.Zone) { return; }
    const FVector CenterA = State->Layout.ChunkCenter(Edge.A);
    const FVector CenterB = State->Layout.ChunkCenter(Edge.B);
    const FVector Position = Player.GetActorLocation();
    const bool bFromA = State->Layout.IsPolygonal() ?
        FVector2D::CrossProduct(Edge.Tangent, FVector2D(Position) - Edge.Opening) >= 0 :
        FVector::DotProduct(Position - (CenterA + CenterB) * 0.5, CenterB - CenterA) <= 0;
    const int32 Source = bFromA ? A.Zone : B.Zone;
    const int32 Destination = bFromA ? B.Zone : A.Zone;
    if (!State->Zones[Source].bAccessible) { return; }
    const int32 Price = State->DoorPrice;
    if (State->bSurvival)
    {
        const auto Method=static_cast<EBreachDoorMethod>(State->DoorMethods[Id]);
        if (Method==EBreachDoorMethod::Card && !State->AccessCards.Contains(Id))
        { Player.ClientFeedback(FString::Printf(TEXT("Cartão de acesso %02d necessário."),Id+1),false); return; }
        if (Method==EBreachDoorMethod::Forced)
        {
            if (Player.ForceDoor!=Id)
            {
                Player.StopFiring();
                Player.ForceDoor=Id;
                Player.ForceDoorStarted=GetWorld()->GetTimeSeconds();
                Player.DoorForceProgress=.01f;
                State->MulticastLootSound(Player.GetActorLocation());
            }
            return;
        }
        State->DoorMethods[Id]=static_cast<uint8>(EBreachDoorMethod::Manual);
    }
    else if (!State->PayForDoor())
    {
        Player.ClientFeedback(FString::Printf(TEXT("Faltam %d moedas."), Price - State->Coins), false);
        return;
    }

    const double FinishAt = State->GetServerWorldTimeSeconds() + FMath::Clamp(RuntimeConfig->DoorOpenTime, 0.1f, 10.0f);
    State->SetDoor(Id, EBreachDoorState::Opening, FinishAt);
    OpeningDoors.Add({Id, Destination, FinishAt});
    Player.ClientFeedback(Price > 0 ? FString::Printf(TEXT("Porta comprada · −%d moedas"), Price) :
        FString(TEXT("Abrindo porta…")), false);
}

void ABreachGameMode::UseMarker(ABreachPlayer& Player, int32 Id)
{
    ABreachGameState* State = GetGameState<ABreachGameState>();
    const FBreachMapMarker& Marker = State->Layout.Markers[Id];
    if (!State->Zones[Marker.Zone].bAccessible) { return; }

    if (Marker.Role == EBreachMarker::Objective)
    {
        if (State->OperationId) { return; }
        const int32 Stage = static_cast<int32>(State->Mission);
        if (!State->ObjectiveMarkers.IsValidIndex(Stage) || State->ObjectiveMarkers[Stage] != Id)
        {
            Player.ClientFeedback(TEXT("Terminal indisponivel nesta etapa."), false);
            return;
        }
        State->Mission = static_cast<EBreachMission>(Stage + 1);
        if (auto* Profile=Player.GetPlayerState<ABreachRunPlayerState>()) { Profile->RecordMissionDevice(Id); }
        RefreshLocks();
        State->ForceNetUpdate();
        Player.ClientFeedback(TEXT("Objetivo concluido."), false);
        return;
    }

    if (Marker.Role != EBreachMarker::Search) { return; }
    ABreachRunPlayerState* Progress = Player.GetPlayerState<ABreachRunPlayerState>();
    if (!Progress) { return; }
    if (!Player.SkillLoot.IsEmpty())
    {
        Player.ClientFeedback(TEXT("Escolha o saque anterior com 1, 2 ou 3."),false);
        return;
    }
    const int32 Round = FMath::Max(1, State->Round);
    if (Progress->HasSearched(Round))
    {
        Player.ClientFeedback(TEXT("Você já pesquisou nesta rodada."), false);
        return;
    }
    const int32 RoundSeed = BreachMap::DeriveSeed(SessionSeed, "LootRound", Round);
    const int32 PlayerSeed = BreachMap::DeriveSeed(RoundSeed, "PlayerSearch", Progress->GetPlayerId());
    FRandomStream Loot(BreachMap::DeriveSeed(PlayerSeed, "Loot", Id));
    const bool bLuckyNecklace = Player.HasLuckyNecklace();
    const bool bDouble=Player.HasGameplaySkill(35);
    const bool bLucky=Player.HasGameplaySkill(14) && Loot.FRand()<BreachSkillTuning::Value(TEXT("LuckyChance"),.2f);
    const auto RollItem = [&Loot, bLuckyNecklace, bDouble, bLucky, &Marker, State](const FBreachItem* Previous)
    {
        const EBreachItemKind Excluded = Previous && Previous->Kind != EBreachItemKind::Weapon ?
            Previous->Kind : EBreachItemKind::Empty;
        const EBreachItemKind Kind = BreachItems::DrawSupply(Loot, !bLuckyNecklace && !bDouble && !bLucky,
            Marker.LootBox, Excluded, State->bSurvival);
        if (Kind == EBreachItemKind::Empty) { return FBreachItem(); }
        if (Kind != EBreachItemKind::Weapon) { return FBreachItem::Make(Kind); }
        const double Roll = Loot.FRand();
        const int32 Tier = Roll < .45 ? 0 : Roll < .75 ? 1 : Roll < .93 ? 2 : Roll < .995 ? 3 : 4;
        TArray<int32> Candidates;
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(BreachMatch::Weapons); ++Index)
        {
            const auto& Weapon = BreachMatch::Weapons[Index];
            if (!Weapon.bPreviewOnly && Weapon.RarityTier == Tier &&
                (!Previous || Previous->Kind != EBreachItemKind::Weapon || Previous->Weapon != Index))
            {
                Candidates.Add(Index);
            }
        }
        if (Candidates.IsEmpty())
        {
            return Marker.LootBox == EBreachLootBox::Miscellaneous && Excluded != EBreachItemKind::Medical ?
                FBreachItem::Make(EBreachItemKind::Medical) : FBreachItem();
        }
        const int32 Index = Candidates[Loot.RandRange(0, Candidates.Num() - 1)];
        return FBreachItem::Make(Kind, Index, BreachMatch::Weapons[Index].Capacity);
    };
    const bool bScrap=Marker.LootBox==EBreachLootBox::Miscellaneous && Player.HasGameplaySkill(50) &&
        Loot.FRand()<BreachSkillTuning::Value(TEXT("ScrapperChance"),.2f);
    const FBreachItem Scrap=bScrap ? FBreachItem::Make(State->bSurvival ? EBreachItemKind::RepairKit : EBreachItemKind::Medical) : FBreachItem();
    if (bDouble || bLucky)
    {
        const int32 Options=FMath::Min(3,1+int32(bDouble)+int32(bLucky)+int32(bLuckyNecklace));
        for (int32 I=0; I<Options*5 && Player.SkillLoot.Num()<Options; ++I)
        {
            const auto Item=RollItem(Player.SkillLoot.IsEmpty() ? nullptr : &Player.SkillLoot.Last());
            if (!Item.IsEmpty() && !Player.SkillLoot.ContainsByPredicate([&](const FBreachItem& Existing)
                { return Existing.Kind==Item.Kind && Existing.Weapon==Item.Weapon; })) { Player.SkillLoot.Add(Item); }
        }
        if (!Player.SkillLoot.IsEmpty())
        {
            Player.SkillLootExtra=Scrap;
            Progress->MarkSearch(Round);
            Player.ClientSupplyCycle(Id);
            State->MulticastLootSound(Marker.Position);
            Player.ClientFeedback(TEXT("Escolha um item com o número exibido."),false);
            return;
        }
    }
    UWorld& World = *GetWorld();
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(BreachSearchLoot), false, &Player);
    const FTransform Terminal=BreachSupply::Placement(State->Layout,Marker);
    const FVector Forward=Terminal.GetUnitAxis(EAxis::X);
    const FVector Right=Terminal.GetUnitAxis(EAxis::Y);
    const FVector Delivery=Terminal.GetLocation()+Forward*53.;
    const double LateralOffsets[]={0.,-29.,29.,-52.,52.};
    TArray<ABreachPickup*, TInlineAllocator<2>> Drops;
    const int32 BaseDrops=bLuckyNecklace ? 2 : 1;
    for (int32 Slot = 0; Slot < BaseDrops+int32(bScrap); ++Slot)
    {
        const FBreachItem Item = Slot==BaseDrops ? Scrap : RollItem(Drops.IsEmpty() ? nullptr : &Drops[0]->GetItem());
        if (Item.IsEmpty()) { continue; }
        ABreachPickup* Pickup = nullptr;
        for (int32 Offset=0; Offset<15 && !Pickup; ++Offset)
        {
            const int32 Column=(Offset+(Slot==0 ? 1 : 2))%5;
            const FVector Probe=Delivery+Forward*(29.+(Offset/5)*31.)+Right*LateralOffsets[Column];
            FHitResult Floor;
            if (!World.LineTraceSingleByChannel(Floor, Probe + FVector(0, 0, 120), Probe - FVector(0, 0, 70),
                ECC_Visibility, Query) || Floor.ImpactNormal.Z < 0.7f || Cast<ABreachPickup>(Floor.GetActor()) ||
                FMath::Abs(Floor.ImpactPoint.Z-Terminal.GetLocation().Z)>48.)
            {
                continue;
            }
            const FVector Location = Floor.ImpactPoint + FVector(0, 0, 14);
            if (!World.LineTraceTestByChannel(Delivery+FVector(0,0,26),Location,ECC_Visibility,Query) &&
                !World.OverlapBlockingTestByChannel(Location, FQuat::Identity, ECC_Visibility,
                FCollisionShape::MakeBox(FVector(24, 17, 12)), Query))
            {
                Pickup = ABreachPickup::Place(World, Item, Location);
            }
        }
        if (!Pickup)
        {
            for (ABreachPickup* Drop : Drops) { Drop->Destroy(); }
            Player.ClientFeedback(TEXT("Sem espaço para o saque. Recolha os itens próximos e tente novamente."), false);
            return;
        }
        Drops.Add(Pickup);
    }
    if (Drops.IsEmpty() && Marker.LootBox != EBreachLootBox::Miscellaneous)
    {
        UE_CLOG(!UE_BUILD_SHIPPING, LogTemp, Warning, TEXT("Loot: caixa %d sem conteúdo elegível"), Id);
        Player.ClientFeedback(TEXT("Nenhum item elegível nesta caixa."), false);
        return;
    }
    Progress->MarkSearch(Round);
    Player.ClientSupplyCycle(Id);
    State->MulticastLootSound(Marker.Position);
    const FString Feedback = Drops.IsEmpty() ? FString(TEXT("Compartimento vazio.")) : Drops.Num() > 1 ?
        FString::Printf(TEXT("%d itens encontrados. Mire no saque e pressione E."),Drops.Num()) :
        FString::Printf(TEXT("%s encontrado. Mire no item e pressione E."), Drops[0]->GetItem().Name());
    Player.ClientFeedback(Feedback, false);
}

void ABreachGameMode::TryInteract(ABreachPlayer& Player)
{
    ABreachGameState* State = GetGameState<ABreachGameState>();
    if (!State || !State->bMapReady || Player.GetHealth() <= 0 || !Player.GetController() ||
        State->Mission == EBreachMission::Complete) { return; }
    int32 Door, Marker;
    ABreachPickup* Pickup = nullptr;
    ABreachOperationTarget* Objective = nullptr;
    if (!State->FindInteraction(Player, Door, Marker, Pickup, &Objective)) { return; }
    if (Objective && State->Operation)
    {
        using Kind=EBreachOpTarget;
        if (Objective->Kind==Kind::Power || Objective->Kind==Kind::Server || Objective->Kind==Kind::Generator ||
            Objective->Kind==Kind::Pump || Objective->Kind==Kind::Alarm || Objective->Kind==Kind::Signal)
        {
            if (Player.TimedInteractionEnds>0) { return; }
            Player.TimedDevice=Objective;
            Player.TimedInteractionEnds=GetWorld()->GetTimeSeconds()+
                BreachSkillTuning::Value(TEXT("DeviceSeconds"),.65f)/Player.SkillInteractionSpeed(7);
            Player.ClientFeedback(TEXT("Segure E para operar o dispositivo."),false);
        }
        else { State->Operation->Interact(Player, *Objective); }
        return;
    }
    if (IsValid(Pickup))
    {
        const FBreachItem& Item = Pickup->GetItem();
        if (State->bSurvival && Item.Kind==EBreachItemKind::Keycard && Item.AccessDoor>=0)
        {
            State->AccessCards.AddUnique(Item.AccessDoor);
            Player.ClientFeedback(FString::Printf(TEXT("Cartão %02d registrado para a equipe."),Item.AccessDoor+1),false);
            Pickup->Destroy();
            State->ForceNetUpdate();
            return;
        }
        if (Item.Kind == EBreachItemKind::AmmoCrate)
        {
            Player.BuyAmmoAtCrate();
            return;
        }
        const EBreachItemKind AmmoKind = BreachItems::CanonicalAmmo(Item.Kind);
        const int32 PreviousReserve = Player.GetAmmoReserve(AmmoKind);
        if (Player.StoreItem(Item))
        {
            const FString Feedback = AmmoKind == EBreachItemKind::Empty ?
                FString::Printf(TEXT("%s no inventário."), Item.Name()) :
                FString::Printf(TEXT("+%d %s na reserva."), Player.GetAmmoReserve(AmmoKind) - PreviousReserve, Item.Name());
            Player.ClientFeedback(Feedback, false);
            Pickup->Destroy();
        }
        else
        {
            Player.ClientFeedback(TEXT("Inventário cheio. Descarte um item para liberar espaço."), false);
        }
    }
    else if (Door != INDEX_NONE) { AttemptDoor(Player, Door); }
    else if (Marker != INDEX_NONE)
    {
        if (State->Layout.Markers[Marker].Role!=EBreachMarker::Search) { UseMarker(Player,Marker); return; }
        if (Player.TimedInteractionEnds>0) { return; }
        const float TimeScale=Player.HasGameplaySkill(6) ? 1.f-BreachSkillTuning::Value(TEXT("SearchTime"),.4f) : 1.f;
        Player.TimedSearch=Marker;
        Player.TimedInteractionEnds=GetWorld()->GetTimeSeconds()+FMath::Max(.1f,
            BreachSkillTuning::Value(TEXT("SearchSeconds"),.9f)*TimeScale/Player.SkillInteractionSpeed());
        Player.ClientFeedback(TEXT("Segure E para pesquisar."),false);
    }
}

void ABreachGameMode::RegisterKill(int32 EnemyId)
{
    Spawns.Defeat(EnemyId);
}

void ABreachGameMode::TryRestart()
{
    const ABreachGameState* State = GetGameState<ABreachGameState>();
    if (bRestarting || !State || (State->Mission != EBreachMission::Complete && !ActivePlayers().IsEmpty())) { return; }
    bRestarting = true;
    FString MapOptions;
    if (bLegacyMap)
    {
        int32 NextWorldSeed;
        do { NextWorldSeed = BreachMap::NewSeed(); } while (NextWorldSeed == WorldSeed);
        MapOptions = FString::Printf(TEXT("LegacyMap?WorldSeed=%d"), NextWorldSeed);
    }
    else
    {
        BreachMapV2::FRequest Next = MapRequest;
        do { Next.Seed = BreachMapV2::NewSeed(); } while (Next.Seed == MapRequest.Seed);
        Next.InsertionRoll = 0;
        Next.PreferredAttempt = INDEX_NONE;
        MapOptions = BreachMapV2::Options(Next);
    }
    const FString Travel = FString::Printf(TEXT("%s?%s?SessionSeed=%d?%s%s"), *MatchSetup.Level,
        *MapOptions, BreachMap::NewSeed(), *MatchSetup.Options(), bDebugMap ? TEXT("?BreachDebug") : TEXT(""));
    if (!GetWorld()->ServerTravel(Travel, true)) { bRestarting = false; }
}
