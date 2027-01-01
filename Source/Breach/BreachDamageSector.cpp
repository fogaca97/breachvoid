#include "BreachDamageSector.h"
#include "BreachPackEffects.h"
#include "CascadeFunctionLibrary.h"
#include "Particles/ParticleSystemComponent.h"
#include "Components/AudioComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/MaterialBillboardComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundWaveProcedural.h"

namespace BreachDamage
{
namespace
{
    constexpr TCHAR Wear[] = TEXT("/Engine/BasicShapes/Plane");
    const FLinearColor Iron(.09f,.105f,.11f), Rust(.23f,.091f,.051f), Blood(.062f,.009f,.009f);
    const FLinearColor Concrete(.28f,.263f,.238f), Cloth(.14f,.15f,.13f), Pale(.39f,.31f,.25f);

    bool Inside(const TArray<FVector2D>& Polygon,FVector2D P,double EdgePadding=0.)
    {
        bool bInside=false;
        for (int32 I=0; I<Polygon.Num(); ++I)
        {
            const FVector2D A=Polygon[I], B=Polygon[(I+1)%Polygon.Num()], D=B-A;
            if (EdgePadding>0 && FVector2D::DistSquared(P,A+D*FMath::Clamp(
                FVector2D::DotProduct(P-A,D)/FMath::Max(1.,D.SizeSquared()),0.,1.))<FMath::Square(EdgePadding))
            { return false; }
            if ((A.Y>P.Y)!=(B.Y>P.Y) && P.X<A.X+(P.Y-A.Y)*(B.X-A.X)/(B.Y-A.Y)) { bInside=!bInside; }
        }
        return bInside;
    }
}

TMap<int32,FSection> Select(const FBreachMapDescriptor& Map,bool bOrbital)
{
    TMap<int32,FSection> Chosen;
    FRandomStream Draw(BreachMap::DeriveSeed(Map.WorldSeed,"IncidentSite",Map.Profile));
    if (Draw.RandRange(1,100)>56) { return Chosen; }
    int32 Anchor=INDEX_NONE;
    float Best=-1.f;
    for (const auto& Chunk : Map.Chunks)
    {
        if (Chunk.Id==0 || Chunk.Coverage==1 || Chunk.Coverage==2 ||
            Map.Zones[Chunk.Zone].Type==EBreachZone::Extraction) { continue; }
        const float Weight=Draw.FRand()+Chunk.Degradation*.34f+(Chunk.Room==TEXT("S16") ? .29f : 0.f);
        if (Weight>Best) { Best=Weight; Anchor=Chunk.Id; }
    }
    if (Anchor==INDEX_NONE) { return Chosen; }
    Chosen.Add(Anchor,{3,Draw.RandRange(0,2),bOrbital && Draw.RandRange(0,1)==0});
    for (const auto& Door : Map.Connections)
    {
        const int32 Neighbor=Door.A==Anchor ? Door.B : Door.B==Anchor ? Door.A : INDEX_NONE;
        if (Neighbor>0 && Map.Chunks.IsValidIndex(Neighbor) && !Map.Chunks[Neighbor].Corridor.IsEmpty() &&
            Map.Zones[Map.Chunks[Neighbor].Zone].Type!=EBreachZone::Extraction)
        {
            Chosen.Add(Neighbor,{1,Draw.RandRange(0,2),false});
            break;
        }
    }
    for (const auto& Door : Map.Connections)
    {
        const int32 Neighbor=Door.A==Anchor ? Door.B : Door.B==Anchor ? Door.A : INDEX_NONE;
        if (Neighbor<=0 || Chosen.Contains(Neighbor) || !Map.Chunks.IsValidIndex(Neighbor) || Map.Chunks[Neighbor].Coverage==1 ||
            Map.Chunks[Neighbor].Coverage==2 || Map.Zones[Map.Chunks[Neighbor].Zone].Type==EBreachZone::Extraction ||
            Draw.RandRange(0,2)==0) { continue; }
        Chosen.Add(Neighbor,{1+Draw.RandRange(0,1),Draw.RandRange(0,2),false});
        if (Chosen.Num()==3) { break; }
    }
    return Chosen;
}

FBox2D RoofCut(const FBreachChunk& Chunk,const FSection* Damage)
{
    if (!Damage || !Damage->bRoof) { return FBox2D(ForceInit); }
    for (double Scale : {1.,.75,.52})
    {
        const FVector2D Half(213*Scale,148*Scale), P=Chunk.Interior;
        bool bClear=true;
        for (double X : {-1.,0.,1.})
        {
            for (double Y : {-1.,0.,1.}) { bClear &= Inside(Chunk.Outline,P+Half*FVector2D(X,Y),22.); }
        }
        if (bClear) { return FBox2D(P-Half,P+Half); }
    }
    return FBox2D(ForceInit);
}

void CutTriangles(const FBox2D& Cut,const TArray<FVector2D>& Outline,TArray<FVector2D>& Points,TArray<int32>& Triangles)
{
    if (!Cut.bIsValid) { Points=Outline; return; }
    TArray<int32> CutIndices;
    for (int32 I=0; I<Triangles.Num(); I+=3)
    {
        TArray<FVector2D> Remaining{Outline[Triangles[I]],Outline[Triangles[I+1]],Outline[Triangles[I+2]]};
        for (int32 Side=0; Side<4 && Remaining.Num()>=3; ++Side)
        {
            const int32 Axis=Side/2;
            const bool bLow=(Side%2)==0;
            const auto Plane=[&](const FVector2D& P) { return bLow ? P[Axis]-Cut.Min[Axis] : Cut.Max[Axis]-P[Axis]; };
            TArray<FVector2D> InsidePoly, OutsidePoly;
            for (int32 J=0; J<Remaining.Num(); ++J)
            {
                const FVector2D& A=Remaining[J], &B=Remaining[(J+1)%Remaining.Num()];
                const double DA=Plane(A), DB=Plane(B);
                (DA>=0. ? InsidePoly : OutsidePoly).Add(A);
                if ((DA>=0.)!=(DB>=0.))
                {
                    const FVector2D Split=FMath::Lerp(A,B,DA/(DA-DB));
                    InsidePoly.Add(Split);
                    OutsidePoly.Add(Split);
                }
            }
            const int32 Base=Points.Num();
            Points.Append(OutsidePoly);
            for (int32 J=1; J+1<OutsidePoly.Num(); ++J) { CutIndices.Append({Base,Base+J,Base+J+1}); }
            Remaining=MoveTemp(InsidePoly);
        }
    }
    Triangles=MoveTemp(CutIndices);
}

void Dress(const TArray<FBreachWallSpan>& Walls,const TArray<FBreachConnection>& Doors,const FBreachChunk& Chunk,int32 Ceiling,
    const FSection& Damage,const FBox2D& Roof,int32 Seed,
    BreachArchitectureKit::FPlace Place,BreachArchitectureKit::FPlaceOriented Oriented,FVector& EffectOrigin,FVector& LeakOrigin)
{
    using namespace BreachArchitectureKit;
    FRandomStream Draw(Seed);
    if (Roof.bIsValid)
    {
        const FVector2D P=Roof.GetCenter(), Half=Roof.GetSize()*.5;
        Place(Field,FVector(P,Ceiling+4),FVector(Half.X*2,Half.Y*2,.2),0,FLinearColor::White);
        for (double Side : {-1.,1.})
        {
            Place(Chamfer,FVector(P+FVector2D(Side*Half.X,0),Ceiling-3),FVector(14,Half.Y*2+21,22),0,Iron);
            Place(Chamfer,FVector(P+FVector2D(0,Side*Half.Y),Ceiling-6),FVector(Half.X*2+17,19,32),0,Rust);
            for (int32 I=0; I<5; ++I)
            {
                const FVector2D FragmentPosition=P+FVector2D(Side*(Half.X-18),Draw.FRandRange(-Half.Y,Half.Y));
                Oriented(Chamfer,FVector(FragmentPosition,Ceiling-17),FVector(39,16,32),
                    FRotator(Draw.FRandRange(-45,45),Draw.FRandRange(0,160),0).Quaternion(),Iron);
            }
        }
    }
    int32 Shown=0;
    for (int32 I=0; I<Walls.Num() && Shown<Damage.Severity; ++I)
    {
        const auto& Wall=Walls[(I+Damage.Pattern*27)%Walls.Num()];
        if (Wall.Chunk!=Chunk.Id || Wall.Bottom!=0 || Wall.bWindow || Wall.Height<Ceiling-25) { continue; }
        const FVector2D A=Wall.From, B=Wall.To;
        const FVector2D X=(B-A).GetSafeNormal(), Y(-X.Y,X.X);
        if (FVector2D::DistSquared(A,B)<FMath::Square(465.) || Ceiling<240) { continue; }
        const FVector2D Base=FMath::Lerp(A,B,.46)+Y*59;
        if (!Inside(Chunk.Outline,Base+Y*45,32.)) { continue; }
        if (Doors.ContainsByPredicate([&](const FBreachConnection& Door)
        {
            return (Door.A==Chunk.Id || Door.B==Chunk.Id) &&
                FVector2D::DistSquared(Door.Opening,Base+Y*55)<FMath::Square(Door.Size.X*.5+215.);
        })) { continue; }
        ++Shown;
        const double Yaw=FMath::Atan2(X.Y,X.X);
        const auto Part=[&](const TCHAR* Asset,double Along,double Forward,double Z,FVector Dims,FLinearColor Color)
        {
            Place(Asset,FVector(Base+X*Along+Y*Forward,Z),Dims,Yaw,Color);
        };
        const auto Line=[&](FVector Start,FVector End,double Size,FLinearColor Color)
        {
            const auto World=[&](const FVector& P) { return FVector(Base+X*P.X+Y*P.Y,P.Z); };
            const FVector From=World(Start), To=World(End);
            Oriented(Chamfer,(From+To)*.5,FVector(Size,Size,FVector::Distance(From,To)+3.),
                FRotationMatrix::MakeFromZ(To-From).ToQuat(),Color);
        };
        const double Drop=FMath::Min(Ceiling*.23,125.);
        if (Shown==1)
        {
            EffectOrigin=FVector(Base-X*32+Y*54,Ceiling-Drop);
            Line({-32,16,Ceiling-Drop-21},{-32,54,Ceiling-Drop-21},10.,Iron);
            if (!Damage.bRoof)
            {
                Line({75,0,Ceiling-30.},{75,36,Ceiling-30.},9.,Iron);
                Line({75,36,Ceiling-30.},{75,36,Ceiling-42.},9.,Iron);
                LeakOrigin=FVector(Base+X*75+Y*36,Ceiling-46.);
            }
        }
        for (int32 Cable=0; Cable<3; ++Cable)
        {
            const double X0=-57+Cable*32.;
            Line({X0,30,double(Ceiling)},{X0+9,45,Ceiling-Drop*.55},4.,Cable%2 ? Rust : Iron);
            Line({X0+9,45,Ceiling-Drop*.55},{X0+25,54,Ceiling-Drop},3.5,Cable%2 ? Rust : Iron);
        }
        Oriented(Chamfer,FVector(Base+Y*45,Ceiling-Drop+31),FVector(105,34,11),
            FRotator(-33,FMath::RadiansToDegrees(Yaw),9).Quaternion(),Iron);
        for (int32 J=0; J<12; ++J)
        {
            const double Forward=Draw.FRandRange(19,175), Along=Draw.FRandRange(-66,66)+Forward*.27;
            const FVector2D P=Base+X*Along+Y*Forward;
            if (!Inside(Chunk.Outline,P,15.)) { continue; }
            const double Z=Draw.FRandRange(2,5);
            Place(SmallDetail,FVector(P,Z),FVector(Draw.FRandRange(5,25),Draw.FRandRange(3,16),Z*2),
                Yaw+Draw.FRandRange(-1.1,1.1),J%3 ? Concrete : FLinearColor(.21f,.30f,.31f));
        }
        for (int32 Trail=0; Trail<3; ++Trail)
        {
            const FVector2D P=Base+X*(Trail*24.)+Y*(42.+Trail*54.);
            if (Inside(Chunk.Outline,P,60.)) { Place(Wear,FVector(P,.44+Trail*.04),FVector(117,48,1),Yaw+1.17,Blood); }
        }
        if (Damage.Severity==3 && Shown==1)
        {
            // The pose is supported by the wall and the ground. All fragments are presentation only.
            Line({-65,5,32},{-57,5,79},27,Cloth);
            Part(Chamfer,-56,7,94,FVector(20,18,23),Pale);
            Line({-67,12,40},{-86,48,10},13,Cloth);
            Line({-62,12,37},{-41,54,8},14,Cloth);
            Line({-74,11,69},{-95,27,46},10,Cloth);
            Line({-47,11,67},{-23,27,59},10,Cloth);
            if (Chunk.Corridor.IsEmpty() && Inside(Chunk.Outline,Base+Y*131-X*99,71.))
            {
                Oriented(Chamfer,FVector(Base+Y*131-X*99,19),FVector(89,56,7),
                    FRotator(21,FMath::RadiansToDegrees(Yaw)+16,0).Quaternion(),Iron);
            }
        }
    }
}

ECondition Condition(const FBreachMapDescriptor& Map,const FBreachChunk& Chunk,const TMap<int32,FSection>& Sectors)
{
    if (const auto* Incident=Sectors.Find(Chunk.Id))
    {
        return Incident->Severity==3 ? ECondition::Destroyed : ECondition::Damaged;
    }
    const bool bNearIncident=Map.Connections.ContainsByPredicate([&](const auto& Door)
    {
        return (Door.A==Chunk.Id && Sectors.Contains(Door.B)) || (Door.B==Chunk.Id && Sectors.Contains(Door.A));
    });
    if ((Chunk.Room==TEXT("S13") || Chunk.Room==TEXT("S16") || Chunk.Room==TEXT("S17")) &&
        (Chunk.Degradation==3 || (Chunk.Degradation>=2 && bNearIncident))) { return ECondition::Contaminated; }
    if (bNearIncident && Chunk.Degradation<2) { return ECondition::Interrupted; }
    return static_cast<ECondition>(FMath::Clamp(Chunk.Degradation,0,3));
}

void DressFloor(const FBreachChunk& Chunk,int32 Seed,ECondition State,BreachArchitectureKit::FPlace Place)
{
    using namespace BreachArchitectureKit;
    const bool bMachine=Chunk.Room==TEXT("S11")||Chunk.Room==TEXT("S19")||Chunk.Room==TEXT("S20")||Chunk.Room==TEXT("S21");
    const bool bWet=Chunk.Room==TEXT("S08")||Chunk.Room==TEXT("S09")||Chunk.Room==TEXT("S17")||Chunk.Room==TEXT("S24");
    const bool bOffice=Chunk.Room==TEXT("S01")||Chunk.Room==TEXT("S02")||Chunk.Room==TEXT("S03");
    const int32 Condition=static_cast<int32>(State);
    FRandomStream Draw(Seed);
    if (!Chunk.Corridor.IsEmpty())
    {
        const FVector2D Direction(FMath::Cos(Chunk.Angle),FMath::Sin(Chunk.Angle)), Side(-Direction.Y,Direction.X);
        const FVector2D Head=Chunk.Interior+Direction*44;
        const FLinearColor Paint(.39f,.30f,.117f);
        if (Inside(Chunk.Outline,Head,114.))
        {
            Place(FloorJoint,FVector(Chunk.Interior,1.0),FVector(88,5,.85),Chunk.Angle,Paint);
            for (double Wing : {-1.,1.})
            {
                Place(FloorJoint,FVector(Head-Direction*14+Side*(Wing*12),1.1),
                    FVector(39,5,.85),Chunk.Angle-Wing*.64,Paint);
            }
        }
    }
    for (int32 I=0; I<Chunk.Outline.Num() && I<8; ++I)
    {
        const FVector2D A=Chunk.Outline[I], B=Chunk.Outline[(I+1)%Chunk.Outline.Num()], X=(B-A).GetSafeNormal(), Y(-X.Y,X.X);
        if (FVector2D::DistSquared(A,B)<90000. || Draw.RandRange(0,4)>Condition+1) { continue; }
        const FVector2D P=FMath::Lerp(A,B,Draw.FRandRange(.17,.83))+Y*Draw.FRandRange(94,132);
        if (!Inside(Chunk.Outline,P,66.)) { continue; }
        const double Yaw=FMath::Atan2(X.Y,X.X);
        if (bMachine || bWet || !Chunk.Corridor.IsEmpty())
        {
            const double PlateWidth=I%2 ? 154. : 102.;
            if (Inside(Chunk.Outline,P,PlateWidth*.5+15.))
            {
                Place(FloorJoint,FVector(P,.52),FVector(PlateWidth,61,1),Yaw,Iron);
                Place(FloorJoint,FVector(P,1.13),FVector(PlateWidth-4,57,.7),Yaw,Concrete);
                for (double Side : {-1.,1.})
                {
                    for (double Across : {-1.,1.})
                    {
                        Place(SmallDetail,FVector(P+X*(Side*(PlateWidth*.5-9))+Y*(Across*21),1.7),
                            FVector(4,4,1.2),Yaw,Iron);
                    }
                }
                if (bMachine)
                {
                    Place(FloorJoint,FVector(P+Y*32,1.4),FVector(113,12,2.5),Yaw,Iron);
                    Place(FloorJoint,FVector(P+Y*32,2.8),FVector(109,6,1.3),Yaw,Rust);
                }
            }
        }
        if (bMachine || bWet)
        {
            Place(FloorJoint,FVector(P,1.0),FVector(69,37,1.5),Yaw,Iron);
            for (int32 Slot=-3; Slot<=3; ++Slot)
            {
                Place(FloorJoint,FVector(P+X*(Slot*8.),1.8),FVector(4,29,.7),Yaw,Concrete);
            }
            if (Condition>0)
            {
                Place(Wear,FVector(P+Y*32.,.49),FVector(97,52,1),Yaw+.25,Rust*.27f);
                if (Condition>=2)
                {
                    Place(Spill,FVector(P+Y*42,.65),FVector(78,43,.2),Yaw-.37,
                        bWet ? FLinearColor(.085f,.105f,.108f) : FLinearColor(.040f,.029f,.021f));
                }
                for (int32 Step=0; Step<3; ++Step)
                {
                    const FVector2D Track=P+X*(32.+Step*19)+Y*(34.+(Step%2)*13);
                    if (!Inside(Chunk.Outline,Track,14.)) { continue; }
                    Place(Wear,FVector(Track,.53),FVector(24,10,1),Yaw+(Step%2 ? .19 : -.16),Iron*.51f);
                }
            }
        }
        else if (bOffice && Condition>0)
        {
            Place(SmallDetail,FVector(P,.42),FVector(21,28,.58),Yaw+.32,FLinearColor(.47f,.39f,.28f));
            Place(SmallDetail,FVector(P+X*26+Y*17,.48),FVector(16,23,.59),Yaw-.62,FLinearColor(.42f,.36f,.28f));
        }
        else
        {
            Place(Wear,FVector(P,.48),FVector(95,65,1),Yaw,FLinearColor(.046f,.042f,.034f));
        }
        if (State==ECondition::Contaminated)
        {
            Place(Spill,FVector(P,.64),FVector(103,57,.2),Yaw,FLinearColor(.074f,.123f,.065f));
        }
        if (State==ECondition::Interrupted || State==ECondition::Abandoned)
        {
            for (int32 Step=0; Step<4; ++Step)
            {
                const FVector2D Track=P+X*(Step*24-28)+Y*(23+(Step%2)*12);
                if (Inside(Chunk.Outline,Track,15.))
                {
                    Place(Wear,FVector(Track,.57),FVector(22,10,1),Yaw+.13*(Step%2?1:-1),Iron*.30f);
                }
            }
        }
        if (State==ECondition::Damaged || State==ECondition::Destroyed)
        {
            for (int32 Debris=0; Debris<5; ++Debris)
            {
                const FVector2D Scrap=P+X*Draw.FRandRange(-43.f,43.f)+Y*Draw.FRandRange(-22.f,39.f);
                if (!Inside(Chunk.Outline,Scrap,12.)) { continue; }
                const double Height=Debris%2 ? 4. : 1.7;
                Place(SmallDetail,FVector(Scrap,Height*.5),FVector(6+Debris*3,5+Debris,Height),
                    Yaw+Debris*.46,Debris==0 ? FLinearColor(.28f,.38f,.40f) : Debris%2 ? Concrete : Iron);
            }
        }
    }
}
}

ABreachDamageSector::ABreachDamageSector()
{
    bReplicates=false;
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.TickInterval=.075f;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Incidente")));
    Beacon=CreateDefaultSubobject<UPointLightComponent>(TEXT("Emergencia"));
    Beacon->SetupAttachment(GetRootComponent());
    Beacon->SetLightColor(FLinearColor(.96f,.11f,.055f));
    Beacon->SetAttenuationRadius(750);
    Beacon->SetCastShadows(false);
    Audio=CreateDefaultSubobject<UAudioComponent>(TEXT("Alarme"));
    Audio->SetupAttachment(GetRootComponent());
    Audio->bAutoActivate=false;
    Audio->bAllowSpatialization=true;
}

void ABreachDamageSector::Build(int32 Seed,bool bSiren,int32 Severity,bool bHasCable,const FVector& LeakOrigin)
{
    Damage=Severity;
    FRandomStream Draw(Seed);
    Age=Draw.FRandRange(0,7);
    using BreachPackEffects::EEffect;
    const auto AttachEffect=[&](EEffect Effect,FVector Position,float Scale,bool bStart)
    {
        auto* Template=BreachPackEffects::Load(Effect);
        if (!Template) { return static_cast<UParticleSystemComponent*>(nullptr); }
        return UCascadeFunctionLibrary::SpawnEmitterAttached(Template,GetRootComponent(),NAME_None,Position,
            FRotator::ZeroRotator,FVector(Scale),EAttachLocation::KeepRelativeOffset,false,EPSCPoolMethod::None,bStart);
    };
    if (!LeakOrigin.IsNearlyZero()) { AttachEffect(EEffect::Drip,LeakOrigin-GetActorLocation(),.62f,true); }
    const bool bPackSteam=bHasCable && Severity>=2 &&
        AttachEffect(EEffect::Steam,FVector(0,0,-12),.49f,true);
    if (bHasCable && Severity>=2) { PackSparks=AttachEffect(EEffect::Sparks,FVector(0,0,-5),.57f,false); }
    const auto FX=[&](const TCHAR* Asset,const TCHAR* Material,FVector Position,FVector Scale)
    {
        auto* MeshAsset=LoadObject<UStaticMesh>(nullptr,Asset,nullptr,LOAD_NoWarn);
        auto* Finish=LoadObject<UMaterialInterface>(nullptr,Material,nullptr,LOAD_NoWarn);
        if (!MeshAsset || !Finish) { return static_cast<UStaticMeshComponent*>(nullptr); }
        auto* Mesh=NewObject<UStaticMeshComponent>(this);
        Mesh->SetupAttachment(GetRootComponent());
        Mesh->SetStaticMesh(MeshAsset);
        Mesh->SetRelativeLocation(Position);
        Mesh->SetRelativeScale3D(Scale);
        Mesh->SetMaterial(0,Finish);
        Mesh->SetCastShadow(false);
        Mesh->SetCollisionProfileName(TEXT("NoCollision"));
        Mesh->SetCanEverAffectNavigation(false);
        Mesh->SetCullDistance(1600);
        Mesh->RegisterComponent();
        return Mesh;
    };
    if (auto* Smoke=bHasCable && !bPackSteam ? LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Breach/Effects/M_MuzzleSmoke.M_MuzzleSmoke"),nullptr,LOAD_NoWarn) : nullptr)
    {
        for (int32 Index=0; Index<7; ++Index)
        {
            auto* Puff=NewObject<UMaterialBillboardComponent>(this);
            Puff->SetupAttachment(GetRootComponent());
            Puff->SetCollisionProfileName(TEXT("NoCollision"));
            Puff->SetCanEverAffectNavigation(false);
            Puff->SetCastShadow(false);
            Puff->SetCullDistance(2600);
            Puff->AddElement(UMaterialInstanceDynamic::Create(Smoke,Puff),nullptr,false,42.f,56.f,nullptr);
            Puff->RegisterComponent();
            Vapor.Add(Puff);
        }
    }
    if (bHasCable && !PackSparks)
    {
        Spark=FX(TEXT("/Game/Breach/Environment/Architecture/Modular/SM_IndustrialChamfer.SM_IndustrialChamfer"),
            BreachArchitectureKit::Lamp,FVector(16,8,0),FVector(.026,.023,.17));
    }
    if (Spark)
    {
        if (auto* Lamp=Spark->CreateDynamicMaterialInstance(0))
        { Lamp->SetVectorParameterValue(TEXT("Color"),FLinearColor(1.6f,.79f,.22f)); }
    }
    if (!bSiren) { return; }
    constexpr int32 Rate=16000, Period=5*Rate;
    Samples.SetNumUninitialized(Period);
    float Hiss=0.f;
    for (int32 I=0; I<Period; ++I)
    {
        const double T=I/double(Rate);
        const double Alarm=FMath::Max(0.,1.-FMath::Abs(T-1.26)*.91);
        const double Tone=FMath::Sin(2.*UE_PI*(410.*T+26.*T*T))+.24*FMath::Sin(2.*UE_PI*(821.*T+49.*T*T));
        Hiss=.88f*Hiss+.12f*Draw.FRandRange(-1.f,1.f);
        const double Arc=FMath::Exp(-FMath::Abs(T-3.45)*27.)*Draw.FRandRange(-1.f,1.f);
        const double Creak=FMath::Sin(T*336.)*FMath::Exp(-FMath::Abs(T-4.49)*8.);
        Samples[I]=static_cast<int16>(FMath::Clamp(Alarm*Tone*.24+Hiss*.15+Arc*.24+Creak*.057,-1.,1.)*32760.);
    }
    Sound=NewObject<USoundWaveProcedural>(this);
    Sound->NumChannels=1;
    Sound->SetSampleRate(Rate);
    Sound->Duration=INDEFINITELY_LOOPING_DURATION;
    Sound->QueueAudio(reinterpret_cast<const uint8*>(Samples.GetData()),Samples.Num()*sizeof(int16));
    FSoundAttenuationSettings Attenuation;
    Attenuation.bSpatialize=true;
    Attenuation.AttenuationShapeExtents=FVector(105);
    Attenuation.FalloffDistance=1060;
    Audio->AdjustAttenuation(Attenuation);
    Audio->SetVolumeMultiplier(.28f);
    Audio->SetSound(Sound);
    Audio->Play();
}

void ABreachDamageSector::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    Age+=DeltaSeconds;
    const double T=FMath::Fmod(Age,4.7);
    if (PackSparks)
    {
        const int32 Cycle=FMath::FloorToInt(Age/4.7);
        if (T<.27 && Cycle!=LastSparkCycle)
        {
            PackSparks->ActivateSystem(true);
            LastSparkCycle=Cycle;
        }
        else if (T>=.48 && PackSparks->IsActive()) { PackSparks->DeactivateSystem(); }
    }
    const double Pulse=FMath::Fmod(Age,2.6);
    const float Flash=Pulse<.24 || (Pulse>.43 && Pulse<.66) ? 1.f : 0.f;
    Beacon->SetIntensity(42.f+Flash*(Damage==3 ? 2500.f : 1550.f));
    if (Spark)
    {
        Spark->SetVisibility(T<.24 || (T>.46 && T<.54));
        const double Arc=T>.46 ? T-.46 : T;
        Spark->SetRelativeLocation(FVector(Arc*92,Arc*27,-Arc*143));
        Spark->SetRelativeRotation(FRotator(T*135,0,18));
    }
    for (int32 Index=0; Index<Vapor.Num(); ++Index)
    {
        const double Puff=FMath::Fmod(Age+Index*.29,2.03)/2.03;
        Vapor[Index]->SetRelativeLocation(FVector(12+Puff*109,FMath::Sin(Puff*4.+Index)*19,-21+Puff*102));
        if (auto* Material=Cast<UMaterialInstanceDynamic>(Vapor[Index]->GetMaterial(0)))
        {
            Material->SetScalarParameterValue(TEXT("Spread"),.23f+.74f*Puff);
            Material->SetScalarParameterValue(TEXT("Strength"),.54f*FMath::Sin(Puff*UE_PI)*(1.f-.55f*Puff));
        }
    }
    if (Sound && Sound->GetAvailableAudioByteCount()<18000)
    {
        Sound->QueueAudio(reinterpret_cast<const uint8*>(Samples.GetData()),Samples.Num()*sizeof(int16));
    }
}
