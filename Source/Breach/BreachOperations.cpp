#include "BreachOperations.h"
#include "BreachArchitectureKit.h"
#include "BreachPrototype.h"
#include "BreachMapV2.h"
#include "Components/BoxComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/LocalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "TimerManager.h"

namespace
{
    using K = EBreachOpTarget;
    constexpr float InteractionRadius = 280;
    constexpr float DefenseRadius = 850;
    const UBreachOperationTuning& Tuning() { return *GetDefault<UBreachOperationTuning>(); }
}

ABreachOperationTarget::ABreachOperationTarget()
{
    bReplicates=true; bAlwaysRelevant=true; SetReplicateMovement(true);
    Bounds=CreateDefaultSubobject<UBoxComponent>(TEXT("Alvo"));
    SetRootComponent(Bounds);
    Bounds->SetBoxExtent(FVector(36,34,45));
    Bounds->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Bounds->SetCollisionResponseToAllChannels(ECR_Ignore);
    Bounds->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
    Bounds->SetCanEverAffectNavigation(false);
    Mesh=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Modelo"));
    Mesh->SetupAttachment(Bounds);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetCanEverAffectNavigation(false);
    StatusPanel=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Indicador"));
    StatusPanel->SetupAttachment(Bounds);
    StatusPanel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    StatusPanel->SetCanEverAffectNavigation(false);
    StatusPanel->SetCastShadow(false);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Trim(
        TEXT("/Game/Breach/Environment/Architecture/Modular/SM_IndustrialChamfer.SM_IndustrialChamfer"));
    if (Trim.Succeeded()) { Mesh->SetStaticMesh(Trim.Object); StatusPanel->SetStaticMesh(Trim.Object); }
}

void ABreachOperationTarget::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ABreachOperationTarget,TargetId);
    DOREPLIFETIME(ABreachOperationTarget,Zone);
    DOREPLIFETIME(ABreachOperationTarget,Kind);
    DOREPLIFETIME(ABreachOperationTarget,bResolved);
    DOREPLIFETIME(ABreachOperationTarget,bDamageable);
}

void ABreachOperationTarget::Setup(int32 InId,const FBreachOpPoint& Point)
{
    TargetId=InId; Zone=Point.Zone; Kind=Point.Kind;
    bDamageable=Kind==K::Sabotage || Kind==K::Origin;
    Refresh();
}

void ABreachOperationTarget::Resolve() { bResolved=true; bDamageable=false; Refresh(); ForceNetUpdate(); }
void ABreachOperationTarget::EnableDamage(bool bEnabled) { bDamageable=bEnabled; Refresh(); ForceNetUpdate(); }

void ABreachOperationTarget::Refresh()
{
    const bool bCart=Kind==K::Cart;
    const bool bSmall=Kind==K::Sample || Kind==K::Data || Kind==K::Trial;
    const FVector Extent=bCart ? FVector(54,37,43) : bSmall ? FVector(36,25,27) : FVector(36,34,45);
    Bounds->SetBoxExtent(Extent);
    Bounds->SetCollisionResponseToChannel(ECC_WorldStatic,bCart || Kind==K::Robot ? ECR_Block : ECR_Ignore);
    Bounds->SetCollisionResponseToChannel(ECC_WorldDynamic,bCart || Kind==K::Robot ? ECR_Block : ECR_Ignore);
    const bool bRemove=bResolved && (bSmall || Kind==K::Evidence);
    Bounds->SetCollisionResponseToChannel(ECC_Visibility,bResolved ? ECR_Ignore : ECR_Block);
    if (GetNetMode()==NM_DedicatedServer) { return; }
    const TCHAR* Asset = bCart || Kind==K::Evidence
        ? TEXT("/Game/Breach/Environment/Interactive/Searchable/Prop_Crate_Large.Prop_Crate_Large")
        : Kind==K::Robot || Kind==K::Server || Kind==K::Signal || Kind==K::Alarm
        ? TEXT("/Game/Breach/Environment/Props/Electronic/Prop_Computer.Prop_Computer")
        : Kind==K::Power || Kind==K::Control || Kind==K::Generator || Kind==K::Pump
        ? TEXT("/Game/Breach/Environment/Props/Electronic/Prop_AccessPoint.Prop_AccessPoint")
        : Kind==K::Sample || Kind==K::Origin
        ? TEXT("/Game/Breach/Environment/Props/Medical/Prop_HealthPack_Tube.Prop_HealthPack_Tube")
        : Kind==K::Cover
        ? TEXT("/Game/Breach/Environment/Props/Storage/Prop_Locker.Prop_Locker") : nullptr;
    UStaticMesh* Model = Asset ? LoadObject<UStaticMesh>(nullptr,Asset,nullptr,LOAD_NoWarn) : nullptr;
    UStaticMesh* Trim = StatusPanel->GetStaticMesh();
    Mesh->SetStaticMesh(Model ? Model : Trim);
    Mesh->SetVisibility(!bRemove);
    if (Mesh->GetStaticMesh())
    {
        const auto ModelBounds=Mesh->GetStaticMesh()->GetBounds();
        const FVector Scale=Extent/ModelBounds.BoxExtent.ComponentMax(FVector(1)) *
            (bResolved && Kind==K::Sabotage ? .48 : 1.0);
        Mesh->SetRelativeScale3D(Scale);
        Mesh->SetRelativeLocation(-ModelBounds.Origin*Scale);
    }
    StatusPanel->SetVisibility(!bRemove && !(bResolved && Kind==K::Sabotage));
    StatusPanel->SetRelativeLocation(FVector(0,-Extent.Y-1,Extent.Z*.35));
    StatusPanel->SetRelativeScale3D(FVector(Extent.X*.010,.026,.056));
    if (auto* Lamp=LoadObject<UMaterialInterface>(nullptr,BreachArchitectureKit::Lamp,nullptr,LOAD_NoWarn))
    {
        if (auto* Signal=StatusPanel->CreateDynamicMaterialInstance(0,Lamp))
        {
            const FLinearColor Color=bResolved ? FLinearColor(.12f,.36f,.18f) :
                Kind==K::Hazard || bDamageable ? FLinearColor(.65f,.12f,.025f) : FLinearColor(.78f,.50f,.10f);
            Signal->SetVectorParameterValue(TEXT("Color"),Color);
        }
    }
    if (!Model)
    {
        Mesh->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,BreachArchitectureKit::Alloy,nullptr,LOAD_NoWarn));
    }
    else { Mesh->EmptyOverrideMaterials(); }
}

FString ABreachOperationTarget::Prompt() const
{
    return bDamageable ? FString::Printf(TEXT("Destrua · %s"),BreachOperations::TargetLabel(Kind)) :
        FString::Printf(TEXT("E  %s"),BreachOperations::TargetLabel(Kind));
}

ABreachOperation::ABreachOperation()
{
    bReplicates=true;
    bAlwaysRelevant=true;
    PrimaryActorTick.bCanEverTick=true;
}

void ABreachOperation::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!HasAuthority() && !bLightingReady)
    {
        const auto* Session=GetWorld()->GetGameState<ABreachGameState>();
        if (Id && Session && Session->bMapReady) { ApplyLighting(); }
    }
}

void ABreachOperation::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ABreachOperation,Id); DOREPLIFETIME(ABreachOperation,RunId);
    DOREPLIFETIME(ABreachOperation,Revision); DOREPLIFETIME(ABreachOperation,Phase);
    DOREPLIFETIME(ABreachOperation,Objective); DOREPLIFETIME(ABreachOperation,Alert);
    DOREPLIFETIME(ABreachOperation,bHasPin); DOREPLIFETIME(ABreachOperation,Pin);
    DOREPLIFETIME(ABreachOperation,PublicDeadline);
    DOREPLIFETIME(ABreachOperation,bFinished); DOREPLIFETIME(ABreachOperation,bWon);
    DOREPLIFETIME(ABreachOperation,bBlackout); DOREPLIFETIME(ABreachOperation,EnergizedZones);
    DOREPLIFETIME(ABreachOperation,EventKind);
}

bool ABreachOperation::Initialize(ABreachGameMode& InMode,int32 InId,int32 Hydraulic,
    const FString& ApprovedHash,FString& Error)
{
    Mode=&InMode; State=Mode->GetGameState<ABreachGameState>(); Id=InId; Policy=Hydraulic;
    if (!State || !BreachOperations::Plan(State->Layout,Id,Policy,PlanData,Error)) { return false; }
    if (Id==11 && Mode->GetMatchSetup().Difficulty.Population==0)
    { Error=TEXT("O ensaio de armamento exige população de infectados maior que zero."); return false; }
    if (!ApprovedHash.IsEmpty() && ApprovedHash!=PlanData.Hash)
    { Error=TEXT("Plano da operação diverge do briefing."); return false; }
    RunId=FGuid::NewGuid();
    for (int32 I=0;I<PlanData.Points.Num();++I)
    {
        const K Kind=PlanData.Points[I].Kind;
        if (Kind==K::Exit || Kind==K::Hazard || Kind==K::Data) { continue; }
        if (!SpawnPoint(I)) { Error=TEXT("Falha ao criar um objetivo da operação."); return false; }
    }
    UE_LOG(LogTemp,Display,TEXT("Run=%s MIS=%d Layout=%s Plano=%s"),*RunId.ToString(),Id,
        *State->Layout.LayoutHash,*PlanData.Hash);
    RefreshStatus();
    return true;
}

ABreachOperationTarget* ABreachOperation::SpawnPoint(int32 Index)
{
    if (!PlanData.Points.IsValidIndex(Index)) { return nullptr; }
    if (auto* Existing=Targets.Find(Index)) { return Existing->Get(); }
    const auto& Point=PlanData.Points[Index];
    // Keep the escort box clear of the floor while sweeping it horizontally.
    const FVector SpawnLocation=Point.Position+(Point.Kind==K::Robot ? FVector(0,0,4) : FVector::ZeroVector);
    auto* Target=GetWorld()->SpawnActorDeferred<ABreachOperationTarget>(ABreachOperationTarget::StaticClass(),
        FTransform(SpawnLocation),this,nullptr,ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if (!Target) { return nullptr; }
    Target->Setup(Index,Point);
    Target->FinishSpawning(FTransform(SpawnLocation));
    Targets.Add(Index,Target);
    if (Point.Kind==K::Sabotage || Point.Kind==K::Origin) { Durability.Add(Index,Tuning().DeviceHealth); }
    return Target;
}

ABreachOperationTarget* ABreachOperation::Find(K Kind) const
{
    for (int32 I=0;I<PlanData.Points.Num();++I)
    {
        if (const auto* Found=Targets.Find(I); Found && (*Found)->Kind==Kind && !(*Found)->bResolved)
        { return Found->Get(); }
    }
    return nullptr;
}

void ABreachOperation::Update(const FString& Text,ABreachOperationTarget* Point)
{
    const FVector NewPin=Point ? Point->GetActorLocation() : FVector::ZeroVector;
    if (Revision && Objective==Text && bHasPin==(Point!=nullptr) && Pin.Equals(NewPin,5)) { return; }
    Objective=Text; bHasPin=Point!=nullptr; Pin=NewPin; ++Revision;
    UE_LOG(LogTemp,Display,TEXT("Run=%s MIS=%d Rev=%d Phase=%d t=%.2f Objetivo=%s"),
        *RunId.ToString(),Id,Revision,Phase,GetWorld()->GetTimeSeconds(),*Objective);
    ForceNetUpdate();
}

bool ABreachOperation::ContainsInZone(int32 Zone,const FVector& Position) const
{
    if (!State->Layout.Chunks.IsValidIndex(Zone)) { return false; }
    const auto& Outline=State->Layout.Chunks[Zone].Outline;
    bool bInside=false;
    for (int32 I=0; I<Outline.Num(); ++I)
    {
        const auto A=Outline[I], B=Outline[(I+1)%Outline.Num()];
        if ((A.Y>Position.Y)!=(B.Y>Position.Y) && Position.X < A.X+(B.X-A.X)*(Position.Y-A.Y)/(B.Y-A.Y))
        { bInside=!bInside; }
    }
    return bInside;
}

int32 ABreachOperation::HostilesIn(int32 Zone) const
{
    int32 Alive=0;
    for (TActorIterator<ABreachInfected> It(GetWorld()); It; ++It)
    { if (Zone==INDEX_NONE || ContainsInZone(Zone,It->GetActorLocation())) { ++Alive; } }
    return Alive;
}

bool ABreachOperation::CheckPhysicalPlan(FString& Error)
{
    const auto* Nav=FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
    if (!Nav) { Error=TEXT("navegação indisponível"); return false; }
    FCollisionQueryParams Query(SCENE_QUERY_STAT(BreachOperationPlan),false);
    for (const auto& Pair : Targets) { Query.AddIgnoredActor(Pair.Value.Get()); }
    for (const auto& Point : PlanData.Points)
    {
        FHitResult Floor;
        FNavLocation Projected;
        const FVector Below=Point.Position-FVector(0,0,45);
        if (!GetWorld()->LineTraceSingleByChannel(Floor,Below+FVector(0,0,60),Below-FVector(0,0,45),
                ECC_Visibility,Query) || Floor.GetActor()!=State || Floor.ImpactNormal.Z<.7 ||
            !Nav->ProjectPointToNavigation(Floor.ImpactPoint,Projected,FVector(110,110,110)) ||
            !ContainsInZone(Point.Zone,Projected.Location))
        {
            Error=FString::Printf(TEXT("alvo %s no setor %d sem piso navegável"),BreachOperations::TargetLabel(Point.Kind),Point.Zone);
            return false;
        }
    }
    return CheckMobileRoute(Error);
}

bool ABreachOperation::CheckMobileRoute(FString& Error)
{
    if (Id!=2 && Id!=8) { return true; }
    RobotWaypoints.Reset();
    RobotDoorAtWaypoint.Reset();
    const auto& Map=State->Layout;
    const auto* Destination=PlanData.Points.FindByPredicate([](const FBreachOpPoint& Point){return Point.Kind==K::Exit;});
    if (!Destination || PlanData.Points.IsEmpty()) { return false; }
    auto Origin=PlanData.Points[0].Position;
    int32 Zone=PlanData.Points[0].Zone;
    const double Radius=Id==8 ? 66 : 51;
    const auto Shape=FCollisionShape::MakeCapsule(Radius,86);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(BreachMobileRoute),false);
    for (int32 Door : PlanData.MobileDoors) { State->IgnoreDoorForRoute(Door,Query); }
    for (TActorIterator<APawn> It(GetWorld()); It; ++It) { Query.AddIgnoredActor(*It); }
    for (const auto& Pair : Targets) { Query.AddIgnoredActor(Pair.Value.Get()); }
    const auto Clear=[&](FVector A,FVector B)
    {
        A.Z=B.Z=92;
        return !GetWorld()->SweepTestByChannel(A,B,FQuat::Identity,ECC_Pawn,Shape,Query);
    };
    const auto WalkWithin=[&](int32 ChunkId,FVector A,FVector B)
    {
        const auto InsideSegment=[&](const FVector& From,const FVector& To)
        {
            const int32 Steps=FMath::Max(1,FMath::CeilToInt32(FVector::Dist2D(From,To)/70));
            for (int32 Step=0;Step<=Steps;++Step)
            { if (!ContainsInZone(ChunkId,FMath::Lerp(From,To,double(Step)/Steps))) { return false; } }
            return Clear(From,To);
        };
        if (InsideSegment(A,B)) { RobotWaypoints.Add(B); return true; }
        const auto& Chunk=Map.Chunks[ChunkId];
        TArray<FVector> Nodes{A,B,FVector(Chunk.Interior,92)};
        FBox2D Bounds(ForceInit);
        for (const auto& Vertex : Chunk.Outline) { Bounds+=Vertex; }
        for (int32 Y=1;Y<9;++Y)
        {
            for (int32 X=1;X<9;++X)
            {
                const FVector Point(Bounds.Min+Bounds.GetSize()*FVector2D(X/9.,Y/9.),92);
                if (ContainsInZone(ChunkId,Point) &&
                    !GetWorld()->OverlapBlockingTestByChannel(Point,FQuat::Identity,ECC_Pawn,Shape,Query))
                { Nodes.Add(Point); }
            }
        }
        TArray<int32> Queue{0};
        TArray<int32> Parent;
        Parent.Init(INDEX_NONE,Nodes.Num());
        TBitArray<> Visited(false,Nodes.Num()); Visited[0]=true;
        for (int32 I=0;I<Queue.Num();++I)
        {
            for (int32 Next=1;Next<Nodes.Num();++Next)
            {
                if (Visited[Next]||!InsideSegment(Nodes[Queue[I]],Nodes[Next])) { continue; }
                Parent[Next]=Queue[I];
                if (Next==1)
                {
                    TArray<int32> Chain;
                    for (int32 At=1;At!=0;At=Parent[At]) { Chain.Add(At); }
                    for (int32 Step=Chain.Num()-1;Step>=0;--Step) { RobotWaypoints.Add(Nodes[Chain[Step]]); }
                    return true;
                }
                Visited[Next]=true; Queue.Add(Next);
            }
        }
        return false;
    };
    for (int32 Door : PlanData.MobileDoors)
    {
        const auto& Edge=Map.Connections[Door];
        const FVector Normal(-Edge.Tangent.Y,Edge.Tangent.X,0);
        FVector Near(Edge.Opening,92), Far=Near-Normal*115;
        Near+=Normal*115;
        if (!ContainsInZone(Zone,Near)) { Swap(Near,Far); }
        const int32 Other=Edge.A==Zone?Edge.B:Edge.A;
        if (!ContainsInZone(Other,Far)||!WalkWithin(Zone,Origin,Near)||!Clear(Near,Far))
        {
            Error=FString::Printf(TEXT("a carga não atravessa o acesso %d partindo do setor %d"),Door,Zone);
            return false;
        }
        RobotDoorAtWaypoint.Add(RobotWaypoints.Num(),Door);
        RobotWaypoints.Add(Far);
        Origin=Far; Zone=Other;
    }
    if (Zone!=Destination->Zone||!WalkWithin(Zone,Origin,Destination->Position))
    { Error=TEXT("a carga não alcança o volume de entrega"); return false; }
    return true;
}

void ABreachOperation::LogDoorBudget() const
{
    TSet<int32> Purchases;
    TArray<int32> Route;
    int32 Zone=0, Samples=0;
    for (const auto& Point : PlanData.Points)
    {
        if (Point.Kind==K::Hazard || (Point.Kind==K::Sample && ++Samples>PlanData.Required)) { continue; }
        if (BreachOperations::Route(State->Layout,Zone,Point.Zone,0,{},Route))
        { for (int32 Door : Route) { Purchases.Add(Door); } Zone=Point.Zone; }
    }
    for (int32 Door : PlanData.MobileDoors) { Purchases.Add(Door); }
    if (Id==13) { for (int32 Door=0;Door<State->Doors.Num();++Door) { Purchases.Add(Door); } }
    int32 Cost=0, Price=State->DoorPrice;
    int32 FirstGap=INDEX_NONE, FirstGapWithAmmo=INDEX_NONE;
    const int32 Refill=State->DoorPrice>0 ? 45 : 0;
    for (int32 I=0;I<Purchases.Num() && Price>0;++I)
    {
        Cost+=Price;
        if (FirstGap==INDEX_NONE && Cost>State->Coins) { FirstGap=I+1; }
        if (FirstGapWithAmmo==INDEX_NONE && Cost>State->Coins-Refill) { FirstGapWithAmmo=I+1; }
        Price=FMath::Min(100,Price+10);
    }
    const int32 Deficit=FMath::Max(0,Cost-State->Coins);
    UE_LOG(LogTemp,Display,TEXT("Run=%s MIS=%d rota de referência: acessos=%d custo=%d saldo=%d défice=%d fonte=hordas/combate"),
        *RunId.ToString(),Id,Purchases.Num(),Cost,State->Coins,Deficit);
    UE_LOG(LogTemp,Display,TEXT("Run=%s primeira compra dependente de combate: normal=%d com reposição integral=%d (-1: sem défice)"),
        *RunId.ToString(),FirstGap,FirstGapWithAmmo);
}

bool ABreachOperation::CoverLaneOccupied() const
{
    for (const auto& Edge : State->Layout.Connections)
    {
        if (Edge.A!=PlanData.Arena && Edge.B!=PlanData.Arena) { continue; }
        const FVector Entrance(Edge.Opening,0);
        const FVector Center(State->Layout.Chunks[PlanData.Arena].Interior,0);
        for (TActorIterator<ABreachInfected> It(GetWorld()); It; ++It)
        {
            const FVector Position(It->GetActorLocation().X,It->GetActorLocation().Y,0);
            if (FMath::PointDistToSegmentSquared(Position,Entrance,Center)<FMath::Square(260.)) { return true; }
        }
    }
    return false;
}

void ABreachOperation::RefreshStatus()
{
    if (bFinished) { return; }
    if (bExtract)
    {
        Update(Id==10 ? TEXT("Escape antes do colapso") : TEXT("Extraia pelo terminal"),Find(K::Exit));
        return;
    }
    const auto Count=[&](const TCHAR* Verb)
    { Update(FString::Printf(TEXT("%s · %d/%d"),Verb,Completed.Num(),PlanData.Required)); };
    switch(Id)
    {
        case 1: Count(TEXT("Recupere as amostras")); break;
        case 2: Update(Phase==0 ? TEXT("Restaure a alimentação do robô") :
            Phase==1 ? TEXT("Inicie o protocolo de retorno") :
            bRobotStopped ? TEXT("Elimine a ameaça e reative o robô") : TEXT("Escolte o robô até a saída"),
            Find(Phase==0 ? K::Power : K::Robot)); break;
        case 3: Update(Phase ? TEXT("Elimine o chefe na arena") : TEXT("Localize a arena do chefe"),Find(K::Control)); break;
        case 4: Count(TEXT("Destrua o equipamento")); break;
        case 5: Update(Phase==0 ? TEXT("Reúna a equipe e ative o alarme") :
            Phase==1 ? FString::Printf(TEXT("Defenda as entradas · %d seladas"),SealedDoors.Num()) :
            FString::Printf(TEXT("Elimine invasores internos · %d"),HostilesIn(PlanData.Arena)),Find(K::Alarm)); break;
        case 6: Update(Phase==0 ? TEXT("Inicie o download") : Phase==1 ?
            FString::Printf(TEXT("Defenda o servidor · %d%%"),FMath::Clamp(FMath::FloorToInt32(100*Timer/
                FMath::Max(1.f,Tuning().DefenseSeconds)),0,100)) : TEXT("Retire a unidade de dados"),
            Find(Phase==2 ? K::Data : K::Server)); break;
        case 7: Update(Phase==0 ? TEXT("Acione o transmissor") : Phase==1 ? TEXT("Sobreviva até a revelação do resgate") :
            TEXT("Destino revelado · Aguarde a chegada"),Find(Phase==2 ? K::Exit : K::Signal)); break;
        case 8: Update(Carrier.IsValid() ? TEXT("Leve o carrinho à saída · só arma secundária") :
            TEXT("Assuma o carrinho para transportar a carga"),Find(Carrier.IsValid()?K::Exit:K::Cart)); break;
        case 9: Update(Phase==0 ? TEXT("Assuma a defesa do túnel") :
            FString::Printf(TEXT("Proteja o túnel · comboio %d%%"),FMath::Clamp(FMath::FloorToInt32(100*Timer/
                FMath::Max(1.f,Tuning().DefenseSeconds)),0,100)),Find(K::Cover)); break;
        case 11: Update(FString::Printf(TEXT("Use armas experimentais · %d/%d eliminações"),
            TrialCount,FMath::Max(1,Tuning().TrialKills)),Find(K::Trial)); break;
        case 12:
            if (Phase==0) { Count(TEXT("Investigue os pontos de entrada")); }
            else { Update(TEXT("Destrua a origem identificada"),Find(K::Origin)); } break;
        case 13:
            if (Phase==0)
            {
                const int32 Open=State->Doors.FilterByPredicate([](EBreachDoorState Door){return Door==EBreachDoorState::Open;}).Num();
                Update(FString::Printf(TEXT("Abra todos os acessos · %d/%d"),Open,State->Doors.Num()),Find(K::Control));
            }
            else { Update(FString::Printf(TEXT("Erradique os remanescentes · %d"),HostilesIn(INDEX_NONE))); } break;
        case 14: Count(TEXT("Reative os geradores")); break;
        case 15: Count(TEXT("Religue as bombas")); break;
        default: Update(TEXT("Localize a saída")); break;
    }
}

void ABreachOperation::Extract()
{
    if (bExtract || bFinished) { return; }
    for (int32 I=0;I<PlanData.Points.Num();++I)
    {
        if (PlanData.Points[I].Kind==K::Exit && SpawnPoint(I))
        { bExtract=true; ++Phase; RefreshStatus(); return; }
    }
    Finish(false,TEXT("Extração indisponível · erro técnico"));
}

void ABreachOperation::Finish(bool bSuccess,const TCHAR* Reason)
{
    if (bFinished) { return; }
    bFinished=true; bWon=bSuccess; bStoppedSpawns=true; PublicDeadline=0;
    ReleaseCart();
    for (int32 Door : EventDoors) { State->SetDoor(Door,EBreachDoorState::Open); }
    EventDoors.Reset(); EventUntil=0; EventKind=0; Alert.Reset(); bBlackout=false; ApplyLighting();
    State->Mission=EBreachMission::Complete;
    State->ForceNetUpdate(); Update(Reason);
}

bool ABreachOperation::DoorBlocked(int32 Door) const { return SealedDoors.Contains(Door)||EventDoors.Contains(Door); }

bool ABreachOperation::DoorwayClear(int32 Door) const
{
    if (!State->Doors.IsValidIndex(Door) || State->Doors[Door]==EBreachDoorState::Opening) { return false; }
    const auto& Edge=State->Layout.Connections[Door];
    const FVector DoorPosition(Edge.Opening,45);
    for (TActorIterator<APawn> It(GetWorld()); It; ++It)
    { if (FVector::Dist2D(It->GetActorLocation(),DoorPosition)<Edge.Size.X*.5+90) { return false; } }
    for (const auto& Pair : Targets)
    {
        if ((Pair.Value->Kind==K::Robot || Pair.Value->Kind==K::Cart) &&
            FVector::Dist2D(Pair.Value->GetActorLocation(),DoorPosition)<Edge.Size.X*.5+90) { return false; }
    }
    return true;
}

bool ABreachOperation::CloseDoor(int32 Door)
{
    if (!DoorwayClear(Door)) { return false; }
    State->SetDoor(Door,EBreachDoorState::Locked);
    return true;
}

bool ABreachOperation::SealPerimeter(FString& Error)
{
    TSet<int32> Closed;
    for (int32 Door : PlanData.PerimeterDoors)
    {
        if (!DoorwayClear(Door)) { Error=TEXT("Desobstrua os batentes externos."); return false; }
        Closed.Add(Door);
    }
    TArray<int32> Path;
    TSet<int32> Reachable;
    for (const auto& Chunk : State->Layout.Chunks)
    {
        if (BreachOperations::Route(State->Layout,0,Chunk.Id,0,Closed,Path)) { Reachable.Add(Chunk.Id); }
    }
    for (TActorIterator<APawn> It(GetWorld()); It; ++It)
    {
        const auto* Player=Cast<ABreachPlayer>(*It);
        if (Player && Player->GetHealth()<=0) { continue; }
        if (!Player && !It->IsA<ABreachInfected>()) { continue; }
        if (!State->Layout.Chunks.ContainsByPredicate([&](const FBreachChunk& Chunk)
            { return Reachable.Contains(Chunk.Id) && ContainsInZone(Chunk.Id,It->GetActorLocation()); }))
        {
            Error=TEXT("Retire os operadores e elimine os infectados do lado externo antes de selar.");
            return false;
        }
    }
    for (int32 Door : Closed)
    {
        State->SetDoor(Door,EBreachDoorState::Locked);
        SealedDoors.Add(Door);
    }
    return true;
}

bool ABreachOperation::Carrying(const ABreachPlayer& Player) const { return Carrier.Get()==&Player; }
ABreachOperationTarget* ABreachOperation::EscortRobot() const
{
    return Id==2 && Phase==2 && !bRobotStopped && !bFinished && !bExtract ? Find(K::Robot) : nullptr;
}

void ABreachOperation::RobotStruck(const ABreachOperationTarget& Target)
{
    if (HasAuthority() && EscortRobot()==&Target)
    {
        bRobotStopped=true;
        Alert=TEXT("Impacto confirmado · robô em proteção");
        RefreshStatus();
    }
}

void ABreachOperation::ReleaseCart()
{
    if (ABreachPlayer* Previous=Carrier.Get()) { Previous->SetOperationCarry(false); }
    Carrier.Reset();
}

void ABreachOperation::Interact(ABreachPlayer& Player,ABreachOperationTarget& Target)
{
    if (!HasAuthority()||bFinished||!bStarted||Player.GetHealth()<=0||Target.bResolved||
        Target.GetOwner()!=this||FVector::DistSquared(Player.GetActorLocation(),Target.GetActorLocation())>
        FMath::Square(InteractionRadius+40)||
        (!State->Zones[Target.Zone].bAccessible && Target.Kind!=K::Cart && Target.Kind!=K::Robot)) { return; }
    const auto Reject=[&](const TCHAR* Message){ Player.ClientFeedback(Message,false); };
    if (Target.Kind==K::Exit)
    {
        if (!bExtract) { Reject(TEXT("A retirada ainda não está disponível.")); return; }
        if (Id==10 && GetWorld()->GetTimeSeconds()>PublicDeadline)
        { Finish(false,TEXT("Instalação perdida · prazo expirado")); return; }
        Finish(true,TEXT("Extração concluída"));
        return;
    }
    const int32 PhaseBefore=Phase;
    const bool bRobotWasStopped=bRobotStopped;
    switch(Target.Kind)
    {
        case K::Sample:
            Completed.Add(Target.TargetId); Target.Resolve();
            if (Completed.Num()>=PlanData.Required) { Extract(); }
            break;
        case K::Power:
            if (Phase==0) { Phase=1; Target.Resolve(); }
            break;
        case K::Robot:
            if (Phase==0) { Reject(TEXT("Alimentação desligada.")); return; }
            if (bRobotStopped)
            {
                for (TActorIterator<ABreachInfected> It(GetWorld()); It; ++It)
                {
                    if (FVector::DistSquared2D(It->GetActorLocation(),Target.GetActorLocation())<FMath::Square(180.))
                    { Reject(TEXT("Elimine o infectado junto ao robô.")); return; }
                }
            }
            if (Phase==1 || bRobotStopped) { Phase=2; bRobotStopped=false; Alert.Reset(); }
            break;
        case K::Sabotage: case K::Origin:
            Reject(TEXT("Use a arma para destruir o alvo.")); return;
        case K::Alarm:
            if (Phase) { Reject(TEXT("Alarme já ativo.")); return; }
            {
                int32 OpenEntries=0;
                for (int32 I=0; I<State->Layout.Connections.Num(); ++I)
                {
                    const auto& Edge=State->Layout.Connections[I];
                    OpenEntries+=(Edge.A==PlanData.Arena || Edge.B==PlanData.Arena) &&
                        State->Doors[I]==EBreachDoorState::Open;
                }
                if (OpenEntries<2) { Reject(TEXT("Abra duas entradas de emergência antes de acionar o alarme.")); return; }
            }
            for (const auto* Operator : Mode->ActivePlayers())
            {
                if (!ContainsInZone(PlanData.Arena,Operator->GetActorLocation()))
                { Reject(TEXT("Reúna os operadores vivos na sala antes do alarme.")); return; }
            }
            Phase=1; Timer=0; PublicDeadline=GetWorld()->GetTimeSeconds()+FMath::Max(1.f,Tuning().SealSeconds);
            Target.Resolve(); break;
        case K::Server:
            if (Phase) { Reject(TEXT("Transferência já iniciada.")); return; }
            Phase=1; Timer=0; break;
        case K::Data:
            if (Phase!=2 || Id!=6) { return; }
            Target.Resolve(); Extract(); break;
        case K::Signal:
            if (Phase) { return; }
            Phase=1; Timer=0;
            PublicDeadline=GetWorld()->GetTimeSeconds()+FMath::Max(2.f,Tuning().RescueSeconds);
            Target.Resolve(); break;
        case K::Cart:
            if (Carrier.Get()==&Player) { ReleaseCart(); break; }
            if (Carrier.IsValid()) { Reject(TEXT("Outro operador já assumiu o carrinho.")); return; }
            Carrier=&Player; LastCarrierPosition=Player.GetActorLocation(); Player.SetOperationCarry(true); break;
        case K::Cover:
            if (!Phase) { Phase=1; Timer=0; }
            break;
        case K::Trial:
        {
            const int32 Index=BreachMatch::Find(BreachMatch::Weapons,TEXT("EX02"));
            const auto* Weapon=BreachMatch::WeaponAt(Index);
            if (!Weapon || !Player.StoreItem(FBreachItem::Make(EBreachItemKind::Weapon,Index,Weapon->Capacity)))
            { Reject(TEXT("Libere espaço para a arma experimental.")); return; }
            Player.StoreItem(FBreachItem::Make(BreachItems::AmmoForWeapon(Index)));
            Target.Resolve(); break;
        }
        case K::Evidence:
            if (Phase) { return; }
            Completed.Add(Target.TargetId);
            if (Completed.Num()==PlanData.Required)
            {
                Phase=1;
                for (const auto& Item : Targets)
                { if (Item.Value->Kind==K::Evidence) { Item.Value->Resolve(); } }
                FBreachOpPoint Revealed=PlanData.Points[PlanData.Secret]; Revealed.Kind=K::Origin;
                const int32 OriginIndex=PlanData.Points.Add(Revealed);
                if (!SpawnPoint(OriginIndex)) { Finish(false,TEXT("Falha técnica ao revelar a origem")); }
            }
            else { Target.Resolve(); }
            break;
        case K::Control:
            if (Id!=13 || Phase) { return; }
            if (State->Doors.ContainsByPredicate([](EBreachDoorState Door){return Door!=EBreachDoorState::Open;}))
            { Reject(TEXT("Abra todas as portas antes de selar o perímetro.")); return; }
            {
                FString Error;
                if (!SealPerimeter(Error)) { Reject(*Error); return; }
            }
            bStoppedSpawns=true; Phase=1; Target.Resolve();
            Mode->Hordes={};
            State->RoundState=EBreachRoundState::Disabled;
            Alert=SealedDoors.IsEmpty() ? TEXT("Entrada de infectados interrompida · sem acesso externo isolável") :
                FString::Printf(TEXT("%d acessos externos selados · entrada interrompida"),SealedDoors.Num());
            break;
        case K::Generator: case K::Pump:
            Completed.Add(Target.TargetId);
            if (Target.Kind==K::Generator)
            {
                EnergizedZones.AddUnique(Target.Zone);
                for (const auto& Edge : State->Layout.Connections)
                {
                    if (Edge.A==Target.Zone) { EnergizedZones.AddUnique(Edge.B); }
                    else if (Edge.B==Target.Zone) { EnergizedZones.AddUnique(Edge.A); }
                }
                ApplyLighting();
            }
            Target.Resolve();
            if (Completed.Num()>=PlanData.Required)
            {
                if (Id==14)
                {
                    for (int32 Zone=0;Zone<State->Zones.Num();++Zone) { EnergizedZones.AddUnique(Zone); }
                    ApplyLighting();
                }
                if (Id==15 && Policy==1) { Finish(true,TEXT("Sistema hidráulico restabelecido")); }
                else { Extract(); }
            }
            break;
        default: return;
    }
    if (Target.bResolved || (Target.Kind!=K::Cart && (Phase!=PhaseBefore || bRobotWasStopped!=bRobotStopped)))
    {
        if (auto* Profile=Player.GetPlayerState<ABreachRunPlayerState>())
        {
            Profile->RecordMissionDevice(Target.TargetId);
        }
    }
    UE_LOG(LogTemp,Display,TEXT("Run=%s MIS=%d Rev=%d alvo=%d jogador=%d t=%.2f"),
        *RunId.ToString(),Id,Revision,Target.TargetId,
        Player.GetPlayerState() ? Player.GetPlayerState()->GetPlayerId() : INDEX_NONE,GetWorld()->GetTimeSeconds());
    RefreshStatus();
    ForceNetUpdate();
}

bool ABreachOperation::Shoot(ABreachOperationTarget& Target,float Damage)
{
    if (!HasAuthority()||!bStarted||bFinished||!Target.bDamageable||Target.bResolved||Damage<=0||
        Target.GetOwner()!=this) { return false; }
    auto* HP=Durability.Find(Target.TargetId);
    if (!HP) { return false; }
    *HP-=Damage;
    if (*HP<=0)
    {
        Target.Resolve(); Completed.Add(Target.TargetId);
        BurstAt(Target.GetActorLocation());
        State->MulticastLootSound(Target.GetActorLocation());
        Alert=TEXT("Equipamento destruído");
        if (Id==12 || Completed.Num()>=PlanData.Required) { Extract(); }
        RefreshStatus();
    }
    return true;
}

void ABreachOperation::EnemyKilled(const ABreachInfected& Enemy,const ABreachPlayer* Killer,int32 WeaponIndex)
{
    if (!HasAuthority()||!bStarted||bFinished||bExtract) { return; }
    if (Id==3 && Boss.Get()==&Enemy) { Extract(); return; }
    if (Id==11 && Killer)
    {
        const auto* Weapon=BreachMatch::WeaponAt(WeaponIndex);
        if (Weapon && FStringView(Weapon->Id).StartsWith(TEXT("EX")))
        {
            if (++TrialCount>=FMath::Max(1,Tuning().TrialKills)) { Extract(); }
            RefreshStatus();
        }
    }
}

void ABreachOperation::EnemyLost(const ABreachInfected& Enemy)
{
    if (!bFinished && ((Id==3 && Phase==1 && !bExtract && Boss.Get()==&Enemy) ||
        (Id==13 && Phase==1)))
    {
        Finish(false,TEXT("Operação interrompida · infectado obrigatório removido sem eliminação"));
    }
}

bool ABreachOperation::TriggerEvent(int32 Kind)
{
    if (!HasAuthority()||!bStarted||bFinished||bExtract||EventUntil>0||Id==5||Id==10||Id==13||
        !FMath::IsWithinInclusive(Kind,1,6)) { return false; }
    if (Kind==2)
    {
        for (int32 Door=0;Door<State->Doors.Num();++Door)
        {
            if (State->Doors[Door]==EBreachDoorState::Open && CloseDoor(Door)) { EventDoors.Add(Door); break; }
        }
        if (EventDoors.IsEmpty()) { return false; }
    }
    EventKind=Kind;
    EventUntil=GetWorld()->GetTimeSeconds()+FMath::Max(1.f,Tuning().EventSeconds);
    static const TCHAR* Alerts[]={TEXT("Apagão temporário"),TEXT("Isolamento temporário"),
        TEXT("Interferência de rádio"),TEXT("Gás no setor"),TEXT("Alarme falso"),TEXT("Névoa temporária")};
    Alert=Alerts[Kind-1];
    bBlackout=Kind==1;
    ApplyLighting(); ForceNetUpdate();
    return true;
}

void ABreachOperation::ApplyLighting()
{
    auto* Session=GetWorld()->GetGameState<ABreachGameState>();
    if (!Session || !Session->bMapReady || GetNetMode()==NM_DedicatedServer) { return; }
    bLightingReady=true;
    if (EventKind==4 || EventKind==6)
    {
        if (!EventFog)
        {
            EventFog=NewObject<UExponentialHeightFogComponent>(this);
            EventFog->RegisterComponent();
        }
        EventFog->SetFogDensity(EventKind==4 ? .018f : .024f);
        EventFog->SetFogInscatteringColor(EventKind==4 ? FLinearColor(.24f,.27f,.12f) :
            FLinearColor(.24f,.27f,.30f));
        EventFog->SetVisibility(true);
    }
    else if (EventFog) { EventFog->SetVisibility(false); }
    TInlineComponentArray<ULocalLightComponent*> Lights(Session);
    for (auto* Light : Lights)
    {
        const float Original=LightLevels.FindOrAdd(Light,Light->Intensity);
        const FVector Position=Light->GetComponentLocation();
        // Zone polygons are map data and are identical on the server and clients.
        State=Session;
        const bool bPowered=Id!=14 || bFinished ||
            EnergizedZones.ContainsByPredicate([&](int32 Zone){return ContainsInZone(Zone,Position);});
        Light->SetIntensity(Original*(bPowered && !bBlackout ? 1.f : .22f));
    }
}

void ABreachOperation::BurstAt_Implementation(FVector_NetQuantize Location)
{
    if (GetNetMode()==NM_DedicatedServer) { return; }
    auto* Light=NewObject<UPointLightComponent>(this);
    Light->SetWorldLocation(Location);
    Light->SetLightColor(FLinearColor(1,.28f,.035f));
    Light->SetIntensity(16500);
    Light->SetAttenuationRadius(620);
    Light->SetCastShadows(false);
    Light->RegisterComponent();
    FTimerHandle Handle;
    GetWorldTimerManager().SetTimer(Handle,[Weak=TWeakObjectPtr<UPointLightComponent>(Light)]()
    { if (Weak.IsValid()) { Weak->DestroyComponent(); } },.18f,false);
}

void ABreachOperation::Advance(double Now,const TArray<ABreachPlayer*>& Players)
{
    if (bFinished || Players.IsEmpty()) { return; }
    if (!bStarted)
    {
        if (PlanWaitSince<0) { PlanWaitSince=Now; }
        if (Now<NextPlanCheck) { return; }
        NextPlanCheck=Now+1;
        FString Error;
        if (UNavigationSystemV1::IsNavigationBeingBuiltOrLocked(this) || !CheckPhysicalPlan(Error))
        {
            if (Now-PlanWaitSince>20)
            {
                const FString Reason=TEXT("Operação interrompida · ")+(Error.IsEmpty()?FString(TEXT("navegação não montada")):Error);
                Finish(false,*Reason);
            }
            return;
        }
        bStarted=true; BeganAt=LastTick=Now;
        LogDoorBudget();
        if (Id==8) { SpawnPoint(PlanData.Points.IndexOfByPredicate([](const auto& P){return P.Kind==K::Exit;})); }
        if (Id==10) { PublicDeadline=Now+FMath::Max(1.f,Tuning().CollapseSeconds); Extract(); }
        if (Id==14) { ApplyLighting(); }
    }
    const double Delta=FMath::Max(0.,Now-LastTick); LastTick=Now;
    if (EventUntil>0 && Now>=EventUntil)
    {
        for (int32 Door : EventDoors) { State->SetDoor(Door,EBreachDoorState::Open); }
        EventDoors.Reset(); EventUntil=0; EventKind=0; bBlackout=false; Alert.Reset(); ApplyLighting();
    }
    const auto NearPlayers=[&](const AActor& Actor,float Radius)
    {
        return Players.ContainsByPredicate([&](const ABreachPlayer* Player)
        { return FVector::DistSquared2D(Player->GetActorLocation(),Actor.GetActorLocation())<FMath::Square(Radius); });
    };
    const auto FirstPoint=[&](K Kind)
    { return PlanData.Points.IndexOfByPredicate([&](const auto& P){return P.Kind==Kind;}); };
    switch(Id)
    {
        case 2:
            if (Phase==2 && !bRobotStopped && !bExtract)
            {
                auto* Robot=Find(K::Robot);
                const int32 Exit=FirstPoint(K::Exit);
                if (!Robot || Exit==INDEX_NONE) { Finish(false,TEXT("Falha técnica na escolta")); break; }
                const FVector Here=Robot->GetActorLocation();
                if (!NearPlayers(*Robot,900))
                {
                    Alert=TEXT("Aproxime-se para o robô retomar a escolta");
                    break;
                }
                double Travel=155.*Delta;
                Alert.Reset();
                while (RobotWaypoints.IsValidIndex(RobotWaypoint) && Travel>0)
                {
                    if (const int32* Door=RobotDoorAtWaypoint.Find(RobotWaypoint);
                        Door && State->Doors[*Door]!=EBreachDoorState::Open)
                    {
                        Alert=TEXT("Abra a próxima porta para o robô");
                        break;
                    }
                    const FVector Current=Robot->GetActorLocation();
                    const FVector Next=RobotWaypoints[RobotWaypoint];
                    const double Distance=FVector::Dist2D(Current,Next);
                    if (Distance<1.) { ++RobotWaypoint; continue; }
                    const double Step=FMath::Min(Travel,Distance);
                    FHitResult Block;
                    Robot->SetActorLocation(Current+(Next-Current).GetSafeNormal2D()*Step,true,&Block);
                    if (Block.bBlockingHit) { Alert=TEXT("Robô aguardando passagem livre"); break; }
                    Travel-=Step;
                }
                if (!RobotWaypoints.IsValidIndex(RobotWaypoint)) { Robot->Resolve(); Extract(); }
            }
            break;
        case 3:
            if (Phase==0 && Players.ContainsByPredicate([&](const ABreachPlayer* P)
                {return ContainsInZone(PlanData.Arena,P->GetActorLocation());}))
            {
                auto* Marker=Find(K::Control);
                if (!Marker) { break; }
                const auto Choices=BreachEnemies::GetCatalog(*Mode->RuntimeConfig);
                const auto* Choice=Choices.FindByPredicate([](const FBreachEnemyChoice& E){return E.BossPhases>0;});
                if (!Choice) { Finish(false,TEXT("Falha técnica · chefe indisponível")); break; }
                auto* Enemy=GetWorld()->SpawnActor<ABreachInfected>(ABreachInfected::StaticClass(),
                    Marker->GetActorLocation()+FVector(0,0,48),FRotator::ZeroRotator);
                if (Enemy)
                {
                    Boss=Enemy; Enemy->OperationArena=PlanData.Arena; Enemy->OperationHome=Enemy->GetActorLocation();
                    Enemy->ConfigureSpawn(INDEX_NONE,*Choice,Mode->MatchSetup.Difficulty.SpeedMultiplier());
                    Marker->Resolve(); Phase=1;
                }
            }
            break;
        case 5:
            if (Phase==1)
            {
                TArray<int32> Entries;
                for (int32 I=0;I<State->Layout.Connections.Num();++I)
                {
                    const auto& Edge=State->Layout.Connections[I];
                    if (Edge.A==PlanData.Arena||Edge.B==PlanData.Arena) { Entries.Add(I); }
                }
                const auto Due=FMath::Clamp(FMath::FloorToInt((1-(PublicDeadline-Now)/
                    FMath::Max(1.f,Tuning().SealSeconds))*Entries.Num()),0,Entries.Num());
                if (NextSeal<Due && CloseDoor(Entries[NextSeal])) { SealedDoors.Add(Entries[NextSeal++]); }
                if (NextSeal==Entries.Num()) { Phase=2; PublicDeadline=0; }
            }
            if (Phase==2 && HostilesIn(PlanData.Arena)==0) { Finish(true,TEXT("Sala isolada e limpa")); }
            break;
        case 6:
            if (Phase==1 && !bExtract)
            {
                auto* Server=Find(K::Server);
                if (Server && NearPlayers(*Server,DefenseRadius)) { Timer+=Delta; Alert.Reset(); }
                else { Alert=TEXT("Retorne à zona de defesa · download pausado"); }
                if (Timer>=FMath::Max(1.f,Tuning().DefenseSeconds) && SpawnPoint(FirstPoint(K::Data)))
                { Phase=2; if (Server) { Server->Resolve(); } }
            }
            break;
        case 7:
            if (Phase==1 && Now>=PublicDeadline-FMath::Clamp(Tuning().RescueLead,1.f,
                FMath::Max(1.f,Tuning().RescueSeconds-1)))
            { if (SpawnPoint(FirstPoint(K::Exit))) { Phase=2; } }
            if (Phase==2 && Now>=PublicDeadline) { PublicDeadline=0; Extract(); }
            break;
        case 8:
            if (auto* Player=Carrier.Get(); Player && !bExtract)
            {
                auto* Cart=Find(K::Cart); auto* Exit=Find(K::Exit);
                if (Player->GetHealth()<=0||!Player->GetController()||!Cart||!Exit) { ReleaseCart(); break; }
                const FVector Here=Cart->GetActorLocation();
                const FVector Goal=Player->GetActorLocation()-Player->GetActorForwardVector()*105;
                if (FVector::DistSquared2D(Here,Goal)>FMath::Square(360.)) { ReleaseCart(); break; }
                const FVector Direction=(Goal-Here).GetSafeNormal2D();
                FHitResult Block;
                Cart->SetActorLocation(Here+Direction*FMath::Min(280.*Delta,FVector::Dist2D(Here,Goal)),true,&Block);
                if (Block.bBlockingHit && FVector::DistSquared2D(Cart->GetActorLocation(),Goal)>FMath::Square(140.))
                {
                    Player->SetActorLocation(LastCarrierPosition,true);
                }
                else { LastCarrierPosition=Player->GetActorLocation(); }
                Alert=Block.bBlockingHit ? TEXT("Passagem obstruída · recue ou solte a carga") : TEXT("");
                const FVector Delivered=Cart->GetActorLocation();
                if (FVector::DistSquared2D(Delivered,Exit->GetActorLocation())<FMath::Square(85.) &&
                    ContainsInZone(Exit->Zone,Delivered+FVector(54,37,0)) &&
                    ContainsInZone(Exit->Zone,Delivered+FVector(-54,37,0)) &&
                    ContainsInZone(Exit->Zone,Delivered+FVector(54,-37,0)) &&
                    ContainsInZone(Exit->Zone,Delivered+FVector(-54,-37,0)))
                { ReleaseCart(); Cart->Resolve(); Extract(); }
            }
            break;
        case 9:
            if (Phase==1 && !bExtract)
            {
                if (!CoverLaneOccupied()) { Timer+=Delta; Alert.Reset(); }
                else { Alert=TEXT("Intrusão na faixa crítica · comboio aguardando"); }
                if (Timer>=FMath::Max(1.f,Tuning().DefenseSeconds)) { Extract(); }
            }
            break;
        case 10:
            if (Now>PublicDeadline+.1) { Finish(false,TEXT("Instalação perdida · prazo expirado")); break; }
            if (Now-BeganAt>=12.*(NextSeal+1))
            {
                int32 Seen=0;
                for (int32 I=0;I<PlanData.Points.Num();++I)
                {
                    if (PlanData.Points[I].Kind!=K::Hazard || Seen++!=NextSeal) { continue; }
                    if (Now-BeganAt<12.*(NextSeal+1)+3)
                    {
                        Alert=TEXT("Instabilidade estrutural · afaste-se das marcas");
                        SpawnPoint(I);
                        break;
                    }
                    if (auto* Hazard=SpawnPoint(I))
                    {
                        const FVector Impact=Hazard->GetActorLocation();
                        BurstAt(Impact);
                        State->MulticastLootSound(Impact);
                        for (auto* Player : Players)
                        {
                            if (FVector::DistSquared2D(Player->GetActorLocation(),Impact)<FMath::Square(175.))
                            { Player->ReceiveHit(1,false); }
                        }
                        Hazard->Resolve();
                    }
                    ++NextSeal; break;
                }
            }
            break;
        case 13:
            if (Phase==1)
            {
                const int32 Left=HostilesIn(INDEX_NONE);
                if (Left==0) { Finish(true,TEXT("Instalação erradicada")); }
                else if (Left<=3)
                {
                    for (TActorIterator<ABreachInfected> It(GetWorld()); It; ++It)
                    {
                        const auto* Zone=State->Layout.Chunks.FindByPredicate([&](const FBreachChunk& Chunk)
                        { return ContainsInZone(Chunk.Id,It->GetActorLocation()); });
                        if (Zone) { Alert=FString::Printf(TEXT("Atividade residual · setor %02d"),Zone->Id+1); break; }
                    }
                }
            }
            break;
        default: break;
    }
    RefreshStatus();
}
