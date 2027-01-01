#pragma once

#include "BreachArchitectureKit.h"

namespace BreachRoomFurnishing
{
    inline int32 VariantCount(int32 Room) { return Room==12 ? 7 : Room==19 ? 5 : 3; }
    enum class EForm : uint8
    {
        Workstation, Lab, Bed, Rack, Pallet, Machine, Console, Decon, Table, Galley, Locker, Bench,
        Briefing, Containment, Morgue, Reception, Booth, Wash, Bunk, Lounge, Cafeteria, Surgery,
        PowerTrain, CoolingTrain, PumpTrain, AssemblyLine, CargoVehicle, Market, Vacant, SampleVault
    };
    struct FRoomFurniture
    {
        EForm Main;
        EForm Secondary;
        bool bIsland;
    };
    struct FImportedPiece
    {
        const TCHAR* Mesh;
        FVector Position;
        FVector Size;
        double YawDegrees=0.;
        bool bSolid=true;
    };
    TConstArrayView<FImportedPiece> ImportedSet(int32 Room,EForm Form,bool bIsland);
    FRoomFurniture ForRoom(int32 Room, int32 Variant);
    FVector Footprint(EForm Kind);
    void Place(EForm Kind, int32 Room, const FVector2D& Center, double Yaw, int32 Degradation, int32 Seed,
        BreachArchitectureKit::FPlace Draw, BreachArchitectureKit::FPlaceOriented Oriented);
}
