#include "BreachMenuWidget.h"
#include "../BreachOperations.h"
#include "../BreachMapV6.h"
#include "../BreachSurvival.h"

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
    constexpr int32 PresetChoice = ProfileChoice + 1;
    constexpr int32 OrganizationChoice = PresetChoice + 1;
    constexpr int32 ExtraFirst = OrganizationChoice + 1;

    int32 EffectiveMapParameter(const BreachMapV2::FRequest& Request, const BreachMapV2::FProfile& Profile, int32 Index)
    {
        using namespace BreachMapV2;
        using namespace BreachMapV6;
        if (Request.Overrides.IsValidIndex(Index) && Request.Overrides[Index] != INDEX_NONE) { return Request.Overrides[Index]; }
        if (Request.Version != 5)
        {
            if (Index == Corridor) { return Request.Preset == Compact ? 40 : Request.Preset == LongHalls ? 65 : 60; }
            if (Index == Compactness) { return Request.Preset == Compact ? 75 : Request.Preset == LongHalls ? 30 : 40; }
            if (Index == Coherence) { return 70; }
            if (Index == Loops) { return 65; }
        }
        return Profile.Defaults[Index];
    }

    int32 MaximumMapParameter(const BreachMapV2::FRequest& Request, int32 Index)
    {
        if (Index >= ExtraFirst || (Request.Version != 5 && Index == BreachMapV2::Corridor)) { return 100; }
        return BreachMapV2::ParameterMax(Request.Profile, Index);
    }
}

void UBreachMenuWidget::InvalidatePreview()
{
    if (PreviewCancel) { PreviewCancel->Store(true); }
    PreviewCancel.Reset();
    ++PreviewRevision;
    bShowingPinnedMap = false;
    MapManifest = FBreachMapDescriptor();
    if (MapPreview) { MapPreview->SetManifest(MapManifest); }
    if (MapStatus) { MapStatus->SetText(FText::FromString(TEXT("Gere a prévia para confirmar a missão."))); }
    if (Buttons.IsValidIndex(ConfirmMapRow)) { Buttons[ConfirmMapRow]->SetIsEnabled(false); }
}

void UBreachMenuWidget::MapSeedChanged(const FText& Text)
{
    if (bSyncingMapControls) { return; }
    MapSeedText = Text.ToString();
    MapRequest.InsertionRoll = 0;
    MapRequest.PreferredAttempt = INDEX_NONE;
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
    MapRequest.Architectural.Reset();
    MapRequest.Preset = BreachMapV6::Mixed;
    MapRequest.Organization = BreachMapV6::Random;
    MapRequest.InsertionRoll = 0;
    MapRequest.PreferredAttempt = INDEX_NONE;
    InvalidatePreview();
    RefreshMapSetup();
}

void UBreachMenuWidget::SetMapParameter(int32 Index, int32 Value)
{
    using namespace BreachMapV2;
    if (bSyncingMapControls || CurrentPage != EPage::MapSetup) { return; }
    const int32 Extra = Index - ExtraFirst;
    if (!MapDefaults.Defaults.IsValidIndex(Index) && !FMath::IsWithinInclusive(Extra, 0, BreachMapV6::ExtraCount-1)) { return; }
    const int32 Previous = Extra >= 0 ?
        (MapRequest.Architectural.IsValidIndex(Extra) && MapRequest.Architectural[Extra] != INDEX_NONE ?
            MapRequest.Architectural[Extra] : BreachMapV6::DefaultExtra(Extra, MapRequest.Preset)) :
        EffectiveMapParameter(MapRequest, MapDefaults, Index);
    if (Previous == Value) { return; }
    if (MapRequest.Version != 5 && MapRequest.Preset != BreachMapV6::Custom)
    {
        const int32 PreviousPreset = MapRequest.Preset;
        if (MapRequest.Overrides.IsEmpty()) { MapRequest.Overrides.Init(INDEX_NONE, ParameterCount); }
        for (int32 Parameter : {int32(Corridor), int32(Compactness)})
        {
            MapRequest.Overrides[Parameter] = EffectiveMapParameter(MapRequest, MapDefaults, Parameter);
        }
        if (MapRequest.Architectural.IsEmpty()) { MapRequest.Architectural.Init(INDEX_NONE, BreachMapV6::ExtraCount); }
        for (int32 I = 0; I < BreachMapV6::ExtraCount; ++I)
        {
            if (MapRequest.Architectural[I] == INDEX_NONE) { MapRequest.Architectural[I] = BreachMapV6::DefaultExtra(I, PreviousPreset); }
        }
        MapRequest.Preset = BreachMapV6::Custom;
    }
    if (Extra >= 0) { MapRequest.Architectural[Extra] = Value; }
    else
    {
        if (MapRequest.Overrides.IsEmpty()) { MapRequest.Overrides.Init(INDEX_NONE, ParameterCount); }
        MapRequest.Overrides[Index] = Value;
    }
    MapRequest.InsertionRoll = 0;
    MapRequest.PreferredAttempt = INDEX_NONE;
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
        MapRequest.InsertionRoll = 0;
        MapRequest.PreferredAttempt = INDEX_NONE;
        InvalidatePreview();
        RefreshMapSetup();
    }
    else if (Index == PresetChoice || Index == OrganizationChoice)
    {
        int32& Entry = Index == PresetChoice ? MapRequest.Preset : MapRequest.Organization;
        Entry = (Entry + Direction + 5) % 5;
        if (Index == PresetChoice && Entry != BreachMapV6::Custom)
        {
            MapRequest.Overrides.Reset();
            MapRequest.Architectural.Reset();
        }
        MapRequest.InsertionRoll = 0;
        MapRequest.PreferredAttempt = INDEX_NONE;
        InvalidatePreview();
        RefreshMapSetup();
    }
    else if (Index < ParameterCount || Index >= ExtraFirst)
    {
        const int32 Slider = Index < ParameterCount ? Index : ParameterCount + Index - ExtraFirst;
        if (MapSliders.IsValidIndex(Slider))
        {
            SetMapParameter(Index, FMath::Clamp(FMath::RoundToInt(MapSliders[Slider]->GetValue()) + Direction * 5,
                0, MaximumMapParameter(MapRequest, Index)));
        }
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
    if (MapRequest.Version != 5)
    {
        Labels[RowChoices.IndexOfByKey(PresetChoice)]->SetText(FText::FromString(FString::Printf(TEXT("Preset: %s"),
            BreachMapV6::PresetLabel(MapRequest.Preset))));
        Labels[RowChoices.IndexOfByKey(OrganizationChoice)]->SetText(FText::FromString(FString::Printf(TEXT("Organização: %s"),
            BreachMapV6::OrganizationLabel(MapRequest.Organization))));
    }
    for (int32 Slider = 0; Slider < MapSliders.Num(); ++Slider)
    {
        const int32 Extra = Slider - ParameterCount;
        const int32 Index = Extra < 0 ? Slider : ExtraFirst + Extra;
        const int32 Value = Extra < 0 ? EffectiveMapParameter(MapRequest, MapDefaults, Index) :
            MapRequest.Architectural.IsValidIndex(Extra) && MapRequest.Architectural[Extra] != INDEX_NONE ?
                MapRequest.Architectural[Extra] : BreachMapV6::DefaultExtra(Extra, MapRequest.Preset);
        const int32 Maximum = MaximumMapParameter(MapRequest, Index);
        MapSliders[Slider]->SetMaxValue(FMath::Max(1, Maximum));
        MapSliders[Slider]->SetIsEnabled(Maximum > 0);
        MapSliders[Slider]->SetValue(Value);
        Labels[RowChoices.IndexOfByKey(Index)]->SetText(FText::FromString(
            FString::Printf(TEXT("%s   %d%%"), Extra < 0 ? ParameterLabel(Index) : BreachMapV6::ExtraLabel(Extra), Value)));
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
    const auto& Setup=GetOwningPlayer<ABreachMenuController>()->GetMatchSetup();
    const int32 Operation=Setup.Operation, Hydraulic=Setup.HydraulicPolicy;
    MapRequest.Operation = Operation;
    MapRequest.Hydraulic = Hydraulic;
    MapRequest.bSurvival = Setup.Mode == BreachSurvival::Mode;
    const BreachMapV2::FRequest Request = MapRequest;
    const auto Cancel = PreviewCancel;
    Async(EAsyncExecution::ThreadPool, [Owner, Request, Revision, Cancel, Operation, Hydraulic]
    {
        FBreachMapDescriptor Draft;
        FString Error;
        const double Started = FPlatformTime::Seconds();
        FBreachOpPlan Plan;
        const bool bValid = BreachMapV2::GenerateSelected(Request, Draft, Error, Cancel.Get()) &&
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
                UE_LOG(LogTemp, Warning, TEXT("Prévia procedural rejeitada: %s"), *Error);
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
            if (Map.GeneratorVersion >= BreachMapV6::Version)
            {
                Widget->MapStatus->SetText(FText::FromString(
                    FString::Printf(TEXT("V6 · %s · %.0f/100 · %d salas · %d corredores"),
                        BreachMapV6::OrganizationLabel(Map.Architecture), Map.ArchitectureScore,
                        Total - Outside - Halls, Halls) + TEXT("\n") + Widget->MapStatus->GetText().ToString()));
            }
            if (Operation)
            {
                Widget->MapStatus->SetText(FText::FromString(BreachOperations::Label(Operation,Hydraulic)+
                    (Operation==5||Operation==13||(Operation==15&&Hydraulic==1) ? TEXT(" · Vitória local\n") :
                    TEXT(" · Extração\n"))+BreachOperations::Brief(Operation)+TEXT("\n")+Widget->MapStatus->GetText().ToString()+
                    TEXT("\nPlano ")+PlanHash.Left(12)));
            }
            UE_LOG(LogTemp, Log, TEXT("Map format %d preview %s took %.1fms, rejected %d: %s"),
                Map.GeneratorVersion, *Map.LayoutHash, Elapsed, Map.RejectedCandidates.Num(),
                *FString::Join(Map.RejectedCandidates,TEXT(" | ")));
        });
    });
}

void UBreachMenuWidget::ConfirmMap()
{
    if (CurrentPage != EPage::MapSetup || bTransitioning || bShowingPinnedMap || MapManifest.LayoutHash.IsEmpty()) { return; }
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

void UBreachMenuWidget::ToggleGenerationAdvanced()
{
    bGenerationAdvanced = !bGenerationAdvanced;
    BuildPage(EPage::MapSetup);
}

void UBreachMenuWidget::ToggleGeneratorVersion()
{
#if !UE_BUILD_SHIPPING
    MapRequest.Version = MapRequest.Version == 5 ? 6 : 5;
    MapRequest.Overrides.Reset();
    MapRequest.Architectural.Reset();
    MapRequest.InsertionRoll = 0;
    MapRequest.PreferredAttempt = INDEX_NONE;
    BuildPage(EPage::MapSetup);
#endif
}

void UBreachMenuWidget::RerollInsertion()
{
#if !UE_BUILD_SHIPPING
    if (MapManifest.GeneratorVersion < BreachMapV6::Version || MapManifest.LayoutHash.IsEmpty()) { return; }
    MapRequest.PreferredAttempt = MapManifest.AttemptIndex;
    ++MapRequest.InsertionRoll;
    GenerateMapPreview();
#endif
}

void UBreachMenuWidget::PinMapPreview()
{
#if !UE_BUILD_SHIPPING
    if (!MapManifest.LayoutHash.IsEmpty() && !bShowingPinnedMap)
    {
        PinnedManifest = MapManifest;
        MapStatus->SetText(FText::FromString(FString::Printf(TEXT("Planta de referência fixada · V%d · Seed %s · %s"),
            PinnedManifest.GeneratorVersion >= BreachMapV6::Version ? 6 : 5,
            *PinnedManifest.MasterSeed, *PinnedManifest.LayoutHash.Left(12))));
    }
#endif
}

void UBreachMenuWidget::CompareMapPreview()
{
#if !UE_BUILD_SHIPPING
    if (!MapPreview || PinnedManifest.LayoutHash.IsEmpty()) { return; }
    bShowingPinnedMap = !bShowingPinnedMap;
    const auto& Displayed = bShowingPinnedMap ? PinnedManifest : MapManifest;
    MapPreview->SetManifest(Displayed);
    MapStatus->SetText(FText::FromString(FString::Printf(
        TEXT("%s · V%d · Seed %s · %d chunks · %.0f m² · %d circuitos"),
        bShowingPinnedMap ? TEXT("Referência") : TEXT("Planta atual"),
        Displayed.GeneratorVersion >= BreachMapV6::Version ? 6 : 5,
        *Displayed.MasterSeed, Displayed.Chunks.Num(), Displayed.AreaM2,
        Displayed.Chunks.IsEmpty() ? 0 : Displayed.Connections.Num() - Displayed.Chunks.Num() + 1)));
    if (Buttons.IsValidIndex(ConfirmMapRow))
    {
        Buttons[ConfirmMapRow]->SetIsEnabled(!bShowingPinnedMap && !MapManifest.LayoutHash.IsEmpty());
    }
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
        MapRequest.Version = GetDefault<UBreachMapV6Settings>()->bUseLegacyV5 ? 5 : 6;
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
    if (MapRequest.Version != 5)
    {
        AddRow(TEXT(""), NAME_None, PresetChoice);
        AddRow(TEXT(""), NAME_None, OrganizationChoice);
    }
    AddRow(TEXT("Editar seed"), GET_FUNCTION_NAME_CHECKED(UBreachMenuWidget, FocusMapSeed));
    MapSeedInput = WidgetTree->ConstructWidget<UEditableTextBox>();
    MapSeedInput->SetText(FText::FromString(MapSeedText));
    MapSeedInput->OnTextChanged.AddDynamic(this, &UBreachMenuWidget::MapSeedChanged);
    Controls->AddChildToVerticalBox(MapSeedInput)->SetPadding(FMargin(0, 4, 0, 8));
    AddRow(TEXT("Sortear seed"), GET_FUNCTION_NAME_CHECKED(UBreachMenuWidget, RollMapSeed));
    AddRow(TEXT("Restaurar padrões do perfil"), GET_FUNCTION_NAME_CHECKED(UBreachMenuWidget, RestoreMapDefaults));
    AddRow(TEXT("Configurações avançadas de geração"), GET_FUNCTION_NAME_CHECKED(UBreachMenuWidget, ToggleGenerationAdvanced),
        INDEX_NONE, FString(), bGenerationAdvanced ? TEXT("−") : TEXT("+"));
    if (bGenerationAdvanced)
    {
    Controls->AddChildToVerticalBox(AddText(TEXT("Ajustes extremos podem afetar a planta e o desempenho."),
        15, TEXT("Regular"), SteelWhite));
#if !UE_BUILD_SHIPPING
    AddRow(TEXT("Gerador de desenvolvimento"), GET_FUNCTION_NAME_CHECKED(UBreachMenuWidget, ToggleGeneratorVersion),
        INDEX_NONE, MapRequest.Version == 5 ? TEXT("Legacy V5") : TEXT("Procedural V6"), TEXT("↔"));
#endif
    auto* ScrollSize = WidgetTree->ConstructWidget<USizeBox>();
    ScrollSize->SetHeightOverride(205);
    LibraryScroll = WidgetTree->ConstructWidget<UScrollBox>();
    ScrollSize->SetContent(LibraryScroll);
    Controls->AddChildToVerticalBox(ScrollSize);
    RowsPanel = WidgetTree->ConstructWidget<UVerticalBox>();
    LibraryScroll->AddChild(RowsPanel);
    const int32 Sliders = ParameterCount + (MapRequest.Version == 5 ? 0 : BreachMapV6::ExtraCount);
    for (int32 SliderIndex = 0; SliderIndex < Sliders; ++SliderIndex)
    {
        const int32 Index = SliderIndex < ParameterCount ? SliderIndex : ExtraFirst + SliderIndex - ParameterCount;
        AddRow(TEXT(""), NAME_None, Index);
        auto* Slider = WidgetTree->ConstructWidget<UBreachMapSlider>();
        Slider->SetStepSize(5);
        Slider->SetSliderBarColor(Gunmetal);
        Slider->SetSliderHandleColor(HazardGold);
        Slider->OnAdjust = [this, Index](float Value)
        {
            SetMapParameter(Index, FMath::Clamp(5 * FMath::RoundToInt(Value/5), 0, MaximumMapParameter(MapRequest, Index)));
        };
        Slider->OnValueChanged.AddDynamic(Slider, &UBreachMapSlider::Adjust);
        RowsPanel->AddChildToVerticalBox(Slider)->SetPadding(FMargin(12, 0, 12, 10));
        MapSliders.Add(Slider);
    }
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
    if (bGenerationAdvanced)
    {
        AddRow(TEXT("Laboratório · Alternar camada"), GET_FUNCTION_NAME_CHECKED(UBreachMenuWidget, CycleMapPreviewMode));
        if (MapRequest.Version >= 6)
        {
            AddRow(TEXT("Sortear spawn e extração"), GET_FUNCTION_NAME_CHECKED(UBreachMenuWidget, RerollInsertion));
        }
        AddRow(TEXT("Fixar planta para comparação"), GET_FUNCTION_NAME_CHECKED(UBreachMenuWidget, PinMapPreview));
        AddRow(TEXT("Alternar planta de referência"), GET_FUNCTION_NAME_CHECKED(UBreachMenuWidget, CompareMapPreview));
        AddRow(TEXT("Exportar manifesto"), GET_FUNCTION_NAME_CHECKED(UBreachMenuWidget, ExportMapPreview));
    }
#endif
    AddRow(TEXT("Cancelar"), GET_FUNCTION_NAME_CHECKED(UBreachMenuWidget, Back));
    InvalidatePreview();
}
