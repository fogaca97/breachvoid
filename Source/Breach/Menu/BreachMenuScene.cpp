#include "BreachMenuScene.h"
#include "../BreachBrand.h"

#include "Camera/CameraComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    const FVector CameraStart(-965, -235, 140);
    const FRotator CameraAim(-1.0f, 0.1f, 0);
    const FLinearColor Cold = BreachBrand::SteelWhite;
    const FLinearColor Emergency = BreachBrand::CriticalRed;

    struct FSurfaceLook
    {
        FLinearColor Tint;
        float Metallic;
        float Roughness;
        float Glow = 0.0f;
    };

    const TMap<FName, FSurfaceLook> Finishes {
        { TEXT("Wall"), { BreachBrand::Gunmetal * 2.0f, 0.40f, 0.68f } },
        { TEXT("Steel"), { BreachBrand::Gunmetal * 3.5f, 0.52f, 0.45f } },
        { TEXT("Bulkhead"), { BreachBrand::Gunmetal * 2.5f, 0.46f, 0.44f } },
        { TEXT("Dark"), { BreachBrand::CarbonBlack, 0.18f, 0.64f } },
        { TEXT("Deck"), { BreachBrand::Gunmetal * 1.8f, 0.32f, 0.53f } },
        { TEXT("Hazard"), { BreachBrand::HazardGold, 0.28f, 0.48f } },
        { TEXT("Cold"), { Cold, 0.0f, 0.40f, 1.3f } },
        { TEXT("Alarm"), { Emergency, 0.0f, 0.36f, 2.0f } },
        { TEXT("DoorLight"), { BreachBrand::HazardGold, 0.0f, 0.35f, 1.8f } }
    };
}

ABreachMenuScene::ABreachMenuScene()
{
    PrimaryActorTick.bCanEverTick = true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Containment")));

    static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeAsset(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderAsset(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> SurfaceAsset(TEXT("/Game/Menu/M_Containment.M_Containment"));
    Cube = CubeAsset.Object;
    Cylinder = CylinderAsset.Object;
    Surface = SurfaceAsset.Object;

    Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("MenuCamera"));
    Camera->SetupAttachment(RootComponent);
    Camera->SetRelativeLocationAndRotation(CameraStart, CameraAim);
    Camera->SetFieldOfView(67.0f);
    Camera->bConstrainAspectRatio = false;
    PreviewWeapon = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LobbyWeaponPreview"));
    PreviewWeapon->SetupAttachment(Camera);
    PreviewWeapon->SetMobility(EComponentMobility::Movable);
    PreviewWeapon->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    PreviewWeapon->SetCastShadow(false);
    PreviewWeapon->SetLightingChannels(false, true, false);
    PreviewWeapon->SetVisibility(false);
    UPointLightComponent* PreviewLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("LobbyPreviewLight"));
    PreviewLight->SetupAttachment(Camera);
    PreviewLight->SetMobility(EComponentMobility::Movable);
    PreviewLight->SetRelativeLocation(FVector(95, 18, 55));
    PreviewLight->SetIntensity(2200);
    PreviewLight->SetAttenuationRadius(210);
    PreviewLight->SetCastShadows(false);
    PreviewLight->SetLightingChannels(false, true, false);
    Camera->PostProcessSettings.bOverride_AutoExposureMinBrightness = true;
    Camera->PostProcessSettings.bOverride_AutoExposureMaxBrightness = true;
    Camera->PostProcessSettings.AutoExposureMinBrightness = 1.0f;
    Camera->PostProcessSettings.AutoExposureMaxBrightness = 1.0f;
    Camera->PostProcessSettings.bOverride_VignetteIntensity = true;
    Camera->PostProcessSettings.VignetteIntensity = 0.37f;

    UExponentialHeightFogComponent* Fog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("ContainmentHaze"));
    Fog->SetupAttachment(RootComponent);
    Fog->SetFogDensity(0.012f);
    Fog->SetFogHeightFalloff(0.45f);
    Fog->SetFogInscatteringColor(BreachBrand::Gunmetal * 3.0f);
    Fog->SetStartDistance(230.0f);
    Fog->SetVolumetricFog(true);
    Fog->SetVolumetricFogDistance(3400.0f);
    Fog->SetVolumetricFogExtinctionScale(0.58f);

    AddPanel(TEXT("Floor"), FVector(-120, 55, -17), FVector(2060, 790, 30), TEXT("Deck"));
    AddPanel(TEXT("Ceiling"), FVector(-120, 55, 436), FVector(2060, 790, 26), TEXT("Dark"));
    for (const int32 Side : {-1, 1})
    {
        const float WallY = 55 + Side * 400;
        AddPanel(*FString::Printf(TEXT("Wall_%d"), Side), FVector(-120, WallY, 216), FVector(2060, 24, 430), TEXT("Wall"));
        AddPanel(*FString::Printf(TEXT("LowRail_%d"), Side), FVector(-120, WallY - Side * 18, 29),
            FVector(2050, 20, 35), TEXT("Bulkhead"));
        for (int32 Bay = 0; Bay < 6; ++Bay)
        {
            const float X = -935.0f + Bay * 315.0f;
            const FString Key = FString::Printf(TEXT("_%d_%d"), Side, Bay);
            AddPanel(*(TEXT("WallPanel") + Key), FVector(X + 140, WallY - Side * 14, 235),
                FVector(280, 17, 254), TEXT("Bulkhead"));
            AddPanel(*(TEXT("WallInset") + Key), FVector(X + 140, WallY - Side * 25, 210),
                FVector(232, 7, 163), TEXT("Wall"));
            AddPanel(*(TEXT("Pillar") + Key), FVector(X, WallY - Side * 28, 220),
                FVector(48, 52, 416), TEXT("Steel"));
            AddPanel(*(TEXT("PillarFoot") + Key), FVector(X, WallY - Side * 39, 38),
                FVector(64, 75, 75), TEXT("Dark"));
            AddPanel(*(TEXT("Brace") + Key), FVector(X, WallY - Side * 70, 360),
                FVector(43, 27, 163), TEXT("Bulkhead"), FRotator(0, 0, Side * 42.0f));
            AddPanel(*(TEXT("FloorStrip") + Key), FVector(X + 130, WallY - Side * 110, 0),
                FVector(125, 8, 3), Bay % 2 == 0 ? TEXT("DoorLight") : TEXT("Dark"));
            AddPanel(*(TEXT("PanelLight") + Key), FVector(X + 135, WallY - Side * 31, 326),
                FVector(64, 4, 5), Bay % 2 == 0 ? TEXT("Cold") : TEXT("Alarm"));
        }
    }

    for (int32 Bay = 0; Bay < 6; ++Bay)
    {
        const float X = -935.0f + Bay * 315.0f;
        const FString Key = FString::FromInt(Bay);
        AddPanel(*(TEXT("CeilingBeam") + Key), FVector(X, 55, 398), FVector(52, 790, 56), TEXT("Bulkhead"));
        AddPanel(*(TEXT("DeckJoint") + Key), FVector(X, 55, -1.0), FVector(4, 765, 1), TEXT("Dark"));
        AddPanel(*(TEXT("CeilingEmitter") + Key), FVector(X + 75, 152, 411),
            FVector(104, 11, 5), Bay % 2 == 0 ? TEXT("Cold") : TEXT("Alarm"));
        if (Bay % 2 == 0)
        {
            AddPoint(*(TEXT("CeilingFill") + Key), FVector(X + 75, 145, 361), Cold, 5600, 730);
        }
        else
        {
            AddPoint(*(TEXT("EmergencyWash") + Key), FVector(X + 75, 145, 367), Emergency, 1, 655, true);
        }
    }

    for (int32 Pipe = 0; Pipe < 4; ++Pipe)
    {
        AddPanel(*FString::Printf(TEXT("ServicePipe_%d"), Pipe), FVector(-131, 300 + Pipe * 27, 372),
            FVector(12, 12, 2010), Pipe == 1 ? TEXT("Hazard") : TEXT("Steel"), FRotator(90, 0, 0), true);
    }

    AddPanel(TEXT("EndWall"), FVector(913, 55, 214), FVector(64, 790, 435), TEXT("Wall"));
    AddPanel(TEXT("DoorFrame"), FVector(862, 100, 205), FVector(54, 435, 408), TEXT("Steel"));
    AddPanel(TEXT("DoorGasket"), FVector(830, 100, 190), FVector(24, 386, 365), TEXT("Dark"));
    for (const int32 Leaf : {-1, 1})
    {
        const float Y = 100 + Leaf * 94.5f;
        const FString Key = FString::FromInt(Leaf);
        AddPanel(*(TEXT("DoorLeaf") + Key), FVector(801, Y, 188), FVector(35, 181, 353), TEXT("Bulkhead"));
        AddPanel(*(TEXT("DoorShield") + Key), FVector(779, Y, 192), FVector(13, 148, 204), TEXT("Steel"));
        AddPanel(*(TEXT("DoorLower") + Key), FVector(776, Y, 59), FVector(14, 147, 38), TEXT("Dark"));
        AddPanel(*(TEXT("DoorEdgeLight") + Key), FVector(818, 100 + Leaf * 207, 204),
            FVector(14, 9, 250), TEXT("Alarm"));
        AddPanel(*(TEXT("DoorLatch") + Key), FVector(762, 100 + Leaf * 31, 192),
            FVector(23, 47, 32), TEXT("Dark"));
        AddPanel(*(TEXT("LatchIndicator") + Key), FVector(749, 100 + Leaf * 31, 192),
            FVector(4, 10, 6), TEXT("DoorLight"));
        for (int32 Stripe = 0; Stripe < 5; ++Stripe)
        {
            AddPanel(*FString::Printf(TEXT("Hazard_%d_%d"), Leaf, Stripe),
                FVector(769, Y - 56 + Stripe * 28, 59), FVector(2, 10, 35),
                TEXT("Hazard"), FRotator(0, 0, 34));
        }
    }
    AddPanel(TEXT("DoorLightHousing"), FVector(806, 100, 381), FVector(48, 187, 26), TEXT("Dark"));
    AddPanel(TEXT("DoorAlarmLight"), FVector(779, 100, 381), FVector(9, 152, 9), TEXT("Alarm"));
    AddPanel(TEXT("LockConsole"), FVector(854, 345, 137), FVector(62, 52, 78), TEXT("Bulkhead"));
    AddPanel(TEXT("LockConsoleScreen"), FVector(819, 345, 153), FVector(8, 30, 24), TEXT("DoorLight"));
    AddPoint(TEXT("DoorColdKey"), FVector(641, 157, 347), Cold, 7400, 715);
    AddPoint(TEXT("DoorRedBounce"), FVector(748, 100, 322), Emergency, 1, 510, true);
    AddPoint(TEXT("DoorLowFill"), FVector(637, 192, 44), Cold, 950, 450);
}

bool ABreachMenuScene::SetWeaponPreview(const TCHAR* Package)
{
    UStaticMesh* Selected = Package ? LoadObject<UStaticMesh>(nullptr, Package) : nullptr;
    PreviewWeapon->SetStaticMesh(Selected);
    PreviewWeapon->SetVisibility(Selected != nullptr);
    if (!Selected) { return false; }

    const FBoxSphereBounds Bounds = Selected->GetBounds();
    const double Scale = 73.0 / FMath::Max(1.0, Bounds.BoxExtent.GetMax() * 2.0);
    const FRotator Rotation(-5, -76, 0);
    const FVector Center(175, 38, 21);
    PreviewWeapon->SetRelativeTransform(FTransform(Rotation, Center - Rotation.RotateVector(Bounds.Origin * Scale),
        FVector(Scale)));
    return true;
}

void ABreachMenuScene::AddPanel(FName Name, FVector Center, FVector Dimensions, FName Finish,
    FRotator Rotation, bool bCylinder)
{
    UStaticMeshComponent* Mesh = CreateDefaultSubobject<UStaticMeshComponent>(Name);
    Mesh->SetupAttachment(RootComponent);
    Mesh->SetStaticMesh(bCylinder ? Cylinder : Cube);
    Mesh->SetRelativeLocationAndRotation(Center, Rotation);
    Mesh->SetRelativeScale3D(Dimensions / 100.0);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetGenerateOverlapEvents(false);
    Mesh->ComponentTags.Add(Finish);
    Panels.Add(Mesh);
    if (Finish == TEXT("Alarm"))
    {
        AlarmPanels.Add(Mesh);
    }
}

void ABreachMenuScene::AddPoint(FName Name, FVector Center, const FLinearColor& Color, float Intensity,
    float Radius, bool bEmergency)
{
    UPointLightComponent* Light = CreateDefaultSubobject<UPointLightComponent>(Name);
    Light->SetupAttachment(RootComponent);
    Light->SetRelativeLocation(Center);
    Light->SetMobility(EComponentMobility::Movable);
    Light->SetLightColor(Color);
    Light->SetIntensity(Intensity);
    Light->SetAttenuationRadius(Radius);
    Light->SetSourceRadius(15.0f);
    Light->SetCastShadows(false);
    if (bEmergency)
    {
        EmergencyLights.Add(Light);
    }
}

void ABreachMenuScene::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    FinishSurfaces();
}

void ABreachMenuScene::BeginPlay()
{
    Super::BeginPlay();
    FinishSurfaces();
}

void ABreachMenuScene::FinishSurfaces()
{
    if (!Surface)
    {
        return;
    }

    for (UStaticMeshComponent* Mesh : Panels)
    {
        const FSurfaceLook& Look = Finishes.FindChecked(Mesh->ComponentTags[0]);
        UMaterialInstanceDynamic* Material = Mesh->CreateDynamicMaterialInstance(0, Surface);
        Material->SetVectorParameterValue(TEXT("Tint"), Look.Tint);
        Material->SetScalarParameterValue(TEXT("Metallic"), Look.Metallic);
        Material->SetScalarParameterValue(TEXT("Roughness"), Look.Roughness);
        Material->SetScalarParameterValue(TEXT("Glow"), Look.Glow);
    }
}

void ABreachMenuScene::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    Elapsed += DeltaSeconds;
    const double T = Elapsed;
    Camera->SetRelativeLocation(CameraStart + FVector(32 * FMath::Sin(T * 0.15),
        24 * FMath::Sin(T * 0.21), 3.4 * FMath::Sin(T * 0.26)));
    Camera->SetRelativeRotation(CameraAim + FRotator(0.35 * FMath::Sin(T * 0.16),
        0.85 * FMath::Sin(T * 0.19), 0));

    const float Wave = 0.5f + 0.5f * FMath::Cos(T * 2.4);
    const float Pulse = 0.19f + 0.81f * Wave * Wave;
    for (UPointLightComponent* Light : EmergencyLights)
    {
        Light->SetIntensity(8700.0f * Pulse);
    }
    for (UStaticMeshComponent* Mesh : AlarmPanels)
    {
        if (UMaterialInstanceDynamic* Material = Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(0)))
        {
            Material->SetScalarParameterValue(TEXT("Glow"), 4.5f * Pulse);
        }
    }
}
