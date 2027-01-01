#include "BreachSupplyTerminal.h"

#include "BreachArchitectureKit.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

FTransform BreachSupply::Placement(const FBreachMapDescriptor& Map,const FBreachMapMarker& Marker)
{
    FVector Front = (Map.CellCenter(Map.Zones[Marker.Zone].Anchor)-Marker.Position).GetSafeNormal2D();
    FVector Location = Marker.Position;
    if (Map.IsPolygonal())
    {
        const auto& Chunks=Map.Zones[Marker.Zone].Chunks;
        const FBreachChunk* Room=Map.Chunks.IsValidIndex(Marker.Zone) && Map.Chunks[Marker.Zone].Zone==Marker.Zone
            ? &Map.Chunks[Marker.Zone] : Chunks.IsEmpty() ? nullptr : &Map.Chunks[Chunks[0]];
        if (Room)
        {
            double Nearest = TNumericLimits<double>::Max();
            const FVector2D P(Marker.Position);
            for (int32 Index=0; Index<Room->Outline.Num(); ++Index)
            {
                const FVector2D A=Room->Outline[Index], B=Room->Outline[(Index+1)%Room->Outline.Num()];
                const FVector2D D=B-A;
                const FVector2D Closest=A+D*FMath::Clamp(FVector2D::DotProduct(P-A,D)/FMath::Max(D.SizeSquared(),1.),0.,1.);
                const double Distance=FVector2D::DistSquared(P,Closest);
                if (Distance>=Nearest) { continue; }
                Nearest=Distance;
                const FVector2D Axis=D.GetSafeNormal();
                FVector2D Inward(-Axis.Y,Axis.X);
                if (FVector2D::DotProduct(Inward,P-Closest)<0) { Inward *= -1; }
                Front=FVector(Inward,0);
            }
            const double Distance=FMath::Sqrt(Nearest);
            if (Distance < 86.) { Location += Front*(86.-Distance); }
        }
    }
    if (Front.IsNearlyZero()) { Front=FVector::ForwardVector; }
    return FTransform(Front.Rotation(),Location);
}

ABreachSupplyTerminal::ABreachSupplyTerminal()
{
    bReplicates=false;
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.bStartWithTickEnabled=false;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Terminal")));
}

void ABreachSupplyTerminal::Build(const FBreachMapMarker& Marker,int32 Id)
{
    const FString MeshPath=FString(BreachArchitectureKit::Chamfer)+TEXT(".SM_IndustrialChamfer");
    auto* Shape=LoadObject<UStaticMesh>(nullptr,*MeshPath);
    if (!Shape) { return; }
    auto* Alloy=LoadObject<UMaterialInterface>(nullptr,BreachArchitectureKit::Alloy);
    auto* Lens=LoadObject<UMaterialInterface>(nullptr,BreachArchitectureKit::Lamp);
    const FLinearColor Graphite(.077f,.088f,.093f), Rails(.145f,.158f,.161f), Dark(.034f,.039f,.04f);
    const FLinearColor Wear(.267f,.266f,.241f);
    const bool bWeapon=Marker.LootBox==EBreachLootBox::Weapon, bItem=Marker.LootBox==EBreachLootBox::Item;
    Accent=bWeapon ? FLinearColor(.32f,.075f,.06f) :
        bItem ? FLinearColor(.14f,.30f,.19f) : FLinearColor(.49f,.34f,.09f);
    const auto Bounds=Shape->GetBounds();
    const auto LocalTransform=[&](FVector Position,FVector Size,FRotator Rotation)
    {
        const FVector Scale=Size/(Bounds.BoxExtent*2.);
        const FQuat Q=Rotation.Quaternion();
        return FTransform(Q,Position-Q.RotateVector(Bounds.Origin*Scale),Scale);
    };
    TMap<FColor,UInstancedStaticMeshComponent*> Batches;
    const auto Piece=[&](FVector P,FVector Size,FLinearColor Tint,FRotator Rotation=FRotator::ZeroRotator)
    {
        auto*& Batch=Batches.FindOrAdd(Tint.ToFColor(false));
        if (!Batch)
        {
            Batch=NewObject<UInstancedStaticMeshComponent>(this);
            Batch->SetupAttachment(GetRootComponent());
            Batch->SetStaticMesh(Shape);
            Batch->SetCollisionProfileName(TEXT("NoCollision"));
            Batch->SetCanEverAffectNavigation(false);
            Batch->bAllowCullDistanceVolume=false;
            Batch->bNeverDistanceCull=true;
            Batch->RegisterComponent();
            if (auto* M=Batch->CreateDynamicMaterialInstance(0,Alloy))
            {
                M->SetVectorParameterValue(TEXT("Color"),Tint);
                M->SetScalarParameterValue(TEXT("Roughness"), .62f);
            }
        }
        Batch->AddInstance(LocalTransform(P,Size,Rotation));
    };
    Piece({-12,0,76},{50,86,146},Graphite);
    Piece({0,0,7},{74,90,14},Dark);
    Piece({0,0,142},{67,88,16},Rails);
    Piece({16,0,103},{40,76,58},Graphite);
    Piece({19,0,72},{35,75,14},Accent);
    Piece({19,0,24},{35,75,13},Rails);
    Piece({13,0,47},{8,68,38},Dark);
    Piece({24,0,29},{27,68,6},Dark);
    for (double Side : {-1.,1.})
    {
        Piece({11,Side*39,74},{bWeapon ? 50. : 44.,12,134},Rails);
        Piece({30,Side*38,49},{13,12,43},Dark);
        Piece({2,Side*43,101},{50,4,33},Dark);
        Piece({-5,Side*44,66},{49,2,7},Accent);
        for (int32 Slat=-2; Slat<=2; ++Slat)
        {
            Piece({2,Side*45,101+Slat*5.},{43,2,2},Rails);
        }
        for (double Level : {18.,69.,134.})
        {
            Piece({36,Side*40,Level},{3,5,5},Wear);
        }
        Piece({-34,Side*25,83},{7,7,98},Dark);
        Piece({-34,Side*25,55},{9,12,6},Rails);
        Piece({-36,Side*29,110},{4,18,32},Rails);
        Piece({-38,Side*29,119},{3,4,9},Accent);
        for (int32 Scratch=0; Scratch<3; ++Scratch)
        {
            Piece({8.+Scratch*4,Side*43.4,56.-Scratch*3},{14.-Scratch*3,.9,.85},
                FLinearColor(.182f,.184f,.176f),FRotator(-10+Scratch*7,0,0));
        }
    }
    for (int32 Stripe=-3; Stripe<=3; ++Stripe)
    {
        Piece({37,Stripe*8.,20},{1.6,4.5,7},Stripe%2 ? Accent : Dark,FRotator(0,0,30));
    }
    Piece({29,-18,114},{17,38,38},Dark,FRotator(15,0,0));
    Piece({36,20,116},{6,24,27},Rails);
    for (int32 Button=0; Button<3; ++Button)
    {
        Piece({40,16+7.*Button,114},{3,4.5,5},Button==0 ? Accent : Graphite);
    }
    Piece({37,25,95},{2,22,15},Dark);
    if (bWeapon)
    {
        for (int32 Cartridge=-1; Cartridge<=1; ++Cartridge)
        {
            Piece({39,25+Cartridge*5.,95},{2,3,8},Accent);
        }
    }
    else if (bItem)
    {
        Piece({39,25,95},{2,11,3},Accent); Piece({39.2,25,95},{2,3,11},Accent);
    }
    else
    {
        Piece({39,25,95},{2,13,9},Accent);
        Piece({40.2,25,97},{1,13,1.5},Dark);
    }
    const auto MovingPiece=[&](const TCHAR* Name,FVector P,FVector Size,FRotator Rotation)
    {
        auto* Mesh=NewObject<UStaticMeshComponent>(this,FName(Name));
        Mesh->SetupAttachment(GetRootComponent());
        Mesh->SetMobility(EComponentMobility::Movable);
        Mesh->SetStaticMesh(Shape);
        Mesh->SetRelativeTransform(LocalTransform(P,Size,Rotation));
        Mesh->SetCollisionProfileName(TEXT("NoCollision"));
        Mesh->SetCanEverAffectNavigation(false);
        Mesh->bAllowCullDistanceVolume=false;
        Mesh->bNeverDistanceCull=true;
        Mesh->RegisterComponent();
        return Mesh;
    };
    Hatch=MovingPiece(TEXT("Compartimento"),{32,0,49},{7,62,34},FRotator::ZeroRotator);
    if (auto* M=Hatch->CreateDynamicMaterialInstance(0,Alloy))
    {
        M->SetVectorParameterValue(TEXT("Color"),Rails);
    }
    auto* Screen=MovingPiece(TEXT("Monitor"),{37,-18,114},{2.7,33,28},FRotator(15,0,0));
    auto* Indicator=MovingPiece(TEXT("Indicador"),{36,0,136},{4,34,4},FRotator::ZeroRotator);
    Signal=Screen->CreateDynamicMaterialInstance(0,Lens);
    if (Signal) { Indicator->SetMaterial(0,Signal); }
    Display=NewObject<UTextRenderComponent>(this);
    Display->SetupAttachment(GetRootComponent());
    Display->SetRelativeLocation(FVector(39,-18,115));
    Display->SetRelativeRotation(FRotator(15,0,0));
    Display->SetHorizontalAlignment(EHTA_Center);
    Display->SetVerticalAlignment(EVRTA_TextCenter);
    Display->SetWorldSize(4.2f);
    Display->SetTextRenderColor(FColor(224,232,220));
    Display->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Display->SetCanEverAffectNavigation(false);
    Display->SetCastShadow(false);
    Display->bAllowCullDistanceVolume=false;
    Display->bNeverDistanceCull=true;
    Display->RegisterComponent();
    auto* Label=NewObject<UTextRenderComponent>(this);
    Label->SetupAttachment(GetRootComponent());
    Label->SetRelativeLocation(FVector(39,1,75));
    Label->SetHorizontalAlignment(EHTA_Center);
    Label->SetVerticalAlignment(EVRTA_TextCenter);
    Label->SetWorldSize(5.5f);
    Label->SetTextRenderColor(FColor(199,188,164));
    Label->SetText(FText::FromString(FString::Printf(TEXT("%s // %03d"), bWeapon ? TEXT("ARM") :
        bItem ? TEXT("SUP") : TEXT("MIX"), Id+1)));
    Label->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Label->SetCanEverAffectNavigation(false);
    Label->SetCastShadow(false);
    Label->bAllowCullDistanceVolume=false;
    Label->bNeverDistanceCull=true;
    Label->RegisterComponent();
    Refresh();
}

void ABreachSupplyTerminal::SetAvailability(bool bValue)
{
    if (bAvailable==bValue) { return; }
    bAvailable=bValue;
    Refresh();
}

void ABreachSupplyTerminal::PlayCycle()
{
    if (!Hatch) { return; }
    Elapsed=0.;
    SetActorTickEnabled(true);
    Refresh();
}

void ABreachSupplyTerminal::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    Elapsed+=DeltaSeconds;
    const double Open=FMath::SmoothStep(0.,1.,FMath::Clamp((Elapsed-.38)/.27,0.,1.))*
        (1.-FMath::SmoothStep(0.,1.,FMath::Clamp((Elapsed-2.05)/.28,0.,1.)));
    Hatch->SetRelativeLocation(FVector(32,0,49.+Open*31.));
    if (Elapsed>=2.34)
    {
        Elapsed=-1.;
        SetActorTickEnabled(false);
    }
    Refresh();
}

void ABreachSupplyTerminal::Refresh()
{
    if (!Display) { return; }
    const int32 State=Elapsed>=0. ? (Elapsed<.38 ? 1 : 2) : (bAvailable ? 0 : 3);
    if (State==DisplayState) { return; }
    DisplayState=State;
    const TCHAR* Labels[]={TEXT("PRONTO"),TEXT("BUSCANDO"),TEXT("RETIRADA"),TEXT("BLOQUEADO")};
    const FLinearColor Colors[]={Accent*1.15f, FLinearColor(.52f,.34f,.10f),
        FLinearColor(.20f,.49f,.28f), FLinearColor(.086f,.041f,.031f)};
    Display->SetText(FText::FromString(Labels[State]));
    if (Signal) { Signal->SetVectorParameterValue(TEXT("Color"),Colors[State]); }
}
