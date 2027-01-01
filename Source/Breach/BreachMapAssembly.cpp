#include "BreachSession.h"

#include "BreachArchitectureKit.h"
#include "BreachBrand.h"
#include "BreachDamageSector.h"
#include "BreachFacilityStructures.h"
#include "BreachMapV2.h"
#include "BreachOrbitalVista.h"
#include "BreachRoomFurnishing.h"
#include "BreachSupplyTerminal.h"
#include "BreachSurvival.h"
#include "Components/BoxComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/TextureCube.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "UObject/UnrealType.h"

namespace
{
    struct FEnvironmentProp
    {
        const TCHAR* Path;
        FVector Size;
        int32 Weight;
        bool bWall;
        const TCHAR* Fallback = nullptr;
        bool bDesk = false;
    };

    const FEnvironmentProp Props[] = {
        {TEXT("Furniture/Prop_Desk_Medium"), {125, 62, 78}, 4, true},
        {TEXT("Furniture/Prop_Chair"), {48, 48, 82}, 2, false},
        {TEXT("Storage/Prop_Locker"), {78, 53, 178}, 4, true},
        {TEXT("Storage/Prop_Shelves_WideTall"), {115, 50, 160}, 3, true},
        {TEXT("Industrial/Prop_Barrel_Large"), {68, 68, 93}, 3, false},
        {TEXT("Electronic/Prop_Computer"), {65, 45, 68}, 3, true},
        {TEXT("Electronic/Prop_AccessPoint"), {56, 28, 118}, 2, true},
        {TEXT("Industrial/Prop_Vent_Big"), {94, 33, 80}, 2, true},
        {TEXT("Industrial/Prop_PipeHolder"), {65, 44, 104}, 3, true},
        {TEXT("Medical/Prop_HealthPack_Tube"), {38, 30, 52}, 2, true},
        {TEXT("../Interactive/Searchable/Prop_Crate_Large"), {97, 75, 69}, 4, false},
        {TEXT("/Game/CR_Computer_1_Demo/Meshes/Cosmic_Retro_Computer_7"), {128, 69, 100}, 4, true, TEXT("Props/Electronic/Prop_Computer")},
        {TEXT("/Game/CR_Computer_1_Demo/Meshes/Cosmic_Retro_Computer_3"), {64, 61, 138}, 4, true, TEXT("Props/Electronic/Prop_AccessPoint")},
        {TEXT("/Game/CR_Computer_1_Demo/Meshes/Cosmic_Retro_Computer_15"), {84, 22, 45}, 4, true, TEXT("Props/Electronic/Prop_Computer"), true},
        {TEXT("/Game/CR_Computer_1_Demo/Meshes/Cosmic_Retro_Computer_14"), {44, 47, 46}, 4, true, TEXT("Props/Electronic/Prop_Computer"), true},
    };
    // Order follows S01–S25 in the procedural room catalog.
    const int32 RoomProps[][3] = {
        {13,0,1},{0,1,6},{0,1,5},{3,10,4},{2,1,10},
        {1,0,10},{0,1,3},{2,8,7},{2,1,3},{12,6,2},
        {8,4,3},{9,2,1},{11,0,9},{14,8,7},{3,2,10},
        {12,8,2},{7,8,6},{11,5,7},{4,8,10},{8,4,7},
        {10,4,3},{14,9,0},{2,9,7},{3,0,7},{0,3,1},
    };

    const TCHAR* SectorLabels[] = {
        TEXT("ADMINISTRAÇÃO"), TEXT("BRIEFING"), TEXT("RECEPÇÃO"), TEXT("DEPÓSITO"), TEXT("DORMITÓRIO"),
        TEXT("DESCANSO"), TEXT("REFEITÓRIO"), TEXT("SANITÁRIOS"), TEXT("VESTIÁRIO"), TEXT("SEGURANÇA"),
        TEXT("MANUTENÇÃO"), TEXT("ENFERMARIA"), TEXT("LABORATÓRIO"), TEXT("SALA TÉCNICA"), TEXT("RESERVA"),
        TEXT("CONTENÇÃO"), TEXT("DESCONTAMINAÇÃO"), TEXT("SERVIDORES"), TEXT("PRODUÇÃO"), TEXT("MÁQUINAS"),
        TEXT("HANGAR"), TEXT("CIRURGIA"), TEXT("NECROTÉRIO"), TEXT("COZINHA"), TEXT("CONVIVÊNCIA")
    };

    UStaticMesh* LoadEnvironmentMesh(const FString& Relative)
    {
        const FString Path = Relative.StartsWith(TEXT("/")) ? Relative : TEXT("/Game/Breach/Environment/") + Relative;
        return LoadObject<UStaticMesh>(nullptr, *(Path + TEXT(".") + FPaths::GetCleanFilename(Path)), nullptr, LOAD_NoWarn);
    }

    double SpanDistance(const FVector2D& P, const FVector2D& A, const FVector2D& B)
    {
        const FVector2D D = B - A;
        const double Along = FMath::Clamp(FVector2D::DotProduct(P - A, D) /
            FMath::Max(D.SizeSquared(), 1.0), 0.0, 1.0);
        return FVector2D::Distance(P, A + D * Along);
    }

    bool FitsOutline(const TArray<FVector2D>& Outline, const FVector2D& P, double Margin)
    {
        bool bInside = false;
        for (int32 I = 0; I < Outline.Num(); ++I)
        {
            const auto& A = Outline[I];
            const auto& B = Outline[(I + 1) % Outline.Num()];
            if (SpanDistance(P, A, B) < Margin) { return false; }
            if ((A.Y > P.Y) != (B.Y > P.Y) && P.X < A.X + (B.X - A.X) * (P.Y - A.Y) / (B.Y - A.Y))
            {
                bInside = !bInside;
            }
        }
        return bInside;
    }

    struct FWallSurfaceMesh
    {
        TArray<FVector> Points, Normals;
        TArray<FVector2D> UVs;
        TArray<FProcMeshTangent> Tangents;
        TArray<int32> Triangles;

        void AddFace(const FVector& Origin, const FVector& Across, const FVector& Up)
        {
            const int32 First = Points.Num();
            const FVector Normal = FVector::CrossProduct(Across, Up).GetSafeNormal();
            const FVector UAxis = Across.GetSafeNormal();
            const FVector VAxis = Up.GetSafeNormal();
            for (const FVector& Point : {Origin, Origin + Across, Origin + Across + Up, Origin + Up})
            {
                Points.Add(Point);
                Normals.Add(Normal);
                Tangents.Emplace(UAxis, false);
                UVs.Emplace(FVector::DotProduct(Point, UAxis) / 300.0, FVector::DotProduct(Point, VAxis) / 300.0);
            }
            Triangles.Append({First, First + 2, First + 1, First, First + 3, First + 2});
        }

        void AddWall(const FBreachWallSpan& Wall, double Thickness)
        {
            const FVector Along(Wall.To - Wall.From, 0);
            const FVector Across = FVector::CrossProduct(FVector::UpVector, Along).GetSafeNormal() * Thickness;
            const FVector Up(0, 0, Wall.Height);
            const FVector A = FVector(Wall.From, Wall.Bottom) - Across * .5;
            const FVector B = A + Along;
            AddFace(A, Along, Up);
            AddFace(B + Across, -Along, Up);
            AddFace(B, Across, Up);
            AddFace(A + Across, -Across, Up);
            AddFace(A + Up, Along, Across);
            AddFace(A + Across, Along, -Across);
        }
    };

    // The generator winds its room outlines counterclockwise. Offset both bands
    // along the interior normals so the paint meets at angled corners.
    void AddFloorMarkings(const FBreachChunk& Chunk, const FBreachMapDescriptor& Layout,
        TArray<FVector>& Points, TArray<int32>& Triangles, double Near, double Far)
    {
        const auto& Outline = Chunk.Outline;
        const int32 Count = Outline.Num();
        if (Count < 3) { return; }
        TArray<FVector2D, TInlineAllocator<32>> Normals, Corners;
        for (int32 I = 0; I < Count; ++I)
        {
            const FVector2D Axis = (Outline[(I + 1) % Count] - Outline[I]).GetSafeNormal();
            Normals.Emplace(-Axis.Y, Axis.X);
        }
        for (int32 I = 0; I < Count; ++I)
        {
            const FVector2D Corner = (Normals[(I + Count - 1) % Count] + Normals[I]).GetSafeNormal();
            Corners.Add(Corner / FMath::Max(.32, FVector2D::DotProduct(Corner, Normals[I])));
        }
        for (int32 I = 0; I < Count; ++I)
        {
            const int32 Next = (I + 1) % Count;
            const FVector2D Origin = Outline[I];
            const FVector2D Span = Outline[Next] - Origin;
            const double Length = Span.Size();
            if (Length < 1) { continue; }
            const FVector2D Axis = Span / Length;
            const auto Paint = [&](double From, double To)
            {
                if (To - From < 2) { return; }
                const FVector2D Start = Origin + Axis * From;
                const FVector2D End = Origin + Axis * To;
                const FVector2D StartNormal = From == 0 ? Corners[I] : Normals[I];
                const FVector2D EndNormal = To == Length ? Corners[Next] : Normals[I];
                const FVector2D A = Start + StartNormal * Near, B = End + EndNormal * Near;
                const FVector2D C = End + EndNormal * Far, D = Start + StartNormal * Far;
                // Tight concave shapes can run out of room for the full band.
                if (FVector2D::DotProduct(B - A, Axis) <= 0 || FVector2D::DotProduct(C - D, Axis) <= 0 ||
                    !FitsOutline(Outline, A, 1) || !FitsOutline(Outline, B, 1) ||
                    !FitsOutline(Outline, C, 1) || !FitsOutline(Outline, D, 1) ||
                    !FitsOutline(Outline, (A + B + C + D) * .25, 1)) { return; }
                const int32 Base = Points.Num();
                for (const FVector2D& Corner : {A, B, C, D}) { Points.Emplace(Corner, .55); }
                Triangles.Append({Base, Base + 2, Base + 1, Base, Base + 3, Base + 2});
            };
            const FName Socket(*FString::FromInt(I));
            TArray<FVector2D, TInlineAllocator<4>> Openings;
            for (const FBreachConnection& Door : Layout.Connections)
            {
                if ((Door.A != Chunk.Id || Door.SocketA != Socket) &&
                    (Door.B != Chunk.Id || Door.SocketB != Socket)) { continue; }
                const double Center = FVector2D::DotProduct(Door.Opening - Origin, Axis);
                const double HalfWidth = Door.Size.X * .5 + 15;
                Openings.Emplace(FMath::Clamp(Center - HalfWidth, 0., Length),
                    FMath::Clamp(Center + HalfWidth, 0., Length));
            }
            Openings.Sort([](const FVector2D& A, const FVector2D& B) { return A.X < B.X; });
            double Cursor = 0;
            for (const FVector2D& Gap : Openings)
            {
                Paint(Cursor, Gap.X);
                Cursor = FMath::Max(Cursor, Gap.Y);
            }
            Paint(Cursor, Length);
        }
    }

    struct FMapLighting
    {
        FLinearColor Interior;
        FLinearColor Sky;
        FLinearColor SunColor;
        float SunPitch;
        float SunLux;
        float Haze;
    };

    // Subterrâneo, militar ao amanhecer, industrial âmbar, hospital nublado,
    // distrito ao entardecer e estação científica de céu frio.
    const FMapLighting LightingProfiles[] = {
        {{.79f,.88f,1}, {1,1,1},             {1,1,1},           -24, 0,  1},
        {{.83f,.90f,1}, {.72f,.85f,1},      {.87f,.94f,1},     -12, 22, 1.5f},
        {{1,.83f,.64f}, {1,.73f,.47f},      {1,.68f,.38f},     -14, 31, 3.2f},
        {{.83f,1,.95f}, {.76f,.82f,.87f},   {.89f,.93f,.97f},  -30, 16, 4.8f},
        {{1,.88f,.75f}, {.92f,.66f,1},      {1,.59f,.40f},      -8, 19, 2.3f},
        {{.67f,.83f,1}, {.69f,.86f,1},      {.80f,.93f,1},     -37, 32, .65f},
    };

    double WastelandRadius(const FBox& Bounds)
    {
        return FMath::Max(42000.,FVector2D(Bounds.GetExtent()).Size()+22000.);
    }

    bool SpawnGoodSky(AActor& Owner, const FBox& Bounds, int32 Profile)
    {
        UClass* SkyClass = LoadClass<AActor>(nullptr,
            TEXT("/Game/GoodSkyV3/Blueprints/BP_GoodSkyV3.BP_GoodSkyV3_C"), nullptr, LOAD_NoWarn);
        if (!SkyClass) { return false; }

        const FTransform Transform(FRotator::ZeroRotator, Bounds.GetCenter());
        AActor* Sky = Owner.GetWorld()->SpawnActorDeferred<AActor>(SkyClass, Transform, &Owner, nullptr,
            ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
        if (!Sky) { return false; }
        Sky->SetReplicates(false);

        static const TCHAR* Presets[] = {
            TEXT("Style Cold"), TEXT("SunRise"), TEXT("SunSet In Burn"),
            TEXT("Style Cold"), TEXT("SunSet Smoothly"), TEXT("Style Cold")
        };
        const FString Preset = Presets[FMath::Clamp(Profile, 0, int32(UE_ARRAY_COUNT(Presets))-1)];
        FProperty* Property = SkyClass->FindPropertyByName(TEXT("SkyPreset"));
        const auto* EnumProperty = CastField<FEnumProperty>(Property);
        const auto* ByteProperty = CastField<FByteProperty>(Property);
        const UEnum* PresetEnum = EnumProperty ? EnumProperty->GetEnum() : ByteProperty ? ByteProperty->Enum.Get() : nullptr;
        if (PresetEnum)
        {
            for (int32 Index=0; Index<PresetEnum->NumEnums(); ++Index)
            {
                if (PresetEnum->GetDisplayNameTextByIndex(Index).ToString()!=Preset) { continue; }
                const int64 Value = PresetEnum->GetValueByIndex(Index);
                if (EnumProperty)
                {
                    EnumProperty->GetUnderlyingProperty()->SetIntPropertyValue(
                        EnumProperty->ContainerPtrToValuePtr<void>(Sky), Value);
                }
                else { ByteProperty->SetPropertyValue_InContainer(Sky, uint8(Value)); }
                break;
            }
        }
        if (const auto* AutoCycle = FindFProperty<FBoolProperty>(SkyClass, TEXT("bAutoCycleInPlay")))
        {
            AutoCycle->SetPropertyValue_InContainer(Sky, false);
        }
        Sky->SetActorEnableCollision(false);
        Sky->FinishSpawning(Transform);

        TInlineComponentArray<UStaticMeshComponent*> DomeMeshes(Sky);
        if (!DomeMeshes.ContainsByPredicate([](const UStaticMeshComponent* Mesh)
        {
            return Mesh->GetStaticMesh() && Mesh->IsVisible();
        }))
        {
            Sky->Destroy();
            return false;
        }
        const double MinRadius = WastelandRadius(Bounds)*3.;
        for (UStaticMeshComponent* Dome : DomeMeshes)
        {
            Dome->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Dome->SetCanEverAffectNavigation(false);
            Dome->SetCastShadow(false);
            Dome->SetAffectDynamicIndirectLighting(false);
            Dome->SetAffectDistanceFieldLighting(false);
            if (Dome->GetStaticMesh() && Dome->GetStaticMesh()->GetName().StartsWith(TEXT("SM_GoodSky_")) &&
                Dome->Bounds.SphereRadius > 1. && Dome->Bounds.SphereRadius < MinRadius)
            {
                Dome->SetWorldScale3D(Dome->GetComponentScale()*(MinRadius/Dome->Bounds.SphereRadius));
            }
        }
        TInlineComponentArray<ULightComponentBase*> Lights(Sky);
        for (ULightComponentBase* Light : Lights) { Light->SetVisibility(false); }
        return true;
    }
}

UStaticMeshComponent* ABreachGameState::AddEnvironmentSkin(UStaticMeshComponent& Block, const TCHAR* Asset, const FVector& Size)
{
    UStaticMesh* Mesh = LoadEnvironmentMesh(Asset);
    if (!Mesh) { Mesh = Cube; }
    if (!Mesh) { return nullptr; }
    auto* Skin = NewObject<UStaticMeshComponent>(this);
    Skin->SetupAttachment(&Block);
    Skin->SetMobility(EComponentMobility::Movable);
    Skin->SetAbsolute(false, false, true);
    Skin->SetStaticMesh(Mesh);
    Skin->SetCollisionProfileName(TEXT("NoCollision"));
    Skin->SetCanEverAffectNavigation(false);
    if (Block.GetMaterial(0)) { Skin->SetMaterial(0, Block.GetMaterial(0)); }
    const FBoxSphereBounds Bounds = Mesh->GetBounds();
    const FVector Dims = Bounds.BoxExtent * 2;
    const FVector Scale(Size.X / FMath::Max(1.0, Dims.X), Size.Y / FMath::Max(1.0, Dims.Y),
        Size.Z / FMath::Max(1.0, Dims.Z));
    Skin->SetRelativeScale3D(Scale);
    Skin->SetRelativeLocation(-Bounds.Origin * Scale / Block.GetRelativeScale3D());
    Skin->RegisterComponent();
    return Skin;
}

const TCHAR* ABreachGameState::RoomLabel(const FBreachChunk& Chunk)
{
    const int32 Index=FCString::Atoi(*Chunk.Room.Mid(1))-1;
    return Index>=0 && Index<UE_ARRAY_COUNT(SectorLabels) ? SectorLabels[Index] :
        Chunk.Corridor.IsEmpty() ? TEXT("SETOR") : TEXT("CORREDOR");
}

void ABreachGameState::BuildTerrestrialBackdrop()
{
    const FBox Bounds=MapBounds();
    const double Radius=WastelandRadius(Bounds);
    const FVector2D Center(Bounds.GetCenter());
    constexpr double GroundZ=-8.;
    constexpr int32 Sides=48;
    const auto RingPoint=[&](int32 Side,double Distance,double Z)
    {
        const double Angle=Side*(UE_TWO_PI/Sides);
        return FVector(Center+FVector2D(FMath::Cos(Angle),FMath::Sin(Angle))*Distance,Z);
    };
    const auto Collider=[&](const FVector& Position,const FVector& Extent,const FRotator& Rotation)
    {
        auto* Box=NewObject<UBoxComponent>(this);
        Box->SetupAttachment(GetRootComponent());
        Box->SetBoxExtent(Extent);
        Box->SetRelativeLocation(Position);
        Box->SetRelativeRotation(Rotation);
        Box->SetCollisionProfileName(TEXT("BlockAll"));
        Box->SetGenerateOverlapEvents(false);
        Box->SetCanEverAffectNavigation(false);
        Box->RegisterComponent();
    };
    Collider(FVector(Center,GroundZ-150),FVector(Radius*1.1,Radius*1.1,150),FRotator::ZeroRotator);
    for (int32 I=0; I<Sides; ++I)
    {
        const FVector A=RingPoint(I,Radius,GroundZ), B=RingPoint((I+1)%Sides,Radius,GroundZ);
        const FVector Span=B-A;
        Collider((A+B)*.5+FVector(0,0,2400),FVector(Span.Size()*.5+35,110,2500),Span.Rotation());
    }
    if (GetNetMode()==NM_DedicatedServer) { return; }

    auto* Terrain=NewObject<UProceduralMeshComponent>(this);
    Terrain->SetupAttachment(GetRootComponent());
    Terrain->SetCollisionProfileName(TEXT("NoCollision"));
    Terrain->SetCanEverAffectNavigation(false);
    Terrain->SetCastShadow(false);
    Terrain->SetLightingChannels(true,true,false);
    Terrain->RegisterComponent();
    const auto Section=[&](int32 Id, const TArray<FVector>& Points, const TArray<int32>& Triangles,
        const TArray<FVector>& Normals, const FLinearColor& Color)
    {
        TArray<FVector2D> UV;
        for (const FVector& Point : Points) { UV.Add(FVector2D(Point)/480.); }
        Terrain->CreateMeshSection_LinearColor(Id,Points,Triangles,Normals,UV,{},{},false);
        if (BlockMaterial)
        {
            Terrain->SetMaterial(Id,BlockMaterial);
            if (auto* Material=Terrain->CreateDynamicMaterialInstance(Id))
            {
                Material->SetVectorParameterValue(TEXT("Color"),Color);
            }
        }
    };
    const double Extent=Radius*1.95;
    Section(0,{FVector(Center+FVector2D(-Extent,-Extent),GroundZ),FVector(Center+FVector2D(-Extent,Extent),GroundZ),
        FVector(Center+FVector2D(Extent,Extent),GroundZ),FVector(Center+FVector2D(Extent,-Extent),GroundZ)},
        {0,1,2,0,2,3},{FVector::UpVector,FVector::UpVector,FVector::UpVector,FVector::UpVector},
        FLinearColor(.19f,.158f,.118f));

    struct FFacets { TArray<FVector> Points, Normals; TArray<int32> Triangles; };
    FFacets Shades[5];
    FRandomStream Random(BreachMap::DeriveSeed(Layout.WorldSeed,"Wasteland",0));
    const auto Face=[&](int32 Shade,const FVector& A,const FVector& B,const FVector& C)
    {
        auto& Mesh=Shades[Shade];
        const int32 Index=Mesh.Points.Num();
        const FVector Normal=FVector::CrossProduct(C-A,B-A).GetSafeNormal();
        Mesh.Points.Append({A,B,C});
        Mesh.Normals.Append({Normal,Normal,Normal});
        Mesh.Triangles.Append({Index,Index+1,Index+2});
    };
    for (int32 Range=0; Range<2; ++Range)
    {
        FVector Foot[Sides], Ridge[Sides], Back[Sides];
        for (int32 I=0; I<Sides; ++I)
        {
            Foot[I]=RingPoint(I,Radius*(Range ? 1.31 : .945),GroundZ-15);
            Ridge[I]=RingPoint(I,Radius*(Range ? 1.56 : 1.13)*Random.FRandRange(.95f,1.05f),
                Radius*Random.FRandRange(.042f,Range ? .28f : .16f));
            Back[I]=RingPoint(I,Radius*(Range ? 1.88 : 1.33),GroundZ-15);
        }
        const int32 Shade=Range ? 3 : 0;
        for (int32 I=0; I<Sides; ++I)
        {
            const int32 J=(I+1)%Sides;
            Face(Shade,Foot[I],Foot[J],Ridge[I]);
            Face(Shade+1,Foot[J],Ridge[J],Ridge[I]);
            Face(Shade+1,Ridge[I],Ridge[J],Back[I]);
            Face(Shade,Back[I],Ridge[J],Back[J]);
        }
    }
    for (int32 I=0; I<36; ++I)
    {
        const FVector P=RingPoint(Random.RandRange(0,Sides-1),Radius*Random.FRandRange(.62f,.91f),GroundZ+1);
        const double Width=Random.FRandRange(105.f,390.f);
        const FVector Peak=P+FVector(Width*.18,-Width*.13,Width*.12);
        const FVector A=P+FVector(-Width,0,0), B=P+FVector(Width*.3,Width*.53,0), C=P+FVector(Width*.5,-Width*.39,0);
        Face(0,A,B,Peak);
        Face(2,B,C,Peak);
        Face(1,C,A,Peak);
    }
    const FLinearColor Palette[]={FLinearColor(.145f,.11f,.084f),FLinearColor(.215f,.163f,.116f),
        FLinearColor(.29f,.24f,.15f),FLinearColor(.095f,.090f,.087f),FLinearColor(.132f,.122f,.108f)};
    for (int32 I=0; I<UE_ARRAY_COUNT(Shades); ++I)
    {
        const auto& Mesh=Shades[I];
        if (!Mesh.Points.IsEmpty()) { Section(I+1,Mesh.Points,Mesh.Triangles,Mesh.Normals,Palette[I]); }
    }
}

void ABreachGameState::AssemblePolygonalLayout()
{
    const bool bRender = GetNetMode() != NM_DedicatedServer;
    const bool bOrbital=OrbitalDistribution.X>=0;
    const auto OrbitalOpenings=BreachOrbital::Plan(Layout,OrbitalDistribution);
    const auto DamageSectors=BreachDamage::Select(Layout,bOrbital);
    const TCHAR* BoxShape = TEXT("/Engine/BasicShapes/Cube");
    const TCHAR* PipeShape = TEXT("/Engine/BasicShapes/Cylinder");
    const TCHAR* WearShape = TEXT("/Engine/BasicShapes/Plane");
    const FLinearColor Steel(.14f, .17f, .18f);
    const FLinearColor DarkSteel(.065f, .081f, .09f);
    const FLinearColor FadedPaint(.22f, .24f, .18f);
    const FLinearColor Conduit(.25f, .16f, .105f);
    UMaterialInterface* Wear = bRender ? LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/Breach/Environment/Materials/Master/M_IndustrialFloorWear.M_IndustrialFloorWear"),
        nullptr, LOAD_NoWarn) : nullptr;
    UMaterialInterface* Alloy = bRender ? LoadObject<UMaterialInterface>(nullptr, BreachArchitectureKit::Alloy, nullptr, LOAD_NoWarn) : nullptr;
    UMaterialInterface* ArchitecturalConcrete = bRender ? LoadObject<UMaterialInterface>(nullptr,
        BreachArchitectureKit::Concrete, nullptr, LOAD_NoWarn) : nullptr;
    UMaterialInterface* Glass = bRender ? LoadObject<UMaterialInterface>(nullptr,BreachArchitectureKit::GlassMaterial,nullptr,LOAD_NoWarn) : nullptr;
    UMaterialInterface* FieldMaterial=bRender ? LoadObject<UMaterialInterface>(nullptr,BreachDamage::FieldMaterial,nullptr,LOAD_NoWarn) : nullptr;
    UMaterialInterface* ClawMaterial=bRender ? LoadObject<UMaterialInterface>(nullptr,BreachDamage::ClawMaterial,nullptr,LOAD_NoWarn) : nullptr;
    UMaterialInterface* SpillMaterial=bRender ? LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/Breach/Environment/Architecture/Modular/M_FacilitySpill.M_FacilitySpill"),nullptr,LOAD_NoWarn) : nullptr;
    UMaterialInterface* RetroMaterial=bRender ? LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/Breach/Environment/Architecture/Modular/M_RetroComputersInstanced.M_RetroComputersInstanced"),
        nullptr,LOAD_NoWarn) : nullptr;
    UMaterialInterface* Indicator = bRender ? LoadObject<UMaterialInterface>(nullptr, BreachArchitectureKit::Lamp, nullptr, LOAD_NoWarn) : nullptr;
    UMaterialInterface* DustMaterial = bRender ? LoadObject<UMaterialInterface>(nullptr, BreachArchitectureKit::DustMaterial, nullptr, LOAD_NoWarn) : nullptr;
    TMap<FString, UStaticMesh*> Meshes;
    TMap<FString, UHierarchicalInstancedStaticMeshComponent*> Batches;
    int32 DecorInstances = 0;
    const auto AddScenery = [&](const FString& Path, const FVector& Position, const FVector& Size, const FQuat& Rotation,
        const FLinearColor& Tint)
    {
        const bool bWear = Path == WearShape;
        const bool bLens = Path == BreachArchitectureKit::Lens;
        const bool bFloorJoint = Path == BreachArchitectureKit::FloorJoint;
        const bool bDust = Path == BreachArchitectureKit::Dust;
        const bool bField=Path==BreachDamage::Field;
        const bool bClaw=Path==BreachDamage::ClawMark;
        const bool bSpill=Path==BreachDamage::Spill;
        const bool bGlass = Path == BreachArchitectureKit::Glazing;
        const bool bStone = Path == BreachArchitectureKit::Stone;
        const bool bSmall = bLens || bDust || Path == BreachArchitectureKit::SmallDetail;
        const bool bKitMesh = bSmall || bGlass || bStone || Path == BreachArchitectureKit::Chamfer;
        if ((bWear && !Wear) || (bDust && !DustMaterial) || (bClaw && !ClawMaterial)) { return false; }
        UStaticMesh* const* Existing = Meshes.Find(Path);
        UStaticMesh* Mesh = Existing ? *Existing : bFloorJoint ? Cube.Get() :
            LoadEnvironmentMesh(bField || bClaw || bSpill ? WearShape : bKitMesh ? BreachArchitectureKit::Chamfer : *Path);
        if (!Existing)
        {
            if (bKitMesh && !Mesh) { Mesh = Cube; }
            Meshes.Add(Path, Mesh);
        }
        if (!Mesh) { return false; }
        const FString Key = Tint.A > 0 ? Path + TEXT("|") + Tint.ToFColor(false).ToHex() : Path;
        UHierarchicalInstancedStaticMeshComponent*& Batch = Batches.FindOrAdd(Key);
        if (!Batch)
        {
            Batch = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
            Batch->bAutoRebuildTreeOnInstanceChanges = false;
            Batch->SetupAttachment(GetRootComponent());
            Batch->SetStaticMesh(Mesh);
            Batch->SetCollisionProfileName(TEXT("NoCollision"));
            Batch->SetCanEverAffectNavigation(false);
            Batch->bAllowCullDistanceVolume = false;
            const bool bSurfaceDetail = bWear || bClaw || bSpill || bDust;
            Batch->SetCullDistances(bSurfaceDetail ? 4500 : 0, bSurfaceDetail ? 7500 : 0);
            if (bFloorJoint || bSmall || bSpill) { Batch->SetCastShadow(false); }
            const bool bKeepMaterials = Path.StartsWith(TEXT("/Game/")) && !bKitMesh;
            const bool bAuthoredProp=Path.StartsWith(TEXT("Props/")) || Path.StartsWith(TEXT("Interactive/")) ||
                Path.StartsWith(TEXT("Lighting/"));
            if (bWear)
            {
                Batch->SetMaterial(0, Wear);
                Batch->SetCastShadow(false);
            }
            else if (bDust) { Batch->SetMaterial(0, DustMaterial); }
            else if (bField) { Batch->SetMaterial(0,FieldMaterial ? FieldMaterial : Glass); Batch->SetCastShadow(false); }
            else if (bClaw) { Batch->SetMaterial(0,ClawMaterial); Batch->SetCastShadow(false); }
            else if (bSpill) { Batch->SetMaterial(0,SpillMaterial ? SpillMaterial : Wear); }
            else if (bGlass && Glass) { Batch->SetMaterial(0,Glass); Batch->SetCastShadow(false); }
            else if (bStone && ArchitecturalConcrete) { Batch->SetMaterial(0,ArchitecturalConcrete); }
            else if (bLens && Indicator)
            {
                Batch->SetMaterial(0, Indicator);
                Batch->SetCastShadow(false);
            }
            else if (bKitMesh && Alloy) { Batch->SetMaterial(0, Alloy); }
            else if (bKeepMaterials && RetroMaterial && Path.StartsWith(TEXT("/Game/CR_Computer_1_Demo/Meshes/")))
            {
                Batch->SetMaterial(0,RetroMaterial);
            }
            else if (bAuthoredProp && Alloy)
            {
                for (int32 Slot=0; Slot<Batch->GetNumMaterials(); ++Slot) { Batch->SetMaterial(Slot,Alloy); }
            }
            else if (!bKeepMaterials && BlockMaterial) { Batch->SetMaterial(0, BlockMaterial); }
            Batch->RegisterComponent();
            if (auto* Material = bKeepMaterials || (bWear && Tint.A <= 0) || bDust || bField
                ? nullptr : Batch->CreateDynamicMaterialInstance(0))
            {
                const FLinearColor Color=Tint.A>0 ? Tint : Path.StartsWith(TEXT("Lighting/")) ? FLinearColor(.37f,.43f,.46f) :
                    Path.Contains(TEXT("Medical/")) ? FLinearColor(.29f,.43f,.36f) :
                    Path.Contains(TEXT("Electronic/")) ? FLinearColor(.125f,.225f,.243f) : BreachBrand::Gunmetal*5.8f;
                Material->SetVectorParameterValue(TEXT("Color"), Color);
                if (bAuthoredProp && Alloy)
                {
                    Material->SetScalarParameterValue(TEXT("Roughness"),.58f);
                    for (int32 Slot=1; Slot<Batch->GetNumMaterials(); ++Slot)
                    {
                        if (auto* Trim=Batch->CreateDynamicMaterialInstance(Slot))
                        {
                            Trim->SetVectorParameterValue(TEXT("Color"),FLinearColor::LerpUsingHSV(Color,
                                Slot%2 ? FLinearColor(.29f,.235f,.13f) : FLinearColor(.075f,.091f,.098f),.49f));
                        }
                    }
                }
                if (bStone)
                {
                    Material->SetScalarParameterValue(TEXT("Roughness"), .71f);
                    Material->SetScalarParameterValue(TEXT("Wear"), .21f);
                }
                else if (bKitMesh && !bLens && !bGlass)
                {
                    Material->SetScalarParameterValue(TEXT("Roughness"),
                        FMath::GetMappedRangeValueClamped(FVector2f(.07f,.46f), FVector2f(.86f,.59f), Color.GetLuminance()));
                }
            }
        }
        const FBoxSphereBounds Bounds = Mesh->GetBounds();
        const FVector Dims = Bounds.BoxExtent * 2;
        const FVector Scale(Size.X / FMath::Max(1.0, Dims.X), Size.Y / FMath::Max(1.0, Dims.Y),
            Size.Z / FMath::Max(1.0, Dims.Z));
        Batch->AddInstance(FTransform(Rotation, Position - Rotation.RotateVector(Bounds.Origin * Scale), Scale));
        ++DecorInstances;
        return true;
    };
    const auto Decor = [&](const FString& Path, const FVector& Position, const FVector& Size, double Yaw,
        FLinearColor Tint = FLinearColor::Transparent)
    {
        return AddScenery(Path, Position, Size, FQuat(FVector::UpVector, Yaw), Tint);
    };
    const auto SolidOriented = [this](const FVector& Position, const FVector& Size, const FQuat& Rotation)
    {
        auto* Box = NewObject<UBoxComponent>(this);
        Box->SetupAttachment(GetRootComponent());
        Box->SetMobility(EComponentMobility::Movable);
        Box->SetBoxExtent(Size*.5, false);
        Box->SetRelativeLocation(Position);
        Box->SetRelativeRotation(Rotation);
        Box->SetGenerateOverlapEvents(false);
        Box->SetCollisionProfileName(TEXT("BlockAll"));
        Box->SetCanEverAffectNavigation(HasAuthority());
        Box->RegisterComponent();
    };
    const auto SolidBox = [&](const FVector& Position, const FVector& Size, double Yaw)
    {
        SolidOriented(Position,Size,FQuat(FVector::UpVector,Yaw));
    };
    UMaterialInterface* Concrete = bRender ? LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/Breach/Environment/Materials/Master/M_ConcreteFloor.M_ConcreteFloor"), nullptr, LOAD_NoWarn) : nullptr;
    const auto& Lighting = LightingProfiles[FMath::Clamp(Layout.Profile, 0, int32(UE_ARRAY_COUNT(LightingProfiles))-1)];
    UMaterialInstanceDynamic* Slabs[4] = {};
    UMaterialInstanceDynamic* WallBacking[4] = {};
    UMaterialInstanceDynamic* CeilingSkin = nullptr;
    UMaterialInterface* ConcreteMaster = ArchitecturalConcrete ? ArchitecturalConcrete : Alloy;
    if (ConcreteMaster)
    {
        for (int32 I = 0; I < UE_ARRAY_COUNT(Slabs); ++I)
        {
            Slabs[I] = UMaterialInstanceDynamic::Create(ConcreteMaster, this);
            const float Tint = .325f - .025f * I;
            Slabs[I]->SetVectorParameterValue(TEXT("Color"), FLinearColor(Tint*1.03f,Tint,Tint*.955f));
            Slabs[I]->SetScalarParameterValue(TEXT("Roughness"),.36f+I*.064f);
            Slabs[I]->SetScalarParameterValue(TEXT("Wear"),.24f+I*.12f);
            WallBacking[I] = UMaterialInstanceDynamic::Create(ConcreteMaster, this);
            WallBacking[I]->SetVectorParameterValue(TEXT("Color"), FLinearColor(.25f,.239f,.216f) * (1.f-I*.08f));
            WallBacking[I]->SetScalarParameterValue(TEXT("Roughness"), .73f + I*.04f);
            WallBacking[I]->SetScalarParameterValue(TEXT("Wear"),.13f+I*.1f);
        }
        CeilingSkin = UMaterialInstanceDynamic::Create(ConcreteMaster, this);
        CeilingSkin->SetVectorParameterValue(TEXT("Color"), FLinearColor(.152f,.145f,.131f));
        CeilingSkin->SetScalarParameterValue(TEXT("Roughness"),.74f);
    }
    if (bRender)
    {
        auto* Exposure = NewObject<UPostProcessComponent>(this);
        Exposure->SetupAttachment(GetRootComponent());
        Exposure->bUnbound = true;
        Exposure->Priority = 1;
        Exposure->Settings.bOverride_AutoExposureMinBrightness = true;
        Exposure->Settings.bOverride_AutoExposureMaxBrightness = true;
        Exposure->Settings.AutoExposureMinBrightness = 1.0f;
        Exposure->Settings.AutoExposureMaxBrightness = 1.0f;
        Exposure->Settings.bOverride_AutoExposureBias = true;
        Exposure->Settings.AutoExposureBias = 1.25f;
        Exposure->Settings.bOverride_ColorSaturation = true;
        Exposure->Settings.ColorSaturation=FVector4(1.09,1.09,1.09,1.0);
        Exposure->Settings.AmbientCubemap = LoadObject<UTextureCube>(nullptr,
            TEXT("/Engine/EngineResources/GrayTextureCube.GrayTextureCube"));
        Exposure->Settings.bOverride_AmbientCubemapTint = true;
        Exposure->Settings.AmbientCubemapTint = FLinearColor(.90f, .94f, 1);
        Exposure->Settings.bOverride_AmbientCubemapIntensity = true;
        Exposure->Settings.AmbientCubemapIntensity = .57f;
        Exposure->Settings.bOverride_AmbientOcclusionIntensity = true;
        Exposure->Settings.AmbientOcclusionIntensity = .66f;
        Exposure->Settings.bOverride_AmbientOcclusionRadius = true;
        Exposure->Settings.AmbientOcclusionRadius = 102.f;
        Exposure->Settings.bOverride_ReflectionMethod = true;
        Exposure->Settings.ReflectionMethod = EReflectionMethod::ScreenSpace;
        Exposure->Settings.bOverride_ScreenSpaceReflectionIntensity = true;
        Exposure->Settings.ScreenSpaceReflectionIntensity = 44.f;
        Exposure->RegisterComponent();

        auto* Fog = NewObject<UExponentialHeightFogComponent>(this);
        Fog->SetupAttachment(GetRootComponent());
        Fog->SetFogDensity(bOrbital ? 0.f : .009f);
        Fog->SetFogInscatteringColor(FLinearColor::LerpUsingHSV(FLinearColor(.47f,.51f,.54f), Lighting.Interior, .25f));
        Fog->SetStartDistance(740.f);
        Fog->SetFogMaxOpacity(.27f);
        Fog->RegisterComponent();

        const bool bHasOutdoor = Layout.Chunks.ContainsByPredicate([](const FBreachChunk& Chunk)
        {
            return Chunk.Coverage == 1;
        });
        if (!bOrbital)
        {
            const bool bGoodSky = SpawnGoodSky(*this, MapBounds(), Layout.Profile);
            if (!bGoodSky)
            {
                auto* Sky = NewObject<USkyAtmosphereComponent>(this);
                Sky->SetupAttachment(GetRootComponent());
                Sky->SetSkyLuminanceFactor(Lighting.Sky);
                Sky->SetMieScatteringScale(Lighting.Haze);
                Sky->SetMieAnisotropy(.68f);
                Sky->RegisterComponent();
            }

            auto* Sun = NewObject<UDirectionalLightComponent>(this);
            Sun->SetupAttachment(GetRootComponent());
            Sun->SetMobility(EComponentMobility::Movable);
            Sun->SetRelativeRotation(FRotator(Lighting.SunPitch, 35 + Layout.Profile * 41, 0));
            Sun->SetLightColor(Lighting.SunColor);
            Sun->SetIntensity(bHasOutdoor && Lighting.SunLux>0 ? Lighting.SunLux : 14.f);
            // Exterior slabs receive the sun on channel 1. Interior fixtures use channel 0.
            Sun->SetLightingChannels(false,true,false);
            Sun->SetIndirectLightingIntensity(0.f);
            Sun->SetCastShadows(true);
            Sun->SetDynamicShadowDistanceMovableLight(16000);
            Sun->SetAtmosphereSunLight(!bGoodSky);
            Sun->RegisterComponent();
        }
    }
    const auto Surface = [this, Concrete, &Slabs, CeilingSkin](const FBreachChunk& Chunk,int32 Z,bool bFloor,
        const FLinearColor& Tint,const FBox2D& Roof = FBox2D(ForceInit))
    {
        TArray<int32> Triangles;
        if (!BreachMapV2::Triangulate(Chunk.Outline, Triangles)) { return; }
        if (bFloor)
        {
            for (int32 Index = 0; Index < Triangles.Num(); Index += 3) { Triangles.Swap(Index, Index+2); }
        }
        auto* Mesh = NewObject<UProceduralMeshComponent>(this);
        Mesh->SetupAttachment(GetRootComponent());
        Mesh->bUseAsOccluder = true;
        Mesh->SetCanEverAffectNavigation(bFloor && HasAuthority());
        Mesh->bCastShadowAsTwoSided = !bFloor;
        if (bFloor && Chunk.Coverage == 1)
        {
            Mesh->SetLightingChannels(true,true,false);
        }
        Mesh->bUseComplexAsSimpleCollision = true;
        Mesh->SetCollisionProfileName(bFloor ? TEXT("BlockAll") : TEXT("NoCollision"));
        TArray<FVector> Points, Normals;
        TArray<FVector2D> UV;
        TArray<FVector2D> CeilingVertices;
        if (!bFloor && Roof.bIsValid) { BreachDamage::CutTriangles(Roof,Chunk.Outline,CeilingVertices,Triangles); }
        const auto& Outline=!bFloor && Roof.bIsValid ? CeilingVertices : Chunk.Outline;
        for (const FVector2D& P : Outline)
        {
            Points.Emplace(P, Z);
            Normals.Add(bFloor ? FVector::UpVector : -FVector::UpVector);
            UV.Add(P / 300);
        }
        if (bFloor)
        {
            const int32 Count = Points.Num();
            const int32 TopIndices = Triangles.Num();
            for (const FVector2D& P : Chunk.Outline)
            {
                Points.Emplace(P, Z - 24);
                Normals.Add(-FVector::UpVector);
                UV.Add(P / 300);
            }
            for (int32 I = 0; I < TopIndices; I += 3)
            {
                const int32 A = Triangles[I], B = Triangles[I+1], C = Triangles[I+2];
                Triangles.Append({C+Count, B+Count, A+Count});
            }
            for (int32 I = 0; I < Count; ++I)
            {
                const int32 J = (I+1) % Count;
                Triangles.Append({I, J, J+Count, I, J+Count, I+Count});
            }
        }
        Mesh->CreateMeshSection_LinearColor(0, Points, Triangles, Normals, UV, {}, {}, bFloor);
        Mesh->RegisterComponent();
        if (auto* Skin = bFloor && Chunk.Coverage != 1 ? Slabs[FMath::Clamp(Chunk.Degradation, 0, 3)] :
            bFloor ? nullptr : CeilingSkin)
        {
            Mesh->SetMaterial(0, Skin);
        }
        else if (Concrete && bFloor && Chunk.Coverage != 1)
        {
            Mesh->SetMaterial(0, Concrete);
        }
        else if (BlockMaterial)
        {
            Mesh->SetMaterial(0, BlockMaterial);
            if (UMaterialInstanceDynamic* Material = Mesh->CreateDynamicMaterialInstance(0))
            {
                Material->SetVectorParameterValue(TEXT("Color"), Tint);
            }
        }
    };

    TArray<FVector> MarkingPoints;
    TArray<int32> MarkingTriangles;
    struct FSceneryClearance
    {
        TArray<int32> Doors;
        TArray<TPair<FVector2D, double>> Markers;
    };
    TArray<FSceneryClearance> Clearance;
    if (Layout.Zones.Num() > 0)
    {
        Clearance.SetNum(Layout.Zones.Num());
        for (int32 I = 0; I < Layout.Connections.Num(); ++I)
        {
            const auto& Door = Layout.Connections[I];
            Clearance[Layout.Chunks[Door.A].Zone].Doors.Add(I);
            Clearance[Layout.Chunks[Door.B].Zone].Doors.Add(I);
            if (Layout.PlannedDoorMethods.IsValidIndex(I) &&
                Layout.PlannedDoorMethods[I] == static_cast<uint8>(EBreachDoorMethod::Card) &&
                Layout.PlannedCardsByDoor.IsValidIndex(I))
            {
                const FVector2D Card(Layout.PlannedCardsByDoor[I]);
                Clearance[Layout.Chunks[Door.A].Zone].Markers.Emplace(Card, 155.);
                Clearance[Layout.Chunks[Door.B].Zone].Markers.Emplace(Card, 155.);
            }
        }
        for (const auto& Marker : Layout.Markers)
        {
            if (!Clearance.IsValidIndex(Marker.Zone)) { continue; }
            if (Marker.Role==EBreachMarker::Search)
            {
                const FTransform Terminal=BreachSupply::Placement(Layout,Marker);
                const FVector Position=Terminal.GetLocation();
                auto& Reserved=Clearance[Marker.Zone].Markers;
                Reserved.Emplace(FVector2D(Position),104.);
                Reserved.Emplace(FVector2D(Position+Terminal.GetUnitAxis(EAxis::X)*112.),115.);
                continue;
            }
            const bool bEnemy = Marker.Role == EBreachMarker::Horde || Marker.Role == EBreachMarker::Encounter;
            Clearance[Marker.Zone].Markers.Emplace(FVector2D(Marker.Position), bEnemy ? 86. : 170.);
        }
    }
    const auto KeepsClear = [&](const FBreachChunk& Chunk,const FVector2D& P,double Radius,
        bool bCheckBoundary=true,double CenterReserve=178.)
    {
        if ((bCheckBoundary && !FitsOutline(Chunk.Outline,P,Radius+70)) ||
            FVector2D::Distance(P,Chunk.Interior)<Radius+CenterReserve)
        {
            return false;
        }
        const auto& Room = Clearance[Chunk.Zone];
        for (int32 Id : Room.Doors)
        {
            const auto& Door = Layout.Connections[Id];
            if (SpanDistance(P, Chunk.Interior, Door.Opening) < Radius + FMath::Max(175., Door.Size.X * .5))
            { return false; }
        }
        return !Room.Markers.ContainsByPredicate([&](const auto& Marker)
        {
            return FVector2D::DistSquared(P, Marker.Key) < FMath::Square(Radius + Marker.Value);
        }) && !SceneryExclusions.ContainsByPredicate([&](const FVector& Objective)
        {
            const FVector2D Target(Objective);
            return FVector2D::DistSquared(P, Target) < FMath::Square(Radius + 205.) ||
                (FitsOutline(Chunk.Outline, Target, 1.) && SpanDistance(P, Chunk.Interior, Target) < Radius + 124.);
        });
    };
    TArray<FVector> SafetyPaintPoints;
    TArray<int32> SafetyPaintTriangles;
    TArray<FVector2D> LaboratoryDisplays;
    for (const FBreachChunk& Chunk : Layout.Chunks)
    {
        const bool bOutdoor = Chunk.Coverage == 1;
        const bool bLaboratory = BreachArchitectureKit::IsLaboratory(Chunk);
        const int32 RoomKind=FCString::Atoi(*Chunk.Room.Mid(1));
        const auto* Damage=DamageSectors.Find(Chunk.Id);
        const bool bEmergency=Damage && Damage->Severity>=2;
        const auto Condition=BreachDamage::Condition(Layout,Chunk,DamageSectors);
        const bool bContaminated=Condition==BreachDamage::ECondition::Contaminated;
        const FBox2D Roof=BreachDamage::RoofCut(Chunk,Damage);
        const int32 Ceiling = Chunk.CeilingHeight > 0 ? Chunk.CeilingHeight : Layout.FloorHeight;
        const float Tone = 1.0f - Chunk.Degradation * .10f;
        const FLinearColor Base = bOutdoor ? FLinearColor(.12f, .13f, .115f) :
            FLinearColor(.29f, .30f, .31f);
        Surface(Chunk, 0, true, Base * Tone);
        if (!bOutdoor && bRender)
        {
            AddFloorMarkings(Chunk,Layout,MarkingPoints,MarkingTriangles,bLaboratory ? 151. : 103.,bLaboratory ? 167. : 115.);
            AddFloorMarkings(Chunk,Layout,SafetyPaintPoints,SafetyPaintTriangles,77.,83.);
        }
        if (!bOutdoor && bRender) { Surface(Chunk,Ceiling,false,BreachBrand::Gunmetal*4,Roof); }
        {
            const int32 Room = FCString::Atoi(*Chunk.Room.Mid(1)) - 1;
            if (Room >= 0 && Room < UE_ARRAY_COUNT(RoomProps) && Chunk.Corridor.IsEmpty() && Chunk.Outline.Num() >= 3)
            {
                FRandomStream Random(BreachMap::DeriveSeed(Layout.WorldSeed, "Environment", Chunk.Id));
                TArray<TPair<FVector2D, double>, TInlineAllocator<14>> Occupied;
                double TwiceArea = 0.;
                for (int32 I = 0; I < Chunk.Outline.Num(); ++I)
                {
                    TwiceArea += FVector2D::CrossProduct(Chunk.Outline[I], Chunk.Outline[(I + 1) % Chunk.Outline.Num()]);
                }
                const int32 Density = FMath::Clamp(6 + FMath::FloorToInt(FMath::Abs(TwiceArea) / 560000.) +
                    Random.RandRange(0, 2), 6, 20);
                const int32 Program=FMath::Clamp(Chunk.MaterialVariant,0,BreachRoomFurnishing::VariantCount(Room)-1);
                const int32 Composition=Program%3;
                const int32 AnchorEdge=(Random.RandRange(0,Chunk.Outline.Num()-1)+Composition)%Chunk.Outline.Num();
                const bool bMedical = Room == 11 || Room == 12 || Room == 21 || Room == 22;
                const bool bIndustrial = Room == 3 || Room == 10 || Room == 18 || Room == 19 || Room == 20;
                const FLinearColor FurniturePaint = bMedical ? FLinearColor(.23f,.30f,.27f) :
                    bIndustrial ? Steel : FadedPaint;
                const FLinearColor FurnitureTint = Chunk.Degradation >= 2 ?
                    FLinearColor::LerpUsingHSV(FurniturePaint, DarkSteel, .4f) : FurniturePaint;
                const auto CanPlace = [&](const FVector2D& P, double Radius)
                {
                    return KeepsClear(Chunk, P, Radius) && !Occupied.ContainsByPredicate([&](const auto& Other)
                    {
                        return FVector2D::DistSquared(P, Other.Key) < FMath::Square(Radius + Other.Value + 93.);
                    });
                };
                using namespace BreachRoomFurnishing;
                const auto Recipe = ForRoom(Room,Program);
                struct FSurfaceDetail { FString Path; FVector Position,Size; double Yaw; FLinearColor Tint; };
                TArray<FSurfaceDetail> SurfaceDetails;
                const auto Furnish=[&](const FString& Path,const FVector& P,const FVector& Size,double Yaw,FLinearColor Tint)
                {
                    if (Path==BreachArchitectureKit::SmallDetail || Path==BreachArchitectureKit::Lens)
                    {
                        SurfaceDetails.Add({Path,P,Size,Yaw,Tint});
                        return true;
                    }
                    return Decor(Path,P,Size,Yaw,Tint);
                };
                const bool bMobileRoom = MobileSceneryZones.Contains(Chunk.Zone);
                const auto Structure=BreachFacilityStructures::Select(RoomKind,Composition,Ceiling);
                using EStructure=BreachFacilityStructures::EStructure;
                if (Structure!=EStructure::None && !bMobileRoom && !bEmergency && !bOutdoor)
                {
                    const bool bMezz=Structure==EStructure::ServiceMezzanine;
                    double BestEdge=0, BestAngle=0;
                    FVector2D Chosen=Chunk.Interior;
                    TArray<TPair<FVector2D,double>,TInlineAllocator<4>> Reservation;
                    for (int32 Side=0; Side<Chunk.Outline.Num(); ++Side)
                    {
                        const FVector2D A=Chunk.Outline[Side], B=Chunk.Outline[(Side+1)%Chunk.Outline.Num()];
                        const double Length=FVector2D::Distance(A,B);
                        if (Length<=BestEdge || Length<(bMezz ? 1030 : 490)) { continue; }
                        const FVector2D WallAxis=(B-A).GetSafeNormal(), Inward(-WallAxis.Y,WallAxis.X);
                        const FVector2D Axis=-WallAxis;
                        for (double Along : {.50,.39,.61})
                        {
                            const FVector2D P=FMath::Lerp(A,B,Along)+Inward*(bMezz ? 240. : 224.);
                            bool bInside=true;
                            const double HalfX=bMezz ? 469. : 190., HalfY=bMezz ? 156. : 126.;
                            for (const double X : {-HalfX,0.,HalfX})
                            {
                                for (const double Y : {-HalfY,0.,HalfY})
                                {
                                    bInside &= FitsOutline(Chunk.Outline,P+Axis*X+Inward*Y,58.);
                                }
                            }
                            if (!bInside) { continue; }
                            TArray<TPair<FVector2D,double>,TInlineAllocator<4>> Candidate;
                            if (bMezz)
                            {
                                for (double Offset : {-365.,-130.,130.,365.})
                                {
                                    Candidate.Emplace(P+Axis*Offset,188.);
                                }
                            }
                            else
                            {
                                Candidate.Emplace(P-Axis*107,151.);
                                Candidate.Emplace(P+Axis*107,151.);
                                Candidate.Emplace(P+Inward*178,114.);
                            }
                            if (Candidate.ContainsByPredicate([&](const auto& Space)
                            {
                                return !KeepsClear(Chunk,Space.Key,Space.Value,false,bMezz ? 60. : 20.);
                            })) { continue; }
                            Chosen=P;
                            BestEdge=Length;
                            BestAngle=FMath::Atan2(Axis.Y,Axis.X);
                            Reservation=MoveTemp(Candidate);
                            break;
                        }
                    }
                    if (BestEdge>0)
                    {
                        BreachFacilityStructures::Build(Structure,Chosen,BestAngle,bRender,AddScenery,SolidOriented);
                        Occupied.Append(Reservation);
                        if (bRender && bMezz && RoomKind==21 && Ceiling>=620)
                        {
                            const FVector2D Rail(FMath::Cos(BestAngle),FMath::Sin(BestAngle));
                            const FVector2D Across(-Rail.Y,Rail.X);
                            const double TrackZ=Ceiling-46.;
                            for (double Side : {-1.,1.})
                            {
                                const FVector2D Track=Chosen+Across*(Side*127);
                                Decor(BreachArchitectureKit::Chamfer,FVector(Track,TrackZ),FVector(760,22,24),BestAngle,DarkSteel);
                                for (double Mount : {-311.,311.})
                                {
                                    Decor(BreachArchitectureKit::Chamfer,FVector(Track+Rail*Mount,Ceiling-20.),
                                        FVector(23,21,40),BestAngle,Steel);
                                }
                            }
                            const FVector2D Trolley=Chosen+Rail*110;
                            Decor(BreachArchitectureKit::Chamfer,FVector(Trolley,TrackZ-12),FVector(27,275,24),BestAngle,
                                FLinearColor(.44f,.29f,.076f));
                            Decor(BreachArchitectureKit::Chamfer,FVector(Trolley,TrackZ-31),FVector(51,58,26),BestAngle,DarkSteel);
                            Decor(PipeShape,FVector(Trolley,TrackZ-89),FVector(4,4,95),BestAngle,Steel);
                            AddScenery(BreachArchitectureKit::Chamfer,FVector(Trolley,TrackZ-141),FVector(12,19,17),
                                FRotator(0,FMath::RadiansToDegrees(BestAngle),28).Quaternion(),FLinearColor(.49f,.31f,.072f));
                        }
                    }
                }
                FRandomStream LayoutDraw(BreachMap::DeriveSeed(Layout.WorldSeed, "FurnitureLayout", Chunk.Id));
                const double LayoutYaw = Chunk.Angle + (Composition == 1 ? UE_HALF_PI : 0.);
                const FVector2D U(FMath::Cos(LayoutYaw),FMath::Sin(LayoutYaw)), V(-U.Y,U.X);
                const int32 TargetStations=Room==14 ? 1 : FMath::Clamp(Density/2+1,3,10);
                if (bLaboratory && (Program==1 || Program==3 || Program==4) && !bMobileRoom && !bOutdoor && Ceiling >= 238)
                {
                    FVector2D Best = Chunk.Interior;
                    double BestY=0, BestLength=0, BestScale=1.;
                    for (int32 Edge=0; Edge<Chunk.Outline.Num(); ++Edge)
                    {
                        const FVector2D A = Chunk.Outline[Edge], B = Chunk.Outline[(Edge+1)%Chunk.Outline.Num()];
                        const double Length = FVector2D::Distance(A,B);
                        if (Length < 360 || Length <= BestLength) { continue; }
                        const FVector2D Axis = (B-A).GetSafeNormal(), Inward(-Axis.Y,Axis.X);
                        for (double Along : {.49,.31,.69})
                        {
                            const double Scales[]={Length>720. && Program==1 ? 1.68 : 1.,1.};
                            for (double Scale : Scales)
                            {
                                const FVector2D P=FMath::Lerp(A,B,Along)+Inward*(74.+48.*Scale);
                                if (!KeepsClear(Chunk,P,158.*Scale,false) || Occupied.ContainsByPredicate([&](const auto& Space)
                                {
                                    return FVector2D::DistSquared(P,Space.Key)<FMath::Square(158.*Scale+Space.Value+35.);
                                })) { continue; }
                                bool bFits=true;
                                for (double X : {-153.,0.,153.})
                                {
                                    for (double Y : {-49.,49.})
                                    {
                                        bFits &= FitsOutline(Chunk.Outline,P+(Axis*X+Inward*Y)*Scale,55.);
                                    }
                                }
                                if (!bFits) { continue; }
                                Best=P; BestLength=Length; BestScale=Scale;
                                BestY=FMath::Atan2(-Axis.Y,-Axis.X);
                                break;
                            }
                            if (BestLength==Length) { break; }
                        }
                    }
                    if (BestLength > 0)
                    {
                        const auto Resize=[&](const FVector& P) { return FVector(Best+(FVector2D(P)-Best)*BestScale,P.Z); };
                        if (bRender)
                        {
                            const auto GlassDetail=[&](const FString& Path,const FVector& P,const FVector& Size,double Yaw,FLinearColor Color)
                            {
                                return Decor(Path,Resize(P),Size*FVector(BestScale,BestScale,1),Yaw,Color);
                            };
                            const auto GlassBranch=[&](const FString& Path,const FVector& P,const FVector& Size,const FQuat& Q,const FLinearColor& Color)
                            {
                                return AddScenery(Path,Resize(P),Size*FVector(BestScale,BestScale,1),Q,Color);
                            };
                            BreachArchitectureKit::DressLaboratory(Best,BestY,Chunk.Degradation,GlassDetail,GlassBranch);
                        }
                        SolidBox(FVector(Best,112),FVector(298*BestScale,94*BestScale,224),BestY);
                        Occupied.Emplace(Best,158.*BestScale);
                        LaboratoryDisplays.Add(Best);
                    }
                }
                const auto CanStandAlone = [](EForm Form)
                {
                    switch (Form)
                    {
                        case EForm::Wash: case EForm::Galley: case EForm::Booth: case EForm::Decon:
                        case EForm::Locker: case EForm::Morgue: case EForm::Vacant:
                            return false;
                        default:
                            return true;
                    }
                };
                const int32 CenterTries = Room!=14 && !bMobileRoom && !bEmergency && !bOutdoor &&
                    FMath::Abs(TwiceArea)>1350000. ? 48 : 0;
                const int32 TargetIslands = Density>=15 && (Recipe.bIsland || bLaboratory) ? 2 : 1;
                const double IslandHeading = LayoutDraw.FRand()*UE_TWO_PI;
                int32 Islands = 0;
                int32 Stations = 0;
                bool bImportedSetPlaced=false;
                for (int32 I=0; I<CenterTries+60 && Stations<TargetStations; ++I)
                {
                    const bool bIsland = I<CenterTries;
                    if (bIsland && Islands>=TargetIslands) { I=CenterTries-1; continue; }
                    EForm Form=Stations==0 ? Recipe.Main : Stations==1 ? Recipe.Secondary :
                        (Stations+Composition)%3==0 ? Recipe.Main : Recipe.Secondary;
                    if (bIsland && !CanStandAlone(Form))
                    {
                        Form = Form==Recipe.Main ? Recipe.Secondary : Recipe.Main;
                        if (!CanStandAlone(Form)) { I=CenterTries-1; continue; }
                    }
                    const FVector Size = Footprint(Form);
                    const double OriginalRadius = FVector2D(Size.X,Size.Y).Size()*.5;
                    auto Set = bImportedSetPlaced || bEmergency || bOutdoor || bMobileRoom ?
                        TConstArrayView<FImportedPiece>() : ImportedSet(Room,Form,bIsland);
                    double SetRadius=0.;
                    for (const auto& Piece : Set)
                    {
                        SetRadius=FMath::Max(SetRadius,FVector2D(Piece.Position).Size()+FVector2D(Piece.Size).Size()*.5);
                    }
                    double Radius = Set.IsEmpty() ? OriginalRadius : SetRadius;
                    FVector2D Position;
                    FVector2D InsetDirection;
                    double Yaw = LayoutYaw;
                    if (bIsland)
                    {
                        const double Heading = IslandHeading + (I%16)*(UE_TWO_PI/16.);
                        const FVector2D Outward = U*FMath::Cos(Heading) + V*FMath::Sin(Heading);
                        InsetDirection=Outward;
                        Position = Chunk.Interior + Outward*(Radius+201.+(I/16)*105.);
                        if (FVector2D::DotProduct(V,Outward)<0.) { Yaw+=UE_PI; }
                    }
                    else
                    {
                        const int32 Edge = (AnchorEdge+I) % Chunk.Outline.Num();
                        const FVector2D A = Chunk.Outline[Edge], B = Chunk.Outline[(Edge+1)%Chunk.Outline.Num()];
                        const FVector2D Axis = (B-A).GetSafeNormal();
                        FVector2D Normal(-Axis.Y,Axis.X);
                        const FVector2D Middle = FMath::Lerp(A,B,LayoutDraw.FRandRange(.16f,.84f));
                        if (!FitsOutline(Chunk.Outline,Middle+Normal*34,1)) { Normal *= -1; }
                        InsetDirection=Normal;
                        Position = Middle + Normal * (Radius + (bMobileRoom ? 80 : 75));
                        const FVector2D Facing(-Normal.Y,Normal.X);
                        Yaw = FMath::Atan2(Facing.Y,Facing.X);
                    }
                    if (!CanPlace(Position,Radius))
                    {
                        if (Set.IsEmpty()) { continue; }
                        Position+=InsetDirection*(OriginalRadius-Radius);
                        Radius=OriginalRadius;
                        Set={};
                        if (!CanPlace(Position,Radius)) { continue; }
                    }
                    if (!Set.IsEmpty())
                    {
                        const FVector2D Along(FMath::Cos(Yaw),FMath::Sin(Yaw)), Back(-Along.Y,Along.X);
                        for (const auto& Piece : Set)
                        {
                            const FVector At(Position+Along*Piece.Position.X+Back*Piece.Position.Y,Piece.Position.Z);
                            const double Angle=Yaw+FMath::DegreesToRadians(Piece.YawDegrees);
                            if (bRender && !Decor(Piece.Mesh,At,Piece.Size,Angle) && Piece.bSolid)
                            {
                                Decor(BreachArchitectureKit::Chamfer,At,Piece.Size,Angle,FurnitureTint);
                            }
                            if (Piece.bSolid) { SolidBox(At,Piece.Size*FVector(.95,.95,1.),Angle); }
                        }
                        bImportedSetPlaced=true;
                        Occupied.Emplace(Position,Radius);
                        Islands+=bIsland ? 1 : 0;
                        ++Stations;
                        continue;
                    }
                    const int32 PieceSeed = BreachMap::DeriveSeed(Layout.WorldSeed,"FurnitureStation",Chunk.Id*128+I);
                    const int32 WearLevel=Condition==BreachDamage::ECondition::Interrupted ? 1 :
                        Condition==BreachDamage::ECondition::Abandoned ? 3 : FMath::Min(3,static_cast<int32>(Condition));
                    if (bRender) { Place(Form,Room,Position,Yaw,WearLevel,PieceSeed,Furnish,AddScenery); }
                    if (bRender && Condition!=BreachDamage::ECondition::Preserved)
                    {
                        const FVector2D Front(FMath::Sin(Yaw),-FMath::Cos(Yaw));
                        const FVector2D Trace=Position+Front*(Size.Y*.5+38.);
                        if (FitsOutline(Chunk.Outline,Trace,39.))
                        {
                            if (Form==EForm::Machine || Form==EForm::PowerTrain || Form==EForm::PumpTrain ||
                                Form==EForm::CoolingTrain)
                            {
                                Decor(BreachDamage::Spill,FVector(Trace,.65),FVector(64,35,.2),Yaw+.31,
                                    FLinearColor(.041f,.028f,.019f));
                            }
                            else if (Form==EForm::Workstation || Form==EForm::Galley)
                            {
                                const bool bKitchen=Form==EForm::Galley;
                                Decor(BreachArchitectureKit::SmallDetail,FVector(Trace,bKitchen ? 1.5 : .6),
                                    bKitchen ? FVector(17,13,3) : FVector(23,18,1.2),Yaw+.36,
                                    bKitchen ? FLinearColor(.32f,.19f,.08f) : FLinearColor(.50f,.44f,.33f));
                            }
                            else if (Form==EForm::Lab && WearLevel>=3)
                            {
                                Decor(BreachDamage::Spill,FVector(Trace,.65),FVector(52,29,.2),Yaw-.21,
                                    FLinearColor(.12f,.17f,.078f));
                            }
                        }
                    }
                    if (bRender && Stations == 0 && Chunk.Id%3 == 0 &&
                        (Form == EForm::Console || Form == EForm::Rack || Form == EForm::Lab || Form == EForm::Machine))
                    {
                        auto* WorkLight = NewObject<UPointLightComponent>(this);
                        WorkLight->SetupAttachment(GetRootComponent());
                        WorkLight->SetRelativeLocation(FVector(Position,Size.Z+12));
                        WorkLight->SetMobility(EComponentMobility::Movable);
                        WorkLight->SetCastShadows(false);
                        WorkLight->SetAttenuationRadius(195);
                        WorkLight->SetIntensity(95);
                        WorkLight->SetLightColor(Chunk.Degradation >= 2 ? FLinearColor(.81f,.19f,.08f) :
                            FLinearColor(.48f,.79f,.72f));
                        WorkLight->RegisterComponent();
                    }
                    FVector Collision = Size * FVector(.96,.96,1.);
                    switch (Form)
                    {
                        case EForm::Workstation: case EForm::Briefing: case EForm::Table: case EForm::Lab:
                            Collision.Z = 82; break;
                        case EForm::Lounge: Collision.Z=98; break;
                        case EForm::Cafeteria: Collision.Z=84; break;
                        case EForm::Bed: Collision.Z = 79; break;
                        case EForm::Bench: Collision.Z = 56; break;
                        case EForm::Galley: Collision.Z = 101; break;
                        default: break;
                    }
                    if (Form==EForm::Booth || Form==EForm::Decon)
                    {
                        const FVector2D Along(FMath::Cos(Yaw),FMath::Sin(Yaw)), Rear(-Along.Y,Along.X);
                        const double Width=Size.X;
                        const double SideX=Form==EForm::Booth ? Width*.48 : Width*.5-15;
                        for (double Side : {-1.,1.})
                        {
                            SolidBox(FVector(Position+Along*(Side*SideX),Size.Z*.47),
                                FVector(Form==EForm::Booth ? 7 : 29,Size.Y,Size.Z*.94),Yaw);
                            if (Form==EForm::Booth)
                            {
                                SolidBox(FVector(Position+Along*(Side*Width*.25)+Rear*29,31),
                                    FVector(41,56,62),Yaw);
                            }
                        }
                        if (Form==EForm::Booth)
                        {
                            SolidBox(FVector(Position,95),FVector(7,Size.Y,190),Yaw);
                        }
                    }
                    else if (Form==EForm::PowerTrain || Form==EForm::CoolingTrain || Form==EForm::PumpTrain)
                    {
                        const FVector2D Along(FMath::Cos(Yaw),FMath::Sin(Yaw)), Side(-Along.Y,Along.X);
                        const FVector2D Walk=Position+Side*(Size.Y*.5-28);
                        SolidBox(FVector(Position-Side*28,Size.Z*.5),FVector(Size.X,Size.Y-56,Size.Z),Yaw);
                        SolidBox(FVector(Walk,17.5),FVector(Size.X-111,53,35),Yaw);
                        for (double End : {-1.,1.})
                        {
                            SolidBox(FVector(Walk+Along*(End*(Size.X*.5-23)),5),FVector(25,51,10),Yaw);
                            SolidBox(FVector(Walk+Along*(End*(Size.X*.5-42)),11),FVector(20,51,22),Yaw);
                        }
                        SolidBox(FVector(Walk+Side*23,70),FVector(Size.X-123,5,71),Yaw);
                    }
                    else if (Form==EForm::Workstation || Form==EForm::Briefing || Form==EForm::Table || Form==EForm::Lab)
                    {
                        const FVector2D Along(FMath::Cos(Yaw),FMath::Sin(Yaw)), Rear(-Along.Y,Along.X);
                        const double Depth=Form==EForm::Briefing ? 80. : Size.Y;
                        SolidBox(FVector(Position,78),FVector(Size.X,Depth,8),Yaw);
                        for (double End : {-1.,1.})
                        {
                            const double Leg=Form==EForm::Lab ? 25. : 9.;
                            SolidBox(FVector(Position+Along*(End*(Size.X*.5-13.)),37),
                                FVector(Leg,Depth-10,74),Yaw);
                        }
                        if (Form!=EForm::Table)
                        {
                            SolidBox(FVector(Position-Along*(Size.X*.22)+Rear*(Form==EForm::Briefing ? 14. : Size.Y*.19),106),
                                FVector(40,13,31),Yaw);
                        }
                        if (Form==EForm::Briefing)
                        {
                            SolidBox(FVector(Position+Along*(Size.X*.28)+Rear*14.,106),FVector(40,13,31),Yaw);
                            for (double Chair : {-70.,0.,70.})
                            {
                                SolidBox(FVector(Position+Along*Chair+Rear*66,25),FVector(47,46,50),Yaw);
                                SolidBox(FVector(Position+Along*Chair+Rear*87,65),FVector(46,8,44),Yaw);
                            }
                        }
                    }
                    else if (Form!=EForm::Vacant) { SolidBox(FVector(Position, Collision.Z*.5), Collision, Yaw); }
                    Occupied.Emplace(Position,Radius);
                    if (bIsland) { ++Islands; }
                    ++Stations;
                }
                bool bTerminalPlaced = false;
                bool bPlacedDamagedProp = false;
                for (int32 Attempt = 0; Room!=14 && Attempt < 96 && Occupied.Num() < Density; ++Attempt)
                {
                    const bool bPlaceTerminal = !bTerminalPlaced && Attempt < 18 && Props[RoomProps[Room][0]].Fallback;
                    const auto& Prop = Props[RoomProps[Room][bPlaceTerminal ? 0 : Random.RandRange(0, 2)]];
                    if (Prop.Fallback && bTerminalPlaced) { continue; }
                    if (Random.RandRange(1, 4) > Prop.Weight) { continue; }
                    const int32 Edge = Attempt < 22 && Composition == 0 ? (AnchorEdge + Attempt % 2) % Chunk.Outline.Num() :
                        Random.RandRange(0, Chunk.Outline.Num() - 1);
                    const FVector2D A = Chunk.Outline[Edge];
                    const FVector2D B = Chunk.Outline[(Edge + 1) % Chunk.Outline.Num()];
                    const FVector2D Direction = (B - A).GetSafeNormal();
                    const bool bTippedChair = Chunk.Degradation >= 3 && !bPlacedDamagedProp &&
                        &Prop == &Props[1] && Random.RandRange(0,2) == 0;
                    const double Radius = Prop.bDesk ? FVector2D(125, 62).Size() * .5 :
                        bTippedChair ? FVector2D(Prop.Size.X, Prop.Size.Z).Size() * .5 :
                        FVector2D(Prop.Size.X, Prop.Size.Y).Size() * .5;
                    const double Along = Composition == 1 && Attempt < 22 ?
                        (Attempt % 2 ? Random.FRandRange(.14f,.35f) : Random.FRandRange(.65f,.86f)) :
                        Random.FRandRange(.12f,.88f);
                    FVector2D P = FMath::Lerp(A, B, Along);
                    FVector2D Normal(-Direction.Y, Direction.X);
                    if (!FitsOutline(Chunk.Outline, P + Normal * 30, 1)) { Normal *= -1; }
                    P += Normal * (Radius + Random.FRandRange(72.0f, Prop.bWall ? 90.0f : 180.0f));
                    if (!CanPlace(P, Radius)) { continue; }
                    FString Path = FString(Prop.Path);
                    if (!Path.StartsWith(TEXT("/Game/")))
                    {
                        Path = Path.StartsWith(TEXT("../")) ? Path.Mid(3) : TEXT("Props/") + Path;
                    }
                    const double Angle = FMath::Atan2(Direction.Y, Direction.X);
                    const double Front=Angle+(FVector2D::CrossProduct(Direction,Normal)>0 ? UE_PI : 0.);
                    const double Yaw=Prop.bWall ? Front : Front+Random.FRandRange(-.20f,.20f);
                    const FVector Position(P, bTippedChair ? Prop.Size.Y * .5 :
                        Prop.Size.Z * .5 + (Prop.bDesk ? 78 : 0));
                    const FQuat Rotation = FQuat(FVector::UpVector, Yaw) *
                        (bTippedChair ? FQuat(FVector::ForwardVector, UE_HALF_PI) : FQuat::Identity);
                    const FLinearColor PropTint = &Prop == &Props[9] || &Prop == &Props[5] || &Prop == &Props[6] || Prop.Fallback ?
                        FLinearColor::Transparent : FurnitureTint;
                    const bool bPlaced = !bRender || AddScenery(Path, Position, Prop.Size, Rotation, PropTint) ||
                        (Prop.Fallback && Decor(Prop.Fallback, Position, Prop.Size, Yaw)) ||
                        Decor(BreachArchitectureKit::Chamfer, Position, Prop.Size, Yaw, FurnitureTint);
                    if (bPlaced)
                    {
                        if (&Prop != &Props[9])
                        {
                            const FVector Foot = Prop.bDesk ? FVector(125,62,78) :
                                bTippedChair ? FVector(Prop.Size.X,Prop.Size.Z,Prop.Size.Y) : Prop.Size;
                            SolidBox(FVector(P,Foot.Z*.5), Foot * FVector(.92,.92,1), Yaw);
                            if (Prop.bDesk)
                            {
                                SolidBox(Position,Prop.Size*FVector(.94,.94,.92),Yaw);
                            }
                        }
                        if (bRender && Prop.bDesk)
                        {
                            Decor(TEXT("Props/Furniture/Prop_Desk_Medium"), FVector(P, 39), FVector(125, 62, 78), Yaw, FurnitureTint);
                            const FVector2D DeskAxis(FMath::Cos(Yaw), FMath::Sin(Yaw));
                            const FVector2D Back(-DeskAxis.Y, DeskAxis.X);
                            const FVector2D End = P + DeskAxis * 52;
                            Decor(BreachArchitectureKit::Chamfer, FVector(End,85), FVector(16,23,14),
                                Yaw, bMedical ? FadedPaint : DarkSteel);
                            Decor(BreachArchitectureKit::Lens, FVector(End-Back*10,88), FVector(11,3,3),
                                Yaw, bIndustrial ? Conduit : FLinearColor(.26f,.49f,.42f));
                            Decor(BreachArchitectureKit::Chamfer, FVector(P + DeskAxis*23+Back*20,79),
                                FVector(46,4,2), Yaw, DarkSteel);
                        }
                        if (bRender && !Prop.Fallback && Prop.Path == Props[0].Path)
                        {
                            const FVector2D Side = P + Direction * (Composition == 2 ? -32. : 32.);
                            Decor(BreachArchitectureKit::Chamfer, FVector(Side, 81.5), FVector(29, 20, 7), Yaw + .07,
                                Composition == 0 ? FadedPaint : DarkSteel);
                            if (Chunk.Degradation >= 2)
                            {
                                Decor(BoxShape, FVector(Side-Direction*22,78.3), FVector(12,17,.6),
                                    Yaw-.22, FLinearColor(.37f,.34f,.26f));
                            }
                        }
                        if (!Prop.Fallback && (Prop.Path == Props[3].Path || Prop.Path == Props[10].Path) && Composition != 1)
                        {
                            const double BoxYaw = Yaw + Random.FRandRange(-.22f,.22f);
                            if (bRender)
                            {
                                Decor(BreachArchitectureKit::Chamfer, FVector(P, Prop.Size.Z + 9), FVector(32, 23, 18),
                                    BoxYaw, Composition == 2 ? Conduit : FadedPaint);
                            }
                        }
                        Occupied.Emplace(P, Radius);
                        bTerminalPlaced |= Prop.Fallback != nullptr;
                        bPlacedDamagedProp |= bTippedChair;
                    }
                }
                for (const auto& Detail : SurfaceDetails)
                {
                    Decor(Detail.Path,Detail.Position,Detail.Size,Detail.Yaw,Detail.Tint);
                }
            }
            if (!bRender) { continue; }
            BreachDamage::DressFloor(Chunk,BreachMap::DeriveSeed(Layout.WorldSeed,"FloorActivity",Chunk.Id),Condition,Decor);
            if (!Chunk.Corridor.IsEmpty() && FitsOutline(Chunk.Outline,Chunk.Interior,93.))
            {
                const FVector2D Axis(FMath::Cos(Chunk.Angle),FMath::Sin(Chunk.Angle));
                auto* Number=NewObject<UTextRenderComponent>(this);
                Number->SetupAttachment(GetRootComponent());
                Number->SetRelativeLocation(FVector(Chunk.Interior+Axis*47,1.65));
                Number->SetRelativeRotation(FRotator(90,FMath::RadiansToDegrees(Chunk.Angle),0));
                Number->SetHorizontalAlignment(EHTA_Center);
                Number->SetVerticalAlignment(EVRTA_TextCenter);
                Number->SetWorldSize(19);
                Number->SetTextRenderColor(FColor(131,111,69));
                Number->SetText(FText::AsNumber(Chunk.Id+1));
                Number->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                Number->SetCanEverAffectNavigation(false);
                Number->SetCastShadow(false);
                Number->SetCullDistance(2000);
                Number->RegisterComponent();
            }
            if (bOutdoor)
            {
                BreachArchitectureKit::DressHorizontal(Chunk, Ceiling, {}, Layout.Profile,
                    BreachMap::DeriveSeed(Layout.WorldSeed, "ArchitectureFloor", Chunk.Id), Decor);
                continue;
            }
            const bool bCorridor = !Chunk.Corridor.IsEmpty();
            if (Damage)
            {
                if (Roof.bIsValid)
                {
                    auto* Rim=NewObject<USpotLightComponent>(this);
                    Rim->SetupAttachment(GetRootComponent());
                    Rim->SetRelativeLocation(FVector(Roof.GetCenter(),Ceiling-12));
                    Rim->SetRelativeRotation(FRotator(-90,0,0));
                    Rim->SetAttenuationRadius(680);
                    Rim->SetOuterConeAngle(63);
                    Rim->SetLightColor(FLinearColor(.48f,.66f,1.f));
                    Rim->SetIntensity(980);
                    Rim->SetCastShadows(false);
                    Rim->RegisterComponent();
                }
            }
            FRandomStream LightVariation(BreachMap::DeriveSeed(Layout.WorldSeed, "SceneryLighting", Chunk.Id));
            FRandomStream Atmosphere(BreachMap::DeriveSeed(Layout.WorldSeed, "SceneryAtmosphere", Chunk.Id));
            double RoomRadius = 0;
            for (const FVector2D& Vertex : Chunk.Outline)
            {
                RoomRadius = FMath::Max(RoomRadius, FVector2D::Distance(Chunk.Interior, Vertex));
            }
            // Fill below the ceiling so tall rooms still light the walking level and walls.
            auto* Fill = NewObject<UPointLightComponent>(this);
            Fill->SetupAttachment(GetRootComponent());
            Fill->SetMobility(EComponentMobility::Movable);
            Fill->SetRelativeLocation(FVector(Chunk.Interior, FMath::Min(Ceiling - 40, 235)));
            const bool bMedical=RoomKind==12 || RoomKind==22 || RoomKind==23;
            const bool bMachines=RoomKind==20 || RoomKind==19;
            const bool bWarmRoom=RoomKind==5 || RoomKind==6 || RoomKind==24;
            const bool bTechnical=RoomKind==14 || RoomKind==18;
            const FLinearColor RoomLight=bEmergency ? FLinearColor(.55f,.093f,.079f) :
                bContaminated ? FLinearColor(.54f,.79f,.61f) : bTechnical ? FLinearColor(.67f,.83f,1.f) :
                bMachines ? FLinearColor(1.f,.76f,.42f) : bWarmRoom ? FLinearColor(1.f,.87f,.69f) : Lighting.Interior;
            Fill->SetLightColor(FLinearColor::LerpUsingHSV(FLinearColor::White,RoomLight,bEmergency ? .68f : .34f));
            const float ConditionGain[]={1.06f,.96f,.87f,.78f,.42f,.84f};
            Fill->SetIntensity(bEmergency ? 720.f :
                FMath::Lerp(4380.f,3370.f,Chunk.Degradation / 3.f)*Atmosphere.FRandRange(.9f,1.07f)*
                ConditionGain[static_cast<int32>(Condition)]*(bCorridor ? .62f : 1.f));
            Fill->SetAttenuationRadius(static_cast<float>(FMath::Clamp(RoomRadius * .84 + 220., 525., 1550.)));
            Fill->SetCastShadows(false);
            Fill->RegisterComponent();

            TArray<FVector2D> Fixtures{Chunk.Interior};
            if (bEmergency) { Fixtures.Reset(); }
            TArray<int32> Triangles;
            if (!bEmergency && BreachMapV2::Triangulate(Chunk.Outline, Triangles))
            {
                const int32 Budget = FMath::Clamp(1 + FMath::FloorToInt(RoomRadius / 760.), 2, bCorridor ? 5 : 4);
                while (Fixtures.Num() < Budget)
                {
                    double BestDistance = FMath::Square(bCorridor ? 465.0 : 550.0);
                    FVector2D Best = Chunk.Interior;
                    for (int32 Index = 0; Index < Triangles.Num(); Index += 3)
                    {
                        const FVector2D P = (Chunk.Outline[Triangles[Index]] + Chunk.Outline[Triangles[Index+1]] +
                            Chunk.Outline[Triangles[Index+2]]) / 3;
                        if (!FitsOutline(Chunk.Outline,P,96.)) { continue; }
                        double Nearest = TNumericLimits<double>::Max();
                        for (const FVector2D& Other : Fixtures)
                        {
                            Nearest = FMath::Min(Nearest, FVector2D::DistSquared(P, Other));
                        }
                        if (Nearest > BestDistance) { Best = P; BestDistance = Nearest; }
                    }
                    if (Best == Chunk.Interior) { break; }
                    Fixtures.Add(Best);
                }
            }
            for (int32 Index = 0; Index < Fixtures.Num(); ++Index)
            {
                auto* Light = NewObject<USpotLightComponent>(this);
                Light->SetupAttachment(GetRootComponent());
                Light->SetMobility(EComponentMobility::Movable);
                const double FixtureZ = Ceiling-BreachArchitectureKit::LuminaireDrop(Ceiling);
                Light->SetRelativeLocation(FVector(Fixtures[Index],FixtureZ-17));
                Light->SetRelativeRotation(FRotator(-90, 0, 0));
                Light->SetInnerConeAngle(35);
                Light->SetOuterConeAngle(70);
                Light->SetSourceRadius(18);
                Light->SetSourceLength(bLaboratory ? 112 : 94);
                Light->SetUseTemperature(true);
                const bool bServiceAccent = Index > 0 && Chunk.Degradation >= 2 && Index % 2 == 1;
                const bool bDim=BreachArchitectureKit::IsDimCorridorLight(Chunk,Index);
                Light->SetTemperature(bServiceAccent ? 3050.f : bMachines ? 3450.f : bWarmRoom ? 3750.f :
                    bLaboratory ? 6650.f : bMedical ? 5550.f : bTechnical ? 7550.f : Atmosphere.FRandRange(4750.f,5850.f));
                Light->SetLightColor(FLinearColor::LerpUsingHSV(FLinearColor::White,RoomLight,bLaboratory ? .10f : .22f));
                Light->SetIntensity((Index == 0 ? (bLaboratory ? 5450.f : 4900.f) : bServiceAccent ? 2100.f : 3280.f) *
                    FMath::Lerp(.9f, 1.12f, LightVariation.FRand()) * Tone *
                    FMath::Square(FMath::Min(Ceiling, 540) / 360.0f)*(bDim ? .36f : 1.f));
                Light->SetAttenuationRadius(FMath::Max(620.0f, Ceiling * 1.65f));
                Light->SetCastShadows(Index==0 && !bDim);
                if (Index == 0)
                {
                    Light->ContactShadowLength = .052f;
                    if (Chunk.Id%3 == 0 || Chunk.Degradation >= 2)
                    {
                        for (int32 I=0; I<12; ++I)
                        {
                            const FVector2D P = Fixtures[Index]+FVector2D(Atmosphere.FRandRange(-155,155),
                                Atmosphere.FRandRange(-130,130));
                            if (!FitsOutline(Chunk.Outline,P,38)) { continue; }
                            const double Z = Atmosphere.FRandRange(96.f,FMath::Max(98.f,Ceiling-130.f));
                            const double Size = Atmosphere.FRandRange(.55f,1.20f);
                            Decor(BreachArchitectureKit::Dust,FVector(P,Z),FVector(Size),0.);
                        }
                    }
                }
                Light->RegisterComponent();
            }
            if (!Roof.bIsValid)
            {
                BreachArchitectureKit::DressHorizontal(Chunk,Ceiling,Fixtures,Layout.Profile,
                    BreachMap::DeriveSeed(Layout.WorldSeed,"ArchitectureFloor",Chunk.Id),Decor);
            }
        }
    }
    const auto PaintFloor = [&](const TArray<FVector>& Points,const TArray<int32>& Triangles, FLinearColor Color)
    {
        if (Points.IsEmpty()) { return; }
        auto* Paint = NewObject<UProceduralMeshComponent>(this);
        Paint->SetupAttachment(GetRootComponent());
        Paint->SetCollisionProfileName(TEXT("NoCollision"));
        Paint->SetCanEverAffectNavigation(false);
        Paint->SetCastShadow(false);
        TArray<FVector> Normals;
        TArray<FVector2D> UVs;
        Normals.Init(FVector::UpVector, Points.Num());
        for (const FVector& P : Points) { UVs.Emplace(P.X/108.,P.Y/108.); }
        Paint->CreateMeshSection_LinearColor(0,Points,Triangles,Normals,UVs,{},{},false);
        auto* Finish=LoadObject<UMaterialInterface>(nullptr,BreachArchitectureKit::PaintMaterial,nullptr,LOAD_NoWarn);
        if (auto* Material = UMaterialInstanceDynamic::Create(Finish ? Finish : BlockMaterial.Get(),Paint))
        {
            Material->SetVectorParameterValue(TEXT("Color"),Color);
            Paint->SetMaterial(0,Material);
        }
        Paint->RegisterComponent();
    };
    PaintFloor(MarkingPoints,MarkingTriangles,FLinearColor(.53f,.50f,.43f));
    PaintFloor(SafetyPaintPoints,SafetyPaintTriangles,FLinearColor(.58f,.38f,.088f));
    const auto Beam = [this](FVector2D From, FVector2D To, double Bottom, double Height, double Thickness,
        const FLinearColor& Color)
    {
        auto* Part = AddBlock(FVector((From + To) * .5, Bottom + Height*.5),
            FVector(FVector2D::Distance(From, To), Thickness, Height), Color);
        const FVector2D D = To-From;
        Part->SetRelativeRotation(FRotator(0, FMath::RadiansToDegrees(FMath::Atan2(D.Y,D.X)), 0));
        return Part;
    };
    TMap<int32, FWallSurfaceMesh> WallSurfaces;
    struct FWallJoint
    {
        FVector2D Point = FVector2D::ZeroVector;
        FVector2D Axis = FVector2D::ZeroVector;
        int32 Height = 0;
        int32 Count = 0;
    };
    TMap<FIntPoint, FWallJoint> WallJoints;
    TSet<int32> SignedSectors;
    TMap<int32, int32> StructuralCounts;
    TSet<int32> BeamedSectors;
    TArray<FBreachWallSpan> VisualWalls;
    VisualWalls.Reserve(Layout.Walls.Num()+32);
    TMap<int32,BreachOrbital::FOpening> OrbitalWalls;
    TSet<int32> GlazedRooms;
    const auto ObservationRoom = [](const FBreachChunk& Room)
    {
        return Room.Coverage == 0 && (Room.Room == TEXT("S10") || Room.Room == TEXT("S12") ||
            Room.Room == TEXT("S13") || Room.Room == TEXT("S14") || Room.Room == TEXT("S16") ||
            Room.Room == TEXT("S17") || Room.Room == TEXT("S18"));
    };
    for (int32 WallIndex=0; WallIndex<Layout.Walls.Num(); ++WallIndex)
    {
        const auto& Wall=Layout.Walls[WallIndex];
        const auto& Room = Layout.Chunks[Wall.Chunk];
        const FVector2D Axis = (Wall.To-Wall.From).GetSafeNormal();
        const FVector2D Mid = (Wall.From+Wall.To)*.5;
        if (const auto* Window=OrbitalOpenings.Find(WallIndex))
        {
            const FVector2D Left=Mid-Axis*Window->Width*.5, Right=Mid+Axis*Window->Width*.5;
            const int32 Top=Window->Sill+Window->Height;
            const auto Add=[&](FVector2D From,FVector2D To,int32 Bottom,int32 Height,bool bWindow=false)
            {
                auto& Part=VisualWalls.AddDefaulted_GetRef();
                Part=Wall;
                Part.From=From; Part.To=To; Part.Bottom=Bottom; Part.Height=Height; Part.bWindow=bWindow;
            };
            Add(Wall.From,Left,0,Wall.Height);
            Add(Right,Wall.To,0,Wall.Height);
            Add(Left,Right,0,Window->Sill);
            OrbitalWalls.Add(VisualWalls.Num(),*Window);
            Add(Left,Right,Window->Sill,Window->Height,true);
            Add(Left,Right,Top,Wall.Height-Top);
            continue;
        }
        FVector2D Inward(-Axis.Y,Axis.X);
        if (!FitsOutline(Room.Outline,Mid+Inward*42,1)) { Inward *= -1; }
        const bool bCanGlaze = !Wall.bWindow && Wall.Bottom == 0 && Wall.Height >= 272 &&
            FVector2D::DistSquared(Wall.From,Wall.To) >= FMath::Square(580.) && ObservationRoom(Room) &&
            !GlazedRooms.Contains(Room.Id) && FitsOutline(Room.Outline,Mid+Inward*42,1);
        const FBreachChunk* Other = bCanGlaze ? Layout.Chunks.FindByPredicate([&](const FBreachChunk& Candidate)
        {
            if (Candidate.Id == Room.Id || GlazedRooms.Contains(Candidate.Id) || !ObservationRoom(Candidate) ||
                !(BreachArchitectureKit::IsLaboratory(Room) || BreachArchitectureKit::IsLaboratory(Candidate) ||
                    Room.Room == TEXT("S16") || Candidate.Room == TEXT("S16"))) { return false; }
            const FVector2D Check = Mid-Inward*42;
            return FitsOutline(Candidate.Outline,Check-Axis*164,1) &&
                FitsOutline(Candidate.Outline,Check+Axis*164,1) && FitsOutline(Candidate.Outline,Check,1);
        }) : nullptr;
        if (!Other)
        {
            VisualWalls.Add(Wall);
            continue;
        }
        const FVector2D Left = Mid-Axis*157, Right = Mid+Axis*157;
        const auto AddPart = [&](FVector2D From,FVector2D To,int32 Bottom,int32 Height,bool bWindow = false)
        {
            auto& Part = VisualWalls.AddDefaulted_GetRef();
            Part.From = From;
            Part.To = To;
            Part.Bottom = Bottom;
            Part.Height = Height;
            Part.bWindow = bWindow;
            Part.Chunk = Room.Id;
        };
        AddPart(Wall.From,Left,0,Wall.Height);
        AddPart(Right,Wall.To,0,Wall.Height);
        AddPart(Left,Right,0,72);
        AddPart(Left,Right,72,145,true);
        AddPart(Left,Right,217,Wall.Height-217);
        GlazedRooms.Add(Room.Id);
        GlazedRooms.Add(Other->Id);
    }
    if (bRender)
    {
        for (const auto& Chunk : Layout.Chunks)
        {
            if (const auto* Incident=DamageSectors.Find(Chunk.Id))
            {
                const int32 Ceiling=Chunk.CeilingHeight>0 ? Chunk.CeilingHeight : Layout.FloorHeight;
                const int32 DamageSeed=BreachMap::DeriveSeed(Layout.WorldSeed,"IncidentDetail",Chunk.Id);
                FVector EffectOrigin=FVector::ZeroVector;
                FVector LeakOrigin=FVector::ZeroVector;
                BreachDamage::Dress(VisualWalls,Layout.Connections,Chunk,Ceiling,*Incident,
                    BreachDamage::RoofCut(Chunk,Incident),DamageSeed,Decor,AddScenery,EffectOrigin,LeakOrigin);
                FActorSpawnParameters Spawn;
                Spawn.Owner=this;
                Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
                const bool bHasCable=!EffectOrigin.IsNearlyZero();
                if (auto* Sector=GetWorld()->SpawnActor<ABreachDamageSector>(
                    bHasCable ? EffectOrigin : FVector(Chunk.Interior,Ceiling-100),FRotator::ZeroRotator,Spawn))
                {
                    Sector->Build(DamageSeed,Incident->Severity==3,Incident->Severity,bHasCable,LeakOrigin);
                }
            }
        }
    }
    int32 OrbitalLights=0;
    TSet<int32> ClawedRooms;
    for (int32 SpanIndex = 0; SpanIndex < VisualWalls.Num(); ++SpanIndex)
    {
        const auto& Wall = VisualWalls[SpanIndex];
        const FBreachChunk& Chunk = Layout.Chunks[Wall.Chunk];
        const FVector2D D = Wall.To-Wall.From;
        const double Length = D.Size();
        const double WallYaw = FMath::Atan2(D.Y,D.X);
        const FVector2D WallCenter = (Wall.From+Wall.To)*.5;
        if (!Wall.bWindow)
        {
            SolidBox(FVector(WallCenter,Wall.Bottom+Wall.Height*.5),FVector(Length,BreachArchitectureKit::WallDepth,Wall.Height),WallYaw);
            if (bRender) { WallSurfaces.FindOrAdd(Wall.Chunk).AddWall(Wall, 23); }
            if (Wall.Bottom == 0)
            {
                for (double Side : {-1.,1.})
                {
                    const FVector2D P = Side < 0 ? Wall.From : Wall.To;
                    auto& Joint = WallJoints.FindOrAdd(FIntPoint(FMath::RoundToInt(P.X),FMath::RoundToInt(P.Y)));
                    if (Joint.Count == 0)
                    {
                        Joint.Point = P;
                        Joint.Axis = -Side*D.GetSafeNormal();
                        Joint.Height = Wall.Height;
                    }
                    else if (FMath::Abs(FVector2D::CrossProduct(Joint.Axis,D.GetSafeNormal())) > .12)
                    {
                        Joint.Height = FMath::Min(Joint.Height,Wall.Height);
                        Joint.Count = 2;
                    }
                    if (Joint.Count == 0) { Joint.Count = 1; }
                }
            }
        }
        else
        {
            SolidBox(FVector(WallCenter,Wall.Bottom+Wall.Height*.5),FVector(Length,12,Wall.Height),WallYaw);
            if (const auto* Opening=OrbitalWalls.Find(SpanIndex))
            {
                const FVector2D Inward=-Opening->Outward, Axis=D.GetSafeNormal();
                for (double End : {-1.,1.})
                {
                    SolidBox(FVector(WallCenter+Axis*(End*(Length*.5-4))+Inward*11.,
                        Wall.Bottom+Wall.Height*.5),FVector(18,65,Wall.Height),WallYaw);
                }
                SolidBox(FVector(WallCenter+Inward*45.,Wall.Bottom-10.),
                    FVector(Length+29,24,14),WallYaw);
            }
            if (bRender)
            {
                if (const auto* Opening=OrbitalWalls.Find(SpanIndex))
                {
                    BreachArchitectureKit::DressOrbitalWindow(Wall,*Opening,Decor,AddScenery);
                    auto* Identification=NewObject<UTextRenderComponent>(this);
                    Identification->SetupAttachment(GetRootComponent());
                    Identification->SetRelativeLocation(FVector(Opening->Center-Opening->Outward*61.,Opening->Sill-10.));
                    Identification->SetRelativeRotation(FVector(-Opening->Outward,0).Rotation());
                    Identification->SetHorizontalAlignment(EHTA_Center);
                    Identification->SetVerticalAlignment(EVRTA_TextCenter);
                    Identification->SetText(FText::FromString(FString::Printf(TEXT("OBS-%03d  //  EXTERIOR"),Chunk.Id+1)));
                    Identification->SetWorldSize(5.5f);
                    Identification->SetTextRenderColor(FColor(193,190,168));
                    Identification->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                    Identification->SetCanEverAffectNavigation(false);
                    Identification->SetCastShadow(false);
                    Identification->SetCullDistance(1950);
                    Identification->RegisterComponent();
                    if (OrbitalLights<14)
                    {
                        auto* Light=NewObject<USpotLightComponent>(this);
                        Light->SetupAttachment(GetRootComponent());
                        Light->SetRelativeLocation(FVector(Opening->Center-Opening->Outward*6,Opening->Sill+Opening->Height*.68));
                        Light->SetRelativeRotation(FVector(-Opening->Outward,-.36).Rotation());
                        Light->SetMobility(EComponentMobility::Movable);
                        Light->SetLightColor(FLinearColor(.46f,.64f,.89f));
                        Light->SetIntensity(275.f+FMath::Min(Opening->Width,600.)*.34);
                        Light->SetInnerConeAngle(28.f);
                        Light->SetOuterConeAngle(61.f);
                        Light->SetAttenuationRadius(525.f);
                        Light->SetSourceRadius(22.f);
                        Light->SetCastShadows(OrbitalLights<5);
                        if (OrbitalLights<5) { Light->ContactShadowLength=.035f; }
                        Light->RegisterComponent();
                        ++OrbitalLights;
                    }
                }
                else { BreachArchitectureKit::DressGlazing(Wall,Decor); }
            }
        }
        if (!Wall.bWindow && Length > 80 && Wall.Height > 85)
        {
            const FVector2D Axis = D/Length;
            for (const double Side : {-1.,1.})
            {
                const FVector2D Inward = FVector2D(-Axis.Y,Axis.X)*Side;
                const FVector2D Probe = WallCenter+Inward*36;
                const auto* Room = FitsOutline(Chunk.Outline,Probe,1.) ? &Chunk :
                    Layout.Chunks.FindByPredicate([&](const FBreachChunk& Other)
                    {
                        return Other.Id != Chunk.Id && FitsOutline(Other.Outline,Probe,1.);
                    });
                if (!Room) { continue; }
                if (bRender)
                {
                    const auto* Incident=DamageSectors.Find(Room->Id);
                    const bool bClaw=Incident && Incident->Severity>=2 && !ClawedRooms.Contains(Room->Id) &&
                        Length>290. && !Clearance[Room->Zone].Doors.ContainsByPredicate([&](int32 DoorId)
                        {
                            const auto& Door=Layout.Connections[DoorId];
                            return FVector2D::DistSquared(Door.Opening,WallCenter)<FMath::Square(Door.Size.X*.5+100.);
                        });
                    if (BreachArchitectureKit::DressWall(Wall,*Room,Inward,Layout.Profile,
                        BreachMap::DeriveSeed(Layout.WorldSeed,"ArchitectureWall",SpanIndex*2+(Side>0)),bClaw,Decor,AddScenery))
                    {
                        ClawedRooms.Add(Room->Id);
                    }
                }
                if (Wall.Bottom!=0 || Wall.Height<290 || Length<430 || Room->Coverage==1 || !Room->Corridor.IsEmpty()) { continue; }
                const int32 Ceiling = Room->CeilingHeight > 0 ? Room->CeilingHeight : Layout.FloorHeight;
                const double Along = BreachArchitectureKit::IsLaboratory(*Room) ? .24 : .33;
                const FVector2D Support = Wall.From+D*Along;
                const FVector2D Inside=Support+Inward*144;
                if (!FitsOutline(Room->Outline,Inside,29)) { continue; }
                const auto& RoomClearance=Clearance[Room->Zone];
                const bool bTooClose = RoomClearance.Doors.ContainsByPredicate([&](int32 Id)
                {
                    const auto& Door = Layout.Connections[Id];
                    const FVector2D Half=Door.Tangent*(Door.Size.X*.5);
                    return SpanDistance(Inside,Door.Opening-Half,Door.Opening+Half) < 153.;
                }) || RoomClearance.Markers.ContainsByPredicate([&](const auto& Marker)
                {
                    return FVector2D::DistSquared(Marker.Key,Inside) < FMath::Square(Marker.Value*.9);
                }) || SceneryExclusions.ContainsByPredicate([&](const FVector& Objective)
                {
                    return FVector2D::DistSquared(FVector2D(Objective),Inside) < FMath::Square(189.);
                }) || LaboratoryDisplays.ContainsByPredicate([&](const FVector2D& Display)
                {
                    return FVector2D::DistSquared(Display,Support+Inward*68) < FMath::Square(178.);
                });
                if (!bTooClose)
                {
                    BreachArchitectureKit::DressButtress(Wall,Inward,Ceiling,Along,bRender,AddScenery,SolidOriented);
                }
            }
        }
        if (bRender && Wall.Height > 85)
        {
            if (Wall.bWindow)
            {
                if (Chunk.Degradation >= 2 && !OrbitalWalls.Contains(SpanIndex))
                {
                    const FVector2D Axis = D.GetSafeNormal();
                    FVector2D Inward(-Axis.Y, Axis.X);
                    const FVector2D Middle = (Wall.From+Wall.To)*.5;
                    if (!FitsOutline(Chunk.Outline,Middle+Inward*55,1)) { Inward *= -1; }
                    FRandomStream Shards(BreachMap::DeriveSeed(Layout.WorldSeed,"WindowShards",SpanIndex));
                    for (int32 I=0; I<6; ++I)
                    {
                        const FVector2D P = Middle+Inward*Shards.FRandRange(53,103)+Axis*Shards.FRandRange(-55,55);
                        if (!FitsOutline(Chunk.Outline,P,10)) { continue; }
                        Decor(BreachArchitectureKit::SmallDetail,FVector(P,1.05),
                            FVector(Shards.FRandRange(4,11),Shards.FRandRange(2,6),1.55),
                            Shards.FRandRange(0,UE_PI),FLinearColor(.28f,.41f,.39f));
                    }
                }
            }
            if (Wall.bWindow || Wall.Bottom != 0 || Length < 150 || Wall.Height < 200 || Chunk.Coverage == 1)
            {
                continue;
            }
            const FVector2D Axis = D / Length;
            const FVector2D Middle = (Wall.From + Wall.To) * .5;
            FVector2D Inward(-Axis.Y, Axis.X);
            if (!FitsOutline(Chunk.Outline, Middle + Inward * 32, 1)) { Inward *= -1; }
            if (!FitsOutline(Chunk.Outline, Middle + Inward * 32, 1)) { continue; }
            const double Yaw = FMath::Atan2(Axis.Y, Axis.X);
            const int32 Ceiling = Chunk.CeilingHeight > 0 ? Chunk.CeilingHeight : Layout.FloorHeight;
            const bool bCorridor = !Chunk.Corridor.IsEmpty();
            const FLinearColor Paint = Chunk.Degradation >= 2 ? DarkSteel : FadedPaint;
            FRandomStream Detail(BreachMap::DeriveSeed(Layout.WorldSeed, "SceneryStructure", SpanIndex));
            const double Run = Length - 34;
            Decor(BoxShape, FVector(Middle + Inward * 13, 17), FVector(Run, 5, 34), Yaw, Paint);

            int32& Bays = StructuralCounts.FindOrAdd(Chunk.Id);
            if (Bays < (bCorridor ? 6 : 4) && Length >= 310 && Wall.Height >= 280)
            {
                ++Bays;
                const double RouteZ = FMath::Min(Wall.Height - 30, Ceiling - 58);
                const double SideOffset = 38;
                const double UtilityLength = FMath::Min(Run, 1750.);
                if (bCorridor || Detail.RandRange(0,2) == 0)
                {
                    Decor(BoxShape, FVector(Middle + Inward * SideOffset, RouteZ),
                        FVector(UtilityLength, 41, 29), Yaw, Steel);
                    const int32 Joints = FMath::Clamp(FMath::FloorToInt(UtilityLength / 370), 1, 4);
                    for (int32 I = 1; I <= Joints; ++I)
                    {
                        const FVector2D Joint = Middle + Inward * SideOffset + Axis * UtilityLength * (I / double(Joints + 1) - .5);
                        Decor(BoxShape, FVector(Joint, RouteZ), FVector(11, 47, 36), Yaw, DarkSteel);
                        const double Hanger = Ceiling - RouteZ - 16;
                        Decor(BreachArchitectureKit::Chamfer, FVector(Joint, Ceiling - Hanger*.5),
                            FVector(9, 13, Hanger), Yaw, DarkSteel);
                    }
                }
                else
                {
                    const FQuat Along = FRotationMatrix::MakeFromZ(FVector(Axis, 0)).ToQuat();
                    const FVector2D RunCenter = Middle + Inward * 48;
                    AddScenery(PipeShape, FVector(RunCenter, RouteZ), FVector(21, 21, UtilityLength), Along, Conduit);
                    AddScenery(PipeShape, FVector(RunCenter, RouteZ - 30), FVector(12, 12, UtilityLength), Along, Steel);
                    for (const double Station : {-.30, .30})
                    {
                        const FVector2D Bracket = RunCenter + Axis * (Station * UtilityLength);
                        Decor(BreachArchitectureKit::Chamfer, FVector(Bracket-Inward*14, RouteZ-15),
                            FVector(13, 45, 57), Yaw, DarkSteel);
                    }
                    const FVector2D Return = RunCenter + Axis * (UtilityLength*.5-7);
                    Decor(BreachArchitectureKit::Chamfer, FVector(Return, RouteZ), FVector(28,28,28), Yaw, Conduit);
                    const double Riser = Ceiling - RouteZ;
                    AddScenery(PipeShape, FVector(Return, RouteZ+Riser*.5), FVector(20,20,Riser), FQuat::Identity, Conduit);
                    Decor(BreachArchitectureKit::Chamfer, FVector(Return, Ceiling-5), FVector(38,38,10), Yaw, DarkSteel);
                }
                if (Detail.RandRange(0,2) != 0)
                {
                    const FVector2D Panel = Middle + Axis * FMath::Min(Length * .21, 135.) + Inward * 40;
                    Decor(BreachArchitectureKit::Chamfer, FVector(Panel, 134), FVector(51, 35, 63), Yaw, DarkSteel);
                    Decor(BreachArchitectureKit::Lens, FVector(Panel + Inward * 18, 148), FVector(25, 3, 7), Yaw,
                        Chunk.Degradation <= 1 ? BreachBrand::OperationalGreen : BreachBrand::HazardGold);
                    Decor(BoxShape, FVector(Panel, RouteZ * .5 + 84), FVector(9, 11, FMath::Max(20., RouteZ - 168)), Yaw, Steel);
                    if (Chunk.Degradation >= 2)
                    {
                        const FVector Root(Panel + Inward * 12, RouteZ - 24);
                        const FVector Bend = Root + FVector(Axis * 29, -36);
                        const FVector End = Bend + FVector(-Axis * 12, -31);
                        for (const auto& Segment : {TPair<FVector,FVector>(Root, Bend), TPair<FVector,FVector>(Bend, End)})
                        {
                            const FVector Cable = Segment.Value - Segment.Key;
                            AddScenery(PipeShape, (Segment.Key + Segment.Value) * .5, FVector(4, 4, Cable.Size()),
                                FRotationMatrix::MakeFromZ(Cable).ToQuat(), Conduit);
                        }
                    }
                }
            }

            if (Length >= 360 && Wall.Height >= 280 && !BeamedSectors.Contains(Chunk.Id))
            {
                double Span = 65;
                while (Span < 1000 && FitsOutline(Chunk.Outline, Middle + Inward * (Span + 55), 30)) { Span += 55; }
                if (Span >= 340)
                {
                    BeamedSectors.Add(Chunk.Id);
                    const double BeamZ = Ceiling - 27;
                    Decor(BoxShape, FVector(Middle + Inward * Span * .5, BeamZ), FVector(Span, 20, 39),
                        Yaw + UE_HALF_PI, DarkSteel);
                    for (double Lip : {-20.,20.})
                    {
                        Decor(BoxShape, FVector(Middle + Inward * Span * .5, BeamZ + Lip),
                            FVector(Span, 39, 7), Yaw + UE_HALF_PI, Steel);
                    }
                }
            }

            if (Chunk.Degradation >= 1 && Length >= 255 && Detail.RandRange(0, 3) <= Chunk.Degradation)
            {
                const FVector2D Patch = Middle + Axis * Detail.FRandRange(-.22f,.22f) * Length + Inward * 105;
                if (FitsOutline(Chunk.Outline, Patch, 82))
                {
                    Decor(WearShape, FVector(Patch, .40), FVector(145 + 33 * Chunk.Degradation, 132, 1),
                        Yaw + Detail.FRandRange(-.40f,.40f));
                    if (Chunk.Degradation >= 2 && (SpanIndex + Chunk.Id) % 5 == 0)
                    {
                        const FLinearColor Stain(.057f,.013f,.010f);
                        Decor(WearShape,FVector(Patch, .48), FVector(148,46,1),Yaw+.22,Stain);
                        Decor(WearShape,FVector(Patch + Axis*42,.53), FVector(64,58,1),Yaw-.38,Stain);
                        for (int32 I=0; I<4; ++I)
                        {
                            const FVector2D Point = Patch+Axis*(I*17-23)+Inward*Detail.FRandRange(-20,20);
                            Decor(BreachArchitectureKit::SmallDetail,FVector(Point,1.7),
                                FVector(Detail.FRandRange(4,10),3,2.9),Yaw+.21*I,Steel);
                        }
                    }
                }
            }
            if (Length >= 280 && bCorridor && Detail.RandRange(0,2) == 0 && FitsOutline(Chunk.Outline, Middle + Inward * 103, 68))
            {
                const FVector2D Grate = Middle + Inward * 103;
                Decor(BoxShape, FVector(Grate, .90), FVector(118, 68, 1.6), Yaw, DarkSteel);
                for (int32 Bar = -3; Bar <= 3; ++Bar)
                {
                    Decor(BoxShape, FVector(Grate + Axis * (Bar * 14), 1.9), FVector(4, 59, .9), Yaw, Steel);
                }
            }
            if (Length >= 280 && Wall.Height >= 235 && !SignedSectors.Contains(Chunk.Id))
            {
                SignedSectors.Add(Chunk.Id);
                const int32 Room = FCString::Atoi(*Chunk.Room.Mid(1)) - 1;
                const TCHAR* Sector = Room >= 0 && Room < UE_ARRAY_COUNT(SectorLabels) ? SectorLabels[Room] :
                    bCorridor ? TEXT("CIRCULAÇÃO") : TEXT("SETOR");
                const FVector Sign(Middle + Inward * 53, 197);
                Decor(BreachArchitectureKit::Chamfer, Sign - FVector(Inward * 18, 0), FVector(216, 34, 20), Yaw, DarkSteel);
                Decor(BreachArchitectureKit::Chamfer, Sign, FVector(235, 6, 38), Yaw, DarkSteel);
                Decor(BoxShape, Sign + FVector(Axis * -111 + Inward * 3, 0), FVector(8, 4, 34), Yaw, BreachBrand::HazardGold);
                auto* Label = NewObject<UTextRenderComponent>(this);
                Label->SetupAttachment(GetRootComponent());
                Label->SetRelativeLocation(Sign + FVector(Inward * 4, 0));
                Label->SetRelativeRotation(FVector(Inward, 0).Rotation());
                Label->SetHorizontalAlignment(EHTA_Center);
                Label->SetVerticalAlignment(EVRTA_TextCenter);
                Label->SetWorldSize(14.f);
                Label->SetTextRenderColor(FColor(216, 219, 202));
                Label->SetText(FText::FromString(FString::Printf(TEXT("%02d  %s"), Chunk.Id + 1, Sector)));
                Label->SetCastShadow(false);
                Label->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                Label->SetCanEverAffectNavigation(false);
                Label->SetCullDistance(3000.f);
                Label->RegisterComponent();
            }
        }
    }
    for (const auto& Pair : WallJoints)
    {
        const auto& Joint = Pair.Value;
        if (Joint.Count < 2 || Layout.Connections.ContainsByPredicate([&](const FBreachConnection& Door)
        {
            const FVector2D Half = Door.Tangent*Door.Size.X*.5;
            return SpanDistance(Joint.Point, Door.Opening-Half, Door.Opening+Half) < 70.;
        })) { continue; }
        const double Yaw = FMath::Atan2(Joint.Axis.Y,Joint.Axis.X);
        SolidBox(FVector(Joint.Point,Joint.Height*.5),FVector(79,79,Joint.Height),Yaw);
        if (bRender)
        {
            Decor(BreachArchitectureKit::Stone,FVector(Joint.Point,Joint.Height*.5),
                FVector(80,80,Joint.Height),Yaw,FLinearColor(.25f,.23f,.20f));
            Decor(BreachArchitectureKit::Chamfer,FVector(Joint.Point,23),FVector(82,82,46),Yaw,Steel);
        }
    }
    for (const auto& Pair : WallSurfaces)
    {
        const FWallSurfaceMesh& Data = Pair.Value;
        auto* Mesh = NewObject<UProceduralMeshComponent>(this);
        Mesh->SetupAttachment(GetRootComponent());
        Mesh->SetCollisionProfileName(TEXT("NoCollision"));
        Mesh->SetCanEverAffectNavigation(false);
        Mesh->bUseAsOccluder = true;
        Mesh->CreateMeshSection_LinearColor(0, Data.Points, Data.Triangles, Data.Normals, Data.UVs, {}, Data.Tangents, false);
        UMaterialInterface* Skin = WallBacking[FMath::Clamp(Layout.Chunks[Pair.Key].Degradation,0,3)];
        Mesh->SetMaterial(0, Skin ? Skin : BlockMaterial.Get());
        Mesh->RegisterComponent();
    }
    for (int32 Id=0; Id<Layout.Connections.Num(); ++Id)
    {
        const auto& Door = Layout.Connections[Id];
        const double Yaw = FMath::Atan2(Door.Tangent.Y,Door.Tangent.X);
        const double Half = Door.Size.X*.5;
        for (double Side : {-1.,1.})
        {
            SolidBox(FVector(Door.Opening+Door.Tangent*(Side*(Half+19)),Door.Size.Y*.5),
                FVector(36,86,Door.Size.Y),Yaw);
        }
        if (bRender)
        {
            BreachArchitectureKit::DressDoor(Door,Id,Layout.WorldSeed,Decor,AddScenery);
            const auto* Incident=DamageSectors.Find(Door.A);
            if (!Incident) { Incident=DamageSectors.Find(Door.B); }
            if (Incident && Incident->Severity>=2)
            {
                const FVector2D Axis=Door.Tangent.GetSafeNormal(), Side(-Axis.Y,Axis.X);
                for (double Face : {-1.,1.})
                {
                    const FVector P(Door.Opening+Axis*(Half+28)+Side*(Face*43),Door.Size.Y*.69);
                    AddScenery(BreachArchitectureKit::Chamfer,P,FVector(13,8,72),
                        FRotator(12*Face,FMath::RadiansToDegrees(Yaw),23*Face).Quaternion(),FLinearColor(.18f,.079f,.062f));
                }
            }
        }
    }
    int32 RetroTerminals = 0;
    for (const auto& Batch : Batches)
    {
        Batch.Value->BuildTreeIfOutdated(true, true);
        if (Batch.Key.StartsWith(TEXT("/Game/CR_Computer_1_Demo/")))
        {
            RetroTerminals += Batch.Value->GetInstanceCount();
        }
    }
    UE_CLOG(RetroTerminals, LogTemp, Log, TEXT("Fab scenery: %d retro terminals"), RetroTerminals);
    UE_CLOG(bRender, LogTemp, Log, TEXT("Procedural scenery: %d instances in %d batches; %d sector signs"),
        DecorInstances, Batches.Num(), SignedSectors.Num());
    for (int32 Index = 0; Index < Layout.Connections.Num(); ++Index)
    {
        const FBreachConnection& Edge = Layout.Connections[Index];
        const FVector2D Half = Edge.Tangent * Edge.Size.X * .5;
        DoorMeshes.Add(Index, Beam(Edge.Opening-Half, Edge.Opening+Half, 0, Edge.Size.Y, 16, BreachBrand::Gunmetal * 5));
    }
    if (bRender && bOrbital)
    {
        const FBox Bounds=MapBounds();
        FActorSpawnParameters Spawn;
        Spawn.Owner=this;
        Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        if (auto* Vista=GetWorld()->SpawnActor<ABreachOrbitalVista>(Bounds.GetCenter(),FRotator::ZeroRotator,Spawn))
        {
            Vista->Build(Layout,Bounds,OrbitalOpenings);
        }
    }
}
