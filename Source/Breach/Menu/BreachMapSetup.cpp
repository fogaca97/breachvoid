#include "BreachMenuWidget.h"
#include "../BreachOperations.h"

#include "../BreachBrand.h"
#include "BreachMapPreview.h"
#include "BreachMenuMode.h"
#include "Async/Async.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace
{
    constexpr int32 SizeChoice = BreachMapV2::ParameterCount;
    constexpr int32 ProfileChoice = SizeChoice + 1;
}

void UBreachMenuWidget::InvalidatePreview()
{
    if (PreviewCancel) { PreviewCancel->Store(true); }
    PreviewCancel.Reset();
    ++PreviewRevision;
    MapManifest = FBreachMapDescriptor();
    if (MapPreview) { MapPreview->SetManifest(MapManifest); }
    if (MapStatus) { MapStatus->SetText(FText::FromString(TEXT("Gere a prévia para confirmar a missão."))); }
    if (Buttons.IsValidIndex(ConfirmMapRow)) { Buttons[ConfirmMapRow]->SetIsEnabled(false); }
}

void UBreachMenuWidget::MapSeedChanged(const FText& Text)
{
    if (bSyncingMapControls) { return; }
    MapSeedText = Text.ToString();
    InvalidatePreview();
}

void UBreachMenuWidget::RollMapSeed()
{
    MapSeedText = FString::Printf(TEXT("%llu"), BreachMapV2::NewSeed());
    MapSeedInput->SetText(FText::FromString(MapSeedText));
    InvalidatePreview();
}

void UBreachMenuWidget::FocusMapSeed()
{
    if (MapSeedInput) { MapSeedInput->SetUserFocus(GetOwningPlayer()); }
}

void UBreachMenuWidget::RestoreMapDefaults()
{
    MapRequest.Size = INDEX_NONE;
    MapRequest.Overrides.Reset();
    InvalidatePreview();
    RefreshMapSetup();
}

void UBreachMenuWidget::SetMapParameter(int32 Index, int32 Value)
{
    using namespace BreachMapV2;
    if (bSyncingMapControls || CurrentPage != EPage::MapSetup || !MapDefaults.Defaults.IsValidIndex(Index)) { return; }
    const int32 Previous = MapRequest.Overrides.IsEmpty() || MapRequest.Overrides[Index] == INDEX_NONE ?
        MapDefaults.Defaults[Index] : MapRequest.Overrides[Index];
    if (Previous == Value) { return; }
    if (MapRequest.Overrides.IsEmpty()) { MapRequest.Overrides.Init(INDEX_NONE, ParameterCount); }
    MapRequest.Overrides[Index] = Value;
    InvalidatePreview();
    RefreshMapSetup();
}

void UBreachMenuWidget::AdjustMapControl(int32 Index, int32 Direction)
{
    using namespace BreachMapV2;
    if (bTransitioning || Index < 0) { return; }
    if (Index == ProfileChoice)
    {
        const int32 Next = (MapRequest.Profile + Direction + UE_ARRAY_COUNT(BreachMatch::Maps)) % UE_ARRAY_COUNT(BreachMatch::Maps);
        FString Error;
        if (GetProfile(Next, MapDefaults, Error))
        {
            PendingMapProfile = MapRequest.Profile = Next;
            RestoreMapDefaults();
        }
    }
    else if (Index == SizeChoice)
    {
        const int32 Size = MapRequest.Size == INDEX_NONE ? MapDefaults.Size : MapRequest.Size;
        MapRequest.Size = (Size + Direction + 5) % 5;
        InvalidatePreview();
        RefreshMapSetup();
    }
    else if (Index < ParameterCount)
    {
        const int32 Previous = MapRequest.Overrides.IsEmpty() || MapRequest.Overrides[Index] == INDEX_NONE ?
            MapDefaults.Defaults[Index] : MapRequest.Overrides[Index];
        SetMapParameter(Index, FMath::Clamp(Previous + Direction * 5, 0, ParameterMax(MapRequest.Profile, Index)));
    }
    const int32 Row = RowChoices.IndexOfByKey(Index);
    if (Row != INDEX_NONE) { SetFocusIndex(Row); }
}

void UBreachMenuWidget::RefreshMapSetup()
{
    using namespace BreachMapV2;
    TGuardValue<bool> Guard(bSyncingMapControls, true);
    const bool bDefault = MapRequest.Size == INDEX_NONE && MapRequest.Overrides.IsEmpty();
    Labels[RowChoices.IndexOfByKey(ProfileChoice)]->SetText(FText::FromString(
        FString::Printf(TEXT("%s / %s"), *MapDefaults.Id, *MapDefaults.Name)));
    Labels[RowChoices.IndexOfByKey(SizeChoice)]->SetText(FText::FromString(FString::Printf(TEXT("Tamanho: %s  ·  %s"),
        SizeLabel(MapRequest.Size == INDEX_NONE ? MapDefaults.Size : MapRequest.Size),
        bDefault ? TEXT("Padrão") : TEXT("Personalizado"))));
    for (int32 Index = 0; Index < ParameterCount; ++Index)
    {
        const int32 Value = MapRequest.Overrides.IsEmpty() || MapRequest.Overrides[Index] == INDEX_NONE ?
            MapDefaults.Defaults[Index] : MapRequest.Overrides[Index];
        const int32 Maximum = ParameterMax(MapRequest.Profile, Index);
        MapSliders[Index]->SetMaxValue(FMath::Max(1, Maximum));
        MapSliders[Index]->SetIsEnabled(Maximum > 0);
        MapSliders[Index]->SetValue(Value);
        Labels[RowChoices.IndexOfByKey(Index)]->SetText(FText::FromString(
            FString::Printf(TEXT("%s   %d%%"), ParameterLabel(Index), Value)));
    }
}

void UBreachMenuWidget::GenerateMapPreview()
{
    if (CurrentPage != EPage::MapSetup || bTransitioning || !MapStatus) { return; }
    InvalidatePreview();
    if (!BreachMapV2::ReadSeed(MapSeedText, MapRequest.Seed))
    {
        MapStatus->SetText(FText::FromString(TEXT("Informe uma seed decimal de 0 a 18446744073709551615.")));
        return;
    }
    MapStatus->SetText(FText::FromString(TEXT("Gerando planta…")));
    PreviewCancel = MakeShared<TAtomic<bool>, ESPMode::ThreadSafe>(false);
    const TWeakObjectPtr<UBreachMenuWidget> Owner(this);
    const int32 Revision = PreviewRevision;
    MapRequest.LootBoxes = GetDefault<UBreachLootBoxSettings>()->Rooms;
    const BreachMapV2::FRequest Request = MapRequest;
    const auto& Setup=GetOwningPlayer<ABreachMenuController>()->GetMatchSetup();
    const int32 Operation=Setup.Operation, Hydraulic=Setup.HydraulicPolicy;
    const auto Cancel = PreviewCancel;
    Async(EAsyncExecution::ThreadPool, [Owner, Request, Revision, Cancel, Operation, Hydraulic]
    {
        FBreachMapDescriptor Draft;
        FString Error;
        const double Started = FPlatformTime::Seconds();
        FBreachOpPlan Plan;
        const bool bValid = BreachMapV2::Generate(Request, Draft, Error, Cancel.Get()) &&
            !Cancel->Load() && BreachOperations::Plan(Draft,Operation,Hydraulic,Plan,Error);
        const double Elapsed = (FPlatformTime::Seconds() - Started) * 1000;
        if (Cancel->Load()) { return; }
        AsyncTask(ENamedThreads::GameThread, [Owner, Revision, bValid, Elapsed, Operation, Hydraulic,
            PlanHash=Plan.Hash, Draft = MoveTemp(Draft), Error = MoveTemp(Error)]() mutable
        {
            auto* Widget = Owner.Get();
            if (!Widget || Widget->CurrentPage != EPage::MapSetup || Widget->PreviewRevision != Revision) { return; }
            Widget->PreviewCancel.Reset();
            if (!bValid)
            {
                Widget->MapStatus->SetText(FText::FromString(Error));
                return;
            }
            Widget->MapManifest = MoveTemp(Draft);
            const auto& Map = Widget->MapManifest;
            Widget->MapPreview->SetManifest(Map);
            const int32 Total = Map.Chunks.Num();
            int32 Outside = 0, Halls = 0, HighCeilings = 0;
            for (const FBreachChunk& Chunk : Map.Chunks)
            {
                Outside += Chunk.Coverage == 1 || Chunk.Coverage == 2;
                Halls += Chunk.Coverage == 3;
                HighCeilings += Chunk.CeilingHeight > Map.FloorHeight;
            }
            Widget->MapStatus->SetText(FText::FromString(FString::Printf(
                TEXT("%s  /  %d chunks  /  %d alas  /  %.0f m²\n%.0f%% exteriores  /  %.0f%% corredores  /  %d conexões alternativas\n%d salas com pé-direito alto  /  Seed %s  ·  %s"),
                BreachMapV2::SizeLabel(Map.SizeCategory), Total, Map.Wings.Num(), Map.AreaM2,
                100.0 * Outside / Total, 100.0 * Halls / Total, Map.Connections.Num()-Total+1,
                HighCeilings, *Map.MasterSeed, *Map.LayoutHash.Left(12))));
            Widget->Buttons[Widget->ConfirmMapRow]->SetIsEnabled(true);
            if (Operation)
            {
                Widget->MapStatus->SetText(FText::FromString(BreachOperations::Label(Operation,Hydraulic)+
                    (Operation==5||Operation==13||(Operation==15&&Hydraulic==1) ? TEXT(" · Vitória local\n") :
                    TEXT(" · Extração\n"))+BreachOperations::Brief(Operation)+TEXT("\n")+Widget->MapStatus->GetText().ToString()+
                    TEXT("\nPlano ")+PlanHash.Left(12)));
            }
            UE_LOG(LogTemp, Log, TEXT("Map V2 preview %s took %.1fms"), *Map.LayoutHash, Elapsed);
        });
    });
}

void UBreachMenuWidget::ConfirmMap()
{
    if (CurrentPage != EPage::MapSetup || bTransitioning || MapManifest.LayoutHash.IsEmpty()) { return; }
    GetOwningPlayer<ABreachMenuController>()->GetMatchSetup().Map = MapManifest.Profile;
    TransitionTo(EPage::Launch);
}

void UBreachMenuWidget::ExportMapPreview()
{
#if !UE_BUILD_SHIPPING
    if (CurrentPage != EPage::MapSetup || MapManifest.LayoutHash.IsEmpty()) { return; }
    const FString Path = FPaths::ProjectSavedDir() / (TEXT("BreachMapV2-") + MapManifest.LayoutHash + TEXT(".json"));
    if (FFileHelper::SaveStringToFile(MapManifest.ToJson(), *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
    {
        UE_LOG(LogTemp, Log, TEXT("Map manifest: %s"), *Path);
        MapStatus->SetText(FText::FromString(FString::Printf(TEXT("Manifesto exportado em Saved.\n%s"), *MapManifest.LayoutHash)));
    }
#endif
}

void UBreachMenuWidget::CycleMapPreviewMode()
{
#if !UE_BUILD_SHIPPING
    if (MapPreview && !MapManifest.LayoutHash.IsEmpty()) { MapPreview->CycleMode(); }
#endif
}

void UBreachMenuWidget::BuildMapSetup()
{
    using namespace BreachMapV2;
    using namespace BreachBrand;
    auto* Controller = GetOwningPlayer<ABreachMenuController>();
    const int32 Profile = Controller->GetMatchSetup().Map;
    FString Error;
    if (!GetProfile(Profile, MapDefaults, Error))
    {
        Panel->AddChildToVerticalBox(AddText(Error, 24, TEXT("BoldCondensed"), SteelWhite));
        AddRow(TEXT("Voltar"), GET_FUNCTION_NAME_CHECKED(UBreachMenuWidget, Back));
        return;
    }
    if (PendingMapProfile != Profile)
    {
        PendingMapProfile = Profile;
        MapRequest = FRequest();
        MapRequest.Profile = Profile;
        MapSeedText = FString::Printf(TEXT("%llu"), NewSeed());
    }
    UTextBlock* Title = AddText(TEXT("Briefing de missão"), 36, TEXT("BoldCondensed"), SteelWhite);
    Panel->AddChildToVerticalBox(Title)->SetPadding(FMargin(0, 0, 0, 12));
    auto* Columns = WidgetTree->ConstructWidget<UHorizontalBox>();
    Panel->AddChildToVerticalBox(Columns);
    auto* ControlWidth = WidgetTree->ConstructWidget<USizeBox>();
    ControlWidth->SetWidthOverride(565);
    auto* Controls = WidgetTree->ConstructWidget<UVerticalBox>();
    ControlWidth->SetContent(Controls);
    Columns->AddChildToHorizontalBox(ControlWidth)->SetPadding(FMargin(0, 0, 16, 0));

    RowsPanel = Controls;
    AddRow(TEXT(""), NAME_None, ProfileChoice);
    AddRow(TEXT(""), NAME_None, SizeChoice);
    AddRow(TEXT("Editar seed"), GET_FUNCTION_NAME_CHECKED(UBreachMenuWidget, FocusMapSeed));
    MapSeedInput = WidgetTree->ConstructWidget<UEditableTextBox>();
    MapSeedInput->SetText(FText::FromString(MapSeedText));
    MapSeedInput->OnTextChanged.AddDynamic(this, &UBreachMenuWidget::MapSeedChanged);
    Controls->AddChildToVerticalBox(MapSeedInput)->SetPadding(FMargin(0, 4, 0, 8));
    AddRow(TEXT("Sortear seed"), GET_FUNCTION_NAME_CHECKED(UBreachMenuWidget, RollMapSeed));
    AddRow(TEXT("Restaurar padrões do perfil"), GET_FUNCTION_NAME_CHECKED(UBreachMenuWidget, RestoreMapDefaults));

    auto* ScrollSize = WidgetTree->ConstructWidget<USizeBox>();
    ScrollSize->SetHeightOverride(330);
    LibraryScroll = WidgetTree->ConstructWidget<UScrollBox>();
    ScrollSize->SetContent(LibraryScroll);
    Controls->AddChildToVerticalBox(ScrollSize);
    RowsPanel = WidgetTree->ConstructWidget<UVerticalBox>();
    LibraryScroll->AddChild(RowsPanel);
    for (int32 Index = 0; Index < ParameterCount; ++Index)
    {
        AddRow(TEXT(""), NAME_None, Index);
        auto* Slider = WidgetTree->ConstructWidget<UBreachMapSlider>();
        Slider->SetStepSize(5);
        Slider->SetSliderBarColor(Gunmetal);
        Slider->SetSliderHandleColor(HazardGold);
        Slider->OnAdjust = [this, Index](float Value)
        {
            SetMapParameter(Index, FMath::Clamp(5 * FMath::RoundToInt(Value/5), 0, ParameterMax(MapRequest.Profile, Index)));
        };
        Slider->OnValueChanged.AddDynamic(Slider, &UBreachMapSlider::Adjust);
        RowsPanel->AddChildToVerticalBox(Slider)->SetPadding(FMargin(12, 0, 12, 10));
        MapSliders.Add(Slider);
    }
    RefreshMapSetup();

    auto* Right = WidgetTree->ConstructWidget<UVerticalBox>();
    Columns->AddChildToHorizontalBox(Right)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    auto* PreviewSize = WidgetTree->ConstructWidget<USizeBox>();
    PreviewSize->SetHeightOverride(414);
    MapPreview = WidgetTree->ConstructWidget<UBreachMapPreview>();
    PreviewSize->SetContent(MapPreview);
    Right->AddChildToVerticalBox(PreviewSize);
    Right->AddChildToVerticalBox(AddText(TEXT("Claro: interior   Verde: aberto   Âmbar: circulação e aberturas   ·   Roda: zoom / arraste: mover"),
        16, TEXT("Regular"), SteelWhite))->SetPadding(FMargin(0, 6, 0, 8));
    MapStatus = AddText(TEXT(""), 19, TEXT("Regular"), SteelWhite);
    MapStatus->SetAutoWrapText(true);
    Right->AddChildToVerticalBox(MapStatus)->SetPadding(FMargin(0, 0, 0, 8));
    RowsPanel = Right;
    AddRow(TEXT("Gerar prévia"), GET_FUNCTION_NAME_CHECKED(UBreachMenuWidget, GenerateMapPreview));
    ConfirmMapRow = Buttons.Num();
    PrimaryRow = ConfirmMapRow;
    AddRow(TEXT("Confirmar missão"), GET_FUNCTION_NAME_CHECKED(UBreachMenuWidget, ConfirmMap), INDEX_NONE, FString(), TEXT("→"));
#if !UE_BUILD_SHIPPING
    AddRow(TEXT("Alternar inspeção da planta"), GET_FUNCTION_NAME_CHECKED(UBreachMenuWidget, CycleMapPreviewMode));
    AddRow(TEXT("Exportar manifesto"), GET_FUNCTION_NAME_CHECKED(UBreachMenuWidget, ExportMapPreview));
#endif
    AddRow(TEXT("Cancelar"), GET_FUNCTION_NAME_CHECKED(UBreachMenuWidget, Back));
    InvalidatePreview();
}
