#include "BreachMenuWidget.h"
#include "../BreachCombat.h"
#include "../BreachVisuals.h"

#include "../BreachBrand.h"
#include "../BreachPrototype.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/World.h"
#include "Engine/Texture2D.h"

void UBreachMenuWidget::ShowBestiary() { TransitionTo(EPage::Bestiary); }
void UBreachMenuWidget::ShowItems() { TransitionTo(EPage::Items); }

void UBreachMenuWidget::SelectLibraryEntry(int32 Index)
{
    if (bTransitioning || !LibraryEntries.IsValidIndex(Index)) { return; }
    PendingChoice = Index;
    SetFocusIndex(RowChoices.IndexOfByKey(Index));
    const FLibraryEntry& Entry = LibraryEntries[Index];
    PreviewTitle->SetText(FText::FromString(Entry.Name));
    PreviewDetails->SetText(FText::FromString(Entry.Details));
    PreviewStatus->SetText(FText::FromString(Entry.Status));
    PreviewStatus->SetColorAndOpacity(Entry.Accent);
    if (LibraryIcon)
    {
        UTexture2D* Texture = BreachVisuals::Icon(Entry.Icon);
        LibraryIcon->SetBrushFromTexture(Texture);
        LibraryIcon->SetVisibility(Texture ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    }
}

void UBreachMenuWidget::BuildLibrary(EPage Page)
{
    using namespace BreachBrand;
    const bool bBestiary = Page == EPage::Bestiary;
    if (bBestiary)
    {
        const ABreachGameMode* Mode = GetWorld()->GetAuthGameMode<ABreachGameMode>();
        const UBreachMapConfig& Config = *(Mode ? Mode : GetDefault<ABreachGameMode>())->GetMapCatalogConfig();
        for (const FBreachEnemyChoice& Enemy : BreachEnemies::GetCatalog(Config))
        {
            const FString Name = !Enemy.DisplayName.IsEmpty() ? Enemy.DisplayName.ToString() :
                Enemy.EnemyClass ? Enemy.EnemyClass->GetDisplayNameText().ToString() : TEXT("Infectado");
            LibraryEntries.Add({Name, Enemy.BossPhases > 0 ? TEXT("CHEFE") : TEXT("INFECTADO"),
                FString::Printf(TEXT("%s · %s\nResistência R%d · %.0f cm/s\n%d PV%s · %d XP por eliminação"),
                    *Enemy.EnemyType.ToString(), *Enemy.Role.ToString(), FMath::Max(1, Enemy.ResistanceTier),
                    FMath::Clamp(Enemy.Speed, 50.0f, 700.0f), Enemy.MaxHealth > 0 ? Enemy.MaxHealth :
                        FMath::RoundToInt(FMath::Max(1, Enemy.Health) * BreachCombat::LegacyHitPoints),
                    Enemy.BossPhases > 0 ? TEXT(" por fase") : TEXT(""), FMath::Max(0, Enemy.XPReward)),
                Enemy.Color});
        }
    }
    else
    {
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(BreachMatch::Weapons); ++Index)
        {
            const auto& Weapon = BreachMatch::Weapons[Index];
            LibraryEntries.Add({Weapon.Name, Weapon.Rarity,
                FString::Printf(TEXT("%s · %s · %s\n%s\nDano %d · D%d · Alcance %g m · Capacidade %d"),
                    Weapon.Id, Weapon.Category, BreachItems::AmmoClassName(Index), Weapon.Mode,
                    Weapon.Damage, Weapon.DamageTier, Weapon.Range, Weapon.Capacity),
                HazardGold, Weapon.Id});
        }
        for (const auto& Item : BreachItems::GetCatalog())
        {
            if (!BreachVisuals::ItemId(Item.Kind)) { continue; }
            FBreachItem IconItem;
            IconItem.Kind = Item.Kind;
            FString Details = Item.bAvailable ? (Item.bAmmo ? TEXT("Vai direto para a reserva da classe.") :
                TEXT("Encontrado ao pesquisar compartimentos. Ocupa um espaço no inventário.")) :
                TEXT("Cadastrado no projeto. Ainda não aparece no saque.");
            if (Item.Charges > 0 && Item.bAvailable)
            {
                Details += FString::Printf(TEXT("\n%s   %d"), Item.bAmmo ? TEXT("Unidades por drop") :
                    TEXT("Valor ou cargas iniciais"), Item.Charges);
            }
            if (Item.Kind == EBreachItemKind::Spotlight) { Details = TEXT("Pesquise dois itens de uma vez."); }
            LibraryEntries.Add({Item.Name, Item.bAvailable ? TEXT("NO SAQUE") : TEXT("PENDENTE"),
                MoveTemp(Details), Item.bAvailable ? HazardGold : SteelWhite, BreachVisuals::IconForItem(IconItem)});
        }
    }

    const auto AddLabel = [this](UVerticalBox* ChildPanel, const FString& Text, int32 Size, const FLinearColor& Color)
    {
        UTextBlock* Label = AddText(Text, Size, TEXT("BoldCondensed"), Color);
        Label->SetAutoWrapText(true);
        ChildPanel->AddChildToVerticalBox(Label)->SetPadding(FMargin(0, 0, 0, 8));
        return Label;
    };
    AddLabel(Panel, FString::Printf(TEXT("%s  /  %d"), bBestiary ? TEXT("Bestiário") : TEXT("Itens"),
        LibraryEntries.Num()), 36, SteelWhite);
    UHorizontalBox* Columns = WidgetTree->ConstructWidget<UHorizontalBox>();
    Panel->AddChildToVerticalBox(Columns)->SetPadding(FMargin(0, 8, 0, 8));
    USizeBox* ListBox = WidgetTree->ConstructWidget<USizeBox>();
    ListBox->SetWidthOverride(550);
    ListBox->SetHeightOverride(480);
    LibraryScroll = WidgetTree->ConstructWidget<UScrollBox>();
    ListBox->SetContent(LibraryScroll);
    Columns->AddChildToHorizontalBox(ListBox)->SetPadding(FMargin(0, 0, 12, 0));
    RowsPanel = WidgetTree->ConstructWidget<UVerticalBox>();
    LibraryScroll->AddChild(RowsPanel);
    for (int32 Index = 0; Index < LibraryEntries.Num(); ++Index)
    {
        AddRow(LibraryEntries[Index].Name, NAME_None, Index);
    }
    UBorder* DetailsFrame = WidgetTree->ConstructWidget<UBorder>();
    DetailsFrame->SetBrushColor(CarbonBlack.CopyWithNewOpacity(0.92f));
    DetailsFrame->SetPadding(FMargin(24));
    Columns->AddChildToHorizontalBox(DetailsFrame)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    UVerticalBox* DetailsPanel = WidgetTree->ConstructWidget<UVerticalBox>();
    DetailsFrame->SetContent(DetailsPanel);
    PreviewStatus = AddLabel(DetailsPanel, TEXT(""), 18, HazardGold);
    if (!bBestiary)
    {
        auto* IconBox = WidgetTree->ConstructWidget<USizeBox>();
        IconBox->SetHeightOverride(104);
        IconBox->SetWidthOverride(104);
        LibraryIcon = WidgetTree->ConstructWidget<UImage>();
        IconBox->SetContent(LibraryIcon);
        DetailsPanel->AddChildToVerticalBox(IconBox)->SetHorizontalAlignment(HAlign_Left);
    }
    PreviewTitle = AddLabel(DetailsPanel, TEXT(""), 40, SteelWhite);
    PreviewDetails = AddLabel(DetailsPanel, TEXT(""), 22, SteelWhite);
    if (LibraryEntries.IsEmpty())
    {
        PreviewDetails->SetText(FText::FromString(TEXT("Nenhuma entrada disponível.")));
    }
    else
    {
        SelectLibraryEntry(0);
    }
    RowsPanel = Panel;
    AddRow(TEXT("Voltar"), GET_FUNCTION_NAME_CHECKED(UBreachMenuWidget, Back));
}
