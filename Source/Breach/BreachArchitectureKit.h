#pragma once

#include "BreachMap.h"

namespace BreachOrbital { struct FOpening; }

namespace BreachArchitectureKit
{
    inline constexpr TCHAR Chamfer[] = TEXT("/Game/Breach/Environment/Architecture/Modular/SM_IndustrialChamfer");
    inline constexpr TCHAR Alloy[] = TEXT("/Game/Breach/Environment/Architecture/Modular/M_IndustrialAlloy.M_IndustrialAlloy");
    inline constexpr TCHAR Concrete[] = TEXT("/Game/Breach/Environment/Architecture/Modular/M_ArchitecturalConcrete.M_ArchitecturalConcrete");
    inline constexpr TCHAR GlassMaterial[] = TEXT("/Game/Breach/Environment/Architecture/Modular/M_ObservationGlass.M_ObservationGlass");
    inline constexpr TCHAR PaintMaterial[] = TEXT("/Game/Breach/Environment/Architecture/Modular/M_CirculationPaint.M_CirculationPaint");
    inline constexpr TCHAR Stone[] = TEXT("ArchitectureConcrete");
    inline constexpr TCHAR Glazing[] = TEXT("ArchitectureGlazing");
    inline constexpr TCHAR Lamp[] = TEXT("/Game/Breach/Environment/Architecture/Modular/M_SceneryIndicator.M_SceneryIndicator");
    inline constexpr TCHAR Lens[] = TEXT("ArchitectureIndicator");
    inline constexpr TCHAR FloorJoint[] = TEXT("ArchitectureFloorJoint");
    inline constexpr TCHAR SmallDetail[] = TEXT("ArchitectureSmallDetail");
    inline constexpr TCHAR Dust[] = TEXT("ArchitectureDust");
    inline constexpr TCHAR DustMaterial[] = TEXT("/Game/Breach/Environment/Architecture/Modular/M_SceneryDust.M_SceneryDust");

    using FPlace = TFunctionRef<bool(const FString&, const FVector&, const FVector&, double, FLinearColor)>;
    using FPlaceOriented = TFunctionRef<bool(const FString&, const FVector&, const FVector&, const FQuat&, const FLinearColor&)>;
    using FCollision = TFunctionRef<void(const FVector&, const FVector&, const FQuat&)>;
    inline constexpr double WallDepth = 80.;
    inline bool IsLaboratory(const FBreachChunk& Room) { return Room.Room == TEXT("S13"); }
    inline double LuminaireDrop(int32 Ceiling) { return FMath::Clamp((Ceiling-205.)*.43,28.,98.); }
    inline bool IsDimCorridorLight(const FBreachChunk& Room,int32 Fixture)
    {
        return !Room.Corridor.IsEmpty() && (Room.Id+Fixture)%3==1;
    }

    bool DressWall(const FBreachWallSpan& Wall,const FBreachChunk& Room,const FVector2D& Inward,
        int32 Profile,int32 Seed,bool bClaw,FPlace Place,FPlaceOriented Oriented);
    void DressHorizontal(const FBreachChunk& Room, int32 Ceiling, const TArray<FVector2D>& Fixtures,
        int32 Profile, int32 Seed, FPlace Place);
    void DressButtress(const FBreachWallSpan& Wall, const FVector2D& Inward, int32 Ceiling,
        double Along, bool bRender, FPlaceOriented Place, FCollision Collide);
    void DressGlazing(const FBreachWallSpan& Wall, FPlace Place);
    void DressOrbitalWindow(const FBreachWallSpan& Wall, const BreachOrbital::FOpening& Opening,
        FPlace Place, FPlaceOriented Oriented);
    void DressLaboratory(const FVector2D& Center, double Yaw, int32 Degradation, FPlace Place, FPlaceOriented Oriented);
    void DressDoor(const FBreachConnection& Door, int32 Id, int32 Seed, FPlace Place, FPlaceOriented Oriented);
}
