#pragma once

#include "BreachMapV2.h"

namespace BreachMapV2
{
    struct FRoomGeometry
    {
        FString Id;
        TArray<FVector2D> Outline;
    };

    struct FRoom
    {
        FString Id;
        FString Kit;
        FString Window;
        double MinArea = 0;
        double MinWidth = 0;
        TArray<double> Weights;
        TArray<FString> Preferred;
    };

    struct FCatalog
    {
        FString Hash;
        TArray<FIntPoint> Sizes;
        TArray<FProfile> Profiles;
        TArray<FRoomGeometry> Geometries;
        TArray<FRoom> Rooms;
        TArray<TArray<double>> Affinity;
        TArray<FString> Corridors;
    };

    const FCatalog* GetCatalog(FString& Error);

    // Shared polygon and gameplay assembly. Neither version depends on the other's planner.
    struct FLayoutPolygon
    {
        FBox2D Bounds = FBox2D(ForceInit);
        TArray<int32> Triangles;
        double Area = 0;
        double Clearance = 0;
        FVector2D Interior = FVector2D::ZeroVector;
    };
    bool DescribePolygon(const TArray<FVector2D>& Points, FLayoutPolygon& Shape, bool bFindInterior);
    bool IntersectsPolygon(const TArray<FVector2D>& A, const FLayoutPolygon& SA, const TArray<FVector2D>& B, const FLayoutPolygon& SB);
    bool AddPlannedDoor(FBreachMapDescriptor& Map, int32 Parent, int32 ParentEdge, int32 Child, int32 ChildEdge,
        int32 Minimum, uint64 Seed);
    void AddArchitecturalConnections(const FCatalog& Catalog, uint64 Seed, FBreachMapDescriptor& Map);
    bool FinishArchitecturalLayout(const FRequest& Request, const FCatalog& Catalog, FBreachMapDescriptor& Map, FString& Error);
}
