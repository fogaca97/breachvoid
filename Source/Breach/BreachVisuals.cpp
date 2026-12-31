#include "BreachVisuals.h"

#include "BreachInventory.h"
#include "BreachMatchSetup.h"
#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "UObject/StrongObjectPtr.h"

namespace
{
    using FVisualItemKind = EBreachItemKind;
    struct FVisualItem { FVisualItemKind Kind; const TCHAR* Id; const TCHAR* Icon; };
    constexpr FVisualItem Items[] = {
        {FVisualItemKind::Medical,TEXT("ITM-01"),TEXT("medkit")},{FVisualItemKind::Ammunition,TEXT("ITM-02"),TEXT("bullet-light")},
        {FVisualItemKind::RifleAmmo,TEXT("ITM-03"),TEXT("bullet-medium")},{FVisualItemKind::HeavyAmmo,TEXT("ITM-04"),TEXT("bullet-heavy")},
        {FVisualItemKind::ShotgunAmmo,TEXT("ITM-05"),TEXT("shells")},{FVisualItemKind::ExplosiveAmmo,TEXT("ITM-06"),TEXT("bomb")},
        {FVisualItemKind::Fuel,TEXT("ITM-07"),TEXT("fuel")},{FVisualItemKind::SpecialAmmo,TEXT("ITM-08"),TEXT("battery-charging")},
        {FVisualItemKind::XPSupply,TEXT("ITM-09"),TEXT("cpu")},{FVisualItemKind::Vest,TEXT("ITM-10"),TEXT("vest")},
        {FVisualItemKind::Helmet,TEXT("ITM-11"),TEXT("hard-hat")},{FVisualItemKind::Sight,TEXT("ITM-12"),TEXT("target")},
        {FVisualItemKind::Light,TEXT("ITM-13"),TEXT("flashlight")},{FVisualItemKind::Grip,TEXT("ITM-14"),TEXT("grip")},
        {FVisualItemKind::Suppressor,TEXT("ITM-15"),TEXT("cylinder")},{FVisualItemKind::AlternateMagazine,TEXT("ITM-16"),TEXT("magazine")},
        {FVisualItemKind::Turret,TEXT("ITM-17"),TEXT("crosshair")},{FVisualItemKind::Robot,TEXT("ITM-18"),TEXT("bot")},
        {FVisualItemKind::Detector,TEXT("ITM-19"),TEXT("radar")},{FVisualItemKind::Decoy,TEXT("ITM-20"),TEXT("radio")},
        {FVisualItemKind::Defense,TEXT("ITM-21"),TEXT("shield-check")},{FVisualItemKind::Keycard,TEXT("ITM-22"),TEXT("credit-card")},
        {FVisualItemKind::AccessTool,TEXT("ITM-23"),TEXT("scan-line")},{FVisualItemKind::Spotlight,TEXT("ITM-24"),TEXT("necklace")},
    };
    static_assert(UE_ARRAY_COUNT(Items) == 24);
}

const TCHAR* BreachVisuals::ItemId(EBreachItemKind Kind)
{
    for (const FVisualItem& Entry : Items) { if (Entry.Kind == Kind) { return Entry.Id; } }
    return nullptr;
}

const TCHAR* BreachVisuals::IconForItem(const FBreachItem& Item)
{
    if (Item.Kind == FVisualItemKind::Weapon)
    {
        if (const auto* Weapon = BreachMatch::WeaponAt(Item.Weapon)) { return Weapon->Id; }
    }
    if (Item.Kind == FVisualItemKind::AmmoCrate) { return TEXT("ammo-box"); }
    if (Item.Kind == FVisualItemKind::RepairKit) { return TEXT("cog"); }
    if (Item.Kind == FVisualItemKind::Grenade) { return TEXT("circle-alert"); }
    const FVisualItemKind Ammo = BreachItems::CanonicalAmmo(Item.Kind);
    const FVisualItemKind Kind = Ammo == FVisualItemKind::Empty ? Item.Kind : Ammo;
    for (const FVisualItem& Entry : Items) { if (Entry.Kind == Kind) { return Entry.Icon; } }
    return nullptr;
}

FLinearColor BreachVisuals::ItemTint(EBreachItemKind Kind)
{
    switch (BreachItems::CanonicalAmmo(Kind))
    {
        case FVisualItemKind::Ammunition: return FLinearColor::FromSRGBColor(FColor(0x64,0xcb,0x82));
        case FVisualItemKind::RifleAmmo: return FLinearColor::FromSRGBColor(FColor(0x55,0xae,0xff));
        case FVisualItemKind::HeavyAmmo: return FLinearColor::FromSRGBColor(FColor(0xe5,0x48,0x48));
        case FVisualItemKind::ShotgunAmmo: return FLinearColor::FromSRGBColor(FColor(0xf8,0x83,0x37));
        case FVisualItemKind::ExplosiveAmmo: return FLinearColor::FromSRGBColor(FColor(0xff,0xd8,0x53));
        case FVisualItemKind::SpecialAmmo: return FLinearColor::FromSRGBColor(FColor(0xab,0x78,0xff));
        case FVisualItemKind::Fuel: return FLinearColor::FromSRGBColor(FColor(0x99,0xa0,0xa8));
        default: return FLinearColor::FromSRGBColor(FColor(0xe8,0xeb,0xed));
    }
}

UTexture2D* BreachVisuals::Icon(const TCHAR* Name)
{
    if (!Name || !*Name) { return nullptr; }
    static TMap<FName, TStrongObjectPtr<UTexture2D>> Cache;
    const FName Key(Name);
    if (const auto* Existing = Cache.Find(Key)) { return Existing->Get(); }
    const FString Path = FPaths::ProjectContentDir() / TEXT("BreachVisuals/Icons") / (FString(Name) + TEXT(".png"));
    UTexture2D* Texture = FPaths::FileExists(Path) ? FImageUtils::ImportFileAsTexture2D(Path) : nullptr;
    Cache.Add(Key, TStrongObjectPtr<UTexture2D>(Texture));
    return Texture;
}

FString BreachVisuals::WeaponPath(int32 Index)
{
    const auto* Weapon = BreachMatch::WeaponAt(Index);
    if (!Weapon) { return {}; }
    static const TMap<FName, FString> Imported = {
#include "BreachFreeWeaponMeshes.inl"
    };
    if (const auto* Mesh = Imported.Find(FName(Weapon->Id)))
    {
        if (FPackageName::DoesPackageExist(FPackageName::ObjectPathToPackageName(*Mesh))) { return *Mesh; }
    }
    const FString Package = FString::Printf(TEXT("/Game/Breach/Weapons/SM_%s"), Weapon->Id);
    return !FCString::Stricmp(Weapon->Id, TEXT("SM02")) || !FPackageName::DoesPackageExist(Package) ?
        FString(Weapon->Package) : Package + TEXT(".SM_") + Weapon->Id;
}
