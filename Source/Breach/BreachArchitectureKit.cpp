#include "BreachArchitectureKit.h"

#include "BreachBrand.h"
#include "BreachDamageSector.h"
#include "BreachOrbitalVista.h"

namespace BreachArchitectureKit
{
namespace
{
    const FLinearColor Shadow(.048f, .061f, .065f);
    const FLinearColor Edge(.15f, .19f, .205f);
    const FLinearColor Bolt(.24f, .27f, .275f);
    const FLinearColor Frost(.81f, .86f, .88f);
    const FLinearColor Amber(.82f,.46f,.16f);
    const FLinearColor Wine(.205f,.058f,.062f);
    const FLinearColor Duct(.26f,.26f,.239f);

    struct FPalette
    {
        FLinearColor Main;
        FLinearColor Lower;
        FLinearColor Accent;
    };

    FPalette Palette(const FBreachChunk& Room, int32 Profile)
    {
        const FLinearColor Profiles[] = {{.39f,.385f,.363f}, {.365f,.382f,.34f}, {.41f,.373f,.31f},
            {.36f,.386f,.37f}, {.39f,.39f,.365f}, {.34f,.365f,.392f}};
        const int32 Type = FCString::Atoi(*Room.Room.Mid(1));
        const bool bClinical = Type == 12 || Type == 13 || Type == 17 || Type == 22;
        const bool bSecure = Type == 10 || Type == 16 || Type == 18;
        const float Condition = Room.Degradation == 3 ? .65f : Room.Degradation == 2 ? .79f : 1.f;
        const FLinearColor Base = Profiles[FMath::Clamp(Profile, 0, UE_ARRAY_COUNT(Profiles)-1)];
        const FLinearColor ProgramColors[]={FLinearColor(1.f,.98f,.93f),FLinearColor(.89f,1.04f,1.f),
            FLinearColor(.94f,.95f,1.07f)};
        const auto& ProgramTone=ProgramColors[FMath::Max(Room.MaterialVariant,0)%3];
        return {(IsLaboratory(Room) ? FLinearColor(.48f,.457f,.412f) : Base) * ProgramTone * Condition,
            (bClinical ? FLinearColor(.237f,.256f,.243f) : FLinearColor(.235f,.231f,.21f)) * Condition,
            bClinical || bSecure ? Wine : FLinearColor(.25f,.185f,.09f)};
    }

    bool Contains(TConstArrayView<FVector2D> Outline, const FVector2D& P)
    {
        bool bInside = false;
        for (int32 I = 0; I < Outline.Num(); ++I)
        {
            const FVector2D& A = Outline[I];
            const FVector2D& B = Outline[(I+1)%Outline.Num()];
            if ((A.Y > P.Y) != (B.Y > P.Y) &&
                P.X < A.X + (P.Y-A.Y) * (B.X-A.X)/(B.Y-A.Y)) { bInside = !bInside; }
        }
        return bInside;
    }
}

bool DressWall(const FBreachWallSpan& Wall,const FBreachChunk& Room,const FVector2D& Inward,
    int32 Profile,int32 Seed,bool bClaw,FPlace Place,FPlaceOriented Oriented)
{
    const FVector2D Delta = Wall.To - Wall.From;
    const double Length = Delta.Size();
    if (Wall.bWindow || Length < 63 || Wall.Height < 90) { return false; }
    const FPalette Colors = Palette(Room, Profile);
    const FVector2D Axis = Delta / Length;
    const double Yaw = FMath::Atan2(Axis.Y, Axis.X);
    const bool bCorridor = !Room.Corridor.IsEmpty();
    const double DesiredWidth = bCorridor ? 215. : 268.;
    const int32 SpanCount = FMath::Clamp(FMath::CeilToInt(Length / DesiredWidth), 1, 18);
    const double Width = Length / SpanCount;
    const double Floor = Wall.Bottom;
    const double Height = Wall.Height;
    FRandomStream Draw(Seed);
    if (Wall.Bottom > 0)
    {
        const FVector2D Center = (Wall.From + Wall.To) * .5;
        Place(Stone, FVector(Center + Inward * 11, Floor + Height * .47),
            FVector(Length-8, 16, Height-12), Yaw, Colors.Lower);
        return false;
    }

    const int32 MarkBay=bClaw && Width>=153 ? SpanCount/2 : INDEX_NONE;
    bool bMarked=false;
    for (int32 Bay = 0; Bay < SpanCount; ++Bay)
    {
        const FVector2D Center = Wall.From + Axis * (Width * (Bay + .5));
        const auto Panel = [&](double Offset, double Depth, double Z, double W, double Thickness, double H,
            const FLinearColor& Tint, const TCHAR* Mesh = Chamfer)
        {
            Place(Mesh, FVector(Center + Axis * Offset + Inward * Depth, Z),
                FVector(W, Thickness, H), Yaw, Tint);
        };

        const double Skirt = FMath::Min(Height*.28, 99.);
        const double Crown = FMath::Clamp(Height*.14, 18., 68.);
        const double MidHeight = Height-Skirt-Crown;
        Panel(0, 19, Skirt*.54, Width-3, 27, Skirt*.91, Colors.Lower, Stone);
        Panel(0, 21, Height-Crown*.48, Width-2, 29, Crown*.79, Colors.Lower, Stone);
        Panel(0, 14, 4, Width, 10, 8, Shadow);
        Panel(0, 14, Height-4, Width, 10, 8, Shadow);
        if (Bay < SpanCount-1)
        {
            Panel(Width*.5, 16, Height*.5, 10, 11, Height-12, Colors.Lower);
        }

        const bool bMissingFacing = Room.Degradation >= 3 && Draw.RandRange(0,4) == 0;
        const int32 Variation = Draw.RandRange(0, 4);
        const FLinearColor PanelColor = (Variation == 0 ? Colors.Lower : Colors.Main);
        const double MidZ = Skirt + MidHeight*.49;
        if (bMissingFacing && Bay!=MarkBay)
        {
            Panel(0, 13, MidZ, Width-13, 7, MidHeight-15, Shadow);
            for (double Rail : {-.31, .31})
            {
                Panel(Rail*Width, 21, MidZ, 10, 15, MidHeight-20, Edge);
            }
            Panel(0, 20, MidZ+MidHeight*.18, Width-23, 11, 17, Colors.Accent);
        }
        else
        {
            const double Relief = Variation == 1 ? 29. : 24.;
            Panel(0, 15, MidZ, Width-3, 17, MidHeight-6, Shadow);
            Panel(0, Relief, MidZ, Width-14, 18, MidHeight-18, PanelColor, Stone);
            if (Bay==MarkBay && MidHeight>=115)
            {
                FRandomStream MarkRandom(BreachMap::DeriveSeed(Seed,"ClawMark",Bay));
                const double Low=FMath::Max(Skirt+18.,154.);
                const double High=Height-Crown-16.;
                const double MarkHeight=FMath::Min(High-Low-4.,double(MarkRandom.FRandRange(70.f,112.f)));
                const double MarkWidth=FMath::Min(Width-38.,MarkHeight*1.22);
                if (MarkHeight>=44. && MarkWidth>=48.)
                {
                    const FVector Base(Center+Inward*(Relief+9.24),(High+Low)*.5);
                    const FVector X=FVector(Axis,0)*(FVector2D::CrossProduct(Axis,Inward)>0 ? -1. : 1.);
                    const FQuat Rotation=FRotationMatrix::MakeFromXY(X,FVector::UpVector).ToQuat();
                    bMarked=Oriented(BreachDamage::ClawMark,Base,FVector(MarkWidth,MarkHeight,.08),Rotation,PanelColor);
                }
            }
            else if (Width > 125 && Height >= 265)
            {
                const double BandZ = FMath::Clamp(141.,Skirt+30.,Height-Crown-22.);
                for (double Z : {BandZ,BandZ-15.})
                {
                    Panel(0, Relief+9.6, Z, Width-15, 1.4, Z == BandZ ? 9 : 5, Colors.Accent, Stone);
                }
                if (Variation == 1 || (bCorridor && Bay % 3 == 1))
                {
                    const double VentZ = FMath::Min(Height-Crown-26., MidZ+MidHeight*.24);
                    Panel(0, Relief+7, VentZ, Width*.69, 10, 42, Shadow);
                    for (int32 Slat = -2; Slat <= 2; ++Slat)
                    {
                        Panel(0, Relief+13, VentZ + Slat*7, Width*.61, 9, 3, Edge, SmallDetail);
                    }
                }
                else
                {
                    Panel(0, Relief+8, MidZ + MidHeight*.24, Width*.72, 5,
                        6, Variation == 4 ? Colors.Accent : Edge, SmallDetail);
                    if (Variation == 4)
                    {
                        Panel(Width*.25, Relief+10, MidZ, Width*.18, 7, 31, Shadow);
                        Panel(Width*.25, Relief+14, MidZ+7, 14, 3, 4, Colors.Accent, SmallDetail);
                    }
                }
                if (Variation % 2 == 0)
                {
                    for (double Side : {-1.,1.})
                    {
                        Panel(Side * (Width*.5-20), Relief+10, Skirt+15, 5, 5, 5, Bolt);
                    }
                }
            }
        }
        if (Bay < SpanCount-1 && Width >= 102 && (Bay % 2 == 1 || bCorridor))
        {
            Panel(Width*.5, 24, Height*.5, 12, 32, Height-8, Edge);
            Panel(Width*.5, 35, Skirt*.64, 18, 24, Skirt*.73, Shadow);
        }
    }
    return bMarked;
}

void DressHorizontal(const FBreachChunk& Room, int32 Ceiling, const TArray<FVector2D>& Fixtures,
    int32 Profile, int32 Seed, FPlace Place)
{
    const bool bCovered = Room.Coverage != 1;
    const bool bCorridor = !Room.Corridor.IsEmpty();
    const FPalette Colors = Palette(Room, Profile);
    const FVector2D U(FMath::Cos(Room.Angle), FMath::Sin(Room.Angle));
    const FVector2D V(-U.Y, U.X);
    TArray<FVector2D, TInlineAllocator<16>> Outline;
    FBox2D Bounds(ForceInit);
    for (const FVector2D& P : Room.Outline)
    {
        const FVector2D Q = P - Room.Interior;
        const FVector2D Local(FVector2D::DotProduct(Q,U), FVector2D::DotProduct(Q,V));
        Outline.Add(Local);
        Bounds += Local;
    }
    if (Outline.Num() < 3) { return; }
    const auto World = [&](const FVector2D& Local) { return Room.Interior + U*Local.X + V*Local.Y; };
    FRandomStream Draw(Seed);
    for (int32 Orientation = 0; Orientation < 2; ++Orientation)
    {
        const auto Axis = [Orientation](const FVector2D& P) { return Orientation == 0 ? P.X : P.Y; };
        const auto Side = [Orientation](const FVector2D& P) { return Orientation == 0 ? P.Y : P.X; };
        const auto Pos = [Orientation](double A, double B)
        {
            return Orientation == 0 ? FVector2D(A,B) : FVector2D(B,A);
        };
        const double Step = FMath::Max(bCorridor ? 290. : 332., (Side(Bounds.Max) - Side(Bounds.Min)) / 25.);
        const double Start = FMath::FloorToDouble(Side(Bounds.Min)/Step)*Step + Step*.54;
        const double Yaw = Room.Angle + Orientation * UE_HALF_PI;
        int32 Line = 0;
        for (double Fixed = Start; Fixed < Side(Bounds.Max); Fixed += Step, ++Line)
        {
            TArray<double, TInlineAllocator<16>> Crossings;
            for (int32 I=0; I<Outline.Num(); ++I)
            {
                const auto& A = Outline[I];
                const auto& B = Outline[(I+1)%Outline.Num()];
                if ((Side(A) <= Fixed) == (Side(B) <= Fixed)) { continue; }
                Crossings.Add(FMath::Lerp(Axis(A), Axis(B), (Fixed-Side(A))/(Side(B)-Side(A))));
            }
            Crossings.Sort();
            for (int32 I=0; I+1<Crossings.Num(); I+=2)
            {
                const double Length = Crossings[I+1] - Crossings[I];
                if (Length < 100) { continue; }
                const FVector2D Center = World(Pos((Crossings[I+1]+Crossings[I])*.5, Fixed));
                Place(FloorJoint, FVector(Center,.32), FVector(Length-46, 2.25, .56), Yaw, Shadow);
                if (bCovered)
                {
                    const bool bStructural = Line % 3 == 0;
                    const double Depth = bStructural ? 22. : 8.;
                    Place(Chamfer, FVector(Center,Ceiling-Depth*.5), FVector(Length-14, bStructural ? 32 : 11, Depth),
                        Yaw, bStructural ? Edge : Shadow);
                }
            }
        }
    }
    if (!bCovered) { return; }
    const bool bLaboratory = IsLaboratory(Room);
    const bool bAlongX = bCorridor || Bounds.GetSize().X >= Bounds.GetSize().Y;
    const auto LocalPoint = [bAlongX](double A, double B) { return bAlongX ? FVector2D(A,B) : FVector2D(B,A); };
    const double RunYaw = Room.Angle + (bAlongX ? 0. : UE_HALF_PI);
    const double Low = bAlongX ? Bounds.Min.X : Bounds.Min.Y;
    const double High = bAlongX ? Bounds.Max.X : Bounds.Max.Y;
    const double SideExtent = (bAlongX ? Bounds.GetSize().Y : Bounds.GetSize().X)*.5;
    const double Drop = FMath::Clamp((Ceiling-210.)*.37, 34., 95.);
    const auto View = TConstArrayView<FVector2D>(Outline.GetData(), Outline.Num());
    for (int32 Lane=0; Lane<2; ++Lane)
    {
        const double Width = Lane == 0 ? (bLaboratory ? 105. : 83.) : 69.;
        const double Offset = FMath::Min(190.,SideExtent*.43)*(Lane == 0 ? -1. : 1.);
        double Start = 0, BestStart = 0, BestLength = 0;
        bool bInside = false;
        for (double X=Low; X<=High+38.; X+=38.)
        {
            const bool bFits = X<=High && Contains(View,LocalPoint(X,Offset-Width*.5-12)) &&
                Contains(View,LocalPoint(X,Offset+Width*.5+12));
            if (bFits && !bInside) { Start = X; }
            if (!bFits && bInside && X-38-Start>BestLength)
            {
                BestStart = Start;
                BestLength = X-38-Start;
            }
            bInside = bFits;
        }
        if (BestLength < 270.) { continue; }
        const FVector2D Mid = World(LocalPoint(BestStart+BestLength*.5,Offset));
        const double Z = Ceiling-Drop*.70;
        if (Lane == 0)
        {
            Place(Chamfer,FVector(Mid,Z),FVector(BestLength,Width,Drop*.44),RunYaw,Duct);
        }
        else
        {
            for (double Rail : {-1.,1.})
            {
                Place(Chamfer,FVector(World(LocalPoint(BestStart+BestLength*.5,Offset+Rail*(Width*.5-4))),Z),
                    FVector(BestLength,7,13),RunYaw,Edge);
            }
            for (int32 Cable=-2; Cable<=2; ++Cable)
            {
                Place(Chamfer,FVector(World(LocalPoint(BestStart+BestLength*.5,Offset+Cable*9)),Z+4),
                    FVector(BestLength,6,7),RunYaw,Cable%2 ? Wine : Shadow);
            }
        }
        for (double X=BestStart+15; X<=BestStart+BestLength-12; X+=Lane==0 ? 167. : 85.)
        {
            const FVector2D P = World(LocalPoint(X,Offset));
            Place(Chamfer,FVector(P,Z),FVector(Lane==0 ? 8 : 5,Width+6,Lane==0 ? Drop*.48 : 5),
                RunYaw,Lane==0 ? Edge : Shadow);
            if (Lane==1 && FMath::RoundToInt((X-BestStart-15)/85.)%3 != 0) { continue; }
            for (double Side : {-1.,1.})
            {
                const FVector2D Anchor = World(LocalPoint(X,Offset+Side*(Width*.5+1)));
                Place(Chamfer,FVector(Anchor,(Ceiling+Z)*.5),FVector(7,7,Ceiling-Z),RunYaw,Edge);
            }
        }
        for (double X : {BestStart+11,BestStart+BestLength-11})
        {
            const FVector2D P = World(LocalPoint(X,Offset));
            Place(Chamfer,FVector(P,(Ceiling+Z)*.5),FVector(22,Width+10,Ceiling-Z+14),RunYaw,Duct);
        }
        if (Lane==0 && (bLaboratory || bCorridor))
        {
            const double Drain = FMath::Min(BestLength, bLaboratory ? 560. : 385.);
            Place(FloorJoint,FVector(Mid,.69),FVector(Drain,29,1.3),RunYaw,Shadow);
            for (double OffsetBar=-Drain*.5+10; OffsetBar<Drain*.5-7; OffsetBar+=14)
            {
                const FVector2D P = Mid+(bAlongX ? U : V)*OffsetBar;
                Place(FloorJoint,FVector(P,1.1),FVector(3,24,.7),RunYaw,Edge);
            }
        }
    }
    const double Extent = FMath::Max(Bounds.GetSize().X, Bounds.GetSize().Y);
    const int32 Limit = FMath::Clamp(FMath::FloorToInt(Extent/350.), 3, 23);
    const FVector2D Half(bCorridor ? 106 : 128, bCorridor ? 56 : 84);
    TSet<FIntPoint> Installed;
    int32 Count = 0;
    for (int32 I=0; I<Limit*5 && Count<Limit; ++I)
    {
        const double Column = 270. * FMath::FloorToDouble((Bounds.Min.X + Bounds.GetSize().X*Draw.FRand())/270.);
        const double Row = 215. * FMath::FloorToDouble((Bounds.Min.Y + Bounds.GetSize().Y*Draw.FRand())/215.);
        const FVector2D Local(Column,Row);
        const FIntPoint Slot(FMath::RoundToInt(Column/270.), FMath::RoundToInt(Row/215.));
        if (Installed.Contains(Slot)) { continue; }
        const FVector2D Center = World(Local);
        if (Fixtures.ContainsByPredicate([&](FVector2D P) { return FVector2D::DistSquared(Center,P) < FMath::Square(176.); }))
        { continue; }
        bool bInside = true;
        for (const FVector2D Corner : {FVector2D(-1,-1), FVector2D(-1,1), FVector2D(1,1), FVector2D(1,-1)})
        {
            bInside &= Contains(TConstArrayView<FVector2D>(Outline.GetData(), Outline.Num()),
                Local + Corner * (Half + FVector2D(14,14)));
        }
        if (!bInside) { continue; }
        Place(Chamfer, FVector(Center, Ceiling-6), FVector(Half.X*2, Half.Y*2, 12), Room.Angle,
            Room.Degradation >= 2 && I % 4 == 0 ? Shadow : Colors.Lower);
        if (Count < (bCorridor ? 2 : 3) && I % 2 == 0)
        {
            Place(FloorJoint, FVector(Center,.75), FVector(104,66,1.45), Room.Angle, Shadow);
            Place(FloorJoint, FVector(Center,1.15), FVector(92,54,1.3), Room.Angle, Colors.Lower);
            for (double Side : {-1.,1.})
            {
                Place(FloorJoint, FVector(Center+U*(Side*30),1.66), FVector(7,29,.8), Room.Angle, Edge);
            }
        }
        Installed.Add(Slot);
        ++Count;
    }
    for (int32 I=0; I<Fixtures.Num(); ++I)
    {
        const FVector2D P = Fixtures[I];
        const double Z = Ceiling-LuminaireDrop(Ceiling);
        const double Length = bLaboratory ? 172. : 148.;
        const bool bWarm = I > 0 && Room.Degradation >= 2 && I%2 == 1;
        for (double Side : {-1.,1.})
        {
            for (double Across : {-1.,1.})
            {
                const FVector2D Pin = P+U*(Side*(Length*.5-18))+V*(Across*15);
                Place(Chamfer,FVector(Pin,(Ceiling+Z)*.5),FVector(6,6,Ceiling-Z),Room.Angle,Shadow);
            }
        }
        Place(Chamfer,FVector(P,Z),FVector(Length,51,14),Room.Angle,Edge);
        const FLinearColor LensColor=(bWarm ? Amber : Frost)*(IsDimCorridorLight(Room,I) ? .38f : 1.f);
        Place(Lens,FVector(P,Z-8),FVector(Length-17,38,4),Room.Angle,LensColor);
        for (int32 Rail=-2; Rail<=2; ++Rail)
        {
            Place(SmallDetail,FVector(P+U*(Rail*(Length-24)/5.),Z-10),FVector(2,42,2),Room.Angle,Edge);
        }
    }
}

void DressButtress(const FBreachWallSpan& Wall, const FVector2D& Inward, int32 Ceiling,
    double Along, bool bRender, FPlaceOriented Place, FCollision Collide)
{
    const FVector2D Delta = Wall.To-Wall.From;
    const FVector2D Base = Wall.From+Delta*Along;
    const FVector2D Axis = Delta.GetSafeNormal();
    const double Height = FMath::Min(static_cast<double>(Wall.Height),static_cast<double>(Ceiling));
    const FVector Foot(Base+Inward*45,0), Knee(Base+Inward*45,Height*.64), Head(Base+Inward*101,Height-4);
    const auto Segment = [&](const FVector& A,const FVector& B,double Width,double Depth)
    {
        const FVector Center = (A+B)*.5;
        const FVector Dim(Width,Depth,FVector::Distance(A,B)+8);
        const FQuat Rotation = FRotationMatrix::MakeFromZX(B-A,FVector(Axis,0)).ToQuat();
        Collide(Center,Dim,Rotation);
        if (bRender) { Place(Stone,Center,Dim,Rotation,FLinearColor(.34f,.326f,.298f)); }
    };
    Segment(Foot+FVector(0,0,4),Knee,47,48);
    Segment(Knee,Head,47,48);
    if (bRender)
    {
        const FQuat Rotation(FVector::UpVector,FMath::Atan2(Axis.Y,Axis.X));
        Place(Chamfer,Foot+FVector(0,0,15),FVector(50,49,30),Rotation,Shadow);
        Place(Stone,FVector(Base+Inward*69,130),FVector(46,2,9),Rotation,Wine);
        Place(Stone,FVector(Base+Inward*69,117),FVector(46,2,5.5),Rotation,Wine);
    }
}

void DressGlazing(const FBreachWallSpan& Wall, FPlace Place)
{
    const FVector2D Delta = Wall.To-Wall.From;
    const double Width = Delta.Size();
    if (Width < 40 || Wall.Height < 40) { return; }
    const FVector2D Axis = Delta/Width, Center = (Wall.From+Wall.To)*.5;
    const double Yaw = FMath::Atan2(Axis.Y,Axis.X);
    const double Bottom = Wall.Bottom, Height = Wall.Height;
    Place(Glazing,FVector(Center,Bottom+Height*.5),FVector(Width-12,4,Height-10),Yaw,FLinearColor(.60f,.72f,.74f));
    for (double Side : {-1.,1.})
    {
        Place(Chamfer,FVector(Center+Axis*(Side*(Width*.5-5)),Bottom+Height*.5),
            FVector(13,49,Height),Yaw,Shadow);
        Place(Stone,FVector(Center,Bottom+Height*.5+Side*(Height*.5-4)),
            FVector(Width,51,13),Yaw,FLinearColor(.34f,.32f,.28f));
    }
    if (Width > 155)
    {
        Place(Chamfer,FVector(Center,Bottom+Height*.5),FVector(10,38,Height-6),Yaw,Edge);
    }
}

void DressOrbitalWindow(const FBreachWallSpan& Wall,const BreachOrbital::FOpening& Opening,
    FPlace Place,FPlaceOriented Oriented)
{
    using E = BreachOrbital::EWindow;
    const FVector2D Axis=(Wall.To-Wall.From).GetSafeNormal(), Inward=-Opening.Outward;
    const double Yaw=FMath::Atan2(Axis.Y,Axis.X);
    const double Width=Opening.Width, H=Opening.Height, Bottom=Opening.Sill, Z=Bottom+H*.5;
    const bool bPorthole=Opening.Style==E::Porthole;
    const bool bSlanted=bPorthole || Opening.Style==E::Chamfered || Opening.Style==E::Observation;
    const int32 Panes=Opening.Style==E::Gallery ? FMath::Clamp(FMath::CeilToInt(Width/186.),2,8) :
        Opening.Style==E::Segmented ? 3 : Opening.Style==E::Observation || Opening.Style==E::Horizontal ? 2 : 1;
    const FLinearColor Steel(.18f,.205f,.216f), Seal(.023f,.03f,.033f), Badge(.40f,.272f,.086f);
    const auto Part=[&](const TCHAR* Shape,double Along,double Offset,double Height,FVector Size,FLinearColor Color)
    {
        Place(Shape,FVector(Opening.Center+Axis*Along+Inward*Offset,Height),Size,Yaw,Color);
    };
    const double Span=Width/Panes;
    for (int32 Pane=0; Pane<Panes; ++Pane)
    {
        Part(Glazing,(Pane+.5)*Span-Width*.5,0,Z,FVector(Span-7,6,H-11),FLinearColor(.63f,.72f,.76f));
        if (Pane>0)
        {
            Part(Chamfer,Pane*Span-Width*.5,8,Z,FVector(12,53,H+8),Steel);
            Part(SmallDetail,Pane*Span-Width*.5,36,Z,FVector(6,5,H*.71),Seal);
        }
    }
    for (double Side : {-1.,1.})
    {
        Part(Chamfer,0,13,Z+Side*(H*.5-3),FVector(Width+25,68,17),Steel);
        Part(Chamfer,0,28,Z+Side*(H*.5-11),FVector(Width-15,23,8),Seal);
        Part(Chamfer,Side*(Width*.5-4),11,Z,FVector(18,65,H+20),Steel);
        Part(Chamfer,Side*(Width*.5-12),27,Z,FVector(8,19,H-10),Seal);
        Part(Lens,Side*(Width*.5-29),44,Bottom+H-17,FVector(14,2.5,3),FLinearColor(.23f,.33f,.37f));
        for (double BoltZ : {Bottom+16,Bottom+H-15})
        {
            Part(SmallDetail,Side*(Width*.5+1),47,BoltZ,FVector(5,4,5),Bolt);
        }
        if (!bSlanted) { continue; }
        for (double Up : {-1.,1.})
        {
            const double Cut=bPorthole ? 26. : 34.;
            const FVector A(Opening.Center+Axis*(Side*(Width*.5-5))+Inward*23,Z+Up*(H*.5-Cut));
            const FVector B(Opening.Center+Axis*(Side*(Width*.5-Cut))+Inward*23,Z+Up*(H*.5-4));
            Oriented(Chamfer,(A+B)*.5,FVector(19,47,FVector::Distance(A,B)+12),
                FRotationMatrix::MakeFromZY(B-A,FVector(Inward,0)).ToQuat(),Steel);
        }
    }
    Part(Chamfer,0,45,Bottom-10,FVector(Width+29,24,14),Shadow);
    for (int32 Index=0; Index<Panes; ++Index)
    {
        Part(SmallDetail,(Index+.5)*Span-Width*.5,58,Bottom-10,FVector(FMath::Min(Span*.67,99.),3,3),Badge);
    }
}

void DressLaboratory(const FVector2D& Center,double Yaw,int32 Degradation,FPlace Place,FPlaceOriented Oriented)
{
    const FVector2D X(FMath::Cos(Yaw),FMath::Sin(Yaw)), Y(-X.Y,X.X);
    const auto Part = [&](const TCHAR* Mesh,double A,double B,double Z,const FVector& Size,const FLinearColor& Tint)
    {
        Place(Mesh,FVector(Center+X*A+Y*B,Z),Size,Yaw,Tint);
    };
    const FLinearColor ConcreteTone(.41f,.385f,.338f);
    Part(Stone,0,0,34,{298,94,68},ConcreteTone);
    Part(Stone,0,39,131,{275,14,169},FLinearColor(.15f,.17f,.167f));
    Part(Stone,0,0,218,{295,89,18},ConcreteTone);
    Part(Glazing,0,-40,141,{274,8,145},FLinearColor(.55f,.68f,.69f));
    for (double End : {-1.,1.})
    {
        Part(Glazing,End*136,0,141,{6,76,145},FLinearColor(.55f,.68f,.69f));
        Part(Chamfer,End*143,0,140,{12,88,152},Shadow);
        Part(Chamfer,End*48,-40,141,{8,14,153},Edge);
    }
    for (int32 Bay=-1; Bay<=1; ++Bay)
    {
        Part(Chamfer,Bay*93,-46,29,{68,6,25},Shadow);
        for (int32 Rail=-1; Rail<=1; ++Rail)
        {
            Part(SmallDetail,Bay*93,-50,29+Rail*5,{60,3,2},Edge);
        }
    }
    Part(Chamfer,0,0,73,{122,58,10},Edge);
    const FLinearColor Specimen = Degradation >= 2 ? Wine : FLinearColor(.11f,.104f,.075f);
    const auto Branch = [&](FVector A,FVector B,double BaseWidth)
    {
        const auto World = [&](const FVector& P) { return FVector(Center+X*P.X+Y*P.Y,P.Z); };
        const FVector Start=World(A), End=World(B);
        Oriented(Chamfer,(Start+End)*.5,FVector(BaseWidth,BaseWidth*.68,FVector::Distance(Start,End)+3),
            FRotationMatrix::MakeFromZ(End-Start).ToQuat(),Specimen);
    };
    Branch({-17,3,78},{4,2,124},30);
    Branch({4,2,124},{22,4,161},23);
    Branch({22,4,161},{-4,8,196},13);
    for (double Side : {-1.,1.})
    {
        Branch({4,2,124},{Side*54,9,147},14);
        Branch({Side*54,9,147},{Side*96,5,181},8);
        Branch({Side*54,9,147},{Side*92,7,155},5);
        Branch({22,4,161},{Side*61,12,194},7);
        Branch({-17,3,78},{Side*65,1,77},12);
    }
    Part(Lens,0,3,202,{166,16,4},Frost);
}

void DressDoor(const FBreachConnection& Door, int32 Id, int32 Seed, FPlace Place, FPlaceOriented Oriented)
{
    const FVector2D Axis = Door.Tangent.GetSafeNormal();
    const FVector2D Normal(-Axis.Y,Axis.X);
    const double Yaw = FMath::Atan2(Axis.Y,Axis.X);
    const double Half = Door.Size.X*.5, Height = Door.Size.Y;
    const auto Detail = [&](const TCHAR* Mesh, double X, double Y, double Z, FVector Size, FLinearColor Tint)
    {
        return Place(Mesh, FVector(Door.Opening+Axis*X+Normal*Y,Z), Size, Yaw, Tint);
    };
    Detail(Chamfer, 0,0,Height+22,FVector(Door.Size.X+56,84,40),Shadow);
    Detail(Chamfer, 0,0,Height+13,FVector(Door.Size.X+23,91,20),BreachBrand::HazardGold);
    Detail(Chamfer, 0,0,Height+42,FVector(Door.Size.X-21,50,13),Edge);
    for (double Side : {-1.,1.})
    {
        Detail(Chamfer, Side*(Half+12),0,Height*.5,FVector(23,82,Height),Shadow);
        Detail(Chamfer, Side*(Half+27),0,(Height-31)*.5,FVector(16,87,Height-31),BreachBrand::HazardGold);
        for (double Face : {-1.,1.})
        {
            const FVector A(Door.Opening+Axis*Side*(Half+27)+Normal*Face*41,Height-29);
            const FVector B(Door.Opening+Axis*Side*(Half-9)+Normal*Face*41,Height+18);
            Oriented(Chamfer,(A+B)*.5,FVector(16,9,FVector::Distance(A,B)+5),
                FRotationMatrix::MakeFromZY(B-A,FVector(Normal,0)).ToQuat(),BreachBrand::HazardGold);
            Detail(Chamfer,Side*(Half+14),Face*41,116,FVector(14,9,38),Shadow);
            Detail(Lens,Side*(Half+14),Face*46,117,FVector(7,3,24),Amber);
        }
    }
    const double Hand = ((Id+Seed%2) % 2 == 0) ? 1. : -1.;
    for (double Face : {-1.,1.})
    {
        Detail(Chamfer, Hand*Face*(Half+43),Face*32,124,FVector(20,22,43),Shadow);
        Detail(Lens, Hand*Face*(Half+43),Face*43,133,FVector(11,3,6),Frost);
        Detail(Chamfer,0,Face*46,Height+40,FVector(99,8,17),Edge);
        Detail(Lens,0,Face*50,Height+40,FVector(76,4,8),Amber);
    }
}
}
