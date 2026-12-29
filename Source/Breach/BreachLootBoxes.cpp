#include "BreachLootBoxes.h"
#include "Internationalization/Culture.h"
#include "Internationalization/Internationalization.h"

#define LOCTEXT_NAMESPACE "BreachLootBoxes"

FText BreachLootBoxes::Name(EBreachLootBox Type)
{
    const bool bEnglish = FInternationalization::Get().GetCurrentLanguage()->GetTwoLetterISOLanguageName() == TEXT("en");
    switch (Type)
    {
        case EBreachLootBox::Weapon:
            return bEnglish ? LOCTEXT("WeaponEn", "Weapon Loot Box") : LOCTEXT("WeaponPt", "Caixa de Armamento");
        case EBreachLootBox::Item:
            return bEnglish ? LOCTEXT("ItemEn", "Item Loot Box") : LOCTEXT("ItemPt", "Caixa de Itens");
        default:
            return bEnglish ? LOCTEXT("MiscEn", "Miscellaneous Loot Box") : LOCTEXT("MiscPt", "Caixa de Miscelânea");
    }
}

#undef LOCTEXT_NAMESPACE

const TCHAR* BreachLootBoxes::Icon(EBreachLootBox Type)
{
    switch (Type)
    {
        case EBreachLootBox::Weapon: return TEXT("P01");
        case EBreachLootBox::Item: return TEXT("boxes");
        default: return TEXT("package");
    }
}
