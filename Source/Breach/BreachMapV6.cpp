#include "BreachMapV6.h"

#include "BreachMapV2Catalog.h"
#include "BreachOperations.h"
#include "BreachRoomFurnishing.h"

namespace BreachMapV6
{
namespace
{
    using namespace BreachMapV2;

    constexpr int32 Ceiling = 400;
    constexpr int32 Tall = 640;
    constexpr int32 DefaultRooms = 65;
    constexpr double SpatialCell = 2400;
    // S01–S25, in the order of the installed room catalog.
    constexpr int32 Bounds[][4] = {
        {4,12,5,15},{5,12,6,16},{8,20,8,25},{4,25,5,30},{4,12,5,18},
        {5,12,5,15},{10,25,12,30},{3,8,4,12},{5,12,6,16},{3,10,4,12},
        {4,14,5,18},{6,18,8,24},{8,22,10,28},{4,12,5,16},{4,25,4,30},
        {8,25,8,30},{3,8,4,12},{5,16,6,22},{15,40,20,50},{10,30,12,40},
        {20,60,25,80},{6,14,7,16},{6,15,8,20},{5,14,6,18},{10,30,12,35}
    };
    constexpr const TCHAR* HallTypes[] = {TEXT("Manutenção"),TEXT("Passagem"),TEXT("Secundário"),
        TEXT("Principal"),TEXT("Integração"),TEXT("Galeria industrial")};

    FRandomStream Stream(uint64 Seed, const ANSICHAR* Domain, int32 Key = 0)
    {
        return FRandomStream(BreachMap::DeriveSeed(static_cast<int32>(Seed), Domain,
            BreachMap::DeriveSeed(static_cast<int32>(Seed >> 32), Domain, Key)));
    }

    FVector2D AngleAxis(double Radians) { return {FMath::Cos(Radians), FMath::Sin(Radians)}; }
    FVector2D Left(FVector2D Axis) { return {-Axis.Y, Axis.X}; }
    FVector2D Quantized(FVector2D Point)
    {
        return {FMath::RoundToDouble(Point.X * 100) / 100, FMath::RoundToDouble(Point.Y * 100) / 100};
    }

    struct FNode
    {
        int32 Wing = 0;
        int32 Parent = INDEX_NONE;
        int32 Room = INDEX_NONE;
        int32 Hall = INDEX_NONE;
        int32 Variant = 0;
        int32 Coverage = 0;
        double Heading = 0;
        double HallMeters = 0;
    };

    struct FPlan
    {
        TArray<FNode> Nodes;
        TArray<int32> WingThemes;
        int32 HallCount = 0;
    };

    template <typename T>
    void Shuffle(TArray<T>& Values, FRandomStream& RandomStream)
    {
        for (int32 I = Values.Num() - 1; I > 0; --I) { Values.Swap(I, RandomStream.RandRange(0, I)); }
    }

    int32 DrawRoom(const FCatalog& Catalog, const FBreachMapDescriptor& Map, int32 Theme,
        const TArray<int32>& Counts, FRandomStream& Draw)
    {
        TArray<double, TInlineAllocator<25>> Weights;
        double Total = 0;
        for (int32 Index = 0; Index < Catalog.Rooms.Num(); ++Index)
        {
            const double Base = FMath::Max(0., Catalog.Rooms[Index].Weights[Map.Profile] / 100.);
            const double Affinity = Theme == INDEX_NONE ? 1. : Catalog.Affinity[Theme][Index];
            const double Weight = FMath::Pow(Base, .5 + Map.Parameters[Identity] * .018) *
                FMath::Lerp(1., Affinity, Map.Parameters[Coherence] / 100.) /
                (1 + Counts[Index] * Map.Parameters[Diversity] * .018);
            Weights.Add(Weight);
            Total += Weight;
        }
        double Pick = Draw.GetFraction() * Total;
        for (int32 Index = 0; Index < Weights.Num(); ++Index)
        {
            if (Weights[Index] > 0 && (Pick -= Weights[Index]) <= 0) { return Index; }
        }
        return Catalog.Rooms.Num() - 1;
    }

    FPlan Plan(const FCatalog& Catalog, const FBreachMapDescriptor& Map, const FRequest& Request,
        TConstArrayView<int32> Params, int32 RoomCount, int32 Halls, bool bRecovery)
    {
        FPlan PlanData;
        PlanData.HallCount = Halls;
        const double Freedom = Map.Parameters[Angular] / 100.;
        auto Wings = Stream(Request.Seed, "V6Wings", Map.AttemptIndex);
        auto Circulation = Stream(Request.Seed, "V6Circulation", Map.AttemptIndex);
        auto Rooms = Stream(Request.Seed, "V6Rooms", Map.AttemptIndex);
        const int32 WingCaps[] = {2,3,4,5,7};
        const int32 MaxWings = FMath::Min(Halls, WingCaps[Map.SizeCategory]);
        const int32 WingCount = Wings.RandRange(FMath::Max(1, MaxWings - 2), MaxWings);
        const double RootHeading = Wings.FRandRange(-180, 180) * UE_PI / 180;
        TArray<double> Lengths;
        const double Central = 13 + 26 * Params[HallLength] / 100.;
        const double Dispersion = Params[HallVariation] / 100.;
        const auto* Config = GetDefault<UBreachMapV6Settings>();
        const double HallScale = Config->HallScale.IsValidIndex(Map.SizeCategory) ?
            FMath::Clamp(Config->HallScale[Map.SizeCategory], .35, 1.5) : 1.;
        for (int32 I = 0; I < Halls; ++I)
        {
            const double Stratum = (I + .15 + .7 * Circulation.GetFraction()) / Halls;
            const double Spread = Stratum < .5 ? 2 * (Stratum - .5) * (Central - 5) :
                2 * (Stratum - .5) * (65 - Central);
            Lengths.Add(FMath::Clamp((Central + Spread * Dispersion) * HallScale, 5., 70.));
        }
        Shuffle(Lengths, Circulation);
        TArray<double> Bearings;
        TArray<int32> Organization;
        TArray<int32> Counts;
        Counts.Init(0, Catalog.Rooms.Num());
        for (int32 W = 0; W < WingCount; ++W)
        {
            const int32 Pattern = Map.Architecture == Hybrid ? 1 + (W % 3) : Map.Architecture;
            Organization.Add(Pattern);
            const double Spread = Pattern == Radial ? W * 360. / WingCount :
                Pattern == Linear ? (W % 2 == 0 ? 0 : 180) : W * 76.;
            Bearings.Add(RootHeading + (Spread + Wings.FRandRange(-25, 25) * Freedom) * UE_PI / 180);
            const int32 Theme = DrawRoom(Catalog, Map, INDEX_NONE, Counts, Rooms);
            PlanData.WingThemes.Add(Theme);
            ++Counts[Theme];
        }
        TArray<int32> LastHall;
        LastHall.Init(INDEX_NONE, WingCount);
        for (int32 I = 0; I < Halls; ++I)
        {
            FNode& Node = PlanData.Nodes.AddDefaulted_GetRef();
            Node.Wing = I % WingCount;
            const int32 Pattern = Organization[Node.Wing];
            Node.Heading = Bearings[Node.Wing];
            if (I > 0)
            {
                if (Pattern == Radial) { Node.Parent = LastHall[Node.Wing] == INDEX_NONE ? 0 : LastHall[Node.Wing]; }
                else if (Pattern == Branched && I > 2 && Circulation.RandRange(0, 2) == 0)
                {
                    Node.Parent = Circulation.RandRange(0, I - 2);
                    Node.Heading += (I % 2 ? 1 : -1) * UE_HALF_PI;
                }
                else { Node.Parent = LastHall[Node.Wing] == INDEX_NONE ? I - 1 : LastHall[Node.Wing]; }
            }
            Node.HallMeters = Lengths[I];
            const double Separation = FMath::Lerp(1.13, .91, Map.Parameters[Compactness] / 100.);
            if (Node.Parent != INDEX_NONE && PlanData.Nodes[Node.Parent].Wing != Node.Wing)
            {
                Node.HallMeters = FMath::Clamp(Node.HallMeters * Separation, 5., 70.);
                Node.Hall = Node.HallMeters >= 32 && Request.Profile >= 3 ? 5 : 4;
            }
            else { Node.Hall = Node.HallMeters < 10 ? 0 : Node.HallMeters < 15 ? 1 : Node.HallMeters < 32 ? 2 : 3; }
            Node.Variant = bRecovery || Circulation.RandRange(0, 99) >= Map.Parameters[Geometry] ? 0 :
                Circulation.RandRange(1, 7);
            if (I == 0 && Pattern == Radial && !bRecovery) { Node.Variant = 3; }
            if (I >= 2 && Node.Variant == 0 && PlanData.Nodes[I - 1].Variant == 0 &&
                PlanData.Nodes[I - 2].Variant == 0 && Node.HallMeters + PlanData.Nodes[I - 1].HallMeters > 68)
            {
                Node.Heading += UE_HALF_PI;
            }
            Node.Coverage = 3;
            LastHall[Node.Wing] = I;
        }
        for (int32 I = 0; I < RoomCount; ++I)
        {
            FNode& Room = PlanData.Nodes.AddDefaulted_GetRef();
            const int32 Hall = I % Halls;
            Room.Parent = Hall;
            Room.Wing = PlanData.Nodes[Hall].Wing;
            const int32 Pattern = Organization[Room.Wing];
            const double Compact = Map.Parameters[Compactness] / 100.;
            if (I >= Halls && Rooms.GetFraction() < .20 + .48 * Compact)
            {
                Room.Parent = I;
            }
            Room.Heading = Bearings[Room.Wing] + ((I / Halls + Hall) % 2 ? 1 : -1) * UE_HALF_PI;
            if (Pattern == Radial) { Room.Heading += UE_PI / 6; }
            Room.Room = DrawRoom(Catalog, Map, PlanData.WingThemes[Room.Wing], Counts, Rooms);
            ++Counts[Room.Room];
        }
        auto Exterior = Stream(Request.Seed, "V6Exterior", Map.AttemptIndex);
        const int32 Outside = Request.Profile == 0 ? 0 : FMath::RoundToInt(RoomCount * Map.Parameters[Outdoor] / 100.);
        for (int32 I = 0; I < Outside; ++I)
        {
            FNode& Yard = PlanData.Nodes.AddDefaulted_GetRef();
            Yard.Parent = Exterior.RandRange(0, Halls - 1);
            Yard.Wing = PlanData.Nodes[Yard.Parent].Wing;
            Yard.Heading = Bearings[Yard.Wing] + UE_HALF_PI;
            Yard.Coverage = Exterior.RandRange(0, 3) == 0 ? 2 : 1;
            Yard.Room = Catalog.Rooms.Num() - 1;
        }
        return PlanData;
    }

    TArray<FVector2D> HallShape(int32 Variant, double Width, double Length)
    {
        const double H = Width * .5;
        const double R = FMath::Max(Width * 1.38, Length * .25);
        if ((Variant == 2 || Variant == 3) && Length >= Width * 3)
        {
            const double X = Length * .5, T = FMath::Max(Width * .62, Length * .20);
            if (Variant == 2) { return {{-X,-H},{X,-H},{X,H},{H,H},{H,T},{-H,T},{-H,H},{-X,H}}; }
            return {{-H,-T},{H,-T},{H,-H},{X,-H},{X,H},{H,H},{H,T},{-H,T},{-H,H},{-X,H},{-X,-H},{-H,-H}};
        }
        if (Variant == 6 && Length >= Width * 2)
        {
            return {{0,0},{Length,0},{Length,Width*.90},{Length*.66,Width*.94},{Length*.30,Width},{0,Width}};
        }
        TArray<FVector2D> Path;
        switch (Variant)
        {
        case 1: Path = {{0,0},{R*2,0},{R*2,R*1.3}}; break;
        case 4: Path = {{0,0},{Length*.8,Length*.6}}; break;
        case 5: Path = {{0,0},{R*1.3,0},{R*1.3,R*1.2},{R*2.6,R*1.2}}; break;
        case 7: Path = {{0,0},{R,0},{R*1.7,R*.2},{R*2.25,R*.65},{R*2.55,R*1.25}}; break;
        default: Path = {{0,0},{Length,0}}; break;
        }
        double Arc = 0;
        for (int32 I = 1; I < Path.Num(); ++I) { Arc += FVector2D::Distance(Path[I - 1], Path[I]); }
        if (Path.Num() > 2 && Length < Width * 4) { Path = {{0,0},{Length,0}}; Arc = Length; }
        for (FVector2D& P : Path) { P *= Length / Arc; }
        TArray<FVector2D> Right, LeftBank;
        for (int32 I = 0; I < Path.Num(); ++I)
        {
            const int32 Before = FMath::Max(0, I - 1), After = FMath::Min(Path.Num() - 1, I + 1);
            const FVector2D A = (Path[Before + 1] - Path[Before]).GetSafeNormal();
            const FVector2D B = (Path[After] - Path[After - 1]).GetSafeNormal();
            const FVector2D Offset = Left(A + B) * (H / (1. + FVector2D::DotProduct(A, B)));
            Right.Add(Path[I] - Offset);
            LeftBank.Add(Path[I] + Offset);
        }
        for (int32 I = LeftBank.Num() - 1; I >= 0; --I) { Right.Add(LeftBank[I]); }
        return Right;
    }

    TArray<FVector2D> MakeShape(const FCatalog& Catalog, const FBreachMapDescriptor& Map, const FNode& Node,
        TConstArrayView<int32> Params,FRandomStream& GeometryStream,bool bSimple,int32 DoorWidth,int32 Program,FString& Form)
    {
        if (Node.Hall != INDEX_NONE)
        {
            constexpr int32 Widths[][2]={{350,420},{350,455},{390,500},{500,700},{500,700},{600,900}};
            const double Width=GeometryStream.FRandRange(Widths[Node.Hall][0],Widths[Node.Hall][1]);
            const int32 Variant = bSimple ? 0 : Node.Variant;
            const int32 Minimum=FMath::Max(DoorWidth,Widths[Node.Hall][0]);
            Form = FString::Printf(TEXT("V6-C%d"), Variant);
            const double StructuralWidth=(FMath::Max(Width,double(Minimum))+154.)/(Variant==6 ? .90 : 1.);
            return HallShape(Variant,StructuralWidth,FMath::Max(Node.HallMeters*100.,StructuralWidth+120.));
        }
        const auto& D = Bounds[Node.Room];
        const auto* Config = GetDefault<UBreachMapV6Settings>();
        const double Scale = Config->RoomScale.IsValidIndex(Map.SizeCategory) ?
            FMath::Clamp(Config->RoomScale[Map.SizeCategory], .2, 1.5) : 1.;
        const double Compact = Map.Parameters[Compactness] / 100.;
        const double RangeScale = FMath::Lerp(1., .77, Compact);
        const FIntPoint Target=Config->FunctionalRoomMinimums.IsValidIndex(Node.Room) ?
            Config->FunctionalRoomMinimums[Node.Room] : FIntPoint(D[2]*100,D[0]*100);
        const double W = FMath::Max(Target.Y+90.,100 * (D[0] + (D[1] - D[0]) * Scale *
            (bSimple ? .34 : RangeScale * GeometryStream.FRandRange(.23, .96))));
        const double L = FMath::Max(Target.X+90.,100 * (D[2] + (D[3] - D[2]) * Scale *
            (bSimple ? .34 : RangeScale * GeometryStream.FRandRange(.23, .96))));
        if (!bSimple && Node.Coverage==0 && W>=680 && L>=760 && Program%3!=0)
        {
            const double X=W*1.16,Y=L*1.15;
            if (Node.Room==12 || Node.Room==15 || Node.Room==19)
            {
                if (Program%3==1)
                {
                    Form=TEXT("V6-U");
                    return {{0,0},{X,0},{X,Y},{X*.70,Y},{X*.70,Y*.71},{X*.30,Y*.71},{X*.30,Y},{0,Y}};
                }
                Form=TEXT("V6-T");
                return {{X*.15,0},{X*.85,0},{X*.85,Y*.57},{X,Y*.57},{X,Y},{0,Y},{0,Y*.57},{X*.15,Y*.57}};
            }
            Form=TEXT("V6-L");
            return {{0,0},{X,0},{X,Y*.73},{X*.72,Y*.73},{X*.72,Y},{0,Y}};
        }
        if (!bSimple && GeometryStream.RandRange(0, 99) < Params[Chamfers])
        {
            const double C = FMath::Min(W, L) * GeometryStream.FRandRange(.09, .19);
            Form = TEXT("V6-Chanfro");
            return {{C,0},{W-C,0},{W,C},{W,L-C},{W-C,L},{C,L},{0,L-C},{0,C}};
        }
        int32 Index = 0;
        if (!bSimple && GeometryStream.RandRange(0, 99) < Map.Parameters[Geometry])
        {
            TArray<int32, TInlineAllocator<24>> Preferred;
            for (int32 I = 2; I < Catalog.Geometries.Num(); ++I)
            {
                if (Catalog.Rooms[Node.Room].Preferred.Contains(Catalog.Geometries[I].Id)) { Preferred.Add(I); }
            }
            if (!Preferred.IsEmpty()) { Index = Preferred[GeometryStream.RandRange(0, Preferred.Num() - 1)]; }
        }
        const auto& GeometryDef = Catalog.Geometries[Index];
        Form = GeometryDef.Id;
        TArray<FVector2D> Points;
        for (const FVector2D& P : GeometryDef.Outline) { Points.Emplace(P.X * W, P.Y * L); }
        return Points;
    }

    struct FPlacement
    {
        int32 Parent;
        int32 ParentEdge;
        int32 OwnEdge;
        double Angle;
        double Rank;
    };

    bool HallHasClearWidth(const TArray<FVector2D>& Outline,double Required)
    {
        for (int32 A=0; A<Outline.Num(); ++A)
        {
            const FVector2D Start=Outline[A], End=Outline[(A+1)%Outline.Num()];
            const double Length=FVector2D::Distance(Start,End);
            if (Length<100.) { continue; }
            const FVector2D Axis=(End-Start)/Length, Normal=Left(Axis);
            for (int32 B=A+2; B<Outline.Num(); ++B)
            {
                if (A==0 && B==Outline.Num()-1) { continue; }
                const FVector2D P=Outline[B]-Start,Q=Outline[(B+1)%Outline.Num()]-Start;
                if (FVector2D::DotProduct((Q-P).GetSafeNormal(),Axis)>-.94) { continue; }
                const double U=FVector2D::DotProduct(P,Axis), V=FVector2D::DotProduct(Q,Axis);
                const double Overlap=FMath::Min(Length,FMath::Max(U,V))-FMath::Max(0.,FMath::Min(U,V));
                const double Distance=FMath::Min(FVector2D::DotProduct(P,Normal),FVector2D::DotProduct(Q,Normal));
                if (Overlap>=70. && Distance>0 && Distance<Required-.5) { return false; }
            }
        }
        return true;
    }

    bool Build(const FCatalog& Catalog, const FRequest& Request, const FPlan& PlanData, TConstArrayView<int32> Params,
        FBreachMapDescriptor& Map, TArray<double>& Clearances, const TAtomic<bool>* Cancel, FString& Error)
    {
        Map.Wings.SetNum(PlanData.WingThemes.Num());
        TArray<FLayoutPolygon> Shapes;
        TMap<FIntPoint, TArray<int32>> Buckets;
        const auto Cell = [](const FVector2D& P)
        {
            return FIntPoint(FMath::FloorToInt(P.X / SpatialCell), FMath::FloorToInt(P.Y / SpatialCell));
        };
        auto Material = Stream(Request.Seed, "V6Materials", Map.AttemptIndex);
        auto Wear = Stream(Request.Seed, "V6Wear", Map.AttemptIndex);
        auto Height = Stream(Request.Seed, "V6Height", Map.AttemptIndex);
        const auto* Dimensions=GetDefault<UBreachMapV6Settings>();
        const int32 DoorWidth=FMath::Clamp(Dimensions->CorridorClearWidth,300,620);
        const int32 HallHeight=FMath::Clamp(Dimensions->CorridorClearHeight,300,620)+100;
        for (int32 Id = 0; Id < PlanData.Nodes.Num(); ++Id)
        {
            if (Cancel && Cancel->Load()) { return false; }
            const FNode& Node = PlanData.Nodes[Id];
            int32 Program=0;
            if (Node.Hall==INDEX_NONE && Node.Coverage==0)
            {
                int32 Ordinal=0;
                for (const auto& Previous : Map.Chunks) { Ordinal+=Previous.Room==Catalog.Rooms[Node.Room].Id; }
                const int32 Count=BreachRoomFurnishing::VariantCount(Node.Room);
                Program=(Stream(Request.Seed,"RoomProgram",Node.Room).RandRange(0,Count-1)+Ordinal)%Count;
            }
            auto RandomStream = Stream(Request.Seed, "V6Footprint", Id + 512 * Map.AttemptIndex);
            bool bPlaced = false;
            for (int32 Pass = 0; Pass < 3 && !bPlaced; ++Pass)
            {
                FString Form;
                const auto Local=MakeShape(Catalog,Map,Node,Params,RandomStream,Pass>0,DoorWidth,Program,Form);
                FLayoutPolygon LocalShape;
                if (!DescribePolygon(Local, LocalShape, true)) { continue; }
                if (Node.Hall!=INDEX_NONE && !HallHasClearWidth(Local,DoorWidth+154.)) { continue; }
                if (Node.Hall == INDEX_NONE && Node.Coverage == 0)
                {
                    const auto& Room = Catalog.Rooms[Node.Room];
                    const FIntPoint Fit=Dimensions->FunctionalRoomMinimums.IsValidIndex(Node.Room) ?
                        Dimensions->FunctionalRoomMinimums[Node.Room] : FIntPoint(0,0);
                    const double UsableMinimum=FMath::Max(Room.MinArea*10000.,double(Fit.X)*Fit.Y);
                    if (LocalShape.Area < UsableMinimum || LocalShape.Clearance * 2 < FMath::Max(Room.MinWidth,double(Fit.Y))) { continue; }
                }
                TArray<FPlacement> Attempts;
                if (Id == 0) { Attempts.Add({INDEX_NONE,0,0,Node.Heading,0}); }
                else for (int32 Parent = 0; Parent < Id; ++Parent)
                {
                    const FBreachChunk& Anchor = Map.Chunks[Parent];
                    if (Pass < 2 && Parent != Node.Parent &&
                        (Anchor.Wing != Node.Wing || (Pass == 0 && Parent >= PlanData.HallCount))) { continue; }
                    for (int32 A = 0; A < Anchor.Outline.Num(); ++A)
                    {
                        const auto D = Anchor.Outline[(A + 1) % Anchor.Outline.Num()] - Anchor.Outline[A];
                        if (D.Size() < DoorWidth + 52) { continue; }
                        const double HeadingBias = FVector2D::DotProduct(-Left(D.GetSafeNormal()), AngleAxis(Node.Heading));
                        for (int32 B = 0; B < Local.Num(); ++B)
                        {
                            const auto Edge = Local[(B + 1) % Local.Num()] - Local[B];
                            if (Edge.Size() < DoorWidth + 52) { continue; }
                            const double Rotation = FMath::Atan2(-D.Y, -D.X) - FMath::Atan2(Edge.Y, Edge.X);
                            const double Frame = Map.Wings[Node.Wing].Chunks.IsEmpty() ? Node.Heading : Map.Wings[Node.Wing].Angle;
                            const double Deviation = FMath::Abs(FMath::Sin(2 * (Rotation - Frame)));
                            const double HallEnd = Node.Hall != INDEX_NONE && Edge.Size() < 850 ? 1.5 : 0.;
                            const double Rank = (Parent == Node.Parent ? 3.5 : 0.) + (Anchor.Wing == Node.Wing ? 1. : 0.) +
                                HeadingBias * 2 + HallEnd + RandomStream.GetFraction() * .7 -
                                Deviation * (1. - Map.Parameters[Angular] / 100.) * 2.2;
                            Attempts.Add({Parent,A,B,Rotation,Rank});
                        }
                    }
                }
                Attempts.StableSort([](const FPlacement& A, const FPlacement& B) { return A.Rank > B.Rank; });
                const int32 Limit = FMath::Min(Attempts.Num(), Pass == 2 ? 2000 : 250);
                for (int32 Option = 0; Option < Limit && !bPlaced; ++Option)
                {
                    if (Cancel && Cancel->Load()) { return false; }
                    const FPlacement& Placement = Attempts[Option];
                    const FVector2D Basis = AngleAxis(Placement.Angle);
                    const auto Rotate = [Basis](const FVector2D& P) { return Basis * P.X + Left(Basis) * P.Y; };
                    const int32 Tries = Placement.Parent == INDEX_NONE ? 1 : 5;
                    for (int32 Step = 0; Step < Tries && !bPlaced; ++Step)
                    {
                        FVector2D Translation = FVector2D::ZeroVector;
                        if (Placement.Parent != INDEX_NONE)
                        {
                            const auto& P = Map.Chunks[Placement.Parent].Outline;
                            const FVector2D A = P[Placement.ParentEdge];
                            const FVector2D Axis = (P[(Placement.ParentEdge + 1) % P.Num()] - A).GetSafeNormal();
                            const double Length = FVector2D::Distance(A, P[(Placement.ParentEdge + 1) % P.Num()]);
                            const double Own = FVector2D::Distance(Local[Placement.OwnEdge], Local[(Placement.OwnEdge + 1) % Local.Num()]);
                            const double Half = DoorWidth * .5 + 26;
                            const double Range = (Length + Own) * .5 - Half * 2;
                            const double StepOffsets[] = {0.,-.93,.93,-.46,.46};
                            const double Scale = Map.Parameters[Offset] / 100.;
                            double Offset = (Length - Own) * .5 + Range * (StepOffsets[Step] * Scale +
                                RandomStream.FRandRange(-.13,.13) * Scale);
                            const double Grid = Map.Wings[Node.Wing].StepCm;
                            if (RandomStream.RandRange(0, 99) < Map.Parameters[Coherence])
                            {
                                Offset = FMath::GridSnap(Offset, Grid);
                            }
                            Offset = FMath::Clamp(Offset, 2 * Half - Own, Length - 2 * Half);
                            Translation = A + Axis * (Offset + Own) - Rotate(Local[Placement.OwnEdge]);
                        }
                        TArray<FVector2D> Outline;
                        FLayoutPolygon Shape = LocalShape;
                        Shape.Bounds = FBox2D(ForceInit);
                        for (const FVector2D& Vertex : Local)
                        {
                            const auto Point = Quantized(Translation + Rotate(Vertex));
                            Outline.Add(Point);
                            Shape.Bounds += Point;
                        }
                        Shape.Interior = Quantized(Translation + Rotate(LocalShape.Interior));
                        TSet<int32> Visited;
                        bool bOverlap = false;
                        const FIntPoint Low = Cell(Shape.Bounds.Min), High = Cell(Shape.Bounds.Max);
                        for (int32 X = Low.X; X <= High.X && !bOverlap; ++X)
                        for (int32 Y = Low.Y; Y <= High.Y && !bOverlap; ++Y)
                        {
                            const auto* Near = Buckets.Find(FIntPoint(X, Y));
                            if (!Near) { continue; }
                            for (int32 Other : *Near)
                            {
                                bool bSeen;
                                Visited.Add(Other, &bSeen);
                                if (!bSeen && IntersectsPolygon(Outline, Shape, Map.Chunks[Other].Outline, Shapes[Other]))
                                {
                                    bOverlap = true;
                                    break;
                                }
                            }
                        }
                        if (bOverlap) { continue; }
                        FBreachChunk& Chunk = Map.Chunks.AddDefaulted_GetRef();
                        Chunk.Id = Chunk.Zone = Id;
                        Chunk.Wing = Node.Wing;
                        Chunk.Outline = MoveTemp(Outline);
                        Chunk.Interior = Shape.Interior;
                        Chunk.Angle = Placement.Angle;
                        Chunk.ModuleId = FName(*Form);
                        if (Placement.Parent != INDEX_NONE && !AddPlannedDoor(Map, Placement.Parent, Placement.ParentEdge,
                            Id, Placement.OwnEdge, DoorWidth, Request.Seed))
                        {
                            Map.Chunks.Pop();
                            continue;
                        }
                        Chunk.Coverage = Node.Coverage;
                        Chunk.MaterialVariant = Material.RandRange(0,2);
                        const bool bTall=Node.Coverage==0 && Height.RandRange(0,99)<Map.Parameters[TallRooms];
                        Chunk.CeilingHeight=Node.Hall!=INDEX_NONE ? HallHeight :
                            bTall || Node.Room==19 || Node.Room==20 ? FMath::Max(Tall,Map.FloorHeight) : Map.FloorHeight;
                        for (int32 Tick = 0; Tick < 3; ++Tick) { Chunk.Degradation += Wear.RandRange(0,99) < Map.Parameters[Degradation]; }
                        if (Node.Hall != INDEX_NONE) { Chunk.Corridor = HallTypes[Node.Hall]; }
                        else if (Node.Coverage == 0)
                        {
                            Chunk.Room = Catalog.Rooms[Node.Room].Id;
                            Chunk.Kit = Catalog.Rooms[Node.Room].Kit;
                            Chunk.MaterialVariant=Program;
                        }
                        auto& Wing = Map.Wings[Node.Wing];
                        if (Wing.Chunks.IsEmpty()) { Wing.Origin = Chunk.Outline[0]; Wing.Angle = Placement.Angle; }
                        Wing.Chunks.Add(Id);
                        Map.AreaM2 += Shape.Area / 10000;
                        Clearances.Add(Shape.Clearance);
                        Shapes.Add(MoveTemp(Shape));
                        for (int32 X = Low.X; X <= High.X; ++X)
                        for (int32 Y = Low.Y; Y <= High.Y; ++Y) { Buckets.FindOrAdd(FIntPoint(X,Y)).Add(Id); }
                        bPlaced = true;
                    }
                }
            }
            if (!bPlaced)
            {
                Error = FString::Printf(TEXT("Sem espaço para o ambiente planejado %d/%d (ala %d)."), Id+1, PlanData.Nodes.Num(), Node.Wing+1);
                return false;
            }
        }
        return true;
    }

    TArray<double> Distances(const FBreachMapDescriptor& Map, int32 Start)
    {
        const int32 Count = Map.Chunks.Num();
        TArray<double> Result;
        Result.Init(TNumericLimits<double>::Max(), Count);
        TBitArray<> Closed(false, Count);
        Result[Start] = 0;
        for (int32 Step = 0; Step < Count; ++Step)
        {
            int32 Here = INDEX_NONE;
            for (int32 I = 0; I < Count; ++I)
            {
                if (!Closed[I] && (Here == INDEX_NONE || Result[I] < Result[Here])) { Here = I; }
            }
            if (Here == INDEX_NONE) { break; }
            Closed[Here] = true;
            for (const auto& Door : Map.Connections)
            {
                const int32 Other = Door.A == Here ? Door.B : Door.B == Here ? Door.A : INDEX_NONE;
                if (Other == INDEX_NONE || Closed[Other]) { continue; }
                const double Distance = FVector2D::Distance(Map.Chunks[Here].Interior, Door.Opening) +
                    FVector2D::Distance(Map.Chunks[Other].Interior, Door.Opening);
                Result[Other] = FMath::Min(Result[Other], Result[Here] + Distance);
            }
        }
        return Result;
    }

    bool AssignInsertion(const FCatalog& Catalog, const FRequest& Request, FBreachMapDescriptor& Map,
        const TArray<double>& Clearances, FString& Error)
    {
        TArray<int32> Degree;
        Degree.Init(0, Map.Chunks.Num());
        for (const auto& Door : Map.Connections) { ++Degree[Door.A]; ++Degree[Door.B]; }
        TArray<int32> Starts, Leaves;
        for (const auto& Chunk : Map.Chunks)
        {
            if (Chunk.Coverage != 0 || !Chunk.Corridor.IsEmpty()) { continue; }
            if (Clearances[Chunk.Id] >= 195) { Starts.Add(Chunk.Id); }
            if (Degree[Chunk.Id] == 1 && Clearances[Chunk.Id] >= 145) { Leaves.Add(Chunk.Id); }
        }
        if (Starts.IsEmpty() || Leaves.Num() < 2)
        {
            Error = TEXT("A planta não oferece inserção de equipa e dois terminais funcionais.");
            return false;
        }
        AddArchitecturalConnections(Catalog, Request.Seed, Map);
        auto Insertion = Stream(Request.Seed, "V6Insertion", Request.InsertionRoll);
        Shuffle(Starts, Insertion);
        const double MinExit = FMath::Clamp(GetDefault<UBreachMapV6Settings>()->ExitDistancePercent,0,100)/100.;
        for (int32 Start : Starts)
        {
            const TArray<double> Dist = Distances(Map, Start);
            double Farthest = 0;
            for (double Distance : Dist) { Farthest = FMath::Max(Farthest, Distance); }
            TArray<int32> Exits;
            for (int32 Leaf : Leaves)
            {
                if (Leaf == Start || Dist[Leaf] < Farthest * MinExit) { continue; }
                if (!Map.Connections.ContainsByPredicate([&](const FBreachConnection& Edge)
                    { return (Edge.A == Leaf && Edge.B == Start) || (Edge.B == Leaf && Edge.A == Start); }))
                {
                    Exits.Add(Leaf);
                }
            }
            if (Exits.IsEmpty()) { continue; }
            Shuffle(Exits, Insertion);
            for (int32 Exit : Exits)
            {
                TArray<int32> Terminals = Leaves;
                Terminals.Remove(Start);
                Terminals.Remove(Exit);
                if (Terminals.IsEmpty()) { continue; }
                const int32 Containment = Terminals[Insertion.RandRange(0, Terminals.Num()-1)];
                int32 Power = INDEX_NONE;
                for (const auto& Chunk : Map.Chunks)
                {
                    const int32 Id = Chunk.Id;
                    if (Chunk.Coverage != 0 || !Chunk.Corridor.IsEmpty() || Id == Start || Id == Exit || Id == Containment) { continue; }
                    if (Power == INDEX_NONE || Dist[Id] < Dist[Power]) { Power = Id; }
                }
                if (Power == INDEX_NONE) { continue; }
                TArray<int32> Order{Start, Power};
                for (int32 I = 0; I < Map.Chunks.Num(); ++I)
                {
                    if (I != Start && I != Power && I != Containment && I != Exit) { Order.Add(I); }
                }
                Order.Add(Containment);
                Order.Add(Exit);
                TArray<int32> Inverse;
                Inverse.SetNum(Order.Num());
                TArray<FBreachChunk> Ordered;
                Ordered.Reserve(Order.Num());
                for (int32 I = 0; I < Order.Num(); ++I)
                {
                    Inverse[Order[I]] = I;
                    FBreachChunk& Chunk = Ordered.Add_GetRef(MoveTemp(Map.Chunks[Order[I]]));
                    Chunk.Id = Chunk.Zone = I;
                }
                Map.Chunks = MoveTemp(Ordered);
                for (auto& Door : Map.Connections) { Door.A = Inverse[Door.A]; Door.B = Inverse[Door.B]; }
                for (auto& Wing : Map.Wings) { for (int32& Id : Wing.Chunks) { Id = Inverse[Id]; } }
                for (auto& Wall : Map.Walls) { Wall.Chunk = Inverse[Wall.Chunk]; }
                Map.InsertionRouteMeters = Dist[Exit] / 100.;
                return true;
            }
        }
        Error = TEXT("Sem rota de extração compatível com a distância mínima.");
        return false;
    }

    double Score(const FCatalog& Catalog, const FPlan& PlanData, FBreachMapDescriptor& Map)
    {
        FBox2D Box(ForceInit);
        TSet<FName> Shapes;
        TMap<FString, int32> RoomIds;
        TArray<int32> Degrees;
        Degrees.Init(0, Map.Chunks.Num());
        for (int32 Index=0; Index<Catalog.Rooms.Num(); ++Index) { RoomIds.Add(Catalog.Rooms[Index].Id, Index); }
        int32 Direct = 0, Intersections = 0, Leaves = 0;
        double Theme = 0;
        for (const auto& Door : Map.Connections)
        {
            ++Degrees[Door.A];
            ++Degrees[Door.B];
            const int32* A = RoomIds.Find(Map.Chunks[Door.A].Room);
            const int32* B = RoomIds.Find(Map.Chunks[Door.B].Room);
            if (A && B) { ++Direct; Theme += FMath::Min(1., Catalog.Affinity[*A][*B] / 1.45); }
        }
        for (const auto& Chunk : Map.Chunks)
        {
            for (const auto& Point : Chunk.Outline) { Box += Point; }
            Shapes.Add(Chunk.ModuleId);
            Intersections += !Chunk.Corridor.IsEmpty() && Degrees[Chunk.Id] > 2;
            Leaves += Degrees[Chunk.Id] == 1;
        }
        Map.Occupancy = Map.AreaM2 * 10000 / FMath::Max(1., Box.GetArea());
        Map.CorridorCount = PlanData.HallCount;
        Map.CorridorClasses.Init(0,4);
        for (const auto& Node : PlanData.Nodes)
        {
            if (Node.Hall == INDEX_NONE) { continue; }
            ++Map.CorridorClasses[Node.HallMeters < 15 ? 0 : Node.HallMeters < 32 ? 1 : Node.HallMeters < 60 ? 2 : 3];
            Map.LongestCorridorMeters = FMath::Max(Map.LongestCorridorMeters, Node.HallMeters);
        }
        const auto Unit = [](double V) { return FMath::Clamp(V, 0., 1.); };
        int32 Groups = 0;
        for (int32 Count : Map.CorridorClasses) { Groups += Count > 0; }
        const int32 Cycles = Map.Connections.Num() - Map.Chunks.Num() + 1;
        const double Expected = .13 + .46 * Map.Parameters[Compactness] / 100.;
        return 15 * Unit(.52 + Intersections * .14 + Map.Wings.Num() * .09) +
            20 * Unit(.5 + Groups * .15) +
            15 * Unit(1. - FMath::Abs(Expected - Map.Occupancy)) +
            10 * Unit(Shapes.Num() / FMath::Max(3., Map.Chunks.Num() * .16)) +
            10 * (Direct ? Theme / Direct : .65) +
            10 * Unit(.4 + Cycles * .15 + Direct * .025) +
            10 * Unit(.55 + Leaves * .025 + Intersections * .05) +
            10 * Unit(1. - FMath::Abs(Map.TargetChunks - Map.Chunks.Num()) * .08);
    }
}

const TCHAR* OrganizationLabel(int32 Value)
{
    const TCHAR* Names[] = {TEXT("Aleatória"),TEXT("Linear"),TEXT("Ramificada"),TEXT("Radial"),TEXT("Híbrida")};
    return Names[FMath::Clamp(Value,0,4)];
}

const TCHAR* PresetLabel(int32 Value)
{
    const TCHAR* Names[] = {TEXT("Misto"),TEXT("Compacta"),TEXT("Corredores longos"),TEXT("Aleatório"),TEXT("Personalizado")};
    return Names[FMath::Clamp(Value,0,4)];
}

const TCHAR* ExtraLabel(int32 Value)
{
    const TCHAR* Names[] = {TEXT("Quantidade de salas"),TEXT("Comprimento de corredores"),
        TEXT("Variação de comprimento"),TEXT("Frequência de chanfros")};
    return Names[FMath::Clamp(Value,0,3)];
}

int32 DefaultExtra(int32 Extra, int32 Preset)
{
    if (Extra == RoomDensity) { return DefaultRooms; }
    if (Extra == Chamfers) { return 45; }
    if (Extra == HallLength) { return Preset == Compact ? 25 : Preset == LongHalls ? 80 : 50; }
    return Preset == Compact ? 70 : Preset == LongHalls ? 80 : 75;
}

bool Generate(const BreachMapV2::FRequest& Request, FBreachMapDescriptor& Out, FString& Error,
    const TAtomic<bool>* Cancel)
{
    using namespace BreachMapV2;
    Out = {};
    const FCatalog* Catalog = GetCatalog(Error);
    if (!Catalog) { return false; }
    if (!Catalog->Profiles.IsValidIndex(Request.Profile) || Catalog->Rooms.Num() != UE_ARRAY_COUNT(Bounds))
    {
        Error = TEXT("Perfil ou catálogo de salas incompatível com os envelopes V6.");
        return false;
    }
    if ((!Request.Overrides.IsEmpty() && Request.Overrides.Num() != ParameterCount) ||
        (!Request.Architectural.IsEmpty() && Request.Architectural.Num() != ExtraCount))
    {
        Error = TEXT("Quantidade de parâmetros V6 inválida.");
        return false;
    }
    const auto* Config = GetDefault<UBreachMapV6Settings>();
    const auto& Profile = Catalog->Profiles[Request.Profile];
    const int32 Size = Request.Size == INDEX_NONE ? Profile.Size : Request.Size;
    if (!FMath::IsWithinInclusive(Size, 0, 4)) { Error = TEXT("Tamanho V6 inválido."); return false; }
    TArray<int32> Parameters = Profile.Defaults;
    TArray<int32> Params;
    const int32 Preset = FMath::Clamp(Request.Preset,0,4);
    auto PresetStream = Stream(Request.Seed, "V6Preset");
    Parameters[Coherence] = 70;
    Parameters[Loops] = 65;
    Parameters[Corridor] = Preset == Compact ? 40 : Preset == LongHalls ? 65 :
        Preset == Seeded ? PresetStream.RandRange(34,81) : 60;
    Parameters[Compactness] = Preset == Compact ? 75 : Preset == LongHalls ? 30 :
        Preset == Seeded ? PresetStream.RandRange(24,78) : 40;
    for (int32 I=0; I<ParameterCount; ++I)
    {
        if (Request.Overrides.IsValidIndex(I) && Request.Overrides[I] != INDEX_NONE)
        {
            Parameters[I] = FMath::Clamp(Request.Overrides[I],0,I == Corridor ? 100 : ParameterMax(Request.Profile,I));
        }
    }
    for (int32 I=0; I<ExtraCount; ++I)
    {
        int32 Value = DefaultExtra(I, Preset);
        if (Preset == Seeded && I == HallLength) { Value = PresetStream.RandRange(23,82); }
        if (Preset == Seeded && I == HallVariation) { Value = PresetStream.RandRange(55,86); }
        if (Request.Architectural.IsValidIndex(I) && Request.Architectural[I] != INDEX_NONE) { Value = Request.Architectural[I]; }
        Params.Add(FMath::Clamp(Value,0,100));
    }
    const FIntPoint Defaults[] = {{6,10},{11,13},{14,19},{20,30},{46,65}};
    const FIntPoint Range = Config->Budgets.IsValidIndex(Size) ? Config->Budgets[Size] : Defaults[Size];
    auto Budget = Stream(Request.Seed, "V6Budget");
    const int32 Low = FMath::Clamp(Range.X,6,65), High = FMath::Clamp(Range.Y,Low,65);
    const int32 Base = Budget.RandRange(Low,High);
    const int32 Rooms = FMath::RoundToInt(FMath::Lerp(double(FMath::RoundToInt(Base * .85)),
        double(FMath::RoundToInt(Base * 2.20)), Params[RoomDensity]/100.));
    const int32 Halls = FMath::Max(2, FMath::RoundToInt(Base * (.18 + .23 * Parameters[Corridor]/100.)));
    int32 Architecture = FMath::Clamp(Request.Organization,0,4);
    if (Architecture == Random)
    {
        auto Pattern = Stream(Request.Seed, "V6Organization");
        TArray<int32> Weights;
        int32 Total = 0;
        for (int32 I=0; I<4; ++I)
        {
            const int32 Weight = Config->OrganizationWeights.IsValidIndex(I) ? FMath::Clamp(Config->OrganizationWeights[I],0,1000) : 25;
            Weights.Add(Weight);
            Total += Weight;
        }
        Architecture = Pattern.RandRange(1,4);
        if (Total > 0)
        {
            int32 Value = Pattern.RandRange(1,Total);
            for (int32 I=0; I<Weights.Num(); ++I) { if ((Value -= Weights[I]) <= 0) { Architecture = I+1; break; } }
        }
    }
    TArray<FString> Rejected;
    const int32 Candidates = FMath::Clamp(Config->Candidates,3,5);
    for (int32 Attempt = 0; Attempt <= Candidates; ++Attempt)
    {
        if (Cancel && Cancel->Load()) { return false; }
        if (Request.PreferredAttempt != INDEX_NONE && Attempt != Request.PreferredAttempt) { continue; }
        if (Attempt == Candidates && !Out.Chunks.IsEmpty()) { break; }
        FBreachMapDescriptor Map;
        Map.GeneratorVersion = Version;
        Map.CatalogVersion = 2;
        Map.ConfigHash = Catalog->Hash;
        Map.MasterSeed = FString::Printf(TEXT("%llu"), Request.Seed);
        Map.WorldSeed = static_cast<int32>(Request.Seed ^ (Request.Seed >> 32));
        Map.Profile = Request.Profile;
        Map.SizeCategory = Size;
        Map.RequestedSize = Request.Size;
        Map.AttemptIndex = Attempt;
        Map.FloorHeight = FMath::Max(Ceiling,FMath::Clamp(Config->CorridorClearHeight,300,620)+100);
        Map.Parameters = Parameters;
        Map.Overrides = Request.Overrides;
        Map.Architecture = Architecture;
        Map.RequestedArchitecture = Request.Organization;
        Map.GenerationPreset = Preset;
        Map.ArchitectureOverrides = Request.Architectural;
        Map.InsertionRoll = Request.InsertionRoll;
        const FPlan PlanData = Plan(*Catalog, Map, Request, Params, Rooms, Halls, Attempt == Candidates);
        Map.MinChunks = Map.MaxChunks = Map.TargetChunks = PlanData.Nodes.Num();
        TArray<double> Clearances;
        FBreachOpPlan Operation;
        FString Reason;
        if (!Build(*Catalog, Request, PlanData, Params, Map, Clearances, Cancel, Reason) ||
            !AssignInsertion(*Catalog, Request, Map, Clearances, Reason) ||
            !FinishArchitecturalLayout(Request, *Catalog, Map, Reason) ||
            !BreachOperations::Plan(Map, Request.Operation, Request.Hydraulic, Operation, Reason))
        {
            if (Cancel && Cancel->Load()) { return false; }
            Rejected.Add(FString::Printf(TEXT("%d: %s"), Attempt+1, *Reason));
            continue;
        }
        const int32 Minimum=FMath::Clamp(Config->CorridorClearWidth,300,620);
        if (Map.Chunks.ContainsByPredicate([&](const auto& Chunk)
        {
            return !Chunk.Corridor.IsEmpty() && (Chunk.CeilingHeight<400 || !HallHasClearWidth(Chunk.Outline,Minimum+154.));
        }) || Map.Connections.ContainsByPredicate([&](const auto& Door)
        {
            return Door.Size.X<Minimum && (!Map.Chunks[Door.A].Corridor.IsEmpty() || !Map.Chunks[Door.B].Corridor.IsEmpty());
        }))
        {
            Rejected.Add(FString::Printf(TEXT("%d: folga final de corredor ou acesso insuficiente"),Attempt+1));
            continue;
        }
        Map.ArchitectureScore = Score(*Catalog, PlanData, Map);
        if (Out.Chunks.IsEmpty() || Map.ArchitectureScore > Out.ArchitectureScore) { Out = MoveTemp(Map); }
    }
    Out.RejectedCandidates = MoveTemp(Rejected);
    if (Out.Chunks.IsEmpty())
    {
        Error = FString::Printf(TEXT("V6 · Seed %llu · %s"), Request.Seed, *FString::Join(Out.RejectedCandidates,TEXT(" | ")));
        return false;
    }
    Out.LayoutHash = BreachMap::HashLayout(Out);
    return true;
}
}
