#pragma once

#include "CoreMinimal.h"

// BV-BRAND-MASTER-001 v2.0. Values are authored in sRGB.
namespace BreachBrand
{
    inline constexpr TCHAR Franchise[] = TEXT("BREACHVOID");
    inline constexpr TCHAR Subtitle[] = TEXT("LAST STAND");

    inline const FLinearColor CarbonBlack = FLinearColor::FromSRGBColor(FColor(0x14, 0x17, 0x1B));
    inline const FLinearColor Gunmetal = FLinearColor::FromSRGBColor(FColor(0x25, 0x2B, 0x31));
    inline const FLinearColor HazardGold = FLinearColor::FromSRGBColor(FColor(0xB5, 0x8B, 0x43));
    inline const FLinearColor SteelWhite = FLinearColor::FromSRGBColor(FColor(0xE5, 0xE7, 0xE9));
    inline const FLinearColor CriticalRed = FLinearColor::FromSRGBColor(FColor(0xA8, 0x3D, 0x36));
    inline const FLinearColor OperationalGreen = FLinearColor::FromSRGBColor(FColor(0x66, 0x81, 0x6D));
}
