#include "BreachSession.h"

#include "BreachBrand.h"
#include "BreachMapV2.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/TextureCube.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace
{
    struct FEnvironmentProp
    {
        const TCHAR* Path;
        FVector Size;
        int32 Weight;
        bool bWall;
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
    };
    // Order follows S01–S25 in the procedural room catalog.
    const int32 RoomProps[][3] = {
        {0,1,5},{0,1,6},{0,1,5},{3,10,4},{2,1,10},
        {1,0,10},{0,1,3},{2,8,7},{2,1,3},{6,5,2},
        {8,4,3},{9,2,1},{0,5,9},{5,8,7},{-1,-1,-1},
        {6,8,2},{7,8,6},{2,5,7},{4,8,10},{8,4,7},
        {10,4,3},{9,5,0},{2,9,7},{3,0,7},{0,3,1},
    };

    UStaticMesh* LoadEnvironmentMesh(const FString& Relative)
    {
        FString Path = TEXT("/Game/Breach/Environment/") + Relative;
        return LoadObject<UStaticMesh>(nullptr, *(Path + TEXT(".") + FPaths::GetCleanFilename(Path)));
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

    struct FConcreteWallMesh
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
        TArray<FVector>& Points, TArray<int32>& Triangles)
    {
        const auto& Outline = Chunk.Outline;
        const int32 Count = Outline.Num();
        if (Count < 3) { return; }
        constexpr double Near = 24.0;
        constexpr double Far = 42.0;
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

void ABreachGameState::AssemblePolygonalLayout()
{
    const bool bRender = GetNetMode() != NM_DedicatedServer;
    TMap<FString, UStaticMesh*> Meshes;
    TMap<UStaticMesh*, UHierarchicalInstancedStaticMeshComponent*> Batches;
    const auto Decor = [&](const FString& Path, const FVector& Position, const FVector& Size, double Yaw)
    {
        UStaticMesh*& Mesh = Meshes.FindOrAdd(Path);
        if (!Mesh)
        {
            Mesh = LoadEnvironmentMesh(Path);
            if (!Mesh) { return; }
        }
        UHierarchicalInstancedStaticMeshComponent*& Batch = Batches.FindOrAdd(Mesh);
        if (!Batch)
        {
            Batch = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
            Batch->bAutoRebuildTreeOnInstanceChanges = false;
            Batch->SetupAttachment(GetRootComponent());
            Batch->SetStaticMesh(Mesh);
            Batch->SetCollisionProfileName(TEXT("NoCollision"));
            Batch->SetCanEverAffectNavigation(false);
            Batch->SetCullDistances(9500, 14500);
            if (BlockMaterial) { Batch->SetMaterial(0, BlockMaterial); }
            Batch->RegisterComponent();
            if (auto* Material = Batch->CreateDynamicMaterialInstance(0))
            {
                const FLinearColor Color = Path.StartsWith(TEXT("Lighting/")) ? FLinearColor(.42,.48,.51) :
                    Path.Contains(TEXT("Medical/")) ? FLinearColor(.37,.44,.38) :
                    Path.Contains(TEXT("Electronic/")) ? FLinearColor(.16,.25,.25) : BreachBrand::Gunmetal * 5.8f;
                Material->SetVectorParameterValue(TEXT("Color"), Color);
            }
        }
        const FBoxSphereBounds Bounds = Mesh->GetBounds();
        const FVector Dims = Bounds.BoxExtent * 2;
        const FVector Scale(Size.X / FMath::Max(1.0, Dims.X), Size.Y / FMath::Max(1.0, Dims.Y),
            Size.Z / FMath::Max(1.0, Dims.Z));
        const FQuat Rotation(FVector::UpVector, Yaw);
        Batch->AddInstance(FTransform(Rotation, Position - Rotation.RotateVector(Bounds.Origin * Scale), Scale));
    };
    UMaterialInterface* Concrete = bRender ? LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/Breach/Environment/Materials/Master/M_ConcreteFloor.M_ConcreteFloor"), nullptr, LOAD_NoWarn) : nullptr;
    const auto& Lighting = LightingProfiles[FMath::Clamp(Layout.Profile, 0, int32(UE_ARRAY_COUNT(LightingProfiles))-1)];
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
        Exposure->Settings.AmbientCubemap = LoadObject<UTextureCube>(nullptr,
            TEXT("/Engine/EngineResources/GrayTextureCube.GrayTextureCube"));
        Exposure->Settings.bOverride_AmbientCubemapTint = true;
        Exposure->Settings.AmbientCubemapTint = FLinearColor(.90f, .94f, 1);
        Exposure->Settings.bOverride_AmbientCubemapIntensity = true;
        Exposure->Settings.AmbientCubemapIntensity = .65f;
        Exposure->RegisterComponent();

        const bool bHasOutdoor = Layout.Chunks.ContainsByPredicate([](const FBreachChunk& Chunk)
        {
            return Chunk.Coverage == 1;
        });
        if (bHasOutdoor && Lighting.SunLux > 0)
        {
            auto* Sky = NewObject<USkyAtmosphereComponent>(this);
            Sky->SetupAttachment(GetRootComponent());
            Sky->SetSkyLuminanceFactor(Lighting.Sky);
            Sky->SetMieScatteringScale(Lighting.Haze);
            Sky->SetMieAnisotropy(.68f);
            Sky->RegisterComponent();

            auto* Sun = NewObject<UDirectionalLightComponent>(this);
            Sun->SetupAttachment(GetRootComponent());
            Sun->SetMobility(EComponentMobility::Movable);
            Sun->SetRelativeRotation(FRotator(Lighting.SunPitch, 35 + Layout.Profile * 41, 0));
            Sun->SetLightColor(Lighting.SunColor);
            Sun->SetIntensity(Lighting.SunLux);
            Sun->SetCastShadows(true);
            Sun->SetDynamicShadowDistanceMovableLight(16000);
            Sun->SetAtmosphereSunLight(true);
            Sun->RegisterComponent();
        }
    }
    const auto Surface = [this, Concrete](const FBreachChunk& Chunk, int32 Z, bool bFloor, const FLinearColor& Tint)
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
        Mesh->bUseComplexAsSimpleCollision = true;
        Mesh->SetCollisionProfileName(bFloor ? TEXT("BlockAll") : TEXT("NoCollision"));
        TArray<FVector> Points, Normals;
        TArray<FVector2D> UV;
        for (const FVector2D& P : Chunk.Outline)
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
        if (Concrete && bFloor && Chunk.Coverage != 1)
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
    for (const FBreachChunk& Chunk : Layout.Chunks)
    {
        const bool bOutdoor = Chunk.Coverage == 1;
        const int32 Ceiling = Chunk.CeilingHeight > 0 ? Chunk.CeilingHeight : Layout.FloorHeight;
        const float Tone = 1.0f - Chunk.Degradation * .10f;
        const FLinearColor Base = bOutdoor ? FLinearColor(.12f, .13f, .115f) :
            FLinearColor(.29f, .30f, .31f);
        Surface(Chunk, 0, true, Base * Tone);
        if (!bOutdoor && bRender && BlockMaterial) { AddFloorMarkings(Chunk, Layout, MarkingPoints, MarkingTriangles); }
        if (!bOutdoor && bRender) { Surface(Chunk, Ceiling, false, BreachBrand::Gunmetal * 4); }
        if (bRender)
        {
            const int32 Room = FCString::Atoi(*Chunk.Room.Mid(1)) - 1;
            if (Room >= 0 && Room < UE_ARRAY_COUNT(RoomProps) && RoomProps[Room][0] >= 0 && Chunk.Outline.Num() >= 3)
            {
                FRandomStream Random(BreachMap::DeriveSeed(Layout.WorldSeed, "Environment", Chunk.Id));
                TArray<TPair<FVector2D, double>, TInlineAllocator<5>> Occupied;
                const int32 Density = Chunk.Corridor.IsEmpty() ? Random.RandRange(2, 5) : 1;
                for (int32 Attempt = 0; Attempt < 20 && Occupied.Num() < Density; ++Attempt)
                {
                    const auto& Prop = Props[RoomProps[Room][Random.RandRange(0, 2)]];
                    if (Random.RandRange(1, 4) > Prop.Weight) { continue; }
                    const int32 Edge = Random.RandRange(0, Chunk.Outline.Num() - 1);
                    const FVector2D A = Chunk.Outline[Edge];
                    const FVector2D B = Chunk.Outline[(Edge + 1) % Chunk.Outline.Num()];
                    const FVector2D Direction = (B - A).GetSafeNormal();
                    const double Radius = FVector2D(Prop.Size.X, Prop.Size.Y).Size() * .5;
                    FVector2D P = FMath::Lerp(A, B, Random.FRandRange(.18f, .82f));
                    FVector2D Normal(-Direction.Y, Direction.X);
                    if (!FitsOutline(Chunk.Outline, P + Normal * 30, 1)) { Normal *= -1; }
                    P += Normal * (Radius + Random.FRandRange(25.0f, Prop.bWall ? 45.0f : 180.0f));
                    if (!FitsOutline(Chunk.Outline, P, Radius + 8) ||
                        FVector2D::Distance(P, Chunk.Interior) < Radius + 200) { continue; }
                    if (Layout.Markers.ContainsByPredicate([&](const FBreachMapMarker& Marker)
                    {
                        return FVector2D::Distance(P, FVector2D(Marker.Position)) < Radius + 155;
                    })) { continue; }
                    if (Layout.Connections.ContainsByPredicate([&](const FBreachConnection& Door)
                    {
                        return (Door.A == Chunk.Id || Door.B == Chunk.Id) &&
                            SpanDistance(P, Chunk.Interior, Door.Opening) < Radius + FMath::Max(170.0, Door.Size.X * .5);
                    })) { continue; }
                    if (Occupied.ContainsByPredicate([&](const auto& Other)
                    {
                        return FVector2D::Distance(P, Other.Key) < Radius + Other.Value + 28;
                    })) { continue; }
                    FString Path = FString(Prop.Path);
                    Path = Path.StartsWith(TEXT("../")) ? Path.Mid(3) : TEXT("Props/") + Path;
                    const double Angle = FMath::Atan2(Direction.Y, Direction.X);
                    Decor(Path, FVector(P, Prop.Size.Z * .5), Prop.Size,
                        Prop.bWall ? Angle : Angle + Random.FRandRange(-.35f, .35f));
                    Occupied.Emplace(P, Radius);
                }
            }
            if (bOutdoor) { continue; }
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
            Fill->SetLightColor(FLinearColor::LerpUsingHSV(FLinearColor::White, Lighting.Interior, .30f));
            Fill->SetIntensity(5200);
            Fill->SetAttenuationRadius(static_cast<float>(RoomRadius + 320));
            Fill->SetCastShadows(false);
            Fill->RegisterComponent();

            TArray<FVector2D> Fixtures{Chunk.Interior};
            TArray<int32> Triangles;
            if (BreachMapV2::Triangulate(Chunk.Outline, Triangles))
            {
                while (Fixtures.Num() < 3)
                {
                    double BestDistance = FMath::Square(600.0);
                    FVector2D Best = Chunk.Interior;
                    for (int32 Index = 0; Index < Triangles.Num(); Index += 3)
                    {
                        const FVector2D P = (Chunk.Outline[Triangles[Index]] + Chunk.Outline[Triangles[Index+1]] +
                            Chunk.Outline[Triangles[Index+2]]) / 3;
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
                Decor(TEXT("Lighting/Prop_Light_Wide"), FVector(Fixtures[Index], Ceiling - 15),
                    FVector(95, 31, 18), Chunk.Angle);
                auto* Light = NewObject<USpotLightComponent>(this);
                Light->SetupAttachment(GetRootComponent());
                Light->SetMobility(EComponentMobility::Movable);
                Light->SetRelativeLocation(FVector(Fixtures[Index], Ceiling - 36));
                Light->SetRelativeRotation(FRotator(-90, 0, 0));
                Light->SetInnerConeAngle(35);
                Light->SetOuterConeAngle(70);
                Light->SetSourceRadius(22);
                Light->SetLightColor(Lighting.Interior);
                Light->SetIntensity((Index == 0 ? 3900.0f : 2000.0f) * Tone * FMath::Square(Ceiling / 360.0f));
                Light->SetAttenuationRadius(FMath::Max(620.0f, Ceiling * 1.65f));
                Light->SetCastShadows(Index == 0);
                Light->RegisterComponent();
            }
        }
    }
    if (!MarkingPoints.IsEmpty())
    {
        auto* Paint = NewObject<UProceduralMeshComponent>(this);
        Paint->SetupAttachment(GetRootComponent());
        Paint->SetCollisionProfileName(TEXT("NoCollision"));
        Paint->SetCanEverAffectNavigation(false);
        Paint->SetCastShadow(false);
        TArray<FVector> Normals;
        Normals.Init(FVector::UpVector, MarkingPoints.Num());
        Paint->CreateMeshSection_LinearColor(0, MarkingPoints, MarkingTriangles, Normals, {}, {}, {}, false);
        auto* Material = UMaterialInstanceDynamic::Create(BlockMaterial, Paint);
        Material->SetVectorParameterValue(TEXT("Color"), FLinearColor::FromSRGBColor(FColor(0xDF, 0xAD, 0x31)));
        Paint->SetMaterial(0, Material);
        Paint->RegisterComponent();
    }
    const auto Beam = [this](FVector2D From, FVector2D To, double Bottom, double Height, double Thickness,
        const FLinearColor& Color)
    {
        auto* Part = AddBlock(FVector((From + To) * .5, Bottom + Height*.5),
            FVector(FVector2D::Distance(From, To), Thickness, Height), Color);
        const FVector2D D = To-From;
        Part->SetRelativeRotation(FRotator(0, FMath::RadiansToDegrees(FMath::Atan2(D.Y,D.X)), 0));
        return Part;
    };
    TMap<int32, FConcreteWallMesh> ConcreteWalls;
    for (const FBreachWallSpan& Wall : Layout.Walls)
    {
        const FBreachChunk& Chunk = Layout.Chunks[Wall.Chunk];
        const FLinearColor Tone = Wall.bWindow ? FLinearColor(.09, .19, .23) :
            BreachBrand::Gunmetal * (6.3f - .65f * Chunk.Degradation);
        auto* Backing = Beam(Wall.From, Wall.To, Wall.Bottom, Wall.Height, Wall.bWindow ? 10 : 22, Tone);
        Backing->bUseAsOccluder = !Wall.bWindow;
        if (Concrete && !Wall.bWindow)
        {
            ConcreteWalls.FindOrAdd(Wall.Chunk).AddWall(Wall, 22);
            Backing->SetHiddenInGame(true);
        }
        if (bRender && Wall.Height > 85)
        {
            const FVector2D D = Wall.To - Wall.From;
            const double Length = D.Size();
            if (Wall.bWindow)
            {
                const int32 Count = FMath::Clamp(FMath::CeilToInt(Length / 420.0), 1, 16);
                for (int32 I = 0; I < Count; ++I)
                {
                    Decor(TEXT("Architecture/Walls/WallWindow_Straight"),
                        FVector(Wall.From + D * ((I + .5) / Count), Wall.Bottom + Wall.Height * .5),
                        FVector(Length / Count, 12, Wall.Height), FMath::Atan2(D.Y, D.X));
                }
            }
            if (!Wall.bWindow && Wall.Bottom == 0 && Length >= 350 && Wall.Height >= 240)
            {
                Decor(Chunk.Degradation >= 2 ? TEXT("Architecture/Columns/Column_Pipes") :
                    TEXT("Architecture/Columns/Column_MetalSupport"),
                    FVector(Wall.From + D * .18, Wall.Height * .5), FVector(35, 34, Wall.Height),
                    FMath::Atan2(D.Y, D.X));
            }
        }
    }
    for (const auto& Pair : ConcreteWalls)
    {
        const FConcreteWallMesh& Data = Pair.Value;
        auto* Mesh = NewObject<UProceduralMeshComponent>(this);
        Mesh->SetupAttachment(GetRootComponent());
        Mesh->SetCollisionProfileName(TEXT("NoCollision"));
        Mesh->SetCanEverAffectNavigation(false);
        Mesh->bUseAsOccluder = true;
        Mesh->CreateMeshSection_LinearColor(0, Data.Points, Data.Triangles, Data.Normals, Data.UVs, {}, Data.Tangents, false);
        Mesh->SetMaterial(0, Concrete);
        Mesh->RegisterComponent();
    }
    for (const auto& Batch : Batches)
    {
        Batch.Value->BuildTreeIfOutdated(true, true);
    }
    for (int32 Index = 0; Index < Layout.Connections.Num(); ++Index)
    {
        const FBreachConnection& Edge = Layout.Connections[Index];
        const FVector2D Half = Edge.Tangent * Edge.Size.X * .5;
        DoorMeshes.Add(Index, Beam(Edge.Opening-Half, Edge.Opening+Half, 0, Edge.Size.Y, 16, BreachBrand::Gunmetal * 5));
    }
}
