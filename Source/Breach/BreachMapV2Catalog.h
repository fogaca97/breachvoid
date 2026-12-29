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
}
