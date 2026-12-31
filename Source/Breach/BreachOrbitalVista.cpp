#include "BreachOrbitalVista.h"

#include "BreachArchitectureKit.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace BreachOrbital
{
namespace
{
    struct FExterior
    {
        FVector2D Center;
        FVector2D Outward;
        double Length;
    };

    bool Favored(const FBreachChunk& Room)
    {
        return Room.Room==TEXT("S01") || Room.Room==TEXT("S02") || Room.Room==TEXT("S03") ||
            Room.Room==TEXT("S06") || Room.Room==TEXT("S07") || Room.Room==TEXT("S10") ||
            Room.Room==TEXT("S13") || Room.Room==TEXT("S14") || Room.Room==TEXT("S18");
    }

    bool ClearHorizon(const FBreachMapDescriptor& Map,const FBreachWallSpan& Wall,const FExterior& Edge)
    {
        const FVector2D Axis=(Wall.To-Wall.From).GetSafeNormal();
        const auto InFrontOfWindow=[&](const FVector2D& From,const FVector2D& To)
        {
            const auto Planes=[&](const FVector2D& Vertex)
            {
                const FVector2D Delta=Vertex-Edge.Center;
                const double Depth=FVector2D::DotProduct(Delta,Edge.Outward);
                const double Offset=FVector2D::DotProduct(Delta,Axis);
                const double Half=Edge.Length*.5+70.+Depth*.65;
                return FVector(Depth-5.,Half-Offset,Half+Offset);
            };
            const FVector A=Planes(From), B=Planes(To);
            double Entry=0., Exit=1.;
            for (int32 Plane=0; Plane<3; ++Plane)
            {
                if (A[Plane]<0. && B[Plane]<0.) { return false; }
                if (A[Plane]>=0. && B[Plane]>=0.) { continue; }
                const double Cross=A[Plane]/(A[Plane]-B[Plane]);
                if (A[Plane]<0.) { Entry=FMath::Max(Entry,Cross); }
                else { Exit=FMath::Min(Exit,Cross); }
            }
            return Entry<=Exit;
        };
        // A conservative viewing wedge includes the neighboring lanes visible through tall/wide glass.
        for (const auto& Chunk : Map.Chunks)
        {
            if (Chunk.Id==Wall.Chunk)
            {
                for (int32 I=0; I<Chunk.Outline.Num(); ++I)
                {
                    if (InFrontOfWindow(Chunk.Outline[I],Chunk.Outline[(I+1)%Chunk.Outline.Num()])) { return false; }
                }
                continue;
            }
            constexpr double LimitValue=TNumericLimits<double>::Max();
            double Furthest=-LimitValue, LateralMin=LimitValue, LateralMax=-LimitValue;
            for (const FVector2D& Vertex : Chunk.Outline)
            {
                const FVector2D Delta=Vertex-Edge.Center;
                Furthest=FMath::Max(Furthest,FVector2D::DotProduct(Delta,Edge.Outward));
                const double Side=FVector2D::DotProduct(Delta,Axis);
                LateralMin=FMath::Min(LateralMin,Side);
                LateralMax=FMath::Max(LateralMax,Side);
            }
            const double Limit=Edge.Length*.5+70.+FMath::Max(0.,Furthest)*.65;
            if (Furthest>2. && LateralMin<Limit && LateralMax>-Limit) { return false; }
        }
        return true;
    }
}

FIntVector Distribution(int32 Profile)
{
    const auto* Settings=GetDefault<UBreachOrbitalSettings>();
    return Settings->Profiles.Contains(Profile)
        ? FIntVector(FMath::Clamp(Settings->CorridorChance,0,100),FMath::Clamp(Settings->RoomChance,0,100),
            FMath::Clamp(Settings->FullPanoramaChance,0,100)) : FIntVector(-1,0,0);
}

TMap<int32,FOpening> Plan(const FBreachMapDescriptor& Map,const FIntVector& Chances)
{
    TMap<int32,FOpening> Openings;
    TMap<int32,FOpening> Fallback;
    if (Chances.X<0) { return Openings; }
    TMap<int32,TArray<int32>> ByChunk;
    for (int32 Index=0; Index<Map.Walls.Num(); ++Index)
    {
        const auto& Wall=Map.Walls[Index];
        const auto& Room=Map.Chunks[Wall.Chunk];
        if (Room.Coverage==1 || Room.Coverage==2 || Wall.bWindow || Wall.Bottom!=0 || Wall.Height<235 ||
            FVector2D::DistSquared(Wall.From,Wall.To)<FMath::Square(200.)) { continue; }
        if (Room.Room==TEXT("S05") || Room.Room==TEXT("S08") || Room.Room==TEXT("S09")) { continue; }
        ByChunk.FindOrAdd(Wall.Chunk).Add(Index);
    }
    for (const auto& Chunk : Map.Chunks)
    {
        const auto* Options=ByChunk.Find(Chunk.Id);
        if (!Options) { continue; }
        const bool bCorridor=!Chunk.Corridor.IsEmpty() || Chunk.Coverage==3;
        const int32 Chance=bCorridor ? Chances.X : Favored(Chunk) ? Chances.Y : Chances.Y/3;
        FRandomStream Draw(BreachMap::DeriveSeed(Map.WorldSeed,"OrbitalWindows",Chunk.Id));
        const bool bRolled=Draw.RandRange(1,100)<=Chance;
        if (!bRolled && (Chance<=0 || !Openings.IsEmpty() || !Fallback.IsEmpty())) { continue; }
        int32 Choice=INDEX_NONE;
        FExterior Best = {};
        double Score=0.;
        for (int32 Id : *Options)
        {
            const auto& Wall=Map.Walls[Id];
            const FVector2D D=Wall.To-Wall.From;
            const double Length=D.Size();
            const FVector2D Axis=D/Length;
            const FVector2D Mid=(Wall.From+Wall.To)*.5;
            FVector2D Outward(Axis.Y,-Axis.X);
            // Canonical polygons are counterclockwise. Use the owning edge rather than the room center
            // so concave wings do not invert the exterior normal.
            bool bOwnEdge=false;
            for (int32 I=0; I<Chunk.Outline.Num(); ++I)
            {
                const FVector2D A=Chunk.Outline[I], B=Chunk.Outline[(I+1)%Chunk.Outline.Num()];
                const FVector2D Direction=(B-A).GetSafeNormal();
                if (FMath::Abs(FVector2D::CrossProduct(Direction,Mid-A))>2. ||
                    FVector2D::DistSquared(Mid,A)>FVector2D::DistSquared(B,A)+4. ||
                    FVector2D::DotProduct(Mid-A,Direction)<-1.) { continue; }
                Outward=FVector2D(Direction.Y,-Direction.X);
                bOwnEdge=true;
                break;
            }
            if (!bOwnEdge) { continue; }
            const FExterior Candidate{Mid,Outward,Length};
            const double Weight=Length*Draw.FRandRange(.78f,1.12f);
            if (Weight<=Score || !ClearHorizon(Map,Wall,Candidate)) { continue; }
            Score=Weight; Choice=Id; Best=Candidate;
        }
        if (Choice==INDEX_NONE) { continue; }
        const auto& Wall=Map.Walls[Choice];
        const bool bPanorama=Best.Length>630 && Draw.RandRange(1,100)<=Chances.Z;
        EWindow Style;
        if (bPanorama || (bCorridor && Best.Length>650 && Draw.RandRange(0,2)==0)) { Style=EWindow::Gallery; }
        else if (Best.Length<310) { Style=EWindow::Porthole; }
        else if (bCorridor) { Style=Draw.RandRange(0,1)==0 ? EWindow::Horizontal : EWindow::Segmented; }
        else { Style=static_cast<EWindow>(Draw.RandRange(0,4)); }
        const int32 Sill=Style==EWindow::Gallery ? 57 : Style==EWindow::Porthole ? 118 : 87;
        const int32 Height=FMath::Min(Wall.Height-Sill-26,Style==EWindow::Gallery ? 251 :
            Style==EWindow::Horizontal ? 104 : Style==EWindow::Porthole ? 81 : 167);
        const double Width=FMath::Min(Best.Length-(bPanorama ? 40 : 90),Style==EWindow::Gallery ? 1450. :
            Style==EWindow::Porthole ? 112. : Style==EWindow::Industrial ? 225. : 615.);
        (bRolled ? Openings : Fallback).Add(Choice,{Best.Center,Best.Outward,Width,Sill,Height,Style});
    }
    if (Openings.IsEmpty()) { Openings=MoveTemp(Fallback); }
    TArray<int32> Candidates;
    Openings.GetKeys(Candidates);
    Candidates.Sort([&](int32 A,int32 B)
    {
        const double AW=Openings.FindChecked(A).Width,BW=Openings.FindChecked(B).Width;
        return AW==BW ? A<B : AW>BW;
    });
    TMap<int32,FOpening> Distributed;
    const int32 Limit=FMath::Clamp(2+Map.Chunks.Num()/13,3,8);
    for (int32 Id : Candidates)
    {
        const auto& Opening=Openings.FindChecked(Id);
        bool bSeparated=true;
        for (const auto& Existing : Distributed)
        {
            bSeparated &= FVector2D::DistSquared(Existing.Value.Center,Opening.Center)>=FMath::Square(1050.);
        }
        if (bSeparated) { Distributed.Add(Id,Opening); }
        if (Distributed.Num()>=Limit) { break; }
    }
    return Distributed;
}
}

ABreachOrbitalVista::ABreachOrbitalVista()
{
    bReplicates=false;
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.TickInterval=.083f;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Orbita")));
}

void ABreachOrbitalVista::Build(const FBreachMapDescriptor& Map,const FBox& Bounds,
    const TMap<int32,BreachOrbital::FOpening>& Openings)
{
    auto* Sphere=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    auto* Metal=LoadObject<UStaticMesh>(nullptr,
        TEXT("/Game/Breach/Environment/Architecture/Modular/SM_IndustrialChamfer.SM_IndustrialChamfer"));
    auto* Sky=LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/Breach/Environment/Architecture/Modular/M_OrbitalSky.M_OrbitalSky"),nullptr,LOAD_NoWarn);
    auto* WorldMaterial=LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/Breach/Environment/Architecture/Modular/M_OrbitalPlanet.M_OrbitalPlanet"),nullptr,LOAD_NoWarn);
    if (!Sphere || !Sky || !WorldMaterial) { return; }
    FRandomStream Draw(BreachMap::DeriveSeed(Map.WorldSeed,"OrbitVista",Map.Profile));
    const auto Mesh=[&](USceneComponent* Parent,UStaticMesh* Asset,FVector Location,FVector Scale,UMaterialInterface* Material)
    {
        auto* Component=NewObject<UStaticMeshComponent>(this);
        Component->SetupAttachment(Parent);
        Component->SetMobility(EComponentMobility::Movable);
        Component->SetStaticMesh(Asset);
        Component->SetCollisionProfileName(TEXT("NoCollision"));
        Component->SetCanEverAffectNavigation(false);
        Component->SetCastShadow(false);
        Component->SetRelativeLocation(Location);
        Component->SetRelativeScale3D(Scale);
        Component->SetMaterial(0,Material);
        Component->RegisterComponent();
        return Component;
    };
    const double Radius=FMath::Max(240000.,Bounds.GetExtent().GetMax()*20.);
    auto* Dome=Mesh(GetRootComponent(),Sphere,FVector::ZeroVector,FVector(Radius/50.),Sky);
    Dome->SetRelativeRotation(FRotator(Draw.FRandRange(-25,25),Draw.FRandRange(0,360),0));
    if (auto* Mat=Dome->CreateDynamicMaterialInstance(0))
    {
        Mat->SetScalarParameterValue(TEXT("Variation"),Draw.FRandRange(1,85));
        Mat->SetScalarParameterValue(TEXT("Nebula"),0.f);
    }
    const BreachOrbital::FOpening* Vantage=nullptr;
    int32 Selected=MAX_int32;
    for (const auto& Entry : Openings)
    {
        if (!Vantage || Entry.Value.Width>Vantage->Width ||
            (Entry.Value.Width==Vantage->Width && Entry.Key<Selected))
        {
            Selected=Entry.Key;
            Vantage=&Entry.Value;
        }
    }
    const FVector2D Bearing=Vantage ? Vantage->Outward : FVector2D(1,0);
    const FVector2D Tangent(-Bearing.Y,Bearing.X);
    const FVector Direction(Bearing,0), Across(Tangent,0);
    const FVector Aperture=Vantage ? FVector(Vantage->Center,Vantage->Sill+Vantage->Height*.5)-GetActorLocation()
        : FVector::ZeroVector;
    const double OrbitDistance=FMath::Max(32000.,Bounds.GetExtent().GetMax()*3.25);
    const FLinearColor Tones[]={FLinearColor(.19f,.33f,.44f),FLinearColor(.42f,.28f,.19f),
        FLinearColor(.31f,.33f,.29f),FLinearColor(.26f,.21f,.38f)};
    const auto Planet=[&](FVector Location,double Size,FLinearColor Tint,float Variation)
    {
        auto* Body=Mesh(GetRootComponent(),Sphere,Location,FVector(Size/50.),WorldMaterial);
        Body->SetRelativeRotation(FRotator(8,Draw.FRandRange(-20,20),-15));
        if (auto* Mat=Body->CreateDynamicMaterialInstance(0))
        {
            Mat->SetVectorParameterValue(TEXT("Color"),Tint);
            Mat->SetVectorParameterValue(TEXT("SunDirection"),FLinearColor(-Bearing.X+Tangent.X*.66,
                -Bearing.Y+Tangent.Y*.66,.45,1));
            Mat->SetScalarParameterValue(TEXT("Variation"),Variation);
        }
        Planets.Add(Body);
    };
    Planet(Aperture+Direction*OrbitDistance+Across*OrbitDistance*.21+FVector(0,0,OrbitDistance*.10),
        OrbitDistance*Draw.FRandRange(.16f,.31f),Tones[Draw.RandRange(0,UE_ARRAY_COUNT(Tones)-1)],Draw.FRandRange(0,20));
    if (Draw.RandRange(0,2)!=0)
    {
        Planet(Aperture+Direction*(OrbitDistance*.78)-Across*(OrbitDistance*.34)+FVector(0,0,OrbitDistance*.11),
            OrbitDistance*.038,FLinearColor(.33f,.31f,.28f),Draw.FRandRange(0,20));
    }
    if (!Vantage || !Metal) { return; }
    auto* Alloy=LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/Breach/Environment/Architecture/Modular/M_OrbitalStructure.M_OrbitalStructure"),nullptr,LOAD_NoWarn);
    if (!Alloy) { Alloy=LoadObject<UMaterialInterface>(nullptr,BreachArchitectureKit::Alloy); }
    auto* Lens=LoadObject<UMaterialInterface>(nullptr,BreachArchitectureKit::Lamp);
    auto* Structure=UMaterialInstanceDynamic::Create(Alloy,this);
    if (Structure)
    {
        Structure->SetVectorParameterValue(TEXT("Color"),FLinearColor(.18f,.20f,.22f));
        Structure->SetVectorParameterValue(TEXT("SunDirection"),FLinearColor(-Bearing.X+Tangent.X*.66,
            -Bearing.Y+Tangent.Y*.66,.45,1));
    }
    Beacon=UMaterialInstanceDynamic::Create(Lens,this);
    if (Beacon) { Beacon->SetVectorParameterValue(TEXT("Color"),FLinearColor(.27f,.16f,.081f)); }
    const int32 Composition=Draw.RandRange(0,3);
    const FVector Site=Aperture+Direction*(Composition==0 ? 7450. : 2200.)-Across*1000.+FVector(0,0,-210.);
    const FRotator Orientation=Direction.Rotation();
    if (Composition!=3)
    {
        Mesh(GetRootComponent(),Metal,Site,FVector(4.8,1.2,1.18),Structure)->SetRelativeRotation(Orientation);
        const FVector Tunnel=Site-Direction*445.;
        const FVector Module=Site-Direction*780.;
        Mesh(GetRootComponent(),Metal,Tunnel,FVector(4.4,.64,.61),Structure)->SetRelativeRotation(Orientation);
        Mesh(GetRootComponent(),Metal,Module,FVector(2.7,1.46,1.28),Structure)->SetRelativeRotation(Orientation);
        if (Composition!=0)
        {
            const FVector Anchor=Aperture+Direction*35.-Across*(Vantage->Width*.38)-FVector(0,0,180.);
            const FVector Run=Module-Anchor;
            Mesh(GetRootComponent(),Metal,(Anchor+Module)*.5,FVector(Run.Size()/100.,.58,.64),Structure)
                ->SetRelativeRotation(Run.Rotation());
            Mesh(GetRootComponent(),Metal,Anchor,FVector(.66,1.08,1.12),Structure)->SetRelativeRotation(Orientation);
        }
        for (double Offset : {-143.,0.,143.})
        {
            Mesh(GetRootComponent(),Metal,Tunnel+Direction*Offset,FVector(.13,.81,.79),Structure)
                ->SetRelativeRotation(Orientation);
        }
        Mesh(GetRootComponent(),Metal,Site+FVector(0,0,167),FVector(.15,.15,2.9),Structure);
        Mesh(GetRootComponent(),Metal,Site+FVector(0,0,319),FVector(.21),Beacon);
        auto* Solar=UMaterialInstanceDynamic::Create(Alloy,this);
        if (Solar)
        {
            Solar->SetVectorParameterValue(TEXT("Color"),FLinearColor(.075f,.13f,.23f));
            Solar->SetVectorParameterValue(TEXT("SunDirection"),FLinearColor(-Bearing.X,-Bearing.Y,.65f,1));
        }
        for (double Wing : {-1.,1.})
        {
            const FVector Frame=Site+Across*(Wing*178.);
            Mesh(GetRootComponent(),Metal,Frame,FVector(.13,2.4,.13),Structure)->SetRelativeRotation(Orientation);
            const FQuat Tilt=FQuat(Direction,.37*Wing)*Orientation.Quaternion();
            const FVector Center=Frame+Across*(Wing*80.);
            auto* Panel=Mesh(GetRootComponent(),Metal,Center,FVector(2.5,1.63,.10),Solar);
            Panel->SetRelativeRotation(Tilt);
            for (double Bus : {-82.,0.,82.})
            {
                auto* Rib=Mesh(GetRootComponent(),Metal,Center+Tilt.RotateVector(FVector(Bus,0,7)),
                    FVector(.035,1.6,.05),Structure);
                Rib->SetRelativeRotation(Tilt);
            }
        }
    }
    Drift=NewObject<USceneComponent>(this);
    Drift->SetupAttachment(GetRootComponent());
    DriftOrigin=Aperture+Direction*5600.+Across*1450.;
    Drift->SetRelativeLocation(DriftOrigin);
    Drift->RegisterComponent();
    const int32 Count=Composition==3 ? 28 : 7;
    auto* Debris=NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
    Debris->SetupAttachment(Drift);
    Debris->SetStaticMesh(Metal);
    Debris->SetMaterial(0,Structure);
    Debris->SetCastShadow(false);
    Debris->SetCollisionProfileName(TEXT("NoCollision"));
    Debris->SetCanEverAffectNavigation(false);
    Debris->bAutoRebuildTreeOnInstanceChanges=false;
    Debris->RegisterComponent();
    for (int32 Index=0; Index<Count; ++Index)
    {
        const FVector P=Across*Draw.FRandRange(-2600,2600)+Direction*Draw.FRandRange(0,3700)+
            FVector(0,0,Draw.FRandRange(-570,900));
        const FVector Scale(Draw.FRandRange(.15f,1.3f),Draw.FRandRange(.22f,.79f),Draw.FRandRange(.13f,.47f));
        Debris->AddInstance(FTransform(FRotator(Draw.FRandRange(0,180),Draw.FRandRange(0,180),0),P,Scale));
    }
    Debris->BuildTreeIfOutdated(true,true);
}

void ABreachOrbitalVista::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    Age+=DeltaSeconds;
    for (UStaticMeshComponent* Planet : Planets) { Planet->AddRelativeRotation(FRotator(0,DeltaSeconds*.035,0)); }
    if (Drift)
    {
        Drift->SetRelativeLocation(DriftOrigin+FVector(19*FMath::Sin(Age*.024),38*FMath::Sin(Age*.016),
            9*FMath::Sin(Age*.019)));
        Drift->SetRelativeRotation(FRotator(0,.8*FMath::Sin(Age*.013),0));
    }
    if (Beacon)
    {
        Beacon->SetVectorParameterValue(TEXT("Color"),FLinearColor(.27f,.16f,.081f)*
            (.78f+.22f*static_cast<float>(FMath::Cos(Age*.52))));
    }
}
