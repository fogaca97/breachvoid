#include "BreachMenuWidget.h"
#include "../BreachCharacterProfile.h"
#include "../BreachSurvival.h"
#include "../BreachVisuals.h"

#include "../BreachBrand.h"
#include "../BreachPrototype.h"
#include "BreachMenuMode.h"
#include "../BreachOperations.h"
#include "BreachMenuScene.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "GameFramework/PlayerState.h"

bool UBreachMenuWidget::IsCatalogPage(EPage Page) const
{
    return Page == EPage::Maps || Page == EPage::Characters || Page == EPage::Weapons;
}

bool UBreachMenuWidget::IsLobbyPage(EPage Page) const
{
    return Page == EPage::Lobby || Page == EPage::Difficulty || Page == EPage::Launch || IsCatalogPage(Page);
}

int32& UBreachMenuWidget::ConfirmedChoice(EPage Page) const
{
    auto& Setup = GetOwningPlayer<ABreachMenuController>()->GetMatchSetup();
    if (Page == EPage::Maps) { return Setup.Map; }
    if (Page == EPage::Characters) { return Setup.Character; }
    return Setup.Weapon;
}

void UBreachMenuWidget::ChooseMap() { OpenCatalog(EPage::Maps); }
void UBreachMenuWidget::ChooseCharacter() { OpenCatalog(EPage::Characters); }
void UBreachMenuWidget::ToggleCharacterPreview()
{
#if !UE_BUILD_SHIPPING && !UE_BUILD_TEST
    auto* Controller=GetOwningPlayer<ABreachMenuController>();
    auto* Profile=GetGameInstance()->GetSubsystem<UBreachCharacterProfile>();
    Profile->SetPreviewEnabled(!Profile->IsPreviewEnabled());
    if (!Profile->CanSelect(Controller->GetMatchSetup().Character)) { Controller->GetMatchSetup().Character=0; }
    BuildPage(EPage::Characters);
#endif
}
void UBreachMenuWidget::ChooseWeapon() { OpenCatalog(EPage::Weapons); }
void UBreachMenuWidget::ShowDifficulty() { TransitionTo(EPage::Difficulty); }
void UBreachMenuWidget::ToggleRulesMode()
{
    auto& Setup = GetOwningPlayer<ABreachMenuController>()->GetMatchSetup();
    Setup.Mode = Setup.Mode == BreachSurvival::Mode ? BreachMatch::Solo : BreachSurvival::Mode;
    BuildPage(EPage::Lobby);
}

void UBreachMenuWidget::CycleOperation()
{
#if !UE_BUILD_SHIPPING
    auto& Setup=GetOwningPlayer<ABreachMenuController>()->GetMatchSetup();
    if (Setup.Operation==15 && Setup.HydraulicPolicy==1) { Setup.HydraulicPolicy=2; }
    else
    {
        Setup.Operation=(Setup.Operation+1)%16;
        Setup.HydraulicPolicy=Setup.Operation==15 ? 1 : 0;
    }
    BuildPage(EPage::Lobby);
#endif
}

void UBreachMenuWidget::RefreshDifficulty()
{
    const auto& Difficulty = GetOwningPlayer<ABreachMenuController>()->GetMatchSetup().Difficulty;
    Labels[0]->SetText(FText::FromString(Difficulty.bGodMode ? TEXT("God Mode   1 · Ligado") : TEXT("God Mode   0 · Desligado")));
    Labels[1]->SetText(FText::FromString(FString::Printf(TEXT("Velocidade dos zumbis   %.2f×"), Difficulty.SpeedMultiplier())));
    Labels[2]->SetText(FText::FromString(FString::Printf(TEXT("Quantidade de zumbis   %.2f×"), Difficulty.PopulationMultiplier())));
}

void UBreachMenuWidget::AdjustDifficulty(int32 Index, int32 Direction)
{
    if (bTransitioning || Index < 0 || Index > 2) { return; }
    auto& Difficulty = GetOwningPlayer<ABreachMenuController>()->GetMatchSetup().Difficulty;
    if (Index == 0)
    {
        Difficulty.bGodMode = !Difficulty.bGodMode;
    }
    else
    {
        int32& Value = Index == 1 ? Difficulty.Speed : Difficulty.Population;
        const int32 Minimum = Index == 1 ? 1 : 0;
        const int32 Range = Difficulty.Maximum - Minimum + 1;
        Value = Minimum + (Value - Minimum + Direction + Range) % Range;
    }
    SetFocusIndex(Index);
    RefreshDifficulty();
}

void UBreachMenuWidget::OpenCatalog(EPage Page)
{
    if (bTransitioning) { return; }
    PendingChoice = ConfirmedChoice(Page);
    TransitionTo(Page);
}

void UBreachMenuWidget::ConfirmChoice()
{
    if (bTransitioning || !IsCatalogPage(CurrentPage)) { return; }
    if (CurrentPage==EPage::Characters &&
        !GetOwningPlayer<ABreachMenuController>()->CanSelectCharacter(PendingChoice)) { return; }
    ConfirmedChoice(CurrentPage) = PendingChoice;
    TransitionTo(EPage::Lobby);
}

void UBreachMenuWidget::LaunchMatch()
{
    if (bTransitioning || CurrentPage != EPage::Lobby) { return; }
    const auto* Controller = GetOwningPlayer<ABreachMenuController>();
    if (!Controller || !Controller->ValidateMatch())
    {
        LobbyStatus->SetText(FText::FromString(TEXT("Conteúdo indisponível. Revise a configuração.")));
        return;
    }
    TransitionTo(EPage::MapSetup);
}

void UBreachMenuWidget::PreviewChoice(int32 Index)
{
    if (CurrentPage == EPage::MapSetup) { AdjustMapControl(Index, 1); return; }
    if (IsLibraryPage(CurrentPage)) { SelectLibraryEntry(Index); return; }
    if (CurrentPage == EPage::Difficulty) { AdjustDifficulty(Index, 1); return; }
    if (bTransitioning || !IsCatalogPage(CurrentPage)) { return; }
    PendingChoice = Index;
    SetFocusIndex(RowChoices.IndexOfByKey(Index));
    FString Title;
    FString Details;
    if (CurrentPage == EPage::Maps)
    {
        const auto& Map = BreachMatch::Maps[Index];
        Title = Map.Name;
        Details = FString::Printf(TEXT("%s  /  Escala %s\n%s"), Map.Id, Map.Scale, Map.Description);
        DrawMapSchematic(Index);
    }
    else if (CurrentPage == EPage::Characters)
    {
        const auto& Character=BreachMatch::Characters[Index];
        const auto* Profile=GetGameInstance()->GetSubsystem<UBreachCharacterProfile>();
        Title=Character.Name;
        Details=FString::Printf(TEXT("%s  ·  %s\n%s\n\n%s\n\nAfinidades\n%s / %s / %s\n\nHabilidade inicial futura\n%s · %s"),
            Character.Id,Character.Difficulty,Character.Specialty,Character.Description,
            BreachMatch::Builds[Character.Affinities[0]-1].Name,
            BreachMatch::Builds[Character.Affinities[1]-1].Name,
            BreachMatch::Builds[Character.Affinities[2]-1].Name,Character.SkillId,Character.SkillName);
        const bool bAllowed=GetOwningPlayer<ABreachMenuController>()->CanSelectCharacter(Index);
        if (!Character.IsStarter())
        {
            Details+=TEXT("\n\nRequisitos de desbloqueio");
            for (const auto& Requirement : Character.Requirements)
            {
                const int32 Progress=Profile ? Profile->Value(Requirement.Metric) : 0;
                Details+=FString::Printf(TEXT("\n%s  %d/%d"),Requirement.Label,
                    FMath::Min(Progress,Requirement.Minimum),Requirement.Minimum);
            }
            if (Index==9 && !bAllowed) { Details+=TEXT("\nBarricadas ainda indisponíveis."); }
        }
        if (Buttons.IsValidIndex(PrimaryRow)) { Buttons[PrimaryRow]->SetIsEnabled(bAllowed); }
    }
    else
    {
        const auto& Weapon = BreachMatch::Weapons[Index];
        Title = Weapon.Name;
        Details = FString::Printf(TEXT("%s / %s\n%s\nDano %d · D%d · %s"), Weapon.Category, Weapon.Rarity,
            Weapon.Mode, Weapon.Damage, Weapon.DamageTier, BreachItems::AmmoClassName(Index));
        if (GetOwningPlayer<ABreachMenuController>()->GetMatchSetup().Mode == BreachSurvival::Mode)
        {
            const int32 Maximum = BreachSurvival::MaxWear(Weapon);
            Details += Maximum < 0 ? FString(TEXT("\nIndestrutível")) :
                FString::Printf(TEXT("\nDurabilidade máxima %d"), Maximum / BreachSurvival::WearUnit);
        }
        ABreachMenuScene* Scene = Cast<ABreachMenuScene>(GetOwningPlayer()->GetViewTarget());
        PreviewPlaceholder->SetVisibility(Scene && Scene->SetWeaponPreview(*BreachVisuals::WeaponPath(Index)) ?
            ESlateVisibility::Collapsed : ESlateVisibility::Visible);
    }
    const bool bConfirmed = Index == ConfirmedChoice(CurrentPage);
    const bool bLocked=CurrentPage==EPage::Characters &&
        !GetOwningPlayer<ABreachMenuController>()->CanSelectCharacter(Index);
    PreviewStatus->SetText(FText::FromString(bLocked ? TEXT("BLOQUEADO POR CONQUISTA") :
        bConfirmed ? TEXT("CONFIRMADO") : TEXT("SELECIONADO · AGUARDANDO CONFIRMAÇÃO")));
    PreviewStatus->SetColorAndOpacity(bConfirmed ? BreachBrand::SteelWhite : BreachBrand::HazardGold);
    PreviewTitle->SetText(FText::FromString(Title));
    PreviewDetails->SetText(FText::FromString(Details));
}

void UBreachMenuWidget::DrawMapSchematic(int32 Index)
{
    using namespace BreachBrand;
    MapSchematic->ClearChildren();
    const auto Block = [this](float Left, float Top, float Right, float Bottom, const FLinearColor& Color)
    {
        UBorder* Shape = WidgetTree->ConstructWidget<UBorder>();
        Shape->SetBrushColor(Color);
        UCanvasPanelSlot* ShapeSlot = MapSchematic->AddChildToCanvas(Shape);
        ShapeSlot->SetAnchors(FAnchors(Left, Top, Right, Bottom));
        ShapeSlot->SetOffsets(FMargin(0));
    };
    Block(0, 0, 1, 1, CarbonBlack);
    constexpr int32 GridLines = 12;
    for (int32 Line = 1; Line < GridLines; ++Line)
    {
        const float Fraction = static_cast<float>(Line) / GridLines;
        Block(Fraction, 0, Fraction + .002f, 1, Gunmetal);
        if (Line % 2 == 0) { Block(0, Fraction, 1, Fraction + .004f, Gunmetal); }
    }
    const float Branch = .31f + .13f * (Index % 3);
    const float End = .71f + .05f * (Index / 3);
    Block(.21f, .48f, End, .53f, Gunmetal);
    Block(Branch, .22f, Branch + .04f, .76f, Gunmetal);
    Block(.08f, .35f, .23f, .66f, Gunmetal);
    Block(Branch - .075f, .16f, Branch + .12f, .34f, Gunmetal);
    Block(Branch - .05f, .68f, Branch + .14f, .84f, Gunmetal);
    Block(End - .035f, .32f, End + .15f, .69f, Gunmetal);
    Block(.12f, .46f, .17f, .55f, HazardGold);
    Block(End + .03f, .46f, End + .08f, .55f, SteelWhite);
}

void UBreachMenuWidget::BuildLobby(EPage Page)
{
    using namespace BreachBrand;
    const auto AddLabel = [this](UVerticalBox* Box, const FString& Text, int32 Size, FName Typeface, const FLinearColor& Color)
    {
        UTextBlock* Label = AddText(Text, Size, Typeface, Color);
        Label->SetAutoWrapText(true);
        Box->AddChildToVerticalBox(Label)->SetPadding(FMargin(0, 0, 0, 8));
        return Label;
    };
    if (Page == EPage::Launch)
    {
        AddLabel(Panel, TEXT("Carregando partida…"), 26, TEXT("BoldCondensed"), SteelWhite);
        LaunchDelay = 0.35f;
        return;
    }
    if (Page == EPage::Difficulty)
    {
        AddLabel(Panel, TEXT("Dificuldade de playtest"), 24, TEXT("BoldCondensed"), SteelWhite);
        AddLabel(Panel, TEXT("1,00× é o padrão. Quantidade 0,00× desativa os zumbis."), 16, TEXT("Regular"), SteelWhite);
        for (int32 Index = 0; Index < 3; ++Index) { AddRow(TEXT(""), NAME_None, Index); }
        AddRow(TEXT("Voltar"), GET_FUNCTION_NAME_CHECKED(UBreachMenuWidget, Back));
        RefreshDifficulty();
        AddLabel(Panel, TEXT("←/→  Ajustar     Enter  Próximo valor     Esc  Voltar"), 15, TEXT("Regular"), SteelWhite);
        return;
    }

    const bool bLobby = Page == EPage::Lobby;
    const auto* Controller = GetOwningPlayer<ABreachMenuController>();
    const auto& Setup = GetOwningPlayer<ABreachMenuController>()->GetMatchSetup();
    const TCHAR* Heading = bLobby ? TEXT("Preparação da partida") : Page == EPage::Maps ? TEXT("Seleção de mapa") :
        Page == EPage::Characters ? TEXT("Seleção de personagem") : TEXT("Seleção de arma inicial");
    UHorizontalBox* HeadingRow = WidgetTree->ConstructWidget<UHorizontalBox>();
    Panel->AddChildToVerticalBox(HeadingRow)->SetPadding(FMargin(0, 4, 0, 12));
    UHorizontalBoxSlot* HeadingSlot = HeadingRow->AddChildToHorizontalBox(AddText(Heading, 36, TEXT("BoldCondensed"), SteelWhite));
    HeadingSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    const bool bSurvival = Setup.Mode == BreachSurvival::Mode;
    UHorizontalBoxSlot* ModeSlot = HeadingRow->AddChildToHorizontalBox(
        AddText(bSurvival ? TEXT("SOBREVIVÊNCIA") : TEXT("CLÁSSICO"), 17, TEXT("BoldCondensed"), HazardGold));
    ModeSlot->SetVerticalAlignment(VAlign_Center);
    UHorizontalBox* Columns = WidgetTree->ConstructWidget<UHorizontalBox>();
    Panel->AddChildToVerticalBox(Columns)->SetPadding(FMargin(0, 8, 0, 12));
    const auto AddColumn = [this, Columns](float Weight, const FLinearColor& Background, EVerticalAlignment Alignment)
    {
        UBorder* Frame = WidgetTree->ConstructWidget<UBorder>();
        Frame->SetBrushColor(Background);
        Frame->SetPadding(FMargin(18, 16));
        UVerticalBox* Content = WidgetTree->ConstructWidget<UVerticalBox>();
        Frame->SetContent(Content);
        Frame->SetVerticalAlignment(Alignment);
        UHorizontalBoxSlot* ColumnSlot = Columns->AddChildToHorizontalBox(Frame);
        FSlateChildSize Size(ESlateSizeRule::Fill);
        Size.Value = Weight;
        ColumnSlot->SetSize(Size);
        if (Columns->GetChildrenCount() > 1) { ColumnSlot->SetPadding(FMargin(12, 0, 0, 0)); }
        return Content;
    };
    RowsPanel = AddColumn(bLobby ? 0.38f : 0.34f, Gunmetal.CopyWithNewOpacity(0.88f), VAlign_Top);
    auto* Preview = AddColumn(bLobby ? 0.40f : 0.66f,
        CarbonBlack.CopyWithNewOpacity(bLobby || Page == EPage::Weapons ? 0.30f : 0.86f),
        bLobby || Page == EPage::Weapons ? VAlign_Bottom : VAlign_Center);

    if (bLobby)
    {
        AddLabel(RowsPanel, TEXT("CONFIGURAÇÃO"), 17, TEXT("BoldCondensed"), HazardGold);
        const auto& Map = BreachMatch::Maps[Setup.Map];
        const auto& Character = BreachMatch::Characters[Setup.Character];
        const auto& Weapon = BreachMatch::Weapons[Setup.Weapon];
        AddRow(TEXT("Modo de jogo"), GET_FUNCTION_NAME_CHECKED(UBreachMenuWidget, ToggleRulesMode), INDEX_NONE,
            bSurvival ? TEXT("Sobrevivência · durabilidade e portas especiais") :
                TEXT("Clássico · economia e munição limitada"), TEXT("↔"));
        AddRow(TEXT("Mapa"), GET_FUNCTION_NAME_CHECKED(UBreachMenuWidget, ChooseMap), INDEX_NONE, Map.Name, TEXT("→"));
        AddRow(TEXT("Personagem"), GET_FUNCTION_NAME_CHECKED(UBreachMenuWidget, ChooseCharacter), INDEX_NONE, Character.Name, TEXT("→"));
        AddRow(TEXT("Arma inicial"), GET_FUNCTION_NAME_CHECKED(UBreachMenuWidget, ChooseWeapon), INDEX_NONE,
            FString::Printf(TEXT("%s  /  %s"), Weapon.Name, Weapon.Category), TEXT("→"));
#if !UE_BUILD_SHIPPING
        AddRow(TEXT("Operação dev"), GET_FUNCTION_NAME_CHECKED(UBreachMenuWidget,CycleOperation), INDEX_NONE,
            BreachOperations::Label(Setup.Operation,Setup.HydraulicPolicy), TEXT("→"));
#endif
        AddRow(TEXT("Dificuldade"), GET_FUNCTION_NAME_CHECKED(UBreachMenuWidget, ShowDifficulty), INDEX_NONE,
            FString::Printf(TEXT("Vel. %.2f× · Qtd. %.2f×%s"), Setup.Difficulty.SpeedMultiplier(),
            Setup.Difficulty.PopulationMultiplier(), Setup.Difficulty.bGodMode ? TEXT(" · God Mode") : TEXT("")),
            TEXT("→"));
        PrimaryRow = Buttons.Num();
        AddRow(TEXT("Personalizar mapa e briefing"), GET_FUNCTION_NAME_CHECKED(UBreachMenuWidget, LaunchMatch),
            INDEX_NONE, FString(), TEXT("→"));
        AddRow(TEXT("Voltar"), GET_FUNCTION_NAME_CHECKED(UBreachMenuWidget, Back));
        LobbyStatus = AddLabel(RowsPanel, TEXT(""), 15, TEXT("Regular"), SteelWhite);

        AddLabel(Preview, TEXT("EQUIPAMENTO INICIAL"), 17, TEXT("BoldCondensed"), HazardGold);
        AddLabel(Preview, Weapon.Name, 45, TEXT("BoldCondensed"), SteelWhite);
        AddLabel(Preview, FString::Printf(TEXT("%s  /  %s"), Character.Name, Weapon.Category), 20, TEXT("Regular"), SteelWhite);

        auto* Team = AddColumn(0.22f, CarbonBlack.CopyWithNewOpacity(0.94f), VAlign_Top);
        AddLabel(Team, TEXT("EQUIPE  01 / 06"), 17, TEXT("BoldCondensed"), HazardGold);
        const APlayerState* PlayerState = Controller->GetPlayerState<APlayerState>();
        const FString Name = PlayerState ? PlayerState->GetPlayerName() : FString();
        AddLabel(Team, FString::Printf(TEXT("%s\n%s"), Name.IsEmpty() ? TEXT("Jogador local") : *Name,
            Character.Name), 19, TEXT("BoldCondensed"), SteelWhite);
        for (int32 Position = 2; Position <= 6; ++Position)
        {
            AddLabel(Team, FString::Printf(TEXT("%02d  Vaga livre"), Position), 16, TEXT("Regular"), SteelWhite);
        }
    }
    else
    {
        AddLabel(RowsPanel, Page == EPage::Maps ? TEXT("PERFIS DISPONÍVEIS") : TEXT("DISPONÍVEIS"),
            17, TEXT("BoldCondensed"), HazardGold);
        const auto AddEntries = [this](const auto& Catalog, auto ShouldInclude, auto Detail, auto Trailing)
        {
            for (int32 Index = 0; Index < static_cast<int32>(UE_ARRAY_COUNT(Catalog)); ++Index)
            {
                if (ShouldInclude(Catalog[Index]))
                {
                    AddRow(Catalog[Index].Name, NAME_None, Index, Detail(Catalog[Index]), Trailing(Catalog[Index]));
                }
            }
        };
        const auto IncludeAll = [](const auto&) { return true; };
        if (Page == EPage::Maps)
        {
            AddEntries(BreachMatch::Maps, IncludeAll, [](const auto& Map) { return Map.Scale; },
                [](const auto& Map) { return Map.Id; });
            AddLabel(Preview, TEXT("ESQUEMA CONCEITUAL"), 17, TEXT("BoldCondensed"), HazardGold);
            USizeBox* Diagram = WidgetTree->ConstructWidget<USizeBox>();
            Diagram->SetHeightOverride(192);
            MapSchematic = WidgetTree->ConstructWidget<UCanvasPanel>();
            Diagram->SetContent(MapSchematic);
            Preview->AddChildToVerticalBox(Diagram)->SetPadding(FMargin(0, 4, 0, 16));
        }
        if (Page == EPage::Characters || Page == EPage::Weapons)
        {
            LibraryScroll = WidgetTree->ConstructWidget<UScrollBox>();
            auto* ListFrame = WidgetTree->ConstructWidget<USizeBox>();
            ListFrame->SetHeightOverride(380);
            ListFrame->SetContent(LibraryScroll);
            RowsPanel->AddChildToVerticalBox(ListFrame);
            UVerticalBox* Actions = RowsPanel;
            RowsPanel = WidgetTree->ConstructWidget<UVerticalBox>();
            LibraryScroll->AddChild(RowsPanel);
            if (Page==EPage::Characters)
            {
                for (int32 I=0; I<UE_ARRAY_COUNT(BreachMatch::Characters); ++I)
                {
                    const auto& Character=BreachMatch::Characters[I];
                    AddRow(Character.Name, NAME_None, I, Character.Specialty,
                        I==Setup.Character ? TEXT("CONFIRMADO") :
                        Controller->CanSelectCharacter(I) ? TEXT("DISPONÍVEL") : TEXT("BLOQUEADO"));
                }
            }
            else
            {
                AddEntries(BreachMatch::Weapons, BreachMatch::CanStartWithWeapon,
                    [](const auto& Weapon) { return Weapon.Rarity; }, [](const auto& Weapon) { return Weapon.Category; });
            }
            RowsPanel = Actions;
            if (Page==EPage::Weapons)
            {
                PreviewPlaceholder = AddLabel(Preview, TEXT("Prévia 3D indisponível"), 17, TEXT("Regular"), SteelWhite);
            }
            else
            {
                if (auto* Icon=BreachVisuals::Icon(TEXT("users")))
                {
                    auto* Badge=WidgetTree->ConstructWidget<UImage>();
                    Badge->SetBrushFromTexture(Icon);
                    Badge->SetColorAndOpacity(HazardGold);
                    auto* Frame=WidgetTree->ConstructWidget<USizeBox>();
                    Frame->SetWidthOverride(32);
                    Frame->SetHeightOverride(32);
                    Frame->SetContent(Badge);
                    Preview->AddChildToVerticalBox(Frame)->SetHorizontalAlignment(HAlign_Left);
                }
            }
        }
        PrimaryRow = Buttons.Num();
        AddRow(TEXT("Confirmar seleção"), GET_FUNCTION_NAME_CHECKED(UBreachMenuWidget, ConfirmChoice), INDEX_NONE, FString(), TEXT("→"));
        AddRow(TEXT("Cancelar"), GET_FUNCTION_NAME_CHECKED(UBreachMenuWidget, Back));
#if !UE_BUILD_SHIPPING && !UE_BUILD_TEST
        if (Page==EPage::Characters)
        {
            const auto* Profile=GetGameInstance()->GetSubsystem<UBreachCharacterProfile>();
            AddRow(TEXT("Teste de personagens"),GET_FUNCTION_NAME_CHECKED(UBreachMenuWidget,ToggleCharacterPreview),
                INDEX_NONE,TEXT("Partidas de teste não registram conquistas."),
                Profile->IsPreviewEnabled() ? TEXT("LIGADO") : TEXT("DESLIGADO"));
        }
#endif
        PreviewStatus = AddLabel(Preview, TEXT(""), 17, TEXT("BoldCondensed"), HazardGold);
        PreviewTitle = AddLabel(Preview, TEXT(""), 37, TEXT("BoldCondensed"), SteelWhite);
        PreviewDetails = AddLabel(Preview, TEXT(""), 20, TEXT("Regular"), SteelWhite);
        if (Page == EPage::Maps)
        {
            AddLabel(Preview, TEXT("O layout final é gerado no briefing."), 17, TEXT("Regular"), SteelWhite);
        }
        PreviewChoice(PendingChoice);
    }
    AddLabel(Panel, bLobby ? TEXT("Esc  Voltar") : TEXT("↑/↓  Navegar     Enter  Selecionar     Esc  Cancelar"),
        15, TEXT("Regular"), SteelWhite);
}
