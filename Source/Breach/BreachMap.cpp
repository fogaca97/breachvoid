#include "BreachMap.h"

#include "JsonObjectConverter.h"
#include "Misc/SecureHash.h"

DEFINE_LOG_CATEGORY_STATIC(LogBreachMap, Log, All);

namespace
{
    constexpr int32 GeneratorVersion = 1;
    const FIntVector Directions[] = {{1, 0, 0}, {0, 1, 0}, {-1, 0, 0}, {0, -1, 0}};

    FIntVector RotateCell(FIntVector Cell, int32 Turns)
    {
        for (int32 Turn = 0; Turn < Turns; ++Turn)
        {
            Cell = FIntVector(-Cell.Y, Cell.X, Cell.Z);
        }
        return Cell;
    }

    FVector RotateOffset(const FVector& Offset, int32 Turns)
    {
        switch (Turns)
        {
            case 1: return FVector(-Offset.Y, Offset.X, Offset.Z);
            case 2: return FVector(-Offset.X, -Offset.Y, Offset.Z);
            case 3: return FVector(Offset.Y, -Offset.X, Offset.Z);
            default: return Offset;
        }
    }

    struct FCanonical
    {
        TArray<uint8> Bytes;

        void Int(uint32 Value)
        {
            for (int32 Shift = 0; Shift < 32; Shift += 8)
            {
                Bytes.Add(static_cast<uint8>(Value >> Shift));
            }
        }

        void String(const FString& Value)
        {
            const FTCHARToUTF8 Utf8(*Value);
            Int(Utf8.Length());
            Bytes.Append(reinterpret_cast<const uint8*>(Utf8.Get()), Utf8.Length());
        }

        void Number(double Value)
        {
            uint64 Bits;
            FMemory::Memcpy(&Bits, &Value, sizeof(Bits));
            Int(static_cast<uint32>(Bits));
            Int(static_cast<uint32>(Bits >> 32));
        }

        void Cell(const FIntVector& Value) { Int(Value.X); Int(Value.Y); Int(Value.Z); }
        void Point(const FVector2D& Value) { Number(Value.X); Number(Value.Y); }
        void Vector(const FVector& Value) { Number(Value.X); Number(Value.Y); Number(Value.Z); }
        FSHAHash Hash() const { return FSHA1::HashBuffer(Bytes.GetData(), Bytes.Num()); }
    };

    FString ComputeLayoutHash(const FBreachMapDescriptor& Map)
    {
        FCanonical Data;
        Data.Int(Map.GeneratorVersion); Data.Int(Map.CatalogVersion); Data.Int(Map.WorldSeed);
        Data.Int(Map.AttemptIndex); Data.Int(Map.ChunkSize); Data.Int(Map.FloorHeight); Data.String(Map.ConfigHash);
        Data.Int(Map.Chunks.Num());
        for (const FBreachChunk& Chunk : Map.Chunks)
        {
            Data.Int(Chunk.Id); Data.Cell(Chunk.Cell); Data.Int(Chunk.Zone);
            Data.String(Chunk.ModuleId.ToString()); Data.Int(Chunk.Rotation);
            if (Map.IsPolygonal())
            {
                Data.Int(Chunk.Outline.Num());
                for (const FVector2D& P : Chunk.Outline) { Data.Point(P); }
                Data.Point(Chunk.Interior); Data.Number(Chunk.Angle);
                Data.Int(Chunk.Wing); Data.Int(Chunk.Coverage); Data.Int(Chunk.Degradation);
                if (Map.GeneratorVersion >= 3) { Data.Int(Chunk.CeilingHeight); }
                Data.String(Chunk.Room); Data.String(Chunk.Corridor); Data.String(Chunk.Kit); Data.Int(Chunk.MaterialVariant);
                Data.Int(Chunk.bHasProp); Data.Point(Chunk.Prop);
            }
        }
        Data.Int(Map.Zones.Num());
        for (const FBreachZoneLayout& Zone : Map.Zones)
        {
            Data.Int(static_cast<uint32>(Zone.Type)); Data.Cell(Zone.Anchor);
            Data.String(Zone.ModuleId.ToString()); Data.Int(Zone.Rotation);
            Data.String(Zone.Presentation ? Zone.Presentation->GetPathName() : FString());
            Data.Int(Zone.Chunks.Num());
            for (int32 Id : Zone.Chunks) { Data.Int(Id); }
        }
        Data.Int(Map.Connections.Num());
        for (const FBreachConnection& Edge : Map.Connections)
        {
            Data.Int(Edge.A); Data.Int(Edge.B); Data.Int(static_cast<uint32>(Edge.Rule));
            Data.String(Edge.SocketA.ToString()); Data.String(Edge.SocketB.ToString());
            Data.Point(Edge.Offset); Data.Point(Edge.Size);
            if (Map.IsPolygonal()) { Data.Point(Edge.Opening); Data.Point(Edge.Tangent); }
        }
        Data.Int(Map.Markers.Num());
        for (const FBreachMapMarker& Marker : Map.Markers)
        {
            Data.Int(Marker.Zone); Data.Int(static_cast<uint32>(Marker.Role));
            Data.Vector(Marker.Position); Data.String(Marker.AgentTag.ToString());
            if (Map.GeneratorVersion >= 7) { Data.Int(static_cast<int32>(Marker.LootBox)); }
        }
        if (Map.IsPolygonal())
        {
            Data.String(Map.MasterSeed); Data.Int(Map.Profile); Data.Int(Map.SizeCategory); Data.Int(Map.RequestedSize);
            Data.Int(Map.MinChunks); Data.Int(Map.MaxChunks); Data.Int(Map.TargetChunks);
            Data.Int(Map.Overrides.Num());
            for (int32 Override : Map.Overrides) { Data.Int(Override); }
            Data.Int(Map.Parameters.Num());
            for (int32 Param : Map.Parameters) { Data.Int(Param); }
            if (Map.GeneratorVersion >= 8)
            {
                Data.Int(Map.Architecture); Data.Int(Map.RequestedArchitecture);
                Data.Int(Map.GenerationPreset); Data.Int(Map.InsertionRoll);
                Data.Int(Map.ArchitectureOverrides.Num());
                for (int32 Value : Map.ArchitectureOverrides) { Data.Int(Value); }
                Data.Int(Map.PlannedDoorMethods.Num());
                for (uint8 Method : Map.PlannedDoorMethods) { Data.Int(Method); }
                Data.Int(Map.PlannedCardsByDoor.Num());
                for (const FVector& Card : Map.PlannedCardsByDoor) { Data.Vector(Card); }
            }
            Data.Number(Map.AreaM2);
            Data.Int(Map.Wings.Num());
            for (const FBreachMapWing& Wing : Map.Wings)
            {
                Data.Point(Wing.Origin); Data.Number(Wing.Angle); Data.Int(Wing.StepCm);
                Data.Int(Wing.Chunks.Num());
                for (int32 Chunk : Wing.Chunks) { Data.Int(Chunk); }
            }
            Data.Int(Map.Walls.Num());
            for (const FBreachWallSpan& Wall : Map.Walls)
            {
                Data.Point(Wall.From); Data.Point(Wall.To); Data.Int(Wall.Bottom);
                Data.Int(Wall.Height); Data.Int(Wall.Chunk); Data.Int(Wall.bWindow);
            }
        }
        return Data.Hash().ToString();
    }

    void AddDefaultModules(TArray<const UBreachChunkModule*>& Catalog)
    {
        const TCHAR* Names[] = {TEXT("Start"), TEXT("Junction"), TEXT("Power"), TEXT("Hangar"),
            TEXT("Containment"), TEXT("Extraction"), TEXT("Annex")};
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(Names); ++Index)
        {
            UBreachChunkModule* Module = NewObject<UBreachChunkModule>();
            Module->Zone = static_cast<EBreachZone>(Index);
            Module->ModuleId = Names[Index];
            Module->Footprint.Add(FIntVector::ZeroValue);
            if (Module->Zone == EBreachZone::Hangar)
            {
                Module->Footprint.Append({FIntVector(1, 0, 0), FIntVector(0, 1, 0), FIntVector(1, 1, 0)});
            }
            Module->Rotations = {0};
            for (const FIntVector& Cell : Module->Footprint)
            {
                for (int32 Side = 0; Side < UE_ARRAY_COUNT(Directions); ++Side)
                {
                    if (!Module->Footprint.Contains(Cell + Directions[Side]))
                    {
                        FBreachSocket& Socket = Module->Sockets.AddDefaulted_GetRef();
                        Socket.Id = FName(*FString::Printf(TEXT("%d_%d_%d"), Cell.X, Cell.Y, Side));
                        Socket.Cell = Cell;
                        Socket.Direction = Directions[Side];
                    }
                }

                for (int32 Side = 0; Side < UE_ARRAY_COUNT(Directions); ++Side)
                {
                    FBreachModuleMarker& Marker = Module->Markers.AddDefaulted_GetRef();
                    Marker.Cell = Cell;
                    Marker.Role = Side % 2 == 0 ? EBreachMarker::Horde : EBreachMarker::Encounter;
                    Marker.Offset = FVector(Directions[Side]) * 320;
                    Marker.AgentTag = TEXT("Humanoid");
                }
            }

            FBreachModuleMarker& Center = Module->Markers.AddDefaulted_GetRef();
            if (Module->Zone == EBreachZone::Start)
            {
                Center.Role = EBreachMarker::PlayerStart;
            }
            else if (Module->Zone == EBreachZone::Power || Module->Zone == EBreachZone::Containment ||
                Module->Zone == EBreachZone::Extraction)
            {
                Center.Role = EBreachMarker::Objective;
            }
            else
            {
                Center.Role = EBreachMarker::Search;
            }
            Catalog.Add(Module);
        }
    }

    bool ValidateCatalog(const UBreachMapConfig& Config, const TArray<const UBreachChunkModule*>& Catalog, FString& Error)
    {
        TSet<FName> Ids;
        TSet<EBreachZone> Types;
        const auto Reject = [&Error](const TCHAR* Reason, FName Id = NAME_None)
        {
            Error = FString::Printf(TEXT("%s (%s)"), Reason, *Id.ToString());
            return false;
        };
        if (Config.ChunkSize < 800 || Config.ChunkSize > 10000 || Config.FloorHeight < 320 ||
            Config.FloorHeight > 2000 || Config.GridRadius.X < 1 || Config.GridRadius.Y < 1 ||
            Config.GridRadius.X > 20 || Config.GridRadius.Y > 20 || Config.MinZones < 6 ||
            Config.MaxZones < Config.MinZones || Config.MaxZones > 32 || Config.MaxAttempts < 1 ||
            Config.MaxAttempts > 128 || Config.PlacementBudget < 1 || Config.PlacementBudget > 10000)
        {
            return Reject(TEXT("Invalid map dimensions or generation limits"));
        }

        for (const UBreachChunkModule* Module : Catalog)
        {
            if (!IsValid(Module))
            {
                return Reject(TEXT("Null catalog entry"));
            }
            const FName Id = Module->ModuleId;
            if (Id.IsNone() || Ids.Contains(Id) || Module->Version < 1 || Module->Weight < 1 ||
                Module->Footprint.IsEmpty() || Module->Footprint.Num() > 16 ||
                !Module->Footprint.Contains(FIntVector::ZeroValue) || Module->Rotations.IsEmpty() ||
                (Module->Presentation && Module->Presentation->HasAnyClassFlags(CLASS_Abstract)))
            {
                return Reject(TEXT("Invalid or duplicate module"), Id);
            }
            Ids.Add(Id);
            Types.Add(Module->Zone);

            TSet<FIntVector> Cells;
            for (const FIntVector& Cell : Module->Footprint)
            {
                if (Cell.Z != 0 || Cell.X < -Config.GridRadius.X || Cell.X > Config.GridRadius.X ||
                    Cell.Y < -Config.GridRadius.Y || Cell.Y > Config.GridRadius.Y || Cells.Contains(Cell))
                {
                    return Reject(TEXT("Unsupported or overlapping footprint"), Id);
                }
                Cells.Add(Cell);
            }
            TArray<FIntVector> Reachable = {FIntVector::ZeroValue};
            for (int32 Index = 0; Index < Reachable.Num(); ++Index)
            {
                for (const FIntVector& Direction : Directions)
                {
                    const FIntVector Neighbor = Reachable[Index] + Direction;
                    if (Cells.Contains(Neighbor)) { Reachable.AddUnique(Neighbor); }
                }
            }
            if (Reachable.Num() != Cells.Num())
            {
                return Reject(TEXT("Disconnected footprint"), Id);
            }

            TSet<int32> Rotations;
            for (int32 Rotation : Module->Rotations)
            {
                if (Rotation < 0 || Rotation > 3 || Rotations.Contains(Rotation))
                {
                    return Reject(TEXT("Invalid or repeated rotation"), Id);
                }
                Rotations.Add(Rotation);
            }

            TSet<FName> SocketIds;
            TSet<FIntVector> SocketEdges;
            for (const FBreachSocket& Socket : Module->Sockets)
            {
                const bool bHorizontal = Socket.Direction.Z == 0 &&
                    FMath::Abs(Socket.Direction.X) + FMath::Abs(Socket.Direction.Y) == 1;
                const bool bVertical = Socket.Direction.X == 0 && Socket.Direction.Y == 0 &&
                    FMath::Abs(Socket.Direction.Z) == 1;
                const FIntVector EdgeKey = Socket.Cell * 2 + Socket.Direction;
                if (Socket.Id.IsNone() || Socket.Profile.IsNone() || SocketIds.Contains(Socket.Id) ||
                    SocketEdges.Contains(EdgeKey) || !Cells.Contains(Socket.Cell) ||
                    Cells.Contains(Socket.Cell + Socket.Direction) ||
                    (Socket.Type == EBreachSocketType::Vertical ? !bVertical : !bHorizontal) ||
                    Socket.Offset.ContainsNaN() || Socket.Size.ContainsNaN() ||
                    Socket.Size.X < 160 || Socket.Size.Y < 210 || Socket.Offset.Y != 0 ||
                    Socket.Offset.Y + Socket.Size.Y > Config.FloorHeight ||
                    FMath::Abs(Socket.Offset.X) + Socket.Size.X * 0.5 > Config.ChunkSize * 0.5 - 30)
                {
                    return Reject(TEXT("Invalid connector boundary, dimensions or profile"), Id);
                }
                SocketIds.Add(Socket.Id);
                SocketEdges.Add(EdgeKey);
            }

            for (const FBreachModuleMarker& Marker : Module->Markers)
            {
                if (!Cells.Contains(Marker.Cell) || Marker.Offset.ContainsNaN() ||
                    FMath::Abs(Marker.Offset.X) > Config.ChunkSize * 0.5 - 65 ||
                    FMath::Abs(Marker.Offset.Y) > Config.ChunkSize * 0.5 - 65 ||
                    Marker.Offset.Z < 0 || Marker.Offset.Z > Config.FloorHeight - 200)
                {
                    return Reject(TEXT("Marker outside playable footprint"), Id);
                }
            }
        }

        const int32 Last = Config.MaxZones > 6 ? 6 : 5;
        for (int32 Index = 0; Index <= Last; ++Index)
        {
            if (!Types.Contains(static_cast<EBreachZone>(Index)))
            {
                return Reject(TEXT("Catalog does not cover all required zone types"));
            }
        }
        return true;
    }

    FString ComputeConfigHash(const UBreachMapConfig& Config, const TArray<const UBreachChunkModule*>& Catalog)
    {
        FCanonical Data;
        Data.Int(Config.GridRadius.X); Data.Int(Config.GridRadius.Y);
        Data.Int(Config.MinZones); Data.Int(Config.MaxZones); Data.Int(Config.MaxAttempts);
        Data.Int(Config.PlacementBudget); Data.Int(Config.ChunkSize); Data.Int(Config.FloorHeight);
        for (const UBreachChunkModule* Module : Catalog)
        {
            Data.String(Module->ModuleId.ToString()); Data.Int(Module->Version);
            Data.Int(static_cast<uint32>(Module->Zone)); Data.Int(Module->Weight);
            Data.String(Module->Presentation ? Module->Presentation->GetPathName() : FString());
            Data.Int(Module->Footprint.Num());
            for (const FIntVector& Cell : Module->Footprint) { Data.Cell(Cell); }
            Data.Int(Module->Rotations.Num());
            for (int32 Rotation : Module->Rotations) { Data.Int(Rotation); }
            Data.Int(Module->Sockets.Num());
            for (const FBreachSocket& Socket : Module->Sockets)
            {
                Data.String(Socket.Id.ToString()); Data.Cell(Socket.Cell); Data.Cell(Socket.Direction);
                Data.Int(static_cast<uint32>(Socket.Type)); Data.String(Socket.Profile.ToString());
                Data.Point(Socket.Offset); Data.Point(Socket.Size);
            }
            Data.Int(Module->Markers.Num());
            for (const FBreachModuleMarker& Marker : Module->Markers)
            {
                Data.Cell(Marker.Cell); Data.Vector(Marker.Offset);
                Data.Int(static_cast<uint32>(Marker.Role)); Data.String(Marker.AgentTag.ToString());
            }
        }
        return Data.Hash().ToString();
    }

    struct FPlacedModule
    {
        const UBreachChunkModule* Module = nullptr;
        FIntVector Anchor = FIntVector::ZeroValue;
        int32 Rotation = 0;
        int32 Parent = INDEX_NONE;
        FBreachSocket ParentSocket;
        FBreachSocket ChildSocket;

        FIntVector Cell(const FBreachSocket& Socket) const { return Anchor + RotateCell(Socket.Cell, Rotation); }
        FIntVector Direction(const FBreachSocket& Socket) const { return RotateCell(Socket.Direction, Rotation); }
    };

    bool Compatible(const FBreachSocket& A, const FBreachSocket& B)
    {
        return A.Type == EBreachSocketType::Horizontal && B.Type == A.Type && A.Profile == B.Profile &&
            A.Size == B.Size && A.Offset.X == -B.Offset.X && A.Offset.Y == B.Offset.Y;
    }

    struct FZoneRequest
    {
        EBreachZone Type;
        int32 Parent;
        int32 Tier;
    };

    struct FPlacementCandidate
    {
        FPlacedModule Placement;
        double Rank;
        int32 Order;
    };

    struct FPlacementSearch
    {
        const UBreachMapConfig& Config;
        const TArray<const UBreachChunkModule*>& Catalog;
        const TArray<FZoneRequest>& Requests;
        FRandomStream& Random;
        int32 Budget;
        TSet<FIntVector> Occupied;
        TArray<FPlacedModule> Placed;

        void AddCandidate(const FPlacedModule& Placement, double Weight, TArray<FPlacementCandidate>& Candidates)
        {
            for (const FIntVector& Local : Placement.Module->Footprint)
            {
                const FIntVector Cell = Placement.Anchor + RotateCell(Local, Placement.Rotation);
                if (FMath::Abs(Cell.X) > Config.GridRadius.X || FMath::Abs(Cell.Y) > Config.GridRadius.Y ||
                    Occupied.Contains(Cell))
                {
                    return;
                }
            }
            const double Rank = -FMath::Loge(FMath::Max(1.e-8, static_cast<double>(Random.FRand()))) / Weight;
            Candidates.Add({Placement, Rank, Candidates.Num()});
        }

        bool Place(int32 Index)
        {
            if (Index == Requests.Num()) { return true; }
            if (Budget <= 0) { return false; }

            const FZoneRequest& Request = Requests[Index];
            TArray<FPlacementCandidate> Candidates;
            for (const UBreachChunkModule* Module : Catalog)
            {
                if (Module->Zone != Request.Type) { continue; }
                const double Weight = static_cast<double>(Module->Weight) / Module->Rotations.Num();
                for (int32 Rotation : Module->Rotations)
                {
                    FPlacedModule Placement;
                    Placement.Module = Module;
                    Placement.Rotation = Rotation;
                    Placement.Parent = Request.Parent;
                    if (Request.Parent == INDEX_NONE)
                    {
                        AddCandidate(Placement, Weight, Candidates);
                        continue;
                    }
                    const FPlacedModule& Parent = Placed[Request.Parent];
                    for (const FBreachSocket& A : Parent.Module->Sockets)
                    {
                        for (const FBreachSocket& B : Module->Sockets)
                        {
                            if (Compatible(A, B) && Parent.Direction(A) == Placement.Direction(B) * -1)
                            {
                                Placement.Anchor = Parent.Cell(A) + Parent.Direction(A) - RotateCell(B.Cell, Rotation);
                                Placement.ParentSocket = A;
                                Placement.ChildSocket = B;
                                AddCandidate(Placement, Weight, Candidates);
                            }
                        }
                    }
                }
            }
            Candidates.Sort([](const FPlacementCandidate& A, const FPlacementCandidate& B)
            {
                return A.Rank == B.Rank ? A.Order < B.Order : A.Rank < B.Rank;
            });

            for (const FPlacementCandidate& Candidate : Candidates)
            {
                if (Budget-- <= 0) { break; }
                const FPlacedModule& Placement = Candidate.Placement;
                Placed.Add(Placement);
                for (const FIntVector& Cell : Placement.Module->Footprint)
                {
                    Occupied.Add(Placement.Anchor + RotateCell(Cell, Placement.Rotation));
                }
                if (Place(Index + 1)) { return true; }
                Placed.Pop();
                for (const FIntVector& Cell : Placement.Module->Footprint)
                {
                    Occupied.Remove(Placement.Anchor + RotateCell(Cell, Placement.Rotation));
                }
            }
            return false;
        }
    };

    void Describe(const TArray<FPlacedModule>& Placed, const TArray<FZoneRequest>& Requests,
        FRandomStream& Random, FBreachMapDescriptor& Map)
    {
        TMap<FIntVector, int32> Ids;
        for (const FPlacedModule& Placement : Placed)
        {
            const int32 ZoneId = Map.Zones.Num();
            FBreachZoneLayout& Zone = Map.Zones.AddDefaulted_GetRef();
            Zone.Type = Placement.Module->Zone;
            Zone.ModuleId = Placement.Module->ModuleId;
            Zone.Anchor = Placement.Anchor;
            Zone.Rotation = Placement.Rotation;
            Zone.Presentation = Placement.Module->Presentation;
            for (const FIntVector& Local : Placement.Module->Footprint)
            {
                const int32 Id = Map.Chunks.Num();
                const FIntVector Cell = Placement.Anchor + RotateCell(Local, Placement.Rotation);
                Zone.Chunks.Add(Id);
                FBreachChunk& Chunk = Map.Chunks.AddDefaulted_GetRef();
                Chunk.Cell = Cell;
                Chunk.Zone = ZoneId;
                Chunk.Id = Id;
                Chunk.ModuleId = Zone.ModuleId;
                Chunk.Rotation = Zone.Rotation;
                Ids.Add(Cell, Id);
            }
            for (const FBreachModuleMarker& Slot : Placement.Module->Markers)
            {
                FBreachMapMarker& Marker = Map.Markers.AddDefaulted_GetRef();
                Marker.Zone = ZoneId;
                Marker.Role = Slot.Role;
                Marker.Position = Map.CellCenter(Placement.Anchor + RotateCell(Slot.Cell, Placement.Rotation))
                    + RotateOffset(Slot.Offset, Placement.Rotation);
                Marker.AgentTag = Slot.AgentTag;
            }
        }

        for (const FBreachChunk& Chunk : Map.Chunks)
        {
            for (const FIntVector& Direction : Directions)
            {
                const int32* Neighbor = Ids.Find(Chunk.Cell + Direction);
                if (Neighbor && *Neighbor > Chunk.Id && Map.Chunks[*Neighbor].Zone == Chunk.Zone)
                {
                    FBreachConnection& Edge = Map.Connections.AddDefaulted_GetRef();
                    Edge.A = Chunk.Id;
                    Edge.B = *Neighbor;
                }
            }
        }

        const auto AddDoor = [&Map, &Ids](const FPlacedModule& A, const FBreachSocket& SocketA,
            const FPlacedModule& B, const FBreachSocket& SocketB, EBreachAccess Rule)
        {
            FBreachConnection& Door = Map.Connections.AddDefaulted_GetRef();
            Door.A = Ids.FindChecked(A.Cell(SocketA));
            Door.B = Ids.FindChecked(B.Cell(SocketB));
            Door.Rule = Rule;
            Door.SocketA = SocketA.Id;
            Door.SocketB = SocketB.Id;
            Door.Offset = SocketA.Offset;
            Door.Size = SocketA.Size;
        };

        for (int32 Zone = 1; Zone < Placed.Num(); ++Zone)
        {
            const FPlacedModule& Child = Placed[Zone];
            EBreachAccess Rule = EBreachAccess::Free;
            if (Requests[Zone].Tier > Requests[Child.Parent].Tier)
            {
                Rule = Requests[Zone].Tier == 1 ? EBreachAccess::Power : EBreachAccess::Containment;
            }
            AddDoor(Placed[Child.Parent], Child.ParentSocket, Child, Child.ChildSocket, Rule);
        }

        TArray<FBreachConnection> Alternatives;
        for (int32 A = 1; A < Placed.Num(); ++A)
        {
            for (int32 B = A + 1; B < Placed.Num(); ++B)
            {
                if (Requests[A].Tier != Requests[B].Tier || Placed[B].Parent == A) { continue; }
                for (const FBreachSocket& SA : Placed[A].Module->Sockets)
                {
                    for (const FBreachSocket& SB : Placed[B].Module->Sockets)
                    {
                        if (Compatible(SA, SB) && Placed[A].Direction(SA) == Placed[B].Direction(SB) * -1 &&
                            Placed[A].Cell(SA) + Placed[A].Direction(SA) == Placed[B].Cell(SB))
                        {
                            AddDoor(Placed[A], SA, Placed[B], SB, EBreachAccess::Free);
                            Alternatives.Add(Map.Connections.Pop());
                        }
                    }
                }
            }
        }
        if (!Alternatives.IsEmpty())
        {
            Map.Connections.Add(Alternatives[Random.RandRange(0, Alternatives.Num() - 1)]);
        }
    }
}

FVector FBreachMapDescriptor::CellCenter(const FIntVector& Cell) const
{
    return FVector(static_cast<double>(Cell.X) * ChunkSize, static_cast<double>(Cell.Y) * ChunkSize,
        static_cast<double>(Cell.Z) * FloorHeight);
}

FVector FBreachMapDescriptor::ChunkCenter(int32 Id) const
{
    const FBreachChunk& Chunk = Chunks[Id];
    return IsPolygonal() ? FVector(Chunk.Interior, 0) : CellCenter(Chunk.Cell);
}

FString FBreachMapDescriptor::ToJson(bool bIncludeHash) const
{
    FBreachMapDescriptor Copy = *this;
    if (!bIncludeHash) { Copy.LayoutHash.Reset(); }
    FString Result;
    FJsonObjectConverter::UStructToJsonObjectString(Copy, Result);
    return Result;
}

int32 BreachMap::DeriveSeed(int32 Root, const ANSICHAR* Domain, int32 Key)
{
    FCanonical Data;
    Data.Int(Root);
    Data.String(ANSI_TO_TCHAR(Domain));
    Data.Int(GeneratorVersion);
    Data.Int(Key);
    const FSHAHash Hash = Data.Hash();
    const uint32 Bits = static_cast<uint32>(Hash.Hash[0]) | (static_cast<uint32>(Hash.Hash[1]) << 8)
        | (static_cast<uint32>(Hash.Hash[2]) << 16) | (static_cast<uint32>(Hash.Hash[3]) << 24);
    int32 Seed;
    FMemory::Memcpy(&Seed, &Bits, sizeof(Seed));
    return Seed;
}

int32 BreachMap::NewSeed()
{
    const FGuid Entropy = FGuid::NewGuid();
    return DeriveSeed(static_cast<int32>(Entropy.A ^ Entropy.B), "SessionEntropy",
        static_cast<int32>(Entropy.C ^ Entropy.D));
}

bool BreachMap::Generate(const UBreachMapConfig& Config, int32 WorldSeed, FBreachMapDescriptor& Out, FString& Error)
{
    Out = FBreachMapDescriptor();
    TArray<const UBreachChunkModule*> Catalog;
    for (const UBreachChunkModule* Module : Config.Modules) { Catalog.Add(Module); }
    if (Catalog.IsEmpty()) { AddDefaultModules(Catalog); }
    if (!ValidateCatalog(Config, Catalog, Error)) { return false; }
    Catalog.Sort([](const UBreachChunkModule& A, const UBreachChunkModule& B)
    {
        return A.ModuleId.LexicalLess(B.ModuleId);
    });

    const FString ConfigHash = ComputeConfigHash(Config, Catalog);
    for (int32 Attempt = 0; Attempt < Config.MaxAttempts; ++Attempt)
    {
        FRandomStream Random(DeriveSeed(WorldSeed, "Layout", Attempt));
        TArray<FZoneRequest> Requests = {
            {EBreachZone::Start, INDEX_NONE, 0}, {EBreachZone::Junction, 0, 0}, {EBreachZone::Power, 1, 0},
            {EBreachZone::Hangar, 1, 0}, {EBreachZone::Containment, 3, 1}, {EBreachZone::Extraction, 4, 2}
        };
        const int32 ZoneCount = Random.RandRange(Config.MinZones, Config.MaxZones);
        while (Requests.Num() < ZoneCount)
        {
            Requests.Add({EBreachZone::Annex, Random.RandRange(1, 3), 0});
        }

        FPlacementSearch Search{Config, Catalog, Requests, Random, Config.PlacementBudget, {}, {}};
        if (Search.Place(0))
        {
            FBreachMapDescriptor Map;
            Map.GeneratorVersion = GeneratorVersion;
            Map.CatalogVersion = Config.CatalogVersion;
            Map.WorldSeed = WorldSeed;
            Map.AttemptIndex = Attempt;
            Map.ChunkSize = Config.ChunkSize;
            Map.FloorHeight = Config.FloorHeight;
            Map.ConfigHash = ConfigHash;
            Describe(Search.Placed, Requests, Random, Map);
            if (Validate(Map, Error))
            {
                Map.LayoutHash = ComputeLayoutHash(Map);
                Out = MoveTemp(Map);
                return true;
            }
        }
        else
        {
            Error = TEXT("No compatible placement within the search budget");
        }
        UE_LOG(LogBreachMap, Warning, TEXT("WorldSeed=%d Generator=%d Catalog=%d Attempt=%d: %s"),
            WorldSeed, GeneratorVersion, Config.CatalogVersion, Attempt, *Error);
    }
    return false;
}

bool BreachMap::Validate(const FBreachMapDescriptor& Map, FString& Error)
{
    const auto Require = [&Error](bool bValid, const TCHAR* Reason)
    {
        if (!bValid) { Error = Reason; }
        return bValid;
    };
    if (!Require(!Map.Zones.IsEmpty() && Map.Zones[0].Type == EBreachZone::Start, TEXT("Missing start zone")))
    {
        return false;
    }

    TSet<FIntVector> Occupied;
    TArray<int32> Ownership;
    Ownership.Init(INDEX_NONE, Map.Chunks.Num());
    for (int32 Zone = 0; Zone < Map.Zones.Num(); ++Zone)
    {
        if (!Require(!Map.Zones[Zone].Chunks.IsEmpty(), TEXT("Empty zone"))) { return false; }
        for (int32 Index : Map.Zones[Zone].Chunks)
        {
            if (!Require(Map.Chunks.IsValidIndex(Index) && Ownership[Index] == INDEX_NONE &&
                Map.Chunks[Index].Zone == Zone, TEXT("Invalid chunk ownership"))) { return false; }
            Ownership[Index] = Zone;
        }
    }
    for (int32 Id = 0; Id < Map.Chunks.Num(); ++Id)
    {
        const FBreachChunk& Chunk = Map.Chunks[Id];
        if (!Require(Chunk.Id == Id && Ownership[Id] != INDEX_NONE && Chunk.Cell.Z == 0 &&
            !Occupied.Contains(Chunk.Cell), TEXT("Duplicate or invalid cell"))) { return false; }
        Occupied.Add(Chunk.Cell);
    }

    TSet<FIntPoint> Edges;
    for (const FBreachConnection& Edge : Map.Connections)
    {
        if (!Require(Map.Chunks.IsValidIndex(Edge.A) && Map.Chunks.IsValidIndex(Edge.B),
            TEXT("Missing connection endpoint"))) { return false; }
        const FIntVector Delta = Map.Chunks[Edge.A].Cell - Map.Chunks[Edge.B].Cell;
        const FIntPoint Key(FMath::Min(Edge.A, Edge.B), FMath::Max(Edge.A, Edge.B));
        const bool bDoor = Ownership[Edge.A] != Ownership[Edge.B];
        if (!Require(FMath::Abs(Delta.X) + FMath::Abs(Delta.Y) == 1 && !Edges.Contains(Key) &&
            (!bDoor || (!Edge.SocketA.IsNone() && !Edge.SocketB.IsNone() &&
                Edge.Size.X >= 160 && Edge.Size.Y >= 210)), TEXT("Invalid or duplicate connection")))
        {
            return false;
        }
        Edges.Add(Key);
    }

    const auto HasMarker = [&Map](int32 Zone, EBreachMarker Role)
    {
        return Map.Markers.ContainsByPredicate([Zone, Role](const FBreachMapMarker& Marker)
        {
            return Marker.Zone == Zone && Marker.Role == Role;
        });
    };
    if (!Require(HasMarker(0, EBreachMarker::PlayerStart) && HasMarker(0, EBreachMarker::Horde),
        TEXT("Missing start or initial horde marker"))) { return false; }

    TArray<int32> PowerZones, ContainmentZones, ExtractionZones;
    for (int32 Zone = 0; Zone < Map.Zones.Num(); ++Zone)
    {
        const FBreachZoneLayout& Layout = Map.Zones[Zone];
        TArray<int32> Reachable = {Layout.Chunks[0]};
        for (int32 Index = 0; Index < Reachable.Num(); ++Index)
        {
            for (const FBreachConnection& Edge : Map.Connections)
            {
                const int32 Neighbor = Edge.A == Reachable[Index] ? Edge.B :
                    (Edge.B == Reachable[Index] ? Edge.A : INDEX_NONE);
                if (Neighbor != INDEX_NONE && Ownership[Neighbor] == Zone) { Reachable.AddUnique(Neighbor); }
            }
        }
        if (!Require(Reachable.Num() == Layout.Chunks.Num(), TEXT("Disconnected zone"))) { return false; }
        // A zone without encounter slots resolves an empty encounter.
        if (HasMarker(Zone, EBreachMarker::Objective))
        {
            switch (Layout.Type)
            {
                case EBreachZone::Power: PowerZones.Add(Zone); break;
                case EBreachZone::Containment: ContainmentZones.Add(Zone); break;
                case EBreachZone::Extraction: ExtractionZones.Add(Zone); break;
                default: break;
            }
        }
    }

    const auto ReachZones = [&Map, &Ownership](EBreachAccess Access)
    {
        TArray<int32> Reachable = {0};
        for (int32 Index = 0; Index < Reachable.Num(); ++Index)
        {
            for (const FBreachConnection& Edge : Map.Connections)
            {
                if (Edge.Rule > Access) { continue; }
                if (Ownership[Edge.A] == Reachable[Index]) { Reachable.AddUnique(Ownership[Edge.B]); }
                if (Ownership[Edge.B] == Reachable[Index]) { Reachable.AddUnique(Ownership[Edge.A]); }
            }
        }
        return Reachable;
    };
    const TArray<int32> Initially = ReachZones(EBreachAccess::Free);
    const TArray<int32> Powered = ReachZones(EBreachAccess::Power);
    const TArray<int32> All = ReachZones(EBreachAccess::Containment);
    const auto AnyReachable = [](const TArray<int32>& Slots, const TArray<int32>& Reachable)
    {
        return Slots.ContainsByPredicate([&Reachable](int32 Zone) { return Reachable.Contains(Zone); });
    };
    return Require(All.Num() == Map.Zones.Num() && AnyReachable(PowerZones, Initially) &&
        AnyReachable(ContainmentZones, Powered) && !AnyReachable(ContainmentZones, Initially) &&
        AnyReachable(ExtractionZones, All) && !AnyReachable(ExtractionZones, Powered),
        TEXT("Mission progression is unreachable or can bypass a prerequisite"));
}

bool BreachMap::MatchesHash(const FBreachMapDescriptor& Map)
{
    return Map.LayoutHash == ComputeLayoutHash(Map);
}

FString BreachMap::HashLayout(const FBreachMapDescriptor& Map)
{
    return ComputeLayoutHash(Map);
}
