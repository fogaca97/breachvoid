#include "BreachMenuWidget.h"
#include "../BreachInterfaceAudio.h"
#include "../BreachBrand.h"
#include "../BreachSession.h"

#include "Blueprint/WidgetTree.h"
#include "BreachMenuMode.h"
#include "BreachMenuScene.h"

#include "../BreachPlayerController.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ScaleBox.h"
#include "Components/ScaleBoxSlot.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "InputCoreTypes.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateBrush.h"

namespace
{
    const FLinearColor& White = BreachBrand::SteelWhite;
    const FLinearColor RowIdle = BreachBrand::CarbonBlack.CopyWithNewOpacity(0.94f);
    const FLinearColor RowActive = BreachBrand::Gunmetal;
    const EWindowMode::Type Modes[] = {
        EWindowMode::Windowed, EWindowMode::WindowedFullscreen, EWindowMode::Fullscreen
    };
    const TCHAR* ModeLabels[] = { TEXT("Janela"), TEXT("Sem bordas"), TEXT("Tela cheia") };
    const TCHAR* QualityLabels[] = { TEXT("Baixa"), TEXT("Média"), TEXT("Alta"), TEXT("Épica"), TEXT("Cinemática") };

    FSlateBrush SolidBrush()
    {
        FSlateBrush Brush;
        Brush.DrawAs = ESlateBrushDrawType::Box;
        return Brush;
    }

    int32 ModeIndex(EWindowMode::Type Mode)
    {
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(Modes); ++Index)
        {
            if (Modes[Index] == Mode)
            {
                return Index;
            }
        }
        return 0;
    }

    UBreachUserSettings* Preferences()
    {
        return Cast<UBreachUserSettings>(UGameUserSettings::GetGameUserSettings());
    }
}

void UBreachMenuWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    SetIsFocusable(true);

    UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>();
    WidgetTree->RootWidget = Canvas;
    bPauseContext = GetOwningPlayer<ABreachPlayerController>() != nullptr;
    {
        UBorder* Backdrop = WidgetTree->ConstructWidget<UBorder>();
        Backdrop->SetBrush(SolidBrush());
        Backdrop->SetBrushColor(BreachBrand::CarbonBlack.CopyWithNewOpacity(bPauseContext ? 0.86f : 0.34f));
        UCanvasPanelSlot* BackdropSlot = Canvas->AddChildToCanvas(Backdrop);
        BackdropSlot->SetAnchors(FAnchors(0, 0, 1, 1));
        BackdropSlot->SetOffsets(FMargin(0));
    }

    MenuWidth = WidgetTree->ConstructWidget<USizeBox>();
    Panel = WidgetTree->ConstructWidget<UVerticalBox>();
    MenuWidth->SetContent(Panel);
    UScaleBox* Fit = WidgetTree->ConstructWidget<UScaleBox>();
    Fit->SetStretch(EStretch::ScaleToFit);
    Fit->SetStretchDirection(EStretchDirection::DownOnly);
    UScaleBoxSlot* FitSlot = CastChecked<UScaleBoxSlot>(Fit->SetContent(MenuWidth));
    FitSlot->SetHorizontalAlignment(HAlign_Left);
    FitSlot->SetVerticalAlignment(VAlign_Center);
    UCanvasPanelSlot* Anchor = Canvas->AddChildToCanvas(Fit);
    Anchor->SetAnchors(FAnchors(0.055f, 0.055f, 0.945f, 0.945f));
    Anchor->SetOffsets(FMargin(0));

    BuildPage(EPage::Home);
    Panel->SetRenderOpacity(0.0f);
}

UTextBlock* UBreachMenuWidget::AddText(const FString& Text, int32 Size, FName Typeface, const FLinearColor& Color)
{
    UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>();
    Label->SetText(FText::FromString(Text));
    Label->SetFont(FCoreStyle::GetDefaultFontStyle(Typeface, Size));
    Label->SetColorAndOpacity(Color);
    Label->SetShadowColorAndOpacity(FLinearColor(0, 0, 0, 0.8f));
    Label->SetShadowOffset(FVector2D(1, 1));
    return Label;
}

void UBreachMenuWidget::AddRow(const FString& Text, FName Callback, int32 Choice, const FString& Detail, const FString& Trailing)
{
    UBreachMenuRow* Button = WidgetTree->ConstructWidget<UBreachMenuRow>();
    const FSlateBrush Brush = SolidBrush();
    FButtonStyle Style;
    Style.SetNormal(Brush).SetHovered(Brush).SetPressed(Brush);
    Style.SetNormalPadding(FMargin(0)).SetPressedPadding(FMargin(0));
    Button->SetStyle(Style);
    Button->SetBackgroundColor(RowIdle);

    UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
    UBorder* Marker = WidgetTree->ConstructWidget<UBorder>();
    Marker->SetBrush(Brush);
    Marker->SetBrushColor(BreachBrand::HazardGold);
    Marker->SetRenderOpacity(0.0f);
    USizeBox* MarkerSize = WidgetTree->ConstructWidget<USizeBox>();
    MarkerSize->SetWidthOverride(3.0f);
    MarkerSize->SetContent(Marker);
    Row->AddChildToHorizontalBox(MarkerSize)->SetVerticalAlignment(VAlign_Fill);

    const bool bPrimary = Buttons.Num() == PrimaryRow;
    const FLinearColor& Foreground = bPrimary ? BreachBrand::CarbonBlack : White;
    UTextBlock* Label = AddText(Text, 23, TEXT("BoldCondensed"), Foreground);
    Label->SetShadowOffset(FVector2D::ZeroVector);
    Label->SetAutoWrapText(IsCatalogPage(CurrentPage) || IsLibraryPage(CurrentPage) || CurrentPage == EPage::MapSetup);
    UVerticalBox* RowText = WidgetTree->ConstructWidget<UVerticalBox>();
    RowText->AddChildToVerticalBox(Label);
    if (!Detail.IsEmpty())
    {
        UTextBlock* Description = AddText(Detail, 17, TEXT("Regular"), White);
        Description->SetAutoWrapText(true);
        Description->SetShadowOffset(FVector2D::ZeroVector);
        RowText->AddChildToVerticalBox(Description)->SetPadding(FMargin(0, 3, 0, 0));
    }
    UHorizontalBoxSlot* LabelSlot = Row->AddChildToHorizontalBox(RowText);
    LabelSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    LabelSlot->SetPadding(FMargin(16, 10, 12, 10));
    LabelSlot->SetVerticalAlignment(VAlign_Center);
    if (!Trailing.IsEmpty())
    {
        UTextBlock* EndLabel = AddText(Trailing, 16, TEXT("BoldCondensed"),
            bPrimary ? BreachBrand::CarbonBlack : BreachBrand::HazardGold);
        EndLabel->SetShadowOffset(FVector2D::ZeroVector);
        UHorizontalBoxSlot* EndSlot = Row->AddChildToHorizontalBox(EndLabel);
        EndSlot->SetPadding(FMargin(4, 0, 16, 0));
        EndSlot->SetVerticalAlignment(VAlign_Center);
    }

    UButtonSlot* Content = CastChecked<UButtonSlot>(Button->SetContent(Row));
    Content->SetPadding(FMargin(0));
    Content->SetHorizontalAlignment(HAlign_Fill);
    Content->SetVerticalAlignment(VAlign_Fill);
    RowsPanel->AddChildToVerticalBox(Button)->SetPadding(FMargin(0, 0, 0, 4));

    Button->OnClicked.AddDynamic(this, &UBreachMenuWidget::PlayRowSound);
    if (Choice != INDEX_NONE)
    {
        Button->OnPick = [this, Choice] { PreviewChoice(Choice); };
        Button->OnClicked.AddDynamic(Button, &UBreachMenuRow::Pick);
    }
    else
    {
        FScriptDelegate Action;
        Action.BindUFunction(this, Callback);
        Button->OnClicked.Add(Action);
    }
    Buttons.Add(Button);
    Markers.Add(Marker);
    Labels.Add(Label);
    RowChoices.Add(Choice);
}

void UBreachMenuWidget::PlayRowSound()
{
    BreachInterfaceAudio::Play(this, BreachInterfaceAudio::EEvent::Confirm);
}

void UBreachMenuWidget::BuildPage(EPage Page)
{
    if (CurrentPage == EPage::Lobby && Page != EPage::Lobby) { LobbyFocusIndex = FocusIndex; }
    CurrentPage = Page;
    if (Page != EPage::Weapons)
    {
        if (const APlayerController* Controller = GetOwningPlayer())
        {
            if (ABreachMenuScene* Scene = Cast<ABreachMenuScene>(Controller->GetViewTarget()))
            {
                Scene->SetWeaponPreview(nullptr);
            }
        }
    }
    Panel->ClearChildren();
    Buttons.Reset();
    Labels.Reset();
    Markers.Reset();
    RowChoices.Reset();
    RowsPanel = Panel;
    PreviewTitle = nullptr;
    PreviewDetails = nullptr;
    LibraryIcon = nullptr;
    PreviewPlaceholder = nullptr;
    MapSeedInput = nullptr;
    MapPreview = nullptr;
    MapStatus = nullptr;
    MapSliders.Reset();
    ConfirmMapRow = INDEX_NONE;
    PreviewStatus = nullptr;
    MapSchematic = nullptr;
    LibraryScroll = nullptr;
    LibraryEntries.Reset();

    LobbyStatus = nullptr;
    PrimaryRow = INDEX_NONE;
    Countdown = nullptr;

    const bool bMainTitle = Page == EPage::Home && !bPauseContext;
    const bool bWide = Page == EPage::MapSetup || IsLibraryPage(Page) ||
        (IsLobbyPage(Page) && Page != EPage::Difficulty && Page != EPage::Launch);
    MenuWidth->SetWidthOverride(bWide ? 1680.0f : 540.0f);
    // Editorial title treatment while the custom wordmark awaits approval.
    UTextBlock* Brand = AddText(BreachBrand::Franchise, bMainTitle ? 66 : 34, TEXT("BoldCondensed"), White);
    Brand->SetShadowOffset(FVector2D::ZeroVector);
    Panel->AddChildToVerticalBox(Brand);

    UTextBlock* Subtitle = AddText(BreachBrand::Subtitle, bMainTitle ? 17 : 13, TEXT("Medium"), BreachBrand::HazardGold);
    FSlateFontInfo SubtitleFont = Subtitle->GetFont();
    SubtitleFont.LetterSpacing = 360;
    Subtitle->SetFont(SubtitleFont);
    Subtitle->SetShadowOffset(FVector2D::ZeroVector);
    Panel->AddChildToVerticalBox(Subtitle)->SetPadding(FMargin(2, 0, 0, bMainTitle ? 32 : 16));

    if (Page == EPage::MapSetup)
    {
        BuildMapSetup();
    }
    else if (IsLibraryPage(Page))
    {
        BuildLibrary(Page);
    }
    else if (IsLobbyPage(Page))
    {
        BuildLobby(Page);
    }
    else if (Page == EPage::Home && bPauseContext)
    {
        const auto* State = GetWorld()->GetGameState<ABreachGameState>();
        Panel->AddChildToVerticalBox(AddText(State && State->bSurvival ? TEXT("Pausa · Sobrevivência") :
            TEXT("Pausa · Clássico"), 25, TEXT("BoldCondensed"), White))
            ->SetPadding(FMargin(0, 0, 0, 12));
        PrimaryRow = Buttons.Num();
        AddRow(TEXT("Continuar"), GET_FUNCTION_NAME_CHECKED(UBreachMenuWidget, Resume), INDEX_NONE, FString(), TEXT("→"));
        AddRow(TEXT("Configurações"), GET_FUNCTION_NAME_CHECKED(UBreachMenuWidget, ShowOptions));
        AddRow(TEXT("Bestiário"), GET_FUNCTION_NAME_CHECKED(UBreachMenuWidget, ShowBestiary));
        AddRow(TEXT("Itens"), GET_FUNCTION_NAME_CHECKED(UBreachMenuWidget, ShowItems));
        AddRow(TEXT("Voltar ao menu principal"), GET_FUNCTION_NAME_CHECKED(UBreachMenuWidget, ReturnToMainMenu));
    }
    else if (Page == EPage::Home)
    {
        LobbyFocusIndex = 0;
        PrimaryRow = Buttons.Num();
        AddRow(TEXT("Jogar"), GET_FUNCTION_NAME_CHECKED(UBreachMenuWidget, Play), INDEX_NONE, FString(), TEXT("→"));
        AddRow(TEXT("Bestiário"), GET_FUNCTION_NAME_CHECKED(UBreachMenuWidget, ShowBestiary));
        AddRow(TEXT("Itens"), GET_FUNCTION_NAME_CHECKED(UBreachMenuWidget, ShowItems));
        AddRow(TEXT("Opções"), GET_FUNCTION_NAME_CHECKED(UBreachMenuWidget, ShowOptions));
        AddRow(TEXT("Sair"), GET_FUNCTION_NAME_CHECKED(UBreachMenuWidget, ShowExit));
    }
    else if (Page == EPage::Options)
    {
        Panel->AddChildToVerticalBox(AddText(bPauseContext ? TEXT("Configurações") : TEXT("Opções"), 25, TEXT("BoldCondensed"), White))
            ->SetPadding(FMargin(0, 0, 0, 10));
        AddRow(TEXT(""), GET_FUNCTION_NAME_CHECKED(UBreachMenuWidget, NextResolution));
        AddRow(TEXT(""), GET_FUNCTION_NAME_CHECKED(UBreachMenuWidget, NextMode));
        AddRow(TEXT(""), GET_FUNCTION_NAME_CHECKED(UBreachMenuWidget, NextQuality));
        AddRow(TEXT(""), GET_FUNCTION_NAME_CHECKED(UBreachMenuWidget, NextVolume));
        PrimaryRow = Buttons.Num();
        AddRow(TEXT("Aplicar"), GET_FUNCTION_NAME_CHECKED(UBreachMenuWidget, Apply));
        AddRow(TEXT("Voltar"), GET_FUNCTION_NAME_CHECKED(UBreachMenuWidget, Back));
        Panel->AddChildToVerticalBox(AddText(TEXT("Use ←/→ ou clique para alterar"), 13, TEXT("Regular"), White))
            ->SetPadding(FMargin(0, 6, 0, 0));
        RefreshOptions();
    }
    else if (Page == EPage::Exit)
    {
        Panel->AddChildToVerticalBox(AddText(TEXT("Sair do jogo?"), 25, TEXT("BoldCondensed"), White))
            ->SetPadding(FMargin(0, 0, 0, 12));
        AddRow(TEXT("Voltar"), GET_FUNCTION_NAME_CHECKED(UBreachMenuWidget, Back));
        AddRow(TEXT("Confirmar saída"), GET_FUNCTION_NAME_CHECKED(UBreachMenuWidget, Quit));
    }
    else if (Page == EPage::VideoConfirm)
    {
        Panel->AddChildToVerticalBox(AddText(TEXT("Manter a configuração de vídeo?"), 23, TEXT("BoldCondensed"), White))
            ->SetPadding(FMargin(0, 0, 0, 8));
        Countdown = AddText(TEXT(""), 15, TEXT("Regular"), BreachBrand::HazardGold);
        Panel->AddChildToVerticalBox(Countdown)->SetPadding(FMargin(0, 0, 0, 12));
        AddRow(TEXT("Manter"), GET_FUNCTION_NAME_CHECKED(UBreachMenuWidget, KeepVideo));
        AddRow(TEXT("Restaurar vídeo anterior"), GET_FUNCTION_NAME_CHECKED(UBreachMenuWidget, RevertVideo));
    }

    FocusIndex = IsCatalogPage(Page) ? FMath::Max(0, RowChoices.IndexOfByKey(PendingChoice)) :
        Page == EPage::Lobby ? LobbyFocusIndex : 0;
    bInitialFocus = true;
}

void UBreachMenuWidget::SetFocusIndex(int32 Index)
{
    if (Buttons.IsEmpty())
    {
        return;
    }
    const int32 Direction = Index < FocusIndex ? -1 : 1;
    FocusIndex = (Index + Buttons.Num()) % Buttons.Num();
    for (int32 Skip = 0; Skip < Buttons.Num() && !Buttons[FocusIndex]->GetIsEnabled(); ++Skip)
    {
        FocusIndex = (FocusIndex + Direction + Buttons.Num()) % Buttons.Num();
    }
    Buttons[FocusIndex]->SetUserFocus(GetOwningPlayer());
    if (LibraryScroll && LibraryScroll->GetChildAt(0) == Buttons[FocusIndex]->GetParent())
    {
        LibraryScroll->ScrollWidgetIntoView(Buttons[FocusIndex]);
    }
}

void UBreachMenuWidget::NativeTick(const FGeometry& Geometry, float DeltaSeconds)
{
    Super::NativeTick(Geometry, DeltaSeconds);

    if (bTransitioning)
    {
        Opacity = FMath::Max(0.0f, Opacity - DeltaSeconds * 7.0f);
        if (Opacity == 0.0f)
        {
            bTransitioning = false;
            BuildPage(NextPage);
        }
    }
    else
    {
        Opacity = FMath::Min(1.0f, Opacity + DeltaSeconds * 4.0f);
    }

    Panel->SetRenderOpacity(FMath::SmoothStep(0.0f, 1.0f, Opacity));
    const float Offset = (1.0f - Opacity) * -12.0f;
    Panel->SetRenderTranslation(FVector2D(Offset, 0));
    if (CurrentPage == EPage::Launch && LaunchDelay > 0)
    {
        LaunchDelay -= DeltaSeconds;
        if (LaunchDelay <= 0)
        {
            if (ABreachMenuController* Controller = GetOwningPlayer<ABreachMenuController>())
            {
                Controller->StartCombat(MapManifest);
            }
        }
    }

    if (bInitialFocus)
    {
        bInitialFocus = false;
        SetFocusIndex(FocusIndex);
    }

    const bool bPointerOverRow = !bKeyboardNavigation && Buttons.ContainsByPredicate([](const UButton* Entry) { return Entry->IsHovered(); });
    for (int32 Index = 0; Index < Buttons.Num(); ++Index)
    {
        const bool bActive = bPointerOverRow ? Buttons[Index]->IsHovered() : Index == FocusIndex;
        const bool bSelected = (IsCatalogPage(CurrentPage) || IsLibraryPage(CurrentPage)) && RowChoices[Index] == PendingChoice;
        const float Target = bActive ? 1.0f : bSelected ? 0.44f : 0.0f;
        const float Alpha = FMath::FInterpTo(Markers[Index]->GetRenderOpacity(), Target, DeltaSeconds, 15.0f);
        Markers[Index]->SetRenderOpacity(Alpha);
        const bool bPrimary = Index == PrimaryRow;
        const FLinearColor PrimaryIdle = BreachBrand::HazardGold.CopyWithNewOpacity(0.85f);
        Buttons[Index]->SetBackgroundColor(bPrimary ? FMath::Lerp(PrimaryIdle, BreachBrand::HazardGold, Alpha) :
            FMath::Lerp(RowIdle, RowActive, FMath::Max(Alpha, bSelected ? 0.65f : 0.0f)));
    }

    if (Countdown && !bTransitioning)
    {
        TimeToConfirm -= DeltaSeconds;
        Countdown->SetText(FText::FromString(FString::Printf(TEXT("Restaurando em %d s"), FMath::Max(0, FMath::CeilToInt(TimeToConfirm)))));
        if (TimeToConfirm <= 0.0f)
        {
            RevertVideo();
        }
    }
}

FReply UBreachMenuWidget::NativeOnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event)
{
    bKeyboardNavigation = false;
    return Super::NativeOnMouseMove(Geometry, Event);
}

FReply UBreachMenuWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    const FKey Key = Event.GetKey();
    bKeyboardNavigation = true;
    if (bTransitioning)
    {
        return FReply::Handled();
    }
    if (MapSeedInput && MapSeedInput->HasUserFocus(GetOwningPlayer()))
    {
        if (Key == EKeys::Escape || Key == EKeys::Enter)
        {
            SetFocusIndex(FocusIndex);
            return FReply::Handled();
        }
        return FReply::Unhandled();
    }
    if (Key == EKeys::Up || Key == EKeys::W || Key == EKeys::Gamepad_DPad_Up || Key == EKeys::Gamepad_LeftStick_Up)
    {
        SetFocusIndex(FocusIndex - 1);
    }
    else if (Key == EKeys::Down || Key == EKeys::S || Key == EKeys::Gamepad_DPad_Down || Key == EKeys::Gamepad_LeftStick_Down || Key == EKeys::Tab)
    {
        SetFocusIndex(FocusIndex + (Key == EKeys::Tab && Event.IsShiftDown() ? -1 : 1));
    }
    else if (Key == EKeys::Left || Key == EKeys::Right || Key == EKeys::Gamepad_DPad_Left || Key == EKeys::Gamepad_DPad_Right
        || Key == EKeys::Gamepad_LeftStick_Left || Key == EKeys::Gamepad_LeftStick_Right)
    {
        const bool bLeft = Key == EKeys::Left || Key == EKeys::Gamepad_DPad_Left || Key == EKeys::Gamepad_LeftStick_Left;
        AdjustOption(FocusIndex, bLeft ? -1 : 1);
    }
    else if (Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right)
    {
        if (CurrentPage == EPage::Home)
        {
            if (!Event.IsRepeat())
            {
                if (bPauseContext)
                {
                    Resume();
                }
                else
                {
                    ShowExit();
                }
            }
        }
        else
        {
            Back();
        }
    }
    else if (Key == EKeys::Enter || Key == EKeys::SpaceBar || Key == EKeys::Gamepad_FaceButton_Bottom)
    {
        if (!Event.IsRepeat() && Buttons.IsValidIndex(FocusIndex) && Buttons[FocusIndex]->GetIsEnabled())
        {
            Buttons[FocusIndex]->OnClicked.Broadcast();
        }
    }
    else
    {
        return Super::NativeOnPreviewKeyDown(Geometry, Event);
    }
    return FReply::Handled();
}

void UBreachMenuWidget::TransitionTo(EPage Page)
{
    if (!bTransitioning)
    {
        NextPage = Page;
        bTransitioning = true;
    }
}

void UBreachMenuWidget::Play() { TransitionTo(EPage::Lobby); }
void UBreachMenuWidget::ShowExit() { TransitionTo(EPage::Exit); }

void UBreachMenuWidget::Resume()
{
    if (!bTransitioning)
    {
        if (ABreachPlayerController* Controller = GetOwningPlayer<ABreachPlayerController>())
        {
            Controller->ResumeCombat();
        }
    }
}

void UBreachMenuWidget::ReturnToMainMenu()
{
    if (!bTransitioning)
    {
        if (ABreachPlayerController* Controller = GetOwningPlayer<ABreachPlayerController>())
        {
            Controller->ReturnToMainMenu();
        }
    }
}

void UBreachMenuWidget::ShowOptions()
{
    ReadPreferences();
    TransitionTo(EPage::Options);
}

void UBreachMenuWidget::Back()
{
    if (bTransitioning || CurrentPage == EPage::Launch)
    {
        return;
    }
    if (CurrentPage == EPage::MapSetup)
    {
        InvalidatePreview();
        PendingMapProfile = INDEX_NONE;
        TransitionTo(EPage::Lobby);
        return;
    }
    if (IsCatalogPage(CurrentPage) || CurrentPage == EPage::Difficulty)
    {
        TransitionTo(EPage::Lobby);
        return;
    }
    if (CurrentPage == EPage::VideoConfirm)
    {
        RevertVideo();
        return;
    }
    if (CurrentPage == EPage::Options)
    {
        if (const UBreachUserSettings* Settings = Preferences())
        {
            Settings->ApplyMasterVolume(GetWorld(), Original.Volume);
        }
    }
    TransitionTo(EPage::Home);
}

void UBreachMenuWidget::Quit()
{
    if (ABreachMenuController* Controller = GetOwningPlayer<ABreachMenuController>())
    {
        Controller->ExitGame();
    }
}

void UBreachMenuWidget::ReadPreferences()
{
    if (const UBreachUserSettings* Settings = Preferences())
    {
        Original.Resolution = Settings->GetScreenResolution();
        Original.Mode = Settings->GetFullscreenMode();
        Original.Quality = Settings->GetOverallScalabilityLevel();
        Original.Volume = Settings->GetMasterVolume();
    }
    if (Original.Resolution.X <= 0 || Original.Resolution.Y <= 0)
    {
        Original.Resolution = FIntPoint(1280, 720);
    }
    Pending = Original;

    Resolutions.Reset();
    UKismetSystemLibrary::GetSupportedFullscreenResolutions(Resolutions);
    Resolutions.RemoveAll([](FIntPoint Size) { return Size.X < 960 || Size.Y < 540; });
    if (Resolutions.IsEmpty())
    {
        Resolutions = { FIntPoint(1280, 720), FIntPoint(1600, 900), FIntPoint(1920, 1080) };
    }
    Resolutions.AddUnique(Original.Resolution);
    Resolutions.Sort([](FIntPoint A, FIntPoint B) { return A.X == B.X ? A.Y < B.Y : A.X < B.X; });
}

void UBreachMenuWidget::RefreshOptions()
{
    const FString Resolution = Pending.Mode == EWindowMode::WindowedFullscreen
        ? FString(TEXT("Área de trabalho"))
        : FString::Printf(TEXT("%d × %d"), Pending.Resolution.X, Pending.Resolution.Y);
    Labels[0]->SetText(FText::FromString(TEXT("Resolução    ") + Resolution));
    Labels[1]->SetText(FText::FromString(FString::Printf(TEXT("Modo de exibição    %s"), ModeLabels[ModeIndex(Pending.Mode)])));
    const TCHAR* Quality = Pending.Quality >= 0 && Pending.Quality < UE_ARRAY_COUNT(QualityLabels)
        ? QualityLabels[Pending.Quality] : TEXT("Personalizada");
    Labels[2]->SetText(FText::FromString(FString::Printf(TEXT("Qualidade gráfica    %s"), Quality)));
    Labels[3]->SetText(FText::FromString(FString::Printf(TEXT("Volume geral    %d%%"), FMath::RoundToInt(100 * Pending.Volume))));
}

void UBreachMenuWidget::AdjustOption(int32 Index, int32 Direction)
{
    if (CurrentPage == EPage::MapSetup && RowChoices.IsValidIndex(Index))
    {
        AdjustMapControl(RowChoices[Index], Direction);
        return;
    }
    if (CurrentPage == EPage::Difficulty) { AdjustDifficulty(Index, Direction); return; }
    if (CurrentPage != EPage::Options || bTransitioning)
    {
        return;
    }
    switch (Index)
    {
        case 0:
            if (Pending.Mode != EWindowMode::WindowedFullscreen)
            {
                const int32 Current = Resolutions.IndexOfByKey(Pending.Resolution);
                Pending.Resolution = Resolutions[(Current + Direction + Resolutions.Num()) % Resolutions.Num()];
            }
            break;
        case 1:
            Pending.Mode = Modes[(ModeIndex(Pending.Mode) + Direction + UE_ARRAY_COUNT(Modes)) % UE_ARRAY_COUNT(Modes)];
            break;
        case 2:
            Pending.Quality = Pending.Quality < 0
                ? (Direction > 0 ? 0 : UE_ARRAY_COUNT(QualityLabels) - 1)
                : (Pending.Quality + Direction + UE_ARRAY_COUNT(QualityLabels)) % UE_ARRAY_COUNT(QualityLabels);
            break;
        case 3:
            Pending.Volume = FMath::Clamp(Pending.Volume + Direction * 0.1f, 0.0f, 1.0f);
            if (const UBreachUserSettings* Settings = Preferences())
            {
                Settings->ApplyMasterVolume(GetWorld(), Pending.Volume);
            }
            break;
        default:
            return;
    }
    RefreshOptions();
}

void UBreachMenuWidget::NextResolution() { SetFocusIndex(0); AdjustOption(0, 1); }
void UBreachMenuWidget::NextMode() { SetFocusIndex(1); AdjustOption(1, 1); }
void UBreachMenuWidget::NextQuality() { SetFocusIndex(2); AdjustOption(2, 1); }
void UBreachMenuWidget::NextVolume() { SetFocusIndex(3); AdjustOption(3, 1); }

void UBreachMenuWidget::Apply()
{
    UBreachUserSettings* Settings = Preferences();
    if (!Settings || bTransitioning)
    {
        return;
    }
    const bool bVideoChange = Pending.Mode != Original.Mode ||
        (Pending.Mode != EWindowMode::WindowedFullscreen && Pending.Resolution != Original.Resolution);
    if (bVideoChange)
    {
        Settings->SetFullscreenMode(Pending.Mode);
        Settings->SetScreenResolution(Pending.Resolution);
        Settings->ApplyResolutionSettings(false);
        TimeToConfirm = 12.0f;
        TransitionTo(EPage::VideoConfirm);
    }
    else
    {
        ApplyPreferences();
    }
}

void UBreachMenuWidget::ApplyPreferences()
{
    if (UBreachUserSettings* Settings = Preferences())
    {
        Settings->SetMasterVolume(Pending.Volume);
        if (Pending.Quality >= 0 && Pending.Quality != Original.Quality)
        {
            Settings->SetOverallScalabilityLevel(Pending.Quality);
        }
        Settings->ConfirmVideoMode();
        Settings->ApplySettings(false);
        Original = Pending;
    }
    TransitionTo(EPage::Home);
}

void UBreachMenuWidget::KeepVideo()
{
    if (!bTransitioning)
    {
        ApplyPreferences();
    }
}

void UBreachMenuWidget::RevertVideo()
{
    if (bTransitioning)
    {
        return;
    }
    if (UBreachUserSettings* Settings = Preferences())
    {
        Settings->SetFullscreenMode(Original.Mode);
        Settings->SetScreenResolution(Original.Resolution);
        Settings->ApplyResolutionSettings(false);
    }
    Pending.Mode = Original.Mode;
    Pending.Resolution = Original.Resolution;
    TransitionTo(EPage::Options);
}
