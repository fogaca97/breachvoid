#include "BreachMapPreview.h"

#include "../BreachBrand.h"
#include "../BreachOperations.h"
#include "../BreachSurvival.h"
#include "Input/Reply.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SLeafWidget.h"

class SBreachMapPreview : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SBreachMapPreview) {}
    SLATE_END_ARGS()
    void Construct(const FArguments&) { SetClipping(EWidgetClipping::ClipToBounds); }

    FVector2D ComputeDesiredSize(float) const override { return FVector2D(560, 440); }
    void Set(const FBreachMapDescriptor& NewMap)
    {
        Map = NewMap;
        Bounds = FBox2D(ForceInit);
        for (const auto& Chunk : Map.Chunks) { for (const auto& P : Chunk.Outline) { Bounds += P; } }
        Pan = FVector2D::ZeroVector;
        Zoom = 1;
        Selected = INDEX_NONE;
        Invalidate(EInvalidateWidgetReason::Paint);
    }
    void CycleMode()
    {
        Mode = (Mode + 1) % 7;
        Invalidate(EInvalidateWidgetReason::Paint);
    }

    int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& Out,
        int32 Layer, const FWidgetStyle&, bool) const override
    {
        using namespace BreachBrand;
        const FPaintGeometry Area = Geometry.ToPaintGeometry();
        FSlateDrawElement::MakeBox(Out, Layer, Area, FCoreStyle::Get().GetBrush("WhiteBrush"), ESlateDrawEffect::None, CarbonBlack);
        if (!Bounds.bIsValid || Map.Chunks.IsEmpty()) { return Layer; }
        const FVector2D Size = Geometry.GetLocalSize();
        const FVector2D Extent = Bounds.GetSize();
        const double Scale = FMath::Max(.0001, FMath::Min((Size.X-44)/Extent.X, (Size.Y-44)/Extent.Y)) * Zoom;
        const auto Project = [&](const FVector2D& P)
        {
            const FVector2D Local = P-Bounds.GetCenter();
            return FVector2D(Local.X, -Local.Y)*Scale + Size*.5 + Pan;
        };
        const FLinearColor Colors[] = {SteelWhite.CopyWithNewOpacity(.75), OperationalGreen, SteelWhite.CopyWithNewOpacity(.42), HazardGold};
        for (const auto& Chunk : Map.Chunks)
        {
            if (Chunk.Outline.Num() < 3) { continue; }
            TArray<FVector2D> Points;
            Points.Reserve(Chunk.Outline.Num() + 1);
            for (const FVector2D& Point : Chunk.Outline) { Points.Add(Project(Point)); }
            Points.Add(Project(Chunk.Outline[0]));
            const uint32 Key = Mode == 1 ? uint32(Chunk.Wing) : Mode == 2 ? GetTypeHash(Chunk.ModuleId.ToString()) :
                GetTypeHash(Chunk.Room);
            const FLinearColor Color = Chunk.Id == Selected && Mode ? HazardGold : Mode && Mode < 4 ?
                FLinearColor::MakeFromHSV8((Key * 43u) % 255, 150, 220) : Colors[Chunk.Coverage];
            FSlateDrawElement::MakeLines(Out, Layer+1, Area, Points, ESlateDrawEffect::None, Color, true, 1.4f);
        }
        for (const auto& Edge : Map.Connections)
        {
            const FVector2D D = Edge.Tangent * Edge.Size.X/2;
            const TArray<FVector2D> Points = {Project(Edge.Opening-D), Project(Edge.Opening+D)};
            FSlateDrawElement::MakeLines(Out, Layer+2, Area, Points, ESlateDrawEffect::None, HazardGold, true, 3);
        }
        double RouteMeters = 0;
        if (Mode == 4 || Mode == 5)
        {
            TSet<int32> ShownSpawnRooms;
            for (const auto& Marker : Map.Markers)
            {
                if (Mode == 4 && Marker.Role != EBreachMarker::PlayerStart && Marker.Role != EBreachMarker::Objective &&
                    Marker.Role != EBreachMarker::Search) { continue; }
                if (Mode == 5 && Marker.Role != EBreachMarker::Encounter && Marker.Role != EBreachMarker::Horde) { continue; }
                if ((Mode == 5 || Marker.Role == EBreachMarker::PlayerStart) && Zoom < 2)
                {
                    if (ShownSpawnRooms.Contains(Marker.Zone)) { continue; }
                    ShownSpawnRooms.Add(Marker.Zone);
                }
                const FVector2D P = Project(FVector2D(Marker.Position));
                const FLinearColor Tint = Mode == 5 ? CriticalRed : Marker.Role == EBreachMarker::PlayerStart ?
                    OperationalGreen : Marker.Role == EBreachMarker::Search ? SteelWhite : HazardGold;
                FSlateDrawElement::MakeBox(Out, Layer+3, Geometry.ToPaintGeometry(FVector2f(5,5),
                    FSlateLayoutTransform(FVector2f(P - FVector2D(2.5)))), FCoreStyle::Get().GetBrush("WhiteBrush"),
                    ESlateDrawEffect::None, Tint);
            }
            if (Mode == 4)
            {
                for (int32 Id = 0; Id < Map.PlannedDoorMethods.Num(); ++Id)
                {
                    if (Map.PlannedDoorMethods[Id] != static_cast<uint8>(EBreachDoorMethod::Card) ||
                        !Map.PlannedCardsByDoor.IsValidIndex(Id)) { continue; }
                    const FVector2D P = Project(FVector2D(Map.PlannedCardsByDoor[Id]));
                    FSlateDrawElement::MakeBox(Out, Layer+3, Geometry.ToPaintGeometry(FVector2f(6,4),
                        FSlateLayoutTransform(FVector2f(P - FVector2D(3,2)))), FCoreStyle::Get().GetBrush("WhiteBrush"),
                        ESlateDrawEffect::None, FLinearColor(.2f,.7f,1.f));
                }
            }
        }
        if (Mode == 6)
        {
            const int32 End = Selected == INDEX_NONE ? Map.Chunks.Num()-1 : Selected;
            TArray<int32> Route;
            if (BreachOperations::Route(Map, 0, End, 0, {}, Route))
            {
                TArray<FVector2D> Path;
                FVector2D Previous = Map.Chunks[0].Interior;
                Path.Add(Project(Previous));
                int32 Zone = 0;
                for (int32 Id : Route)
                {
                    const auto& Door = Map.Connections[Id];
                    Zone = Door.A == Zone ? Door.B : Door.A;
                    const FVector2D Center = Map.Chunks[Zone].Interior;
                    RouteMeters += (FVector2D::Distance(Previous, Door.Opening) + FVector2D::Distance(Door.Opening, Center)) / 100;
                    Path.Add(Project(Door.Opening));
                    Path.Add(Project(Center));
                    Previous = Center;
                }
                if (Path.Num() > 1)
                {
                    FSlateDrawElement::MakeLines(Out, Layer+3, Area, Path, ESlateDrawEffect::None, OperationalGreen, true, 2.4f);
                }
            }
        }
        if (Mode)
        {
            const FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 12);
            const TCHAR* Modes[] = {TEXT("Briefing"), TEXT("Alas e grids locais"), TEXT("Famílias geométricas"), TEXT("Função e janelas"),
                TEXT("Inserção · objetivos · extração · caixas · cartões"), TEXT("Posições de infectados"), TEXT("Rota a partir da inserção")};
            const FString LayerName = Mode == 6 ? FString::Printf(TEXT("%s · %.1f m estimados"), Modes[Mode], RouteMeters) :
                FString(Modes[Mode]);
            FSlateDrawElement::MakeText(Out, Layer+3, Geometry.ToPaintGeometry(FVector2f(340, 20),
                FSlateLayoutTransform(FVector2f(12, 10))), FText::FromString(LayerName), Font, ESlateDrawEffect::None, SteelWhite);
            if (Mode == 1)
            {
                for (const auto& Wing : Map.Wings)
                {
                    const FVector2D X(FMath::Cos(Wing.Angle), FMath::Sin(Wing.Angle));
                    const FVector2D Y(-X.Y, X.X);
                    for (int32 Grid = 0; Grid <= 4; ++Grid)
                    {
                        const double Step = Grid*Wing.StepCm;
                        const TArray<FVector2D> Row{Project(Wing.Origin+X*Step), Project(Wing.Origin+X*Step+Y*Wing.StepCm*4)};
                        const TArray<FVector2D> Col{Project(Wing.Origin+Y*Step), Project(Wing.Origin+Y*Step+X*Wing.StepCm*4)};
                        FSlateDrawElement::MakeLines(Out, Layer+2, Area, Row, ESlateDrawEffect::None, SteelWhite, true, .75f);
                        FSlateDrawElement::MakeLines(Out, Layer+2, Area, Col, ESlateDrawEffect::None, SteelWhite, true, .75f);
                    }
                }
            }
            if (Mode == 3)
            {
                for (const auto& Wall : Map.Walls)
                {
                    if (!Wall.bWindow) { continue; }
                    const TArray<FVector2D> Window{Project(Wall.From), Project(Wall.To)};
                    FSlateDrawElement::MakeLines(Out, Layer+2, Area, Window, ESlateDrawEffect::None, OperationalGreen, true, 3);
                }
            }
            if (Map.Chunks.IsValidIndex(Selected))
            {
                const auto& Chunk = Map.Chunks[Selected];
                const FString Text = FString::Printf(TEXT("Chunk %d · Ala %d · %s · %s"),
                    Selected + 1, Chunk.Wing + 1, *Chunk.ModuleId.ToString(), *Chunk.Room);
                FSlateDrawElement::MakeText(Out, Layer+3, Geometry.ToPaintGeometry(FVector2f(400, 20),
                    FSlateLayoutTransform(FVector2f(12, Size.Y-24))), FText::FromString(Text), Font, ESlateDrawEffect::None, SteelWhite);
            }
        }
        return Layer+3;
    }

    FReply OnMouseWheel(const FGeometry& Geometry, const FPointerEvent& Event) override
    {
        const FVector2D Pivot = Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition()) - Geometry.GetLocalSize()*.5;
        const double Before = Zoom;
        Zoom = FMath::Clamp(Zoom * FMath::Pow(1.2, Event.GetWheelDelta()), 1.0, 8.0);
        Pan = Pivot + (Pan-Pivot)*Zoom/Before;
        if (Zoom == 1) { Pan = FVector2D::ZeroVector; }
        Invalidate(EInvalidateWidgetReason::Paint);
        return FReply::Handled();
    }

    FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override
    {
        if (Event.GetEffectingButton() != EKeys::LeftMouseButton) { return FReply::Unhandled(); }
        if (Mode && Bounds.bIsValid)
        {
            const FVector2D Size = Geometry.GetLocalSize(), Extent = Bounds.GetSize();
            const double Scale = FMath::Max(.0001, FMath::Min((Size.X-44)/Extent.X, (Size.Y-44)/Extent.Y)) * Zoom;
            const FVector2D Local = (Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition()) - Size * .5 - Pan) / Scale;
            const FVector2D Point = Bounds.GetCenter() + FVector2D(Local.X, -Local.Y);
            Selected = INDEX_NONE;
            for (const auto& Chunk : Map.Chunks)
            {
                bool bInside = false;
                for (int32 I = 0; I < Chunk.Outline.Num(); ++I)
                {
                    const FVector2D A = Chunk.Outline[I], B = Chunk.Outline[(I+1)%Chunk.Outline.Num()];
                    if ((A.Y > Point.Y) != (B.Y > Point.Y) &&
                        Point.X < A.X+(Point.Y-A.Y)*(B.X-A.X)/(B.Y-A.Y)) { bInside = !bInside; }
                }
                if (bInside) { Selected = Chunk.Id; break; }
            }
            Invalidate(EInvalidateWidgetReason::Paint);
        }
        return FReply::Handled().CaptureMouse(SharedThis(this));
    }
    FReply OnMouseButtonUp(const FGeometry&, const FPointerEvent&) override
    {
        return HasMouseCapture() ? FReply::Handled().ReleaseMouseCapture() : FReply::Unhandled();
    }
    FReply OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) override
    {
        if (!HasMouseCapture()) { return FReply::Unhandled(); }
        Pan += Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition()) -
            Geometry.AbsoluteToLocal(Event.GetLastScreenSpacePosition());
        Invalidate(EInvalidateWidgetReason::Paint);
        return FReply::Handled();
    }

private:
    FBreachMapDescriptor Map;
    FBox2D Bounds = FBox2D(ForceInit);
    FVector2D Pan = FVector2D::ZeroVector;
    double Zoom = 1;
    int32 Mode = 0;
    int32 Selected = INDEX_NONE;
};

void UBreachMapPreview::SetManifest(const FBreachMapDescriptor& Map)
{
    Manifest = Map;
    if (Preview) { Preview->Set(Map); }
}

void UBreachMapPreview::CycleMode()
{
    if (Preview) { Preview->CycleMode(); }
}

TSharedRef<SWidget> UBreachMapPreview::RebuildWidget()
{
    SAssignNew(Preview, SBreachMapPreview);
    Preview->Set(Manifest);
    return Preview.ToSharedRef();
}

void UBreachMapPreview::ReleaseSlateResources(bool bReleaseChildren)
{
    Super::ReleaseSlateResources(bReleaseChildren);
    Preview.Reset();
}
