#pragma once

#include "BreachMatchSetup.h"
#include "Engine/DeveloperSettings.h"
#include "BreachSurvival.generated.h"

UENUM()
enum class EBreachDoorMethod : uint8 { Manual, Forced, Card };

UCLASS(Config=Game, DefaultConfig, meta=(DisplayName="BREACH - Sobrevivência"))
class UBreachSurvivalSettings : public UDeveloperSettings
{
    GENERATED_BODY()
public:
    UPROPERTY(Config, EditAnywhere, Category="Portas", meta=(ClampMin="0", ClampMax="100")) int32 ForcedWeight=25;
    UPROPERTY(Config, EditAnywhere, Category="Portas", meta=(ClampMin="0", ClampMax="100")) int32 CardWeight=20;
    UPROPERTY(Config, EditAnywhere, Category="Portas", meta=(ClampMin="0.25")) float ForceSeconds=2.5f;
    UPROPERTY(Config, EditAnywhere, Category="Armas", meta=(ClampMin="1", ClampMax="100")) int32 RepairPercent=35;
    UPROPERTY(Config, EditAnywhere, Category="Armas", meta=(ClampMin="0", ClampMax="100")) int32 RepairWeight=8;
    UPROPERTY(Config, EditAnywhere, Category="Armas", meta=(ClampMin="0.1")) float EnergyCoolingRate=25.f;
};

namespace BreachSurvival
{
    inline constexpr TCHAR Mode[] = TEXT("Survival");
    inline constexpr int32 WearUnit=1000;
    inline int32 MaxWear(const BreachMatch::FWeapon& Weapon)
    {
        const FStringView Id(Weapon.Id);
        if (Weapon.RarityTier>=4 || Id==TEXT("HW01") || Id==TEXT("HW02") ||
            Id==TEXT("EX04") || Id==TEXT("EX08") || Id==TEXT("ML07")) { return -1; }
        constexpr int32 Reference[]={825,594,400,244};
        return FMath::DivideAndRoundUp(140,FMath::Max(1,Weapon.Damage)) *
            Reference[FMath::Clamp(Weapon.RarityTier,0,3)] * WearUnit;
    }
    inline bool Continuous(const BreachMatch::FWeapon& Weapon)
    {
        const FStringView Id(Weapon.Id);
        return Id==TEXT("HW01")||Id==TEXT("HW02")||Id==TEXT("EX04")||Id==TEXT("EX08")||
            Id==TEXT("ML05")||Id==TEXT("ML07");
    }
}
