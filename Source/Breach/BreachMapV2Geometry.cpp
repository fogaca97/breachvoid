#include "BreachMapV2Catalog.h"
#include "BreachSurvival.h"
#include "Algo/Reverse.h"

namespace BreachMapV2
{
namespace
{
    TArray<FVector2D> CorridorOutline(int32 Variant, double Width, double Run)
    {
        const double H = Width * .5;
        if (Variant == 2)
        {
            return {{-Run,-H},{Run,-H},{Run,H},{H,H},{H,Run},{-H,Run},{-H,H},{-Run,H}};
        }
        if (Variant == 3)
        {
            return {{-H,-Run},{H,-Run},{H,-H},{Run,-H},{Run,H},{H,H},{H,Run},{-H,Run},
                {-H,H},{-Run,H},{-Run,-H},{-H,-H}};
        }
        TArray<FVector2D> Line;
        switch (Variant)
        {
        case 1: Line = {{0,0},{Run,0},{Run,Run}}; break;
        case 4: Line = {{0,0},{Run,Run}}; break;
        case 5: Line = {{0,0},{Run,0},{Run,Run},{2*Run,Run}}; break;
        case 6: Line = {{0,0},{Run,0},{Run,Run},{0,Run}}; break;
        case 7: Line = {{0,0},{Run,0},{1.55*Run,.15*Run},{1.95*Run,.55*Run},{2.1*Run,1.1*Run}}; break;
        default: Line = {{0,0},{Run*1.8,0}}; break;
        }
        TArray<FVector2D> Right, Left;
        for (int32 I = 0; I < Line.Num(); ++I)
        {
            const int32 Previous = FMath::Max(0, I-1);
            const int32 Next = FMath::Min(I+1, Line.Num()-1);
            const FVector2D Before = (Line[Previous+1]-Line[Previous]).GetSafeNormal();
            const FVector2D After = (Line[Next]-Line[Next-1]).GetSafeNormal();
            const FVector2D Normal(-Before.Y-After.Y, Before.X+After.X);
            const FVector2D Offset = Normal * (H / (1 + FVector2D::DotProduct(Before, After)));
            Right.Add(Line[I]-Offset);
            Left.Add(Line[I]+Offset);
        }
        for (int32 I = Left.Num()-1; I >= 0; --I) { Right.Add(Left[I]); }
        return Right;
    }

    constexpr double Tolerance = 0.20; // cm, larger than the 0.01 cm coordinate quantum
    constexpr double AccessWidth = 140;
    constexpr double SharedMinimum = AccessWidth + 60;
    constexpr int32 Generator = 7;
    constexpr int32 StandardCeiling = 400;
    constexpr int32 TallCeiling = 640;

    class FPcg
    {
    public:
        FPcg(uint64 Seed, const ANSICHAR* Domain, int32 Attempt = 0)
        {
            uint64 Key = 14695981039346656037ull;
            for (const ANSICHAR* C = Domain; *C; ++C) { Key = (Key ^ uint8(*C)) * 1099511628211ull; }
            Stream = ((Key ^ (uint64(Attempt) << 32) ^ Generator) << 1) | 1;
            Next(); State += Seed ^ Key; Next();
        }

        uint32 Next()
        {
            const uint64 Old = State;
            State = Old * 6364136223846793005ull + Stream;
            const uint32 Value = static_cast<uint32>(((Old >> 18) ^ Old) >> 27);
            const uint32 Rot = uint32(Old >> 59);
            return (Value >> Rot) | (Value << ((0u - Rot) & 31));
        }

        double Unit() { return Next() / 4294967296.0; }
        bool Percent(int32 Pct) { return Unit() * 100 < Pct; }
        int32 Index(int32 Count)
        {
            const uint32 Bound = static_cast<uint32>(Count);
            const uint32 Cut = (0u - Bound) % Bound;
            uint32 Value;
            do { Value = Next(); } while (Value < Cut);
            return Value % Bound;
        }
        double Between(double Low, double High) { return Low + (High - Low) * Unit(); }

    private:
        uint64 State = 0;
        uint64 Stream = 1;
    };

    FVector2D Quantize(const FVector2D& P)
    {
        return FVector2D(FMath::RoundToInt64(P.X * 100) / 100.0, FMath::RoundToInt64(P.Y * 100) / 100.0);
    }

    double Cross(const FVector2D& A, const FVector2D& B) { return A.X * B.Y - A.Y * B.X; }
    double Turn(const FVector2D& A, const FVector2D& B, const FVector2D& C) { return Cross(B - A, C - A); }
    bool InTriangle(const FVector2D& P, const FVector2D& A, const FVector2D& B, const FVector2D& C)
    {
        return Turn(A, B, P) >= 0 && Turn(B, C, P) >= 0 && Turn(C, A, P) >= 0;
    }

    using FFootprint = FLayoutPolygon;

    double ClearDistance(const TArray<FVector2D>& Points, const FVector2D& P)
    {
        double Closest = TNumericLimits<double>::Max();
        for (int32 I = 0; I < Points.Num(); ++I)
        {
            const FVector2D A = Points[I];
            const FVector2D D = Points[(I + 1) % Points.Num()] - A;
            const double T = FMath::Clamp(FVector2D::DotProduct(P - A, D) / D.SizeSquared(), 0.0, 1.0);
            Closest = FMath::Min(Closest, (P - A - D * T).SizeSquared());
        }
        return FMath::Sqrt(Closest);
    }

    bool Contains(const TArray<FVector2D>& P, const TArray<int32>& Triangles, const FVector2D& Point)
    {
        for (int32 I = 0; I < Triangles.Num(); I += 3)
        {
            if (InTriangle(Point, P[Triangles[I]], P[Triangles[I+1]], P[Triangles[I+2]])) { return true; }
        }
        return false;
    }

    bool DescribeFootprint(const TArray<FVector2D>& Points, FFootprint& Shape, bool bFindInterior)
    {
        if (!Triangulate(Points, Shape.Triangles)) { return false; }
        for (const FVector2D& P : Points) { Shape.Bounds += P; }
        for (int32 I = 0; I < Shape.Triangles.Num(); I += 3)
        {
            Shape.Area += Turn(Points[Shape.Triangles[I]], Points[Shape.Triangles[I+1]], Points[Shape.Triangles[I+2]]) / 2;
        }
        if (!bFindInterior) { return true; }
        for (int32 Y = 1; Y < 12; ++Y)
        {
            for (int32 X = 1; X < 12; ++X)
            {
                const FVector2D P = Shape.Bounds.Min + Shape.Bounds.GetSize() * FVector2D(X / 12.0, Y / 12.0);
                if (!Contains(Points, Shape.Triangles, P)) { continue; }
                const double Distance = ClearDistance(Points, P);
                if (Distance > Shape.Clearance) { Shape.Clearance = Distance; Shape.Interior = Quantize(P); }
            }
        }
        return Shape.Clearance >= 100;
    }

    bool TrianglesOverlap(const FVector2D (&A)[3], const FVector2D (&B)[3])
    {
        const auto Separated = [&A, &B](const FVector2D (&Base)[3])
        {
            for (int32 I = 0; I < 3; ++I)
            {
                const FVector2D Edge = (Base[(I+1)%3] - Base[I]).GetSafeNormal();
                const FVector2D Axis(-Edge.Y, Edge.X);
                double AMin = FVector2D::DotProduct(A[0], Axis), AMax = AMin;
                double BMin = FVector2D::DotProduct(B[0], Axis), BMax = BMin;
                for (int32 J = 1; J < 3; ++J)
                {
                    const double VA = FVector2D::DotProduct(A[J], Axis), VB = FVector2D::DotProduct(B[J], Axis);
                    AMin = FMath::Min(AMin, VA); AMax = FMath::Max(AMax, VA);
                    BMin = FMath::Min(BMin, VB); BMax = FMath::Max(BMax, VB);
                }
                if (FMath::Min(AMax, BMax) - FMath::Max(AMin, BMin) <= Tolerance) { return true; }
            }
            return false;
        };
        return !Separated(A) && !Separated(B);
    }

    bool Overlap(const TArray<FVector2D>& A, const FFootprint& SA, const TArray<FVector2D>& B, const FFootprint& SB)
    {
        if (!SA.Bounds.Intersect(SB.Bounds)) { return false; }
        for (int32 I = 0; I < SA.Triangles.Num(); I += 3)
        {
            const FVector2D TA[] = {A[SA.Triangles[I]], A[SA.Triangles[I+1]], A[SA.Triangles[I+2]]};
            for (int32 J = 0; J < SB.Triangles.Num(); J += 3)
            {
                const FVector2D TB[] = {B[SB.Triangles[J]], B[SB.Triangles[J+1]], B[SB.Triangles[J+2]]};
                if (TrianglesOverlap(TA, TB)) { return true; }
            }
        }
        return false;
    }

    struct FShared
    {
        int32 EdgeA = 0;
        int32 EdgeB = 0;
        double Low = 0;
        double High = 0;
    };

    bool SharedEdge(const TArray<FVector2D>& A, int32 I, const TArray<FVector2D>& B, int32 J, FShared& Out)
    {
        const FVector2D Origin = A[I];
        const FVector2D D = A[(I+1)%A.Num()] - Origin;
        const double Length = D.Size();
        const FVector2D T = D / Length;
        const FVector2D X = B[J] - Origin, Y = B[(J+1)%B.Num()] - Origin;
        if (FMath::Abs(Cross(T, X)) > Tolerance || FMath::Abs(Cross(T, Y)) > Tolerance) { return false; }
        const double U = FVector2D::DotProduct(T, X), V = FVector2D::DotProduct(T, Y);
        if (U <= V) { return false; }
        Out = {I, J, FMath::Max(0.0, V), FMath::Min(Length, U)};
        return Out.High - Out.Low > Tolerance;
    }

    void AddConnection(FBreachMapDescriptor& Map, int32 A, int32 B, const FShared& Shared, FPcg& Openings)
    {
        const auto& Outline = Map.Chunks[A].Outline;
        const FVector2D Origin = Outline[Shared.EdgeA];
        const FVector2D Axis = (Outline[(Shared.EdgeA+1)%Outline.Num()] - Origin).GetSafeNormal();
        const double Width = Shared.High - Shared.Low >= 400 ? 320 : AccessWidth;
        const double Mid = Openings.Between(Shared.Low + Width/2 + 25, Shared.High - Width/2 - 25);
        FBreachConnection& Connection = Map.Connections.AddDefaulted_GetRef();
        Connection.A = A; Connection.B = B;
        Connection.SocketA = FName(*FString::FromInt(Shared.EdgeA));
        Connection.SocketB = FName(*FString::FromInt(Shared.EdgeB));
        Connection.Opening = Quantize(Origin + Axis * Mid);
        Connection.Tangent = Axis;
        Connection.Size = FVector2D(Width, 240);
    }

    int32 PickParent(const FBreachMapDescriptor& Map, const TArray<int32>& Pool, FPcg& Random)
    {
        FVector2D Center = FVector2D::ZeroVector;
        for (int32 Id : Pool) { Center += Map.Chunks[Id].Interior; }
        Center /= Pool.Num();
        double Radius = 0;
        for (int32 Id : Pool) { Radius += FVector2D::Distance(Center, Map.Chunks[Id].Interior); }
        Radius = FMath::Max(100.0, Radius / Pool.Num());
        TArray<double, TInlineAllocator<65>> Weights;
        double Total = 0;
        for (int32 Id : Pool)
        {
            const double Weight = FMath::Exp(-3.0 * Map.Parameters[Compactness] / 100.0 *
                FVector2D::Distance(Center, Map.Chunks[Id].Interior) / Radius);
            Weights.Add(Weight); Total += Weight;
        }
        double Pick = Random.Unit() * Total;
        for (int32 I = 0; I < Pool.Num(); ++I)
        {
            if ((Pick -= Weights[I]) <= 0) { return Pool[I]; }
        }
        return Pool.Last();
    }

    bool Grow(const FCatalog& Catalog, FBreachMapDescriptor& Map, FPcg& Random, FPcg& WingRandom, FPcg& Openings,
        FString& Error, const TAtomic<bool>* Cancel)
    {
        const FIntPoint WingBounds[] = {{1,1},{1,2},{2,4},{3,5},{4,7}};
        const FIntPoint Range = WingBounds[Map.SizeCategory];
        const int32 WingCount = Range.X + WingRandom.Index(Range.Y - Range.X + 1);
        TArray<FFootprint> Shapes;
        TArray<int32> All;
        for (int32 WingIndex = 0; WingIndex < WingCount; ++WingIndex)
        {
            FBreachMapWing& Wing = Map.Wings.AddDefaulted_GetRef();
            const int32 Budget = Map.TargetChunks / WingCount + (WingIndex < Map.TargetChunks % WingCount ? 1 : 0);
            for (int32 Slot = 0; Slot < Budget; ++Slot)
            {
                const bool bRoot = Map.Chunks.IsEmpty();
                const int32 Id = Map.Chunks.Num();
                const double Roll = Random.Unit() * 100;
                const bool bCorridor = !bRoot && Roll >= Map.Parameters[Outdoor] &&
                    Roll < Map.Parameters[Outdoor] + Map.Parameters[Corridor];
                const bool bExterior = !bRoot && Roll < Map.Parameters[Outdoor];
                const int32 Coverage = bCorridor ? 3 : bExterior ? (Random.Percent(25) ? 2 : 1) : 0;
                const int32 Variant = bCorridor ? Random.Index(Catalog.Corridors.Num()) : 0;
                const int32 CorridorGeometry[] = {1,8,9,14,6,11,10,22};
                bool bPlaced = false;
                for (int32 Attempt = 0; Attempt < 280 && !bPlaced; ++Attempt)
                {
                    if (Cancel && Cancel->Load()) { return false; }
                    const bool bFallback = Attempt >= 210;
                    const int32 Kind = bRoot || (bCorridor && bFallback) ? 1 : bCorridor ? CorridorGeometry[Variant] :
                        !bFallback && Random.Percent(Map.Parameters[Geometry]) ? 2 + Random.Index(22) : Random.Index(2);
                    const int32 CorridorVariant = bFallback ? 0 : Variant;
                    const FRoomGeometry& GeometryDef = Catalog.Geometries[Kind];
                    TArray<FVector2D> Points;
                    if (bCorridor)
                    {
                        const double Width = Random.Between(350, 470);
                        const double Run = Random.Between(480, 680);
                        Points = CorridorOutline(CorridorVariant, Width, Run);
                    }
                    else
                    {
                        const double W = bRoot ? 3500 : Random.Between(1550, 3120);
                        const double H = Kind == 0 || bRoot ? W : Random.Between(1600, 3380);
                        for (const FVector2D& P : GeometryDef.Outline) { Points.Emplace(P.X * W, P.Y * H); }
                        if (Kind > 1 && Random.Percent(50))
                        {
                            for (FVector2D& Point : Points) { Point.X = W-Point.X; }
                            Algo::Reverse(Points);
                        }
                    }
                    int32 Parent = INDEX_NONE;
                    int32 ParentEdge = 0, OwnEdge = 0;
                    double Angle = 0;
                    if (!bRoot)
                    {
                        Parent = PickParent(Map, Slot == 0 ? All : Wing.Chunks, Random);
                        const auto& Existing = Map.Chunks[Parent].Outline;
                        ParentEdge = Random.Index(Existing.Num());
                        OwnEdge = Random.Index(Points.Num());
                        const FVector2D A = Existing[ParentEdge];
                        const FVector2D E = Existing[(ParentEdge+1)%Existing.Num()] - A;
                        const FVector2D B = Points[OwnEdge];
                        const FVector2D F = Points[(OwnEdge+1)%Points.Num()] - B;
                        const double L = E.Size(), C = F.Size();
                        if (FMath::Min(L,C) < SharedMinimum) { continue; }
                        Angle = FMath::Atan2(-E.Y,-E.X) - FMath::Atan2(F.Y,F.X);
                        const double Reference = Slot == 0 ? Map.Wings[Map.Chunks[Parent].Wing].Angle : Wing.Angle;
                        const double Degrees = FMath::RadiansToDegrees(Angle - Reference);
                        if (FMath::Abs(Degrees - 90 * FMath::RoundToInt(Degrees / 90)) > 5 &&
                            !Random.Percent(Map.Parameters[Angular])) { continue; }
                        const double T = FMath::Clamp((L-C)*0.5 + (Random.Unit()-0.5)*(L+C-2*SharedMinimum)*
                            Map.Parameters[Offset]/100.0, SharedMinimum-C, L-SharedMinimum);
                        const auto Rotate = [Angle](const FVector2D& P)
                        {
                            return FVector2D(P.X*FMath::Cos(Angle)-P.Y*FMath::Sin(Angle),
                                P.X*FMath::Sin(Angle)+P.Y*FMath::Cos(Angle));
                        };
                        const FVector2D Origin = A + E/L*(T+C) - Rotate(B);
                        for (FVector2D& Point : Points) { Point = Quantize(Origin + Rotate(Point)); }
                    }
                    else { for (FVector2D& Point : Points) { Point = Quantize(Point); } }
                    FFootprint Shape;
                    if (!DescribeFootprint(Points, Shape, false)) { continue; }
                    bool bBlocked = false;
                    for (int32 I = 0; I < Shapes.Num() && !bBlocked; ++I)
                    {
                        bBlocked = Overlap(Points, Shape, Map.Chunks[I].Outline, Shapes[I]);
                    }
                    if (bBlocked) { continue; }
                    FShared Shared;
                    if (!bRoot && (!SharedEdge(Map.Chunks[Parent].Outline, ParentEdge, Points, OwnEdge, Shared) ||
                        Shared.High - Shared.Low < SharedMinimum - Tolerance)) { continue; }
                    Shape = {};
                    if (!DescribeFootprint(Points, Shape, true)) { continue; }
                    FBreachChunk& Chunk = Map.Chunks.AddDefaulted_GetRef();
                    Chunk.Id = Id; Chunk.Zone = Id; Chunk.Wing = WingIndex; Chunk.Coverage = Coverage;
                    Chunk.Angle = Angle; Chunk.ModuleId = FName(*GeometryDef.Id);
                    Chunk.Outline = MoveTemp(Points); Chunk.Interior = Shape.Interior;
                    if (bCorridor) { Chunk.Corridor = Catalog.Corridors[CorridorVariant]; }
                    if (Slot == 0) { Wing.Origin = Chunk.Outline[0]; Wing.Angle = Angle; }
                    Wing.Chunks.Add(Id); All.Add(Id);
                    Map.AreaM2 += Shape.Area / 10000;
                    Shapes.Add(MoveTemp(Shape));
                    if (!bRoot) { AddConnection(Map, Parent, Id, Shared, Openings); }
                    bPlaced = true;
                }
                if (!bPlaced)
                {
                    Error = FString::Printf(TEXT("Sem encaixe válido para o chunk %d de %d."), Id + 1, Map.TargetChunks);
                    return false;
                }
            }
        }
        return true;
    }

    struct FContact
    {
        int32 A;
        int32 B;
        FShared Shared;
    };

    TArray<FContact> Contacts(const FBreachMapDescriptor& Map)
    {
        TArray<FBox2D> Bounds;
        for (const FBreachChunk& Chunk : Map.Chunks)
        {
            FBox2D Box(ForceInit);
            for (const FVector2D& P : Chunk.Outline) { Box += P; }
            Bounds.Add(Box.ExpandBy(Tolerance));
        }
        TArray<FContact> Result;
        for (int32 A = 0; A < Map.Chunks.Num(); ++A)
        {
            const auto& First = Map.Chunks[A].Outline;
            for (int32 B = A+1; B < Map.Chunks.Num(); ++B)
            {
                if (!Bounds[A].Intersect(Bounds[B])) { continue; }
                const auto& Second = Map.Chunks[B].Outline;
                for (int32 I = 0; I < First.Num(); ++I)
                {
                    for (int32 J = 0; J < Second.Num(); ++J)
                    {
                        FShared Shared;
                        if (SharedEdge(First, I, Second, J, Shared)) { Result.Add({A, B, Shared}); }
                    }
                }
            }
        }
        return Result;
    }

    const FBreachConnection* FindConnection(const FBreachMapDescriptor& Map, int32 A, int32 B, FName SocketA, FName SocketB)
    {
        return Map.Connections.FindByPredicate([=](const FBreachConnection& C)
        {
            return (C.A == A && C.B == B && C.SocketA == SocketA && C.SocketB == SocketB) ||
                (C.B == A && C.A == B && C.SocketB == SocketA && C.SocketA == SocketB);
        });
    }

    FName SocketId(int32 Edge) { return FName(*FString::FromInt(Edge)); }

    bool AssignRooms(const FCatalog& Catalog, FBreachMapDescriptor& Map, FPcg& Random, FPcg& Materials, FPcg& Wear, FPcg& Decoration)
    {
        TArray<int32> Assigned, Counts;
        Assigned.Init(INDEX_NONE, Map.Chunks.Num());
        Counts.Init(0, Catalog.Rooms.Num());
        for (FBreachChunk& Chunk : Map.Chunks)
        {
            Chunk.MaterialVariant = Materials.Index(3);
            for (int32 Trial = 0; Trial < 3; ++Trial)
            {
                Chunk.Degradation += Wear.Percent(Map.Parameters[Degradation]) ? 1 : 0;
            }
            if (Chunk.Coverage != 0) { continue; }
            FFootprint Shape;
            if (!DescribeFootprint(Chunk.Outline, Shape, true)) { return false; }
            TArray<int32> Neighbors;
            bool bWideOpening = false;
            for (const FBreachConnection& Edge : Map.Connections)
            {
                const int32 Other = Edge.A == Chunk.Id ? Edge.B : Edge.B == Chunk.Id ? Edge.A : INDEX_NONE;
                if (Other == INDEX_NONE) { continue; }
                bWideOpening |= Edge.Size.X >= 300;
                if (Assigned[Other] != INDEX_NONE) { Neighbors.AddUnique(Assigned[Other]); }
            }
            double Total = 0;
            TArray<double> Weights;
            for (int32 I = 0; I < Catalog.Rooms.Num(); ++I)
            {
                const FRoom& Room = Catalog.Rooms[I];
                const double Theme = Room.Weights[Map.Profile] / 100;
                if (Theme <= 0 || Shape.Area < Room.MinArea * 10000 || Shape.Clearance * 2 < Room.MinWidth ||
                    (Room.Id == TEXT("S21") && !bWideOpening))
                {
                    Weights.Add(0); continue;
                }
                double LogSum = 0;
                for (int32 Neighbor : Neighbors) { LogSum += FMath::Loge(Catalog.Affinity[Neighbor][I]); }
                const double Affinity = Neighbors.IsEmpty() ? 1.0 : FMath::Exp(LogSum / Neighbors.Num());
                const double Preference = Room.Preferred.Contains(Chunk.ModuleId.ToString().ToUpper()) ? 1 : .7;
                const double Weight = FMath::Pow(Theme, .25 + 2.0 * Map.Parameters[Identity] / 100.0) *
                    FMath::Lerp(1.0, Affinity, Map.Parameters[Coherence] / 100.0) /
                    (1 + Counts[I] * Map.Parameters[Diversity] / 35.0) * Preference;
                Weights.Add(Weight); Total += Weight;
            }
            if (Total <= 0) { return false; }
            double Remaining = Random.Unit() * Total;
            for (int32 I = 0; I < Weights.Num(); ++I)
            {
                if (Weights[I] <= 0 || (Remaining -= Weights[I]) > 0) { continue; }
                Chunk.Room = Catalog.Rooms[I].Id;
                Chunk.Kit = Catalog.Rooms[I].Kit;
                ++Counts[I]; Assigned[Chunk.Id] = I; break;
            }
            if (Chunk.Room.IsEmpty()) { return false; }
            if (Chunk.Room == TEXT("S15")) { continue; }
            for (int32 Try = 0; Try < 12; ++Try)
            {
                const FVector2D Candidate = Quantize(FVector2D(Decoration.Between(Shape.Bounds.Min.X, Shape.Bounds.Max.X),
                    Decoration.Between(Shape.Bounds.Min.Y, Shape.Bounds.Max.Y)));
                if (FVector2D::DistSquared(Candidate, Chunk.Interior) < 180*180 ||
                    !Contains(Chunk.Outline, Shape.Triangles, Candidate) || ClearDistance(Chunk.Outline, Candidate) < 64 ||
                    Map.Connections.ContainsByPredicate([&](const FBreachConnection& Edge)
                    {
                        return (Edge.A == Chunk.Id || Edge.B == Chunk.Id) &&
                            FVector2D::DistSquared(Edge.Opening, Candidate) < 170*170;
                    })) { continue; }
                Chunk.Prop = Candidate;
                Chunk.bHasProp = true;
                break;
            }
        }
        return true;
    }

    void BuildWalls(const FCatalog& Catalog, const TArray<FContact>& Touching, FBreachMapDescriptor& Map, FPcg& Openings)
    {
        struct FInterval { double Low, High; int32 Other; const FBreachConnection* Door; };
        const auto RoomPolicy = [&Catalog](const FBreachChunk& Chunk)
        {
            const FRoom* Room = Catalog.Rooms.FindByPredicate([&](const FRoom& R) { return R.Id == Chunk.Room; });
            return Room ? Room->Window : FString();
        };
        for (const FBreachChunk& Chunk : Map.Chunks)
        {
            const auto& P = Chunk.Outline;
            for (int32 Side = 0; Side < P.Num(); ++Side)
            {
                const FVector2D A = P[Side], D = P[(Side+1)%P.Num()] - A;
                const double Length = D.Size();
                const FVector2D Axis = D / Length;
                TArray<FInterval> Intervals;
                for (const FContact& Contact : Touching)
                {
                    if (Contact.A == Chunk.Id && Contact.Shared.EdgeA == Side)
                    {
                        Intervals.Add({Contact.Shared.Low, Contact.Shared.High, Contact.B,
                            FindConnection(Map, Contact.A, Contact.B, SocketId(Side), SocketId(Contact.Shared.EdgeB))});
                    }
                    else if (Contact.B == Chunk.Id && Contact.Shared.EdgeB == Side)
                    {
                        FShared Reverse;
                        if (SharedEdge(P, Side, Map.Chunks[Contact.A].Outline, Contact.Shared.EdgeA, Reverse))
                        {
                            Intervals.Add({Reverse.Low, Reverse.High, Contact.A, nullptr});
                        }
                    }
                }
                Intervals.Sort([](const FInterval& First, const FInterval& Second) { return First.Low < Second.Low; });
                const auto Add = [&](double Low, double High, int32 Bottom, int32 Height, bool bWindow = false)
                {
                    if (High - Low <= Tolerance || Height <= 0) { return; }
                    FBreachWallSpan& Wall = Map.Walls.AddDefaulted_GetRef();
                    Wall.From = Quantize(A + Axis * Low); Wall.To = Quantize(A + Axis * High);
                    Wall.Bottom = Bottom; Wall.Height = Height; Wall.Chunk = Chunk.Id; Wall.bWindow = bWindow;
                };
                const int32 BoundaryHeight = Chunk.Coverage == 1 || Chunk.Coverage == 2 ? 100 : Chunk.CeilingHeight;
                double Cursor = 0;
                for (const FInterval& Segment : Intervals)
                {
                    const double Low = FMath::Max(Cursor, Segment.Low);
                    Add(Cursor, Low, 0, BoundaryHeight);
                    Cursor = FMath::Max(Cursor, Segment.High);
                    if (Segment.Other < Chunk.Id) { continue; } // shared wall belongs to lower ID
                    const FBreachChunk& Neighbor = Map.Chunks[Segment.Other];
                    const int32 SharedHeight = FMath::Max(Chunk.CeilingHeight, Neighbor.CeilingHeight);
                    if (Segment.Door)
                    {
                        const double Mid = FVector2D::DotProduct(Segment.Door->Opening - A, Axis);
                        const double Half = Segment.Door->Size.X * .5;
                        const int32 Head = static_cast<int32>(Segment.Door->Size.Y);
                        Add(Low, Mid-Half, 0, SharedHeight);
                        Add(Mid+Half, Segment.High, 0, SharedHeight);
                        Add(Mid-Half, Mid+Half, Head, SharedHeight-Head);
                        continue;
                    }
                    const FString Policy = RoomPolicy(Chunk), NeighborPolicy = RoomPolicy(Neighbor);
                    const bool bExterior = Chunk.Coverage == 1 || Neighbor.Coverage == 1;
                    const FString& InteriorPolicy = Chunk.Coverage == 1 ? NeighborPolicy : Policy;
                    const bool bPrivate = Chunk.Room == TEXT("S05") || Chunk.Room == TEXT("S08") ||
                        Neighbor.Room == TEXT("S05") || Neighbor.Room == TEXT("S08");
                    const bool bWindow = Segment.High-Low >= 275 && Openings.Percent(55) &&
                        (bExterior ? InteriorPolicy != TEXT("none") && !InteriorPolicy.IsEmpty() :
                            !bPrivate && (Policy == TEXT("observation") || NeighborPolicy == TEXT("observation")));
                    if (!bWindow)
                    {
                        Add(Low, Segment.High, 0, SharedHeight); continue;
                    }
                    const int32 Sill = InteriorPolicy == TEXT("high") ? 165 : 95;
                    const double Half = (Chunk.Room == TEXT("S03") || Neighbor.Room == TEXT("S07")) ? 100 : 66;
                    const double Mid = (Low + Segment.High) / 2;
                    Add(Low, Mid-Half, 0, SharedHeight);
                    Add(Mid+Half, Segment.High, 0, SharedHeight);
                    Add(Mid-Half, Mid+Half, 0, Sill);
                    Add(Mid-Half, Mid+Half, Sill, 95, true);
                    Add(Mid-Half, Mid+Half, Sill+95, SharedHeight-Sill-95);
                }
                Add(Cursor, Length, 0, BoundaryHeight);
            }
        }
    }

    void AdaptGameplay(FBreachMapDescriptor& Map, uint64 Seed)
    {
        // Existing game mode consumes zones, access gates and markers. They do not participate in geometry.
        const int32 Containment = Map.Chunks.Num()-2, Extraction = Map.Chunks.Num()-1;
        for (FBreachConnection& Edge : Map.Connections)
        {
            const int32 Stage = FMath::Max(Edge.A, Edge.B);
            Edge.Rule = Stage == Extraction ? EBreachAccess::Containment :
                Stage == Containment ? EBreachAccess::Power : EBreachAccess::Free;
        }
        for (const FBreachChunk& Chunk : Map.Chunks)
        {
            FBreachZoneLayout& Zone = Map.Zones.AddDefaulted_GetRef();
            Zone.Type = Chunk.Id == 0 ? EBreachZone::Start : Chunk.Id == 1 ? EBreachZone::Power :
                Chunk.Id == Containment ? EBreachZone::Containment : Chunk.Id == Extraction ? EBreachZone::Extraction :
                EBreachZone::Annex;
            Zone.ModuleId = Chunk.ModuleId;
            Zone.Chunks.Add(Chunk.Id);
            const auto Mark = [&](EBreachMarker Role, FVector2D Position)
            {
                FBreachMapMarker& Marker = Map.Markers.AddDefaulted_GetRef();
                Marker.Zone = Chunk.Id; Marker.Role = Role;
                Marker.Position = FVector(Position, 0); Marker.AgentTag = TEXT("Humanoid");
            };
            if (Chunk.Id == 0) { Mark(EBreachMarker::PlayerStart, Chunk.Interior); }
            else if (Chunk.Id == 1 || Chunk.Id >= Containment) { Mark(EBreachMarker::Objective, Chunk.Interior); }
            TArray<int32> Triangles;
            Triangulate(Chunk.Outline, Triangles);
            FPcg SpawnRandom(Seed, "SpawnPositions", Chunk.Id);
            if (Chunk.Id == 0)
            {
                const double StartAngle = SpawnRandom.Unit() * 2 * UE_PI;
                for (int32 Slot = 0; Slot < 6; ++Slot)
                {
                    const double Angle = StartAngle + Slot * UE_PI / 3;
                    const FVector2D P = Quantize(Chunk.Interior + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * 110);
                    if (Contains(Chunk.Outline, Triangles, P) && ClearDistance(Chunk.Outline, P) >= 70)
                    {
                        Mark(EBreachMarker::PlayerStart, P);
                    }
                }
            }
            const double SpawnAngle = SpawnRandom.Unit() * UE_HALF_PI;
            TArray<FVector2D> EnemyPoints;
            const int32 EnemyLimit = Map.GeneratorVersion >= 8 ? (Chunk.Id == 0 ? 22 : 14) :
                (Chunk.Id == 0 ? 42 : 28);
            for (int32 Side = 0; Side < 12; ++Side)
            {
                const double Radians = Chunk.Angle + SpawnAngle + Side * UE_PI / 6;
                const FVector2D D(FMath::Cos(Radians), FMath::Sin(Radians));
                for (const double Distance : {380.0, 345.0, 270.0, 190.0, 110.0})
                {
                    const FVector2D P = Quantize(Chunk.Interior + D * Distance);
                    if ((Chunk.Id == 0 && Distance < 345) || !Contains(Chunk.Outline, Triangles, P) ||
                        ClearDistance(Chunk.Outline, P) < 82 ||
                        EnemyPoints.ContainsByPredicate([&](const FVector2D& Other)
                        {
                            return FVector2D::DistSquared(P, Other) < FMath::Square(115.0);
                        }) ||
                        Map.Connections.ContainsByPredicate([&](const FBreachConnection& Door)
                        {
                            if (Door.A != Chunk.Id && Door.B != Chunk.Id) { return false; }
                            const FVector2D Delta = P - Door.Opening;
                            const double Along = FMath::Clamp(FVector2D::DotProduct(Delta, Door.Tangent),
                                -Door.Size.X * .5, Door.Size.X * .5);
                            return (Delta - Door.Tangent * Along).SizeSquared() < FMath::Square(150.0);
                        })) { continue; }
                    EnemyPoints.Add(P);
                    Mark(Side % 2 == 0 ? EBreachMarker::Horde : EBreachMarker::Encounter, P);
                    break;
                }
            }
            for (int32 Edge = 0; Edge < Chunk.Outline.Num(); ++Edge)
            {
                const FVector2D A = Chunk.Outline[Edge];
                const FVector2D B = Chunk.Outline[(Edge + 1) % Chunk.Outline.Num()];
                const FVector2D Axis = (B-A).GetSafeNormal();
                const FVector2D Inward(-Axis.Y, Axis.X);
                const double StartSpacing[] = {.10, .25, .42, .58, .75, .90};
                const double NormalSpacing[] = {.12, .38, .62, .88};
                const TConstArrayView<double> Spacing = Chunk.Id == 0 ?
                    MakeArrayView(StartSpacing) : MakeArrayView(NormalSpacing);
                for (const double Along : Spacing)
                {
                    if (EnemyPoints.Num() >= EnemyLimit) { break; }
                    const FVector2D P = Quantize(FMath::Lerp(A, B, Along) + Inward * 135);
                    if (!Contains(Chunk.Outline, Triangles, P) || ClearDistance(Chunk.Outline, P) < 85 ||
                        EnemyPoints.ContainsByPredicate([&](const FVector2D& Other)
                        { return FVector2D::DistSquared(P, Other) < FMath::Square(210.0); })) { continue; }
                    EnemyPoints.Add(P);
                    Mark(EBreachMarker::Horde, P);
                }
            }
        }
    }

    bool ReadLootWeights(const FCatalog& Catalog, const FRequest& Request,
        TMap<FName, FBreachLootBoxWeights>& Weights, FString& Error)
    {
        for (const auto& Row : Request.LootBoxes)
        {
            const bool bCorridor = Row.Room == TEXT("Corridor");
            const bool bKnown = bCorridor || Catalog.Rooms.ContainsByPredicate([&](const FRoom& Room)
            {
                return FName(*Room.Id) == Row.Room;
            });
            if (!bKnown || Weights.Contains(Row.Room) || Row.bEnabled == bCorridor ||
                !FMath::IsWithinInclusive(Row.Miscellaneous, 0, 100) ||
                !FMath::IsWithinInclusive(Row.Weapon, 0, 100) ||
                !FMath::IsWithinInclusive(Row.Item, 0, 100) ||
                Row.Miscellaneous + Row.Weapon + Row.Item != (bCorridor ? 0 : 100))
            {
                Error = FString::Printf(TEXT("Configuração de caixas inválida: %s"), *Row.Room.ToString());
                return false;
            }
            Weights.Add(Row.Room, Row);
        }
        if (Weights.Num() == Catalog.Rooms.Num() + 1) { return true; }
        Error = TEXT("Faltam probabilidades de caixas para um ou mais cômodos.");
        return false;
    }

    bool PlaceLootBoxes(FBreachMapDescriptor& Map, uint64 Seed,
        const TMap<FName, FBreachLootBoxWeights>& Weights, FString& Error)
    {
        const bool bArchitectural = Map.GeneratorVersion >= 8;
        TMap<int32, FVector2D> BoxPositions;
        for (const FBreachChunk& Chunk : Map.Chunks)
        {
            if (Chunk.Coverage != 0 || !Chunk.Corridor.IsEmpty()) { continue; }
            const auto* Row = Weights.Find(FName(*Chunk.Room));
            if (!Row)
            {
                Error = FString::Printf(TEXT("Sala %d sem configuração de caixa (%s)."), Chunk.Id, *Chunk.Room);
                return false;
            }
            FFootprint Footprint;
            if (!DescribeFootprint(Chunk.Outline, Footprint, false)) { return false; }
            FPcg PositionRandom(Seed, "LootBoxPosition", Chunk.Id);
            const auto TryPosition = [&](FVector2D Point, bool bTight = false)
            {
                Point = Quantize(Point);
                if (!Contains(Chunk.Outline, Footprint.Triangles, Point) ||
                    ClearDistance(Chunk.Outline, Point) < (bTight ? 70 : 105) ||
                    Map.Markers.ContainsByPredicate([&](const FBreachMapMarker& Marker)
                    {
                        if (bArchitectural && (Marker.Role == EBreachMarker::Horde ||
                            Marker.Role == EBreachMarker::Encounter)) { return false; }
                        return Marker.Zone == Chunk.Id && FVector2D::DistSquared(Point, FVector2D(Marker.Position)) <
                            FMath::Square(bTight ? 120.0 : 155.0);
                    }) || Map.Connections.ContainsByPredicate([&](const FBreachConnection& Door)
                    {
                        if (Door.A != Chunk.Id && Door.B != Chunk.Id) { return false; }
                        const FVector2D Delta = Point - Door.Opening;
                        const double Along = FMath::Clamp(FVector2D::DotProduct(Delta, Door.Tangent),
                            -Door.Size.X * .5, Door.Size.X * .5);
                        return (Delta - Door.Tangent * Along).SizeSquared() < FMath::Square(bTight ? 150.0 : 250.0);
                    }))
                {
                    return false;
                }
                FPcg TypeRandom(Seed, "LootBoxType", Chunk.Id);
                const int32 Roll = TypeRandom.Index(100);
                auto& Marker = Map.Markers.AddDefaulted_GetRef();
                Marker.Zone = Chunk.Id;
                Marker.Role = EBreachMarker::Search;
                Marker.Position = FVector(Point, 0);
                Marker.LootBox = Roll < Row->Miscellaneous ? EBreachLootBox::Miscellaneous :
                    Roll < Row->Miscellaneous + Row->Weapon ? EBreachLootBox::Weapon : EBreachLootBox::Item;
                if (bArchitectural) { BoxPositions.Add(Chunk.Id, Point); }
                return true;
            };
            bool bPlaced = false;
            const int32 FirstEdge = PositionRandom.Index(Chunk.Outline.Num());
            for (int32 Step = 0; Step < Chunk.Outline.Num() && !bPlaced; ++Step)
            {
                const int32 Edge = (FirstEdge + Step) % Chunk.Outline.Num();
                const FVector2D A = Chunk.Outline[Edge], B = Chunk.Outline[(Edge + 1) % Chunk.Outline.Num()];
                const FVector2D Axis = (B - A).GetSafeNormal();
                const FVector2D Inward(-Axis.Y, Axis.X);
                for (double Along : { .50, .25, .75, .12, .88 })
                {
                    if (TryPosition(FMath::Lerp(A, B, Along) + Inward * 140)) { bPlaced = true; break; }
                }
            }
            for (int32 Y = 1; Y < 20 && !bPlaced; ++Y)
            {
                for (int32 X = 1; X < 20 && !bPlaced; ++X)
                {
                    bPlaced = TryPosition(Footprint.Bounds.Min + Footprint.Bounds.GetSize() * FVector2D(X / 20.0, Y / 20.0));
                }
            }
            if (bArchitectural && !bPlaced)
            {
                for (int32 Y = 1; Y < 24 && !bPlaced; ++Y)
                {
                    for (int32 X = 1; X < 24 && !bPlaced; ++X)
                    {
                        bPlaced = TryPosition(Footprint.Bounds.Min +
                            Footprint.Bounds.GetSize() * FVector2D(X / 24.0, Y / 24.0), true);
                    }
                }
            }
            if (!bPlaced)
            {
                Error = FString::Printf(TEXT("Seed %llu, sala %d (%s): sem posição livre para a caixa."), Seed, Chunk.Id, *Chunk.Room);
                UE_CLOG(!UE_BUILD_SHIPPING, LogTemp, Warning, TEXT("%s"), *Error);
                return false;
            }
        }
        if (bArchitectural)
        {
            Map.Markers.RemoveAll([&](const FBreachMapMarker& Marker)
            {
                if (Marker.Role != EBreachMarker::Horde && Marker.Role != EBreachMarker::Encounter) { return false; }
                const FVector2D* Box = BoxPositions.Find(Marker.Zone);
                return Box && FVector2D::DistSquared(*Box, FVector2D(Marker.Position)) < FMath::Square(155.0);
            });
        }
        return true;
    }
}

bool Triangulate(const TArray<FVector2D>& Polygon, TArray<int32>& Indices)
{
    Indices.Reset();
    if (Polygon.Num() < 3 || Polygon.Num() > 32) { return false; }
    TArray<int32, TInlineAllocator<32>> Active;
    for (int32 I = 0; I < Polygon.Num(); ++I)
    {
        if ((Polygon[I]-Polygon[(I+1)%Polygon.Num()]).SizeSquared() < 1) { return false; }
        Active.Add(I);
    }
    while (Active.Num() > 2)
    {
        bool bRemoved = false;
        for (int32 I = 0; I < Active.Num(); ++I)
        {
            const int32 A = Active[(I+Active.Num()-1)%Active.Num()], B = Active[I], C = Active[(I+1)%Active.Num()];
            if (Turn(Polygon[A], Polygon[B], Polygon[C]) <= 0.01) { continue; }
            bool bContains = false;
            for (int32 P : Active)
            {
                if (P != A && P != B && P != C && InTriangle(Polygon[P], Polygon[A], Polygon[B], Polygon[C]))
                {
                    bContains = true; break;
                }
            }
            if (bContains) { continue; }
            Indices.Append({A, B, C});
            Active.RemoveAt(I);
            bRemoved = true;
            break;
        }
        if (!bRemoved) { return false; }
    }
    return true;
}

bool Generate(const FRequest& Request, FBreachMapDescriptor& Out, FString& Error, const TAtomic<bool>* Cancel)
{
    Out = FBreachMapDescriptor();
    const FCatalog* Catalog = GetCatalog(Error);
    if (!Catalog) { return false; }
    TMap<FName, FBreachLootBoxWeights> LootWeights;
    if (!ReadLootWeights(*Catalog, Request, LootWeights, Error)) { return false; }
    if (!Catalog->Profiles.IsValidIndex(Request.Profile) ||
        (!Request.Overrides.IsEmpty() && Request.Overrides.Num() != ParameterCount && Request.Overrides.Num() != TallRooms))
    {
        Error = TEXT("Perfil ou parâmetros inválidos."); return false;
    }
    const FProfile& Profile = Catalog->Profiles[Request.Profile];
    const int32 Size = Request.Size == INDEX_NONE ? Profile.Size : Request.Size;
    if (!Catalog->Sizes.IsValidIndex(Size)) { Error = TEXT("Categoria de tamanho inválida."); return false; }
    TArray<int32> Resolved = Profile.Defaults;
    if (!Request.Overrides.IsEmpty())
    {
        for (int32 I = 0; I < Request.Overrides.Num(); ++I)
        {
            if (Request.Overrides[I] != INDEX_NONE) { Resolved[I] = Request.Overrides[I]; }
        }
    }
    for (int32 I = 0; I < ParameterCount; ++I)
    {
        if (Resolved[I] < 0 || Resolved[I] > ParameterMax(Request.Profile, I))
        {
            Error = FString::Printf(TEXT("%s fora da faixa do perfil."), ParameterLabel(I)); return false;
        }
    }
    if (Resolved[Outdoor] + Resolved[Corridor] > 100)
    {
        Error = TEXT("Exteriores e corredores ultrapassam 100%."); return false;
    }
    const FIntPoint Limits = Catalog->Sizes[Size];
    FPcg Budget(Request.Seed, "Budget");
    const int32 Target = Limits.X + Budget.Index(Limits.Y - Limits.X + 1);
    for (int32 Attempt = 0; Attempt < 8; ++Attempt)
    {
        if (Cancel && Cancel->Load()) { return false; }
        FBreachMapDescriptor Map;
        Map.GeneratorVersion = Generator; Map.CatalogVersion = 2; Map.ConfigHash = Catalog->Hash;
        Map.MasterSeed = FString::Printf(TEXT("%llu"), Request.Seed);
        Map.WorldSeed = static_cast<int32>(Request.Seed ^ (Request.Seed >> 32));
        Map.Profile = Request.Profile; Map.SizeCategory = Size; Map.RequestedSize = Request.Size; Map.AttemptIndex = Attempt;
        Map.MinChunks = Limits.X; Map.MaxChunks = Limits.Y; Map.TargetChunks = Target;
        Map.Overrides = Request.Overrides; Map.Parameters = Resolved; Map.FloorHeight = StandardCeiling;
        FPcg Geometry(Request.Seed, "Geometry", Attempt), Wings(Request.Seed, "Wings", Attempt);
        FPcg Openings(Request.Seed, "Openings", Attempt), LoopsStream(Request.Seed, "Connections", Attempt);
        FPcg Rooms(Request.Seed, "RoomAssignment", Attempt), Materials(Request.Seed, "Materials", Attempt);
        FPcg DegradationStream(Request.Seed, "Degradation", Attempt);
        FPcg Decoration(Request.Seed, "Decoration", Attempt);
        if (!Grow(*Catalog, Map, Geometry, Wings, Openings, Error, Cancel)) { continue; }
        FPcg Heights(Request.Seed, "RoomHeights", Attempt);
        for (FBreachChunk& Chunk : Map.Chunks)
        {
            Chunk.CeilingHeight = Chunk.Coverage == 0 && Heights.Percent(Resolved[TallRooms]) ? TallCeiling : Map.FloorHeight;
        }
        const TArray<FContact> Touching = Contacts(Map);
        for (const FContact& Contact : Touching)
        {
            if (Contact.Shared.High - Contact.Shared.Low < SharedMinimum ||
                !LoopsStream.Percent(Resolved[Loops]) ||
                FindConnection(Map, Contact.A, Contact.B, SocketId(Contact.Shared.EdgeA), SocketId(Contact.Shared.EdgeB)))
            {
                continue;
            }
            AddConnection(Map, Contact.A, Contact.B, Contact.Shared, Openings);
        }
        if (!AssignRooms(*Catalog, Map, Rooms, Materials, DegradationStream, Decoration))
        {
            Error = TEXT("Não foi possível atribuir função a todas as salas internas."); continue;
        }
        AdaptGameplay(Map, Request.Seed);
        BuildWalls(*Catalog, Touching, Map, Openings);
        if (!PlaceLootBoxes(Map, Request.Seed, LootWeights, Error)) { continue; }
        if (Validate(Map, Error))
        {
            Map.LayoutHash = BreachMap::HashLayout(Map);
            Out = MoveTemp(Map);
            return true;
        }
    }
    Error = FString::Printf(TEXT("Seed %llu: %s"), Request.Seed, *Error);
    return false;
}

bool Validate(const FBreachMapDescriptor& Map, FString& Error)
{
    const int32 Count = Map.Chunks.Num();
    const bool bHasHeights = Map.GeneratorVersion >= 3;
    const int32 AllowedTallCeiling = Map.GeneratorVersion >= 4 ? TallCeiling : 600;
    const bool bArchitectural = Map.GeneratorVersion >= 8;
    if (!Map.IsPolygonal() || Map.GeneratorVersion < 2 || Map.GeneratorVersion > 9 || Count != Map.TargetChunks ||
        Count < 6 || Count > (bArchitectural ? 256 : 65) || Count < Map.MinChunks || Count > Map.MaxChunks ||
        Map.Zones.Num() != Count || Map.Wings.IsEmpty() || Map.Wings.Num() > 7 ||
        Map.Parameters.Num() != (bHasHeights ? ParameterCount : TallRooms) || Map.FloorHeight <= 240)
    {
        Error = TEXT("Estrutura ou orçamento do manifesto inválido."); return false;
    }
    TArray<FFootprint> Shapes;
    TBitArray<> Membership(false, Count);
    for (int32 W = 0; W < Map.Wings.Num(); ++W)
    {
        for (const int32 Id : Map.Wings[W].Chunks)
        {
            if (!Map.Chunks.IsValidIndex(Id) || Membership[Id] || Map.Chunks[Id].Wing != W)
            {
                Error = TEXT("Vínculo de ala inválido."); return false;
            }
            Membership[Id] = true;
        }
    }
    for (const FBreachChunk& Chunk : Map.Chunks)
    {
        FFootprint Shape;
        if (Chunk.Id != Shapes.Num() || Chunk.Zone != Chunk.Id || !Membership[Chunk.Id] ||
            Chunk.Coverage < 0 || Chunk.Coverage > 3 || (Map.Profile == 0 && (Chunk.Coverage == 1 || Chunk.Coverage == 2)) ||
            (bHasHeights && Chunk.CeilingHeight != Map.FloorHeight && (Chunk.Coverage != 0 || Chunk.CeilingHeight != AllowedTallCeiling)) ||
            !DescribeFootprint(Chunk.Outline, Shape, false) || !Contains(Chunk.Outline, Shape.Triangles, Chunk.Interior))
        {
            Error = TEXT("Contorno, cobertura ou interior inválido."); return false;
        }
        for (int32 I = 0; I < Shapes.Num(); ++I)
        {
            if (Overlap(Chunk.Outline, Shape, Map.Chunks[I].Outline, Shapes[I]))
            {
                Error = TEXT("Chunks sobrepostos."); return false;
            }
        }
        Shapes.Add(MoveTemp(Shape));
    }
    if (Map.GeneratorVersion >= 7)
    {
        TArray<int32> Boxes;
        Boxes.Init(0, Count);
        for (const auto& Marker : Map.Markers)
        {
            if (Marker.Role != EBreachMarker::Search) { continue; }
            if (!Boxes.IsValidIndex(Marker.Zone) || ++Boxes[Marker.Zone] > 1 ||
                Marker.LootBox > EBreachLootBox::Item ||
                !Contains(Map.Chunks[Marker.Zone].Outline, Shapes[Marker.Zone].Triangles, FVector2D(Marker.Position)))
            {
                Error = TEXT("Caixa de loot duplicada ou inválida.");
                return false;
            }
        }
        for (const auto& Chunk : Map.Chunks)
        {
            if (Boxes[Chunk.Id] != (Chunk.Coverage == 0 && Chunk.Corridor.IsEmpty() ? 1 : 0))
            {
                Error = TEXT("Distribuição de caixas incompatível com os cômodos do mapa.");
                return false;
            }
        }
    }
    for (const FBreachConnection& Edge : Map.Connections)
    {
        const int32 I = FCString::Atoi(*Edge.SocketA.ToString()), J = FCString::Atoi(*Edge.SocketB.ToString());
        if (!Map.Chunks.IsValidIndex(Edge.A) || !Map.Chunks.IsValidIndex(Edge.B) || Edge.A == Edge.B)
        {
            Error = TEXT("Conexão inválida."); return false;
        }
        const auto& A = Map.Chunks[Edge.A].Outline;
        const auto& B = Map.Chunks[Edge.B].Outline;
        FShared Shared;
        if (!A.IsValidIndex(I) || !B.IsValidIndex(J) || !SharedEdge(A,I,B,J,Shared))
        {
            Error = TEXT("Arestas da conexão não coincidem."); return false;
        }
        const FVector2D Axis = (A[(I+1)%A.Num()] - A[I]).GetSafeNormal();
        const double Mid = FVector2D::DotProduct(Edge.Opening - A[I], Axis);
        if (FMath::Abs(Cross(Axis, Edge.Opening - A[I])) > Tolerance ||
            Edge.Size.X < AccessWidth || Mid - Edge.Size.X/2 < Shared.Low + 20 ||
            Mid + Edge.Size.X/2 > Shared.High - 20 || Edge.Size.Y < 220)
        {
            Error = TEXT("Abertura sem folga física."); return false;
        }
    }
    for (int32 Stage = 0; Stage < 3; ++Stage)
    {
        TArray<int32> Visited{0};
        for (int32 I = 0; I < Visited.Num(); ++I)
        {
            const int32 Id = Visited[I];
            for (const FBreachConnection& C : Map.Connections)
            {
                if (static_cast<int32>(C.Rule) > Stage) { continue; }
                if (C.A == Id) { Visited.AddUnique(C.B); }
                if (C.B == Id) { Visited.AddUnique(C.A); }
            }
        }
        if (Visited.Num() != Count - (2-Stage) || !Visited.Contains(1) ||
            Visited.Contains(Count-2) != (Stage >= 1) || Visited.Contains(Count-1) != (Stage >= 2))
        {
            Error = TEXT("Mapa desconectado ou objetivos fora de ordem."); return false;
        }
    }
    return true;
}

bool DescribePolygon(const TArray<FVector2D>& Points, FLayoutPolygon& Shape, bool bFindInterior)
{
    Shape = {};
    return DescribeFootprint(Points, Shape, bFindInterior);
}

bool IntersectsPolygon(const TArray<FVector2D>& A, const FLayoutPolygon& SA,
    const TArray<FVector2D>& B, const FLayoutPolygon& SB)
{
    return Overlap(A, SA, B, SB);
}

bool AddPlannedDoor(FBreachMapDescriptor& Map, int32 Parent, int32 ParentEdge, int32 Child, int32 ChildEdge,
    int32 Minimum, uint64 Seed)
{
    FShared Shared;
    if (!SharedEdge(Map.Chunks[Parent].Outline, ParentEdge, Map.Chunks[Child].Outline, ChildEdge, Shared) ||
        Shared.High - Shared.Low < Minimum + 50) { return false; }
    FPcg Openings(Seed, "ArchitecturalDoor", Child);
    const auto& Outline = Map.Chunks[Parent].Outline;
    const FVector2D Origin = Outline[ParentEdge];
    const FVector2D Axis = (Outline[(ParentEdge+1)%Outline.Num()] - Origin).GetSafeNormal();
    const double Width = Shared.High - Shared.Low >= FMath::Max(400,Minimum+50) ? FMath::Max(320,Minimum) : Minimum;
    const double Mid = Openings.Between(Shared.Low + Width / 2 + 25, Shared.High - Width / 2 - 25);
    auto& Door = Map.Connections.AddDefaulted_GetRef();
    Door.A = Parent; Door.B = Child;
    Door.SocketA = SocketId(ParentEdge); Door.SocketB = SocketId(ChildEdge);
    Door.Opening = Quantize(Origin + Axis * Mid);
    Door.Tangent = Axis;
    Door.Size = FVector2D(Width, 240);
    return true;
}

void AddArchitecturalConnections(const FCatalog& Catalog, uint64 Seed, FBreachMapDescriptor& Map)
{
    FPcg LoopsStream(Seed, "V6OptionalConnections", Map.AttemptIndex);
    FPcg Openings(Seed, "V6Openings", Map.AttemptIndex);
    const TArray<FContact> Touching = Contacts(Map);
    for (const FContact& Contact : Touching)
    {
        if (Contact.Shared.High - Contact.Shared.Low < SharedMinimum || !LoopsStream.Percent(Map.Parameters[Loops]) ||
            Map.Connections.ContainsByPredicate([&](const FBreachConnection& Door)
            {
                return (Door.A == Contact.A && Door.B == Contact.B) || (Door.A == Contact.B && Door.B == Contact.A);
            })) { continue; }
        if (Map.GeneratorVersion>=9)
        {
            const int32 Width=Map.Connections.IsEmpty() ? 300 : FMath::Max(300,FMath::FloorToInt(Map.Connections[0].Size.X));
            AddPlannedDoor(Map,Contact.A,Contact.Shared.EdgeA,Contact.B,Contact.Shared.EdgeB,Width,Seed);
        }
        else { AddConnection(Map, Contact.A, Contact.B, Contact.Shared, Openings); }
    }
    FPcg Windows(Seed, "V6Windows", Map.AttemptIndex);
    BuildWalls(Catalog, Touching, Map, Windows);
}

bool FinishArchitecturalLayout(const FRequest& Request, const FCatalog& Catalog, FBreachMapDescriptor& Map, FString& Error)
{
    TMap<FName, FBreachLootBoxWeights> LootWeights;
    if (!ReadLootWeights(Catalog, Request, LootWeights, Error)) { return false; }
    AdaptGameplay(Map, Request.Seed ^ static_cast<uint64>(Request.InsertionRoll));
    if (!PlaceLootBoxes(Map, Request.Seed, LootWeights, Error) || !Validate(Map, Error)) { return false; }
    if (!Request.bSurvival) { return true; }
    // An edge ascending the traversal tree gets its card on the already accessible side.
    TArray<int32> Depth, Gate;
    Depth.Init(MAX_int32, Map.Chunks.Num());
    Gate.Init(MAX_int32, Map.Chunks.Num());
    for (int32 Stage = 0; Stage < 3; ++Stage)
    {
        TArray<int32> Queue{0};
        TBitArray<> Seen(false, Map.Chunks.Num());
        Seen[0] = true;
        Depth[0] = Gate[0] = 0;
        TArray<int32> Dist;
        Dist.Init(0, Map.Chunks.Num());
        for (int32 I = 0; I < Queue.Num(); ++I)
        {
            const int32 Id = Queue[I];
            for (const auto& Door : Map.Connections)
            {
                if (static_cast<int32>(Door.Rule) > Stage) { continue; }
                const int32 Next = Door.A == Id ? Door.B : Door.B == Id ? Door.A : INDEX_NONE;
                if (Next == INDEX_NONE || Seen[Next]) { continue; }
                Seen[Next] = true;
                Dist[Next] = Dist[Id] + 1;
                if (Gate[Next] == MAX_int32)
                {
                    Gate[Next] = Stage;
                    Depth[Next] = Dist[Next];
                }
                Queue.Add(Next);
            }
        }
    }
    const auto* Settings = GetDefault<UBreachSurvivalSettings>();
    FPcg Doors(Request.Seed, "V6DoorMethods", Map.AttemptIndex);
    Map.PlannedCardsByDoor.Init(FVector::ZeroVector, Map.Connections.Num());
    TArray<FVector2D> Cards;
    for (int32 Id = 0; Id < Map.Connections.Num(); ++Id)
    {
        const auto& Door = Map.Connections[Id];
        const int32 Roll = Doors.Index(100);
        EBreachDoorMethod Method = Roll < Settings->CardWeight ? EBreachDoorMethod::Card :
            Roll < Settings->CardWeight + Settings->ForcedWeight ? EBreachDoorMethod::Forced : EBreachDoorMethod::Manual;
        if (Method == EBreachDoorMethod::Card)
        {
            const bool bFromA = Gate[Door.A] == Gate[Door.B] ? Depth[Door.A] <= Depth[Door.B] : Gate[Door.A] < Gate[Door.B];
            const auto& Source = Map.Chunks[bFromA ? Door.A : Door.B];
            FPcg Position(Request.Seed, "V6CardPosition", Id);
            const double StartAngle = Position.Unit() * 2 * UE_PI;
            TArray<int32> Triangles;
            Triangulate(Source.Outline, Triangles);
            Method = EBreachDoorMethod::Forced;
            for (int32 Try = 0; Try < 40; ++Try)
            {
                const double Angle = StartAngle + Try * 2.399963;
                const FVector2D Point = Quantize(Source.Interior + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) *
                    (110. + 20. * (Try % 22)));
                if (!Contains(Source.Outline, Triangles, Point) || ClearDistance(Source.Outline, Point) < 80 ||
                    Cards.ContainsByPredicate([&](FVector2D Other) { return FVector2D::DistSquared(Other, Point) < 6400; }) ||
                    Map.Markers.ContainsByPredicate([&](const FBreachMapMarker& Marker)
                    {
                        return Marker.Zone == Source.Id && FVector2D::DistSquared(FVector2D(Marker.Position),Point) <
                            (Marker.Role == EBreachMarker::PlayerStart ? 14400 : 3600);
                    })) { continue; }
                Map.PlannedCardsByDoor[Id] = FVector(Point, 16);
                Cards.Add(Point);
                Method = EBreachDoorMethod::Card;
                break;
            }
        }
        Map.PlannedDoorMethods.Add(static_cast<uint8>(Method));
    }
    return true;
}
}
